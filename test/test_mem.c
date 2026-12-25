/**
 * @file test_mem.c
 * @module Test
 * @brief Host tests of the flash driver, the EEPROM emulation and the NVRAM manager.
 * @description
 *   The tests work on the simulated flash of the host port: they look at
 *   its bytes, count the erase and write jobs and reset it to start over.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>

#include "harness.h"
#include "Det.h"
#include "Fls.h"
#include "Fls_Host.h"
#include "Fee.h"
#include "Fee_Cfg.h"
#include "NvM.h"
#include "NvM_Cfg.h"
#include "NvM_Test_Cbk.h"

static const Fls_ConfigType Flash =
{
    0U,        /* base address */
    65536U,    /* total size */
    1024U,     /* sector size */
    8U,        /* page size */
    64U        /* max write length */
};

extern unsigned int NvM_Test_Ended;
extern unsigned int NvM_Test_Failed;

/* Brings the whole chain up as the startup code of an ECU would. */
static void start(void)
{
    Fls_Host_Reset();
    Det_Clear();
    NvM_Test_Ended = 0U;
    NvM_Test_Failed = 0U;
    CHECK(Fls_Init(&Flash) == E_OK);
    CHECK(Fee_Init(&Fee_Configuration) == E_OK);
    CHECK(NvM_Init(&NvM_Configuration) == E_OK);
}

static void fill(uint8 * Data, unsigned int Length, uint8 Value)
{
    unsigned int i;
    for (i = 0U; i < Length; i++)
    {
        Data[i] = (uint8)(Value + i);
    }
}

static NvM_RequestResultType statusOf(NvM_BlockIdType BlockId)
{
    NvM_RequestResultType result = NVM_REQ_NOT_OK;
    CHECK(NvM_GetErrorStatus(BlockId, &result) == E_OK);
    return result;
}

/* --------------------------------------------------------------- Fls */

TEST_CASE(fls_programming_clears_bits_only)
{
    const uint8 first[2] = {0xF0U, 0x0FU};
    const uint8 second[2] = {0x3CU, 0xF3U};
    uint8 read[2];
    Fls_Host_Reset();
    CHECK(Fls_Init(&Flash) == E_OK);
    CHECK(Fls_Write(100U, first, 2U) == E_OK);
    CHECK(Fls_GetJobResult() == MEMIF_JOB_OK);
    CHECK(Fls_Write(100U, second, 2U) == E_OK);
    CHECK(Fls_GetJobResult() == MEMIF_JOB_FAILED);
    /* 0xF0 & 0x3C is 0x30: the byte can not go back to 1. */
    CHECK(Fls_Read(100U, read, 2U) == E_OK);
    CHECK(read[0] == 0x30U);
    /* 0x0F & 0xF3 is 0x03. */
    CHECK(read[1] == 0x03U);
}

TEST_CASE(fls_erase_resets_whole_sectors)
{
    const uint8 data[4] = {1U, 2U, 3U, 4U};
    uint8 read[4];
    Fls_Host_Reset();
    CHECK(Fls_Init(&Flash) == E_OK);
    CHECK(Fls_Write(1020U, data, 4U) == E_OK);
    CHECK(Fls_Erase(1022U, 1U) == E_OK);
    CHECK(Fls_Read(1020U, read, 4U) == E_OK);
    CHECK(read[3] == 0xFFU);
    CHECK(Fls_Host_EraseCount() == 1U);
    CHECK(Fls_Erase(0U, 2048U) == E_OK);
    CHECK(Fls_Host_EraseCount() == 3U);
}

TEST_CASE(fls_rejects_ranges_outside_the_area)
{
    uint8 byte = 0U;
    Fls_Host_Reset();
    CHECK(Fls_Init(&Flash) == E_OK);
    CHECK(Fls_Read(65535U, &byte, 2U) == E_NOT_OK);
    CHECK(Fls_Write(65535U, &byte, 2U) == E_NOT_OK);
    CHECK(Fls_Write(0U, &byte, 65U) == E_NOT_OK);
    CHECK(Fls_Erase(0U, 0U) == E_NOT_OK);
    Fls_Cancel();
    CHECK(Fls_GetJobResult() == MEMIF_JOB_CANCELED);
    CHECK(Fls_GetStatus() == MEMIF_IDLE);
}

/* --------------------------------------------------------------- Fee */

