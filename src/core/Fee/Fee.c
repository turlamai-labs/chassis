/**
 * @file Fee.c
 * @module Fee
 * @brief Flash EEPROM emulation.
 * @description
 *   A sector starts with a header page: marker 0xA5, a sequence number
 *   and its CRC. A record is a header page followed by the data, page by
 *   page. The record header holds the block number, the length, the CRC
 *   of the data, the CRC of the first six bytes and a status byte that an
 *   invalidation clears. Fee_Init scans the sectors from the oldest to
 *   the active one and keeps the newest record of every block in the
 *   index. A write appends a record to the active sector; when the
 *   sector is full the live records are copied into the next sector,
 *   which becomes the active one, and the remaining sectors are erased.
 * @srs SRS_Fee_00001 SRS_Fee_00002 SRS_Fee_00003 SRS_Fee_00004
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define FEE_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Crc.h"
#include "Fls.h"
#include "Fee.h"
#include "Fee_Cfg.h"

/* Development error detection is on unless the configuration switches it off. */
#ifndef FEE_DEV_ERROR_DETECT
#define FEE_DEV_ERROR_DETECT                (STD_ON)
#endif

#define FEE_MODULE_ID                       (0x0024U)

/* Service identifiers towards Det. */
#define FEE_SID_INIT                        (0x01U)
#define FEE_SID_DEINIT                      (0x0AU)
#define FEE_SID_WRITE                       (0x02U)
#define FEE_SID_READ                        (0x03U)
#define FEE_SID_INVALIDATE                  (0x05U)
#define FEE_SID_ERASE_IMMEDIATE             (0x07U)

/* Layout of the record header page. */
#define FEE_RECORD_HEADER_SIZE              (8U)
#define FEE_RECORD_STATUS_VALID             (0xFFU)
#define FEE_RECORD_STATUS_INVALID           (0x00U)

/* Layout of the sector header page. */
#define FEE_SECTOR_MARKER                   (0xA5U)
#define FEE_SECTOR_HEADER_SIZE              (4U)

/* The index entry of a block that has no record. */
#define FEE_INDEX_INVALID                   (0U)
#define FEE_INDEX_VALID                     (1U)

/** Where the newest record of one block lies. */
typedef struct
{
    uint8 Sector;                           /* Sector of the record. */
    Fls_AddressType Offset;                 /* Record start inside the sector. */
    uint8 Valid;                            /* FEE_INDEX_VALID or FEE_INDEX_INVALID. */
    uint16 Length;                          /* Data bytes of the record. */
} Fee_IndexEntry;

/** The configuration of the last Fee_Init; NULL_PTR before it. */
static const Fee_ConfigType * Fee_Config = NULL;

static Fee_IndexEntry Index[FEE_BLOCK_COUNT];
static uint32 SectorSize = 0U;              /* Bytes of one sector. */
static uint8 Active = 0U;                   /* Sector that takes new records. */
static uint16 ActiveSequence = 0U;          /* Sequence number of the active sector. */
static uint32 ActiveUsed = 0U;              /* Bytes of the active sector behind its last record. */
static MemIf_JobResultType JobResult = MEMIF_JOB_PENDING;

/** One page as it goes to the flash. */
static uint8 Page[FEE_VIRTUAL_PAGE_SIZE];

/**
 * @brief Report a development error.
 * @param[in] ApiId Service identifier.
 * @param[in] ErrorId Error identifier.
 */
static void Fee_ReportError(uint8 ApiId, uint8 ErrorId)
{
#if defined(FEE_DEV_ERROR_DETECT) && (FEE_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)FEE_MODULE_ID, 0U, ApiId, ErrorId);
#else
    (void)ApiId;
    (void)ErrorId;
#endif
}

/**
 * @brief Return the first byte of a sector inside the flash area.
 * @param[in] Sector Sector number.
 * @return Fls address of the sector.
 */
static Fls_AddressType Fee_SectorAddress(uint8 Sector)
{
    return Fee_Config->FeeBaseAddress + ((Fls_AddressType)Sector * SectorSize);
}