TEST_CASE(fee_init_formats_an_erased_region)
{
    const uint8 * bytes;
    Fls_Host_Reset();
    CHECK(Fls_Init(&Flash) == E_OK);
    CHECK(Fee_Init(&Fee_Configuration) == E_OK);
    bytes = Fls_Host_Bytes();
    CHECK(bytes[0] == 0xA5U);           /* marker */
    CHECK(bytes[1] == 0U);              /* sequence 1 */
    CHECK(bytes[2] == 1U);
    CHECK(bytes[8] == 0xFFU);           /* the first record page is empty */
    CHECK(bytes[1024] == 0xFFU);        /* the other sectors are erased */
    CHECK(Fee_GetJobResult() == MEMIF_JOB_PENDING);
}

TEST_CASE(fee_write_then_read_returns_the_bytes)
{
    uint8 data[16];
    uint8 read[16];
    start();
    fill(data, 16U, 0x10U);
    CHECK(Fee_Write(FEE_BLOCK_CALIBRATION, data, 16U) == E_OK);
    CHECK(Fee_GetJobResult() == MEMIF_JOB_OK);
    memset(read, 0, sizeof(read));
    CHECK(Fee_Read(FEE_BLOCK_CALIBRATION, read, 16U) == E_OK);
    CHECK(Fee_GetJobResult() == MEMIF_JOB_OK);
    CHECK(memcmp(data, read, 16U) == 0);
}

TEST_CASE(fee_newest_record_wins)
{
    uint8 data[16];
    uint8 read[16];
    start();
    fill(data, 16U, 0x10U);
    CHECK(Fee_Write(FEE_BLOCK_CALIBRATION, data, 16U) == E_OK);
    fill(data, 16U, 0x20U);
    CHECK(Fee_Write(FEE_BLOCK_CALIBRATION, data, 16U) == E_OK);
    CHECK(Fee_Read(FEE_BLOCK_CALIBRATION, read, 16U) == E_OK);
    CHECK(read[0] == 0x20U);
    CHECK(read[15] == 0x2FU);
}

TEST_CASE(fee_same_bytes_are_not_written_again)
{
    uint8 data[8];
    uint32 writes;
    start();
    fill(data, 8U, 1U);
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_OK);
    writes = Fls_Host_WriteCount();
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_OK);
    CHECK(Fls_Host_WriteCount() == writes);
    data[3] ^= 1U;
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_OK);
    CHECK(Fls_Host_WriteCount() > writes);
}

TEST_CASE(fee_invalidate_makes_the_block_inconsistent)
{
    uint8 data[8];
    uint8 read[8];
    start();
    fill(data, 8U, 1U);
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_OK);
    CHECK(Fee_InvalidateBlock(FEE_BLOCK_COUNTERS) == E_OK);
    CHECK(Fee_Read(FEE_BLOCK_COUNTERS, read, 8U) == E_OK);
    CHECK(Fee_GetJobResult() == MEMIF_BLOCK_INCONSISTENT);
    /* Erasing an immediate block forgets the record only in the index. */
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_OK);
    CHECK(Fee_EraseImmediateBlock(FEE_BLOCK_COUNTERS) == E_OK);
    CHECK(Fee_Read(FEE_BLOCK_COUNTERS, read, 8U) == E_OK);
    CHECK(Fee_GetJobResult() == MEMIF_BLOCK_INCONSISTENT);
}

TEST_CASE(fee_index_is_rebuilt_after_restart)
{
    uint8 data[16];
    uint8 read[16];
    start();
    fill(data, 16U, 0x40U);
    CHECK(Fee_Write(FEE_BLOCK_CALIBRATION, data, 16U) == E_OK);
    CHECK(Fee_DeInit() == E_OK);
    CHECK(Fee_Init(&Fee_Configuration) == E_OK);
    CHECK(Fee_Read(FEE_BLOCK_CALIBRATION, read, 16U) == E_OK);
    CHECK(memcmp(data, read, 16U) == 0);
}

TEST_CASE(fee_corrupted_data_is_reported)
{
    uint8 data[8];
    uint8 read[8];
    start();
    fill(data, 8U, 1U);
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_OK);
    /* The data starts behind the header page of the record at offset 8. */
    Fls_Host_Bytes()[16U] ^= 0xFFU;
    CHECK(Fee_Read(FEE_BLOCK_COUNTERS, read, 8U) == E_OK);
    CHECK(Fee_GetJobResult() == MEMIF_BLOCK_INCONSISTENT);
}