/**
 * @brief Round a byte count up to a multiple of the page size.
 * @param[in] Length Byte count.
 * @return Length rounded up to pages.
 */
static uint32 Fee_RoundToPages(uint32 Length)
{
    const uint32 page = (uint32)FEE_VIRTUAL_PAGE_SIZE;
    return ((Length + page - 1U) / page) * page;
}

/**
 * @brief Bytes a record with Length data bytes occupies.
 * @param[in] Length Data bytes.
 * @return Record size, a multiple of the page size.
 */
static uint32 Fee_RecordSize(uint16 Length)
{
    return FEE_VIRTUAL_PAGE_SIZE + Fee_RoundToPages((uint32)Length);
}

/**
 * @brief Store a 16-bit value in two bytes, high byte first.
 * @param[out] Bytes The two bytes.
 * @param[in] Value The value.
 */
static void Fee_Put16(uint8 * Bytes, uint16 Value)
{
    Bytes[0] = (uint8)(Value >> 8);
    Bytes[1] = (uint8)(Value & 0xFFU);
}

/**
 * @brief Read a 16-bit value from two bytes, high byte first.
 * @param[in] Bytes The two bytes.
 * @return The value.
 */
static uint16 Fee_Get16(const uint8 * Bytes)
{
    return (uint16)(((uint16)Bytes[0] << 8) | (uint16)Bytes[1]);
}

/**
 * @brief Write one page at a page boundary.
 * @description Bytes behind the data of the last page stay erased (0xFF).
 * @param[in] Address Page address inside the flash area.
 * @param[in] Data Bytes of the page; may be NULL_PTR for an empty page.
 * @param[in] Length Bytes to copy into the page; at most the page size.
 * @return E_OK when the flash holds the page, E_NOT_OK when the job failed.
 */
static Std_ReturnType Fee_WritePage(Fls_AddressType Address, const uint8 * Data, uint16 Length)
{
    uint16 i;
    for (i = 0U; i < FEE_VIRTUAL_PAGE_SIZE; i++)
    {
        Page[i] = (i < Length) ? Data[i] : 0xFFU;
    }
    if (Fls_Write(Address, Page, (Fls_LengthType)FEE_VIRTUAL_PAGE_SIZE) != E_OK)
    {
        return E_NOT_OK;
    }
    return (Fls_GetJobResult() == MEMIF_JOB_OK) ? E_OK : E_NOT_OK;
}

/**
 * @brief Write bytes page by page, the last page padded with 0xFF.
 * @param[in] Address Page address inside the flash area.
 * @param[in] Data Bytes to write; must not be NULL_PTR.
 * @param[in] Length Number of bytes.
 * @return E_OK when the flash holds the bytes, E_NOT_OK when a job failed.
 */
static Std_ReturnType Fee_WriteBytes(Fls_AddressType Address, const uint8 * Data, uint16 Length)
{
    uint32 i;
    for (i = 0U; i < Length; i += FEE_VIRTUAL_PAGE_SIZE)
    {
        const uint16 chunk = (uint16)(((Length - i) > FEE_VIRTUAL_PAGE_SIZE) ? FEE_VIRTUAL_PAGE_SIZE : (Length - i));
        if (Fee_WritePage(Address + i, &Data[i], chunk) != E_OK)
        {
            return E_NOT_OK;
        }
    }
    return E_OK;
}

/**
 * @brief Read the header page of a record.
 * @param[in] Address Record address inside the flash area.
 * @param[out] BlockNumber Block number of the record.
 * @param[out] Length Data length of the record.
 * @param[out] DataCrc CRC of the data of the record.
 * @param[out] Valid Set to 1 when the header is intact and the record is not invalidated.
 * @return 1 when a record header stands here, 0 when the page is empty or damaged.
 */
static uint8 Fee_ReadRecordHeader(Fls_AddressType Address, Fee_BlockNumberType * BlockNumber, uint16 * Length,
                                  uint16 * DataCrc, uint8 * Valid)
{
    uint8 header[FEE_RECORD_HEADER_SIZE];
    if (Fls_Read(Address, header, FEE_RECORD_HEADER_SIZE) != E_OK)
    {
        return 0U;
    }
    /* An erased page is the end of the sector. */
    if ((header[0] == 0xFFU) && (header[1] == 0xFFU) && (header[7] == 0xFFU))
    {
        return 0U;
    }
    if (Crc_CalculateCRC8(header, 6U, 0xFFU) != header[6])
    {
        return 0U;
    }
    *BlockNumber = Fee_Get16(&header[0]);
    *Length = Fee_Get16(&header[2]);
    *DataCrc = Fee_Get16(&header[4]);
    *Valid = (header[7] == FEE_RECORD_STATUS_VALID) ? 1U : 0U;
    return 1U;
}

/**
 * @brief Read the header page of a sector.
 * @param[in] Sector Sector number.
 * @param[out] Sequence Sequence number written into the header.
 * @return 1 when the sector is formatted, 0 when it is erased or damaged.
 */
static uint8 Fee_ReadSectorHeader(uint8 Sector, uint16 * Sequence)
{
    uint8 header[FEE_SECTOR_HEADER_SIZE];
    if (Fls_Read(Fee_SectorAddress(Sector), header, FEE_SECTOR_HEADER_SIZE) != E_OK)
    {
        return 0U;
    }
    if ((header[0] != FEE_SECTOR_MARKER) || (Crc_CalculateCRC8(header, 3U, 0xFFU) != header[3]))
    {
        return 0U;
    }
    *Sequence = Fee_Get16(&header[1]);
    return 1U;
}

/**
 * @brief Erase a sector and write its header.
 * @param[in] Sector Sector number.
 * @param[in] Sequence Sequence number of the sector.
 * @return E_OK when the sector is ready, E_NOT_OK when a job failed.
 */
static Std_ReturnType Fee_FormatSector(uint8 Sector, uint16 Sequence)
{
    uint8 header[FEE_VIRTUAL_PAGE_SIZE];
    if (Fls_Erase(Fee_SectorAddress(Sector), SectorSize) != E_OK)
    {
        return E_NOT_OK;
    }
    if (Fls_GetJobResult() != MEMIF_JOB_OK)
    {
        return E_NOT_OK;
    }
    header[0] = FEE_SECTOR_MARKER;
    Fee_Put16(&header[1], Sequence);
    header[3] = Crc_CalculateCRC8(header, 3U, 0xFFU);
    return Fee_WritePage(Fee_SectorAddress(Sector), header, FEE_SECTOR_HEADER_SIZE);
}

/**
 * @brief Scan the sectors and fill the index.
 * @description The sectors are visited from the one after the active sector up to the active sector, so the newest record of a block is written last.
 * @return E_OK when every sector was read, E_NOT_OK when a job failed.
 */