TEST_CASE(fee_full_sector_moves_the_live_blocks)
{
    uint8 data[100];
    unsigned int i;
    uint8 read[100];
    start();
    /* Every write of 100 bytes takes 112 bytes of the 1024 byte sector:
     * the ninth write does not fit and starts the garbage collection. */
    for (i = 0U; i < 9U; i++)
    {
        fill(data, 100U, (uint8)(i * 3U));
        CHECK(Fee_Write(FEE_BLOCK_SETTINGS, data, 100U) == E_OK);
    }
    fill(data, 8U, 7U);
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_OK);
    CHECK(Fee_Read(FEE_BLOCK_SETTINGS, read, 100U) == E_OK);
    CHECK(read[0] == 24U);
    CHECK(Fee_Read(FEE_BLOCK_COUNTERS, read, 8U) == E_OK);
    CHECK(read[3] == 10U);
    /* The second sector carries the live records after the move. */
    CHECK(Fls_Host_Bytes()[1024] == 0xA5U);
    CHECK(Fls_Host_Bytes()[1026] == 2U);
}

TEST_CASE(fee_rejects_wrong_parameters)
{
    uint8 data[8];
    start();
    CHECK(Fee_Write(0U, data, 8U) == E_NOT_OK);
    CHECK(Fee_Write(99U, data, 8U) == E_NOT_OK);
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, NULL, 8U) == E_NOT_OK);
    /* 20 bytes do not fit into the 8 byte block. */
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 20U) == E_NOT_OK);
    CHECK(Fee_Read(FEE_BLOCK_COUNTERS, data, 20U) == E_NOT_OK);
    CHECK(Fee_DeInit() == E_OK);
    CHECK(Fee_Write(FEE_BLOCK_COUNTERS, data, 8U) == E_NOT_OK);
    CHECK(Fee_Read(FEE_BLOCK_COUNTERS, data, 8U) == E_NOT_OK);
    CHECK(Fee_GetStatus() == MEMIF_IDLE);
}

/* --------------------------------------------------------------- NvM */

TEST_CASE(nvm_write_then_read_through_the_ram_blocks)
{
    uint8 source[8];
    start();
    fill(source, 8U, 0x50U);
    CHECK(NvM_WriteBlock(NVM_BLOCK_COUNTERS, source) == E_OK);
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_PENDING);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_OK);
    CHECK(NvM_Test_Ended == 1U);
    memset(Counters, 0, sizeof(Counters));
    CHECK(NvM_ReadBlock(NVM_BLOCK_COUNTERS, NULL) == E_OK);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_OK);
    CHECK(Counters[0] == 0x50U);
    CHECK(Counters[7] == 0x57U);
    CHECK(NvM_Test_Ended == 2U);
}

TEST_CASE(nvm_write_uses_the_ram_block_when_no_buffer_is_given)
{
    start();
    fill(Calibration, 16U, 0x60U);
    CHECK(NvM_WriteBlock(NVM_BLOCK_CALIBRATION, NULL) == E_OK);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_CALIBRATION) == NVM_REQ_OK);
    memset(Calibration, 0, sizeof(Calibration));
    CHECK(NvM_ReadBlock(NVM_BLOCK_CALIBRATION, NULL) == E_OK);
    NvM_MainFunction();
    CHECK(Calibration[0] == 0x60U);
}

TEST_CASE(nvm_initial_values_at_the_first_start)
{
    unsigned int i;
    start();
    memset(Counters, 0xEE, sizeof(Counters));
    CHECK(NvM_ReadBlock(NVM_BLOCK_COUNTERS, NULL) == E_OK);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_OK);
    for (i = 0U; i < 8U; i++)
    {
        CHECK(Counters[i] == 0U);
    }
    /* Without initial values an empty block is reported as inconsistent. */
    CHECK(NvM_ReadBlock(NVM_BLOCK_CALIBRATION, NULL) == E_OK);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_CALIBRATION) == NVM_REQ_INTEGRITY_FAILED);
    CHECK(NvM_Test_Failed == 1U);
}

TEST_CASE(nvm_redundant_block_covers_a_corrupted_copy)
{
    uint8 source[8];
    uint8 read[8];
    start();
    fill(source, 8U, 3U);
    CHECK(NvM_WriteBlock(NVM_BLOCK_COUNTERS, source) == E_OK);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_OK);
    /* The primary copy lies at offset 8 of the first sector. */
    Fls_Host_Bytes()[8U] ^= 0xFFU;
    memset(Counters, 0, sizeof(Counters));
    CHECK(NvM_ReadBlock(NVM_BLOCK_COUNTERS, NULL) == E_OK);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_OK);
    CHECK(Counters[0] == 3U);
    (void)read;
}

TEST_CASE(nvm_read_only_block_refuses_writes)
{
    uint8 data[4] = {0U, 0U, 0U, 0U};
    start();
    CHECK(NvM_WriteBlock(NVM_BLOCK_SETTINGS, data) == E_NOT_OK);
    CHECK(NvM_WriteBlock(0U, data) == E_NOT_OK);
    CHECK(NvM_WriteBlock(9U, data) == E_NOT_OK);
    CHECK(NvM_WriteBlock(NVM_BLOCK_CALIBRATION, NULL) == E_OK);
    CHECK(NvM_ReadBlock(NVM_BLOCK_CALIBRATION, NULL) == E_OK);
}