static Std_ReturnType Fee_Scan(void)
{
    uint16 s;
    uint16 b;
    uint16 highest = 0U;
    sint8 found = -1;
    uint16 sequence;
    uint8 i;

    for (s = 0U; s < Fee_Config->FeeSectorCount; s++)
    {
        if (Fee_ReadSectorHeader((uint8)s, &sequence) != 0U)
        {
            if ((found < 0) || (sequence > highest))
            {
                highest = sequence;
                found = (sint8)s;
            }
        }
    }
    if (found < 0)
    {
        /* An erased region: start with the first sector. */
        return E_NOT_OK;
    }
    Active = (uint8)found;
    ActiveSequence = highest;
    for (b = 0U; b < FEE_BLOCK_COUNT; b++)
    {
        Index[b].Valid = FEE_INDEX_INVALID;
        Index[b].Length = 0U;
    }
    ActiveUsed = FEE_VIRTUAL_PAGE_SIZE;
    for (i = 1U; i <= (uint8)Fee_Config->FeeSectorCount; i++)
    {
        const uint8 sector = (uint8)((Active + i) % Fee_Config->FeeSectorCount);
        Fls_AddressType offset = FEE_VIRTUAL_PAGE_SIZE;
        for (;;)
        {
            Fls_AddressType address = Fee_SectorAddress(sector) + offset;
            Fee_BlockNumberType block;
            uint16 length;
            uint16 crc;
            uint8 valid;
            if ((offset + FEE_VIRTUAL_PAGE_SIZE) > SectorSize)
            {
                break;
            }
            if (Fee_ReadRecordHeader(address, &block, &length, &crc, &valid) == 0U)
            {
                break;
            }
            if ((block >= 1U) && (block <= FEE_BLOCK_COUNT))
            {
                Index[block - 1U].Sector = sector;
                Index[block - 1U].Offset = offset;
                Index[block - 1U].Valid = (valid != 0U) ? FEE_INDEX_VALID : FEE_INDEX_INVALID;
                Index[block - 1U].Length = length;
            }
            offset += Fee_RecordSize(length);
            if (sector == Active)
            {
                ActiveUsed = offset;
            }
        }
    }
    return E_OK;
}

/**
 * @brief Move the live records into the next sector and make it the active one.
 * @return E_OK when every live record was copied, E_NOT_OK when a job failed.
 */
static Std_ReturnType Fee_CollectGarbage(void)
{
    const uint8 target = (uint8)((Active + 1U) % Fee_Config->FeeSectorCount);
    const Fls_AddressType base = Fee_SectorAddress(target);
    uint32 offset = FEE_VIRTUAL_PAGE_SIZE;
    uint16 b;
    uint16 i;
    uint8 sector;

    if (Fee_FormatSector(target, (uint16)(ActiveSequence + 1U)) != E_OK)
    {
        return E_NOT_OK;
    }
    for (b = 0U; b < FEE_BLOCK_COUNT; b++)
    {
        Fls_AddressType source;
        uint8 header[FEE_RECORD_HEADER_SIZE];
        if (Index[b].Valid != FEE_INDEX_VALID)
        {
            continue;
        }
        source = Fee_SectorAddress(Index[b].Sector) + Index[b].Offset;
        /* The header page is copied and the status byte is valid again. */
        if (Fls_Read(source, header, FEE_RECORD_HEADER_SIZE) != E_OK)
        {
            return E_NOT_OK;
        }
        header[7] = FEE_RECORD_STATUS_VALID;
        if (Fee_WritePage(base + offset, header, FEE_RECORD_HEADER_SIZE) != E_OK)
        {
            return E_NOT_OK;
        }
        offset += FEE_VIRTUAL_PAGE_SIZE;
        for (i = 0U; i < Index[b].Length; i += FEE_VIRTUAL_PAGE_SIZE)
        {
            const uint16 rest = (uint16)(Index[b].Length - i);
            const uint16 chunk = (uint16)((rest > FEE_VIRTUAL_PAGE_SIZE) ? FEE_VIRTUAL_PAGE_SIZE : rest);
            if (Fls_Read(source + FEE_VIRTUAL_PAGE_SIZE + i, Page, chunk) != E_OK)
            {
                return E_NOT_OK;
            }
            if (Fee_WritePage(base + offset, Page, chunk) != E_OK)
            {
                return E_NOT_OK;
            }
            offset += FEE_VIRTUAL_PAGE_SIZE;
        }
        Index[b].Sector = target;
        Index[b].Offset = offset - Fee_RecordSize(Index[b].Length);
    }
    Active = target;
    ActiveSequence = (uint16)(ActiveSequence + 1U);
    ActiveUsed = offset;
    /* Every other sector holds stale records only. */
    for (sector = 0U; sector < Fee_Config->FeeSectorCount; sector++)
    {
        if ((sector != target) && (Fls_Erase(Fee_SectorAddress(sector), SectorSize) != E_OK))
        {
            return E_NOT_OK;
        }
    }
    return E_OK;
}

/**
 * @brief Copy the newest record of a block.
 * @param[in] Entry Index entry of the block.
 * @param[out] DataPtr Buffer that receives the bytes.
 * @param[in] Length Capacity of the buffer.
 * @return E_OK when the bytes were read, E_NOT_OK when a job failed.
 */
static Std_ReturnType Fee_CopyRecord(const Fee_IndexEntry * Entry, uint8 * DataPtr, uint16 Length)
{
    const Fls_AddressType data = Fee_SectorAddress(Entry->Sector) + Entry->Offset + FEE_VIRTUAL_PAGE_SIZE;
    const uint16 count = (Length < Entry->Length) ? Length : Entry->Length;
    return (Fls_Read(data, DataPtr, (Fls_LengthType)count) == E_OK) ? E_OK : E_NOT_OK;
}

/**
 * @brief Find the index entry of a block number.
 * @param[in] BlockNumber Number of the block.
 * @return The entry or NULL_PTR when the number is no configured block.
 */
static Fee_IndexEntry * Fee_EntryOf(Fee_BlockNumberType BlockNumber)
{
    if ((BlockNumber < 1U) || (BlockNumber > FEE_BLOCK_COUNT))
    {
        return NULL;
    }
    return &Index[BlockNumber - 1U];
}

Std_ReturnType Fee_Init(const Fee_ConfigType * ConfigPtr)
{
    uint16 b;
    uint16 s;
    if (ConfigPtr == NULL)
    {
        Fee_ReportError(FEE_SID_INIT, FEE_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if ((ConfigPtr->FeeSectorCount < 2U) || (ConfigPtr->FeeVirtualPageSize < FEE_RECORD_HEADER_SIZE)
        || (ConfigPtr->FeeBlockCount != FEE_BLOCK_COUNT) || (ConfigPtr->FeeBlocks == NULL)
        || ((ConfigPtr->FeeRegionSize % ConfigPtr->FeeSectorCount) != 0U))
    {
        Fee_ReportError(FEE_SID_INIT, FEE_E_INIT_FAILED);
        return E_NOT_OK;
    }
    SectorSize = ConfigPtr->FeeRegionSize / ConfigPtr->FeeSectorCount;
    if ((SectorSize % ConfigPtr->FeeVirtualPageSize) != 0U)
    {
        Fee_ReportError(FEE_SID_INIT, FEE_E_INIT_FAILED);
        return E_NOT_OK;
    }
    for (b = 0U; b < ConfigPtr->FeeBlockCount; b++)
    {
        if ((ConfigPtr->FeeBlocks[b].FeeBlockNumber != (b + 1U))
            || (Fee_RecordSize(ConfigPtr->FeeBlocks[b].FeeBlockSize) > SectorSize))
        {
            Fee_ReportError(FEE_SID_INIT, FEE_E_INIT_FAILED);
            return E_NOT_OK;
        }
    }
    Fee_Config = ConfigPtr;
    JobResult = MEMIF_JOB_PENDING;
    if (Fee_Scan() != E_OK)
    {
        /* An erased region: the first sector is formatted and becomes the active one. */
        if (Fee_FormatSector(0U, 1U) != E_OK)
        {
            Fee_Config = NULL;
            Fee_ReportError(FEE_SID_INIT, FEE_E_INIT_FAILED);
            return E_NOT_OK;
        }
        for (s = 1U; s < Fee_Config->FeeSectorCount; s++)
        {
            if (Fls_Erase(Fee_SectorAddress((uint8)s), SectorSize) != E_OK)
            {
                Fee_Config = NULL;
                Fee_ReportError(FEE_SID_INIT, FEE_E_INIT_FAILED);
                return E_NOT_OK;
            }
        }
        Active = 0U;
        ActiveSequence = 1U;
        ActiveUsed = FEE_VIRTUAL_PAGE_SIZE;
        for (b = 0U; b < FEE_BLOCK_COUNT; b++)
        {
            Index[b].Valid = FEE_INDEX_INVALID;
            Index[b].Length = 0U;
        }
    }
    return E_OK;
}

Std_ReturnType Fee_DeInit(void)
{
    Fee_Config = NULL;
    return E_OK;
}

Std_ReturnType Fee_Write(Fee_BlockNumberType BlockNumber, const uint8 * DataPtr, uint16 Length)
{
    Fee_IndexEntry * entry;
    uint8 header[FEE_RECORD_HEADER_SIZE];
    uint16 crc;
    uint32 size;
    if (Fee_Config == NULL)
    {
        Fee_ReportError(FEE_SID_WRITE, FEE_E_UNINIT);
        return E_NOT_OK;
    }
    entry = Fee_EntryOf(BlockNumber);
    if (entry == NULL)
    {
        Fee_ReportError(FEE_SID_WRITE, FEE_E_INVALID_BLOCK_NO);
        return E_NOT_OK;
    }
    if ((DataPtr == NULL) || (Length > Fee_Config->FeeBlocks[BlockNumber - 1U].FeeBlockSize))
    {
        Fee_ReportError(FEE_SID_WRITE, FEE_E_INVALID_PARAM);
        return E_NOT_OK;
    }
    size = Fee_RecordSize(Length);
    if (size > SectorSize)
    {
        return E_NOT_OK;
    }
    crc = Crc_CalculateCRC16(DataPtr, Length, 0xFFFFU);
    /* The same bytes are already stored: no write, no wear. */
    if ((entry->Valid == FEE_INDEX_VALID) && (entry->Length == Length))
    {
        const Fls_AddressType data = Fee_SectorAddress(entry->Sector) + entry->Offset + FEE_VIRTUAL_PAGE_SIZE;
        uint8 same = 1U;
        uint32 i;
        for (i = 0U; (i < Length) && (same != 0U); i += FEE_VIRTUAL_PAGE_SIZE)
        {
            const uint16 chunk = (uint16)(((Length - i) > FEE_VIRTUAL_PAGE_SIZE) ? FEE_VIRTUAL_PAGE_SIZE : (Length - i));
            if ((Fls_Compare(data + i, &DataPtr[i], (Fls_LengthType)chunk) != E_OK)
                || (Fls_GetJobResult() != MEMIF_JOB_OK))
            {
                same = 0U;
            }
        }
        if (same != 0U)
        {
            JobResult = MEMIF_JOB_OK;
            return E_OK;
        }
    }
    if ((ActiveUsed + size) > SectorSize)
    {
        if (Fee_CollectGarbage() != E_OK)
        {
            JobResult = MEMIF_JOB_FAILED;
            return E_NOT_OK;
        }
    }
    if ((ActiveUsed + size) > SectorSize)
    {
        return E_NOT_OK;
    }
    Fee_Put16(&header[0], BlockNumber);
    Fee_Put16(&header[2], Length);
    Fee_Put16(&header[4], crc);
    header[6] = Crc_CalculateCRC8(header, 6U, 0xFFU);
    header[7] = FEE_RECORD_STATUS_VALID;
    if ((Fee_WritePage(Fee_SectorAddress(Active) + ActiveUsed, header, FEE_RECORD_HEADER_SIZE) != E_OK)
        || (Fee_WriteBytes(Fee_SectorAddress(Active) + ActiveUsed + FEE_VIRTUAL_PAGE_SIZE, DataPtr, Length) != E_OK))
    {
        JobResult = MEMIF_JOB_FAILED;
        return E_NOT_OK;
    }
    entry->Sector = Active;
    entry->Offset = ActiveUsed;
    entry->Valid = FEE_INDEX_VALID;
    entry->Length = Length;
    ActiveUsed += size;
    JobResult = MEMIF_JOB_OK;
    return E_OK;
}

Std_ReturnType Fee_Read(Fee_BlockNumberType BlockNumber, uint8 * DataPtr, uint16 Length)
{
    Fee_IndexEntry * entry;
    if (Fee_Config == NULL)
    {
        Fee_ReportError(FEE_SID_READ, FEE_E_UNINIT);
        return E_NOT_OK;
    }
    entry = Fee_EntryOf(BlockNumber);
    if (entry == NULL)
    {
        Fee_ReportError(FEE_SID_READ, FEE_E_INVALID_BLOCK_NO);
        return E_NOT_OK;
    }
    if ((DataPtr == NULL) || (Length > Fee_Config->FeeBlocks[BlockNumber - 1U].FeeBlockSize))
    {
        Fee_ReportError(FEE_SID_READ, FEE_E_INVALID_PARAM);
        return E_NOT_OK;
    }
    if (entry->Valid != FEE_INDEX_VALID)
    {
        JobResult = MEMIF_BLOCK_INCONSISTENT;
        return E_OK;
    }
    if (Fee_CopyRecord(entry, DataPtr, Length) != E_OK)
    {
        JobResult = MEMIF_JOB_FAILED;
        return E_NOT_OK;
    }
    JobResult = MEMIF_JOB_OK;
    if (entry->Length == Length)
    {
        uint16 stored;
        uint8 header[FEE_RECORD_HEADER_SIZE];
        if (Fls_Read(Fee_SectorAddress(entry->Sector) + entry->Offset, header, FEE_RECORD_HEADER_SIZE) != E_OK)
        {
            JobResult = MEMIF_JOB_FAILED;
            return E_NOT_OK;
        }
        stored = Fee_Get16(&header[4]);
        if (Crc_CalculateCRC16(DataPtr, Length, 0xFFFFU) != stored)
        {
            JobResult = MEMIF_BLOCK_INCONSISTENT;
        }
    }
    return E_OK;
}

Std_ReturnType Fee_InvalidateBlock(Fee_BlockNumberType BlockNumber)
{
    Fee_IndexEntry * entry;
    const uint8 status = FEE_RECORD_STATUS_INVALID;
    Fls_AddressType address;
    if (Fee_Config == NULL)
    {
        Fee_ReportError(FEE_SID_INVALIDATE, FEE_E_UNINIT);
        return E_NOT_OK;
    }
    entry = Fee_EntryOf(BlockNumber);
    if (entry == NULL)
    {
        Fee_ReportError(FEE_SID_INVALIDATE, FEE_E_INVALID_BLOCK_NO);
        return E_NOT_OK;
    }
    if (entry->Valid != FEE_INDEX_VALID)
    {
        JobResult = MEMIF_JOB_OK;
        return E_OK;
    }
    address = Fee_SectorAddress(entry->Sector) + entry->Offset + 7U;
    if ((Fls_Write(address, &status, 1U) != E_OK) || (Fls_GetJobResult() != MEMIF_JOB_OK))
    {
        JobResult = MEMIF_JOB_FAILED;
        return E_NOT_OK;
    }
    entry->Valid = FEE_INDEX_INVALID;
    JobResult = MEMIF_JOB_OK;
    return E_OK;
}

Std_ReturnType Fee_EraseImmediateBlock(Fee_BlockNumberType BlockNumber)
{
    Fee_IndexEntry * entry;
    if (Fee_Config == NULL)
    {
        Fee_ReportError(FEE_SID_ERASE_IMMEDIATE, FEE_E_UNINIT);
        return E_NOT_OK;
    }
    entry = Fee_EntryOf(BlockNumber);
    if (entry == NULL)
    {
        Fee_ReportError(FEE_SID_ERASE_IMMEDIATE, FEE_E_INVALID_BLOCK_NO);
        return E_NOT_OK;
    }
    entry->Valid = FEE_INDEX_INVALID;
    JobResult = MEMIF_JOB_OK;
    return E_OK;
}

MemIf_StatusType Fee_GetStatus(void)
{
    return MEMIF_IDLE;
}

MemIf_JobResultType Fee_GetJobResult(void)
{
    return JobResult;
}

void Fee_MainFunction(void)
{
    /* Every job finishes inside its service. */
}

#define FEE_STOP_SEC_CODE
#include "MemMap.h"