TEST_CASE(nvm_cancel_jobs_and_invalidate)
{
    uint8 data[8];
    start();
    fill(data, 8U, 1U);
    CHECK(NvM_WriteBlock(NVM_BLOCK_COUNTERS, data) == E_OK);
    NvM_CancelJobs();
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_CANCELED);
    NvM_MainFunction();
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_CANCELED);
    CHECK(NvM_InvalidateNvBlock(NVM_BLOCK_COUNTERS) == E_OK);
    CHECK(NvM_ReadBlock(NVM_BLOCK_COUNTERS, NULL) == E_OK);
    NvM_MainFunction();
    /* Nothing was written since the start-up, so the initial values come back. */
    CHECK(statusOf(NVM_BLOCK_COUNTERS) == NVM_REQ_OK);
}

TEST_CASE(nvm_init_refuses_identifiers_out_of_order)
{
    NvM_ConfigType config = NvM_Configuration;
    NvM_BlockDescriptorType blocks[NVM_BLOCK_COUNT];
    uint8 i;
    for (i = 0U; i < NVM_BLOCK_COUNT; i++)
    {
        blocks[i] = NvM_Configuration.NvMBlocks[i];
    }
    blocks[1U].NvMNvramBlockIdentifier = 9U;
    config.NvMBlocks = blocks;
    CHECK(NvM_Init(&config) == E_NOT_OK);
    {
        Det_ErrorType error;
        CHECK(Det_GetLastError(&error) == E_OK);
        CHECK(error.ErrorId == NVM_E_INIT_FAILED);
    }
    /* A write is refused until a consistent configuration is installed. */
    CHECK(NvM_WriteBlock(NVM_BLOCK_COUNTERS, NULL) == E_NOT_OK);
}

TEST_CASE(nvm_services_before_init_report_uninit)
{
    NvM_RequestResultType result = NVM_REQ_OK;
    uint8 data[8] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
    CHECK(NvM_DeInit() == E_OK);
    CHECK(NvM_WriteBlock(NVM_BLOCK_COUNTERS, data) == E_NOT_OK);
    CHECK(NvM_ReadBlock(NVM_BLOCK_COUNTERS, NULL) == E_NOT_OK);
    CHECK(NvM_InvalidateNvBlock(NVM_BLOCK_COUNTERS) == E_NOT_OK);
    CHECK(NvM_GetErrorStatus(NVM_BLOCK_COUNTERS, &result) == E_NOT_OK);
    NvM_CancelJobs();
    NvM_MainFunction();
    {
        Det_ErrorType error;
        CHECK(Det_GetLastError(&error) == E_OK);
        CHECK(error.ModuleId == 0x0025U);
        /* The last report came from NvM_CancelJobs. */
        CHECK(error.ApiId == 0x04U);
    }
}

TEST_LIST(Mem,
    TEST_ENTRY(fls_programming_clears_bits_only),
    TEST_ENTRY(fls_erase_resets_whole_sectors),
    TEST_ENTRY(fls_rejects_ranges_outside_the_area),
    TEST_ENTRY(fee_init_formats_an_erased_region),
    TEST_ENTRY(fee_write_then_read_returns_the_bytes),
    TEST_ENTRY(fee_newest_record_wins),
    TEST_ENTRY(fee_same_bytes_are_not_written_again),
    TEST_ENTRY(fee_invalidate_makes_the_block_inconsistent),
    TEST_ENTRY(fee_index_is_rebuilt_after_restart),
    TEST_ENTRY(fee_corrupted_data_is_reported),
    TEST_ENTRY(fee_full_sector_moves_the_live_blocks),
    TEST_ENTRY(fee_rejects_wrong_parameters),
    TEST_ENTRY(nvm_write_then_read_through_the_ram_blocks),
    TEST_ENTRY(nvm_write_uses_the_ram_block_when_no_buffer_is_given),
    TEST_ENTRY(nvm_initial_values_at_the_first_start),
    TEST_ENTRY(nvm_redundant_block_covers_a_corrupted_copy),
    TEST_ENTRY(nvm_read_only_block_refuses_writes),
    TEST_ENTRY(nvm_cancel_jobs_and_invalidate),
    TEST_ENTRY(nvm_services_before_init_report_uninit),
    TEST_ENTRY(nvm_init_refuses_identifiers_out_of_order))
;
