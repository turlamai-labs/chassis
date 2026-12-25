/**
 * @file NvM.c
 * @module NvM
 * @brief NVRAM manager.
 * @description
 *   Two queues hold the requests: one write and one read per block,
 *   each pointing at the buffer the application gave (or NULL_PTR for
 *   the RAM block of the descriptor). NvM_MainFunction runs the first
 *   queued write, then the first queued read, and sets the status of
 *   the block and calls the callback of the configuration. A write
 *   stores the bytes in the Fee block of the identifier and, when the
 *   descriptor names one, in the redundant Fee block too. A read takes
 *   the primary block when its data is consistent, else the redundant
 *   one, else it copies the initial values of the descriptor into the
 *   RAM block when nothing was written since the start-up, and else it
 *   reports NVM_REQ_INTEGRITY_FAILED.
 * @srs SRS_NvM_00001 SRS_NvM_00002 SRS_NvM_00003 SRS_NvM_00004
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define NVM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Fee.h"
#include "NvM.h"
#include "NvM_Cfg.h"

/* Development error detection is on unless the configuration switches it off. */
#ifndef NVM_DEV_ERROR_DETECT
#define NVM_DEV_ERROR_DETECT                (STD_ON)
#endif

#define NVM_MODULE_ID                      (0x0025U)

/* Service identifiers towards Det. */
#define NVM_SID_INIT                       (0x01U)
#define NVM_SID_DEINIT                     (0x0AU)
#define NVM_SID_READ_BLOCK                 (0x02U)
#define NVM_SID_WRITE_BLOCK                (0x03U)
#define NVM_SID_CANCEL_JOBS                (0x04U)
#define NVM_SID_GET_ERROR_STATUS           (0x06U)
#define NVM_SID_INVALIDATE                 (0x07U)

/** One queued request. */
typedef struct
{
    uint8 Queued;                            /* 1 when a request waits. */
    uint8 * Buffer;                          /* Application buffer; NULL_PTR for the RAM block. */
} NvM_Request;

/** The configuration of the last NvM_Init; NULL_PTR before it. */
static const NvM_ConfigType * NvM_Config = NULL;

static NvM_Request Writes[NVM_BLOCK_COUNT];
static NvM_Request Reads[NVM_BLOCK_COUNT];
static NvM_RequestResultType Status[NVM_BLOCK_COUNT];
static uint8 Written[NVM_BLOCK_COUNT];     /* 1 once a write of the block finished. */

/**
 * @brief Report a development error.
 * @param[in] ApiId Service identifier.
 * @param[in] ErrorId Error identifier.
 */
static void NvM_ReportError(uint8 ApiId, uint8 ErrorId)
{
#if defined(NVM_DEV_ERROR_DETECT) && (NVM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)NVM_MODULE_ID, 0U, ApiId, ErrorId);
#else
    (void)ApiId;
    (void)ErrorId;
#endif
}

/**
 * @brief Return the descriptor of a block identifier.
 * @param[in] BlockId Identifier of the block.
 * @return The descriptor or NULL_PTR when the identifier is no block.
 */
static const NvM_BlockDescriptorType * NvM_DescriptorOf(NvM_BlockIdType BlockId)
{
    if ((NvM_Config == NULL) || (BlockId < 1U) || ((uint16)BlockId > NvM_Config->NvMBlockCount))
    {
        return NULL;
    }
    return &NvM_Config->NvMBlocks[BlockId - 1U];
}

/**
 * @brief Call the callback of the configuration that belongs to a result.
 * @param[in] Result Result of the finished job.
 */
static void NvM_Notify(NvM_RequestResultType Result)
{
    if (Result == NVM_REQ_OK)
    {
        if (NvM_Config->NvMJobEndNotification != NULL)
        {
            NvM_Config->NvMJobEndNotification();
        }
    }
    else if (NvM_Config->NvMJobErrorNotification != NULL)
    {
        NvM_Config->NvMJobErrorNotification();
    }
}

/**
 * @brief Run the queued write of a block.
 * @param[in] Index Position of the block in the lists.
 * @param[in] Descriptor Descriptor of the block.
 */
static void NvM_DoWrite(uint16 Index, const NvM_BlockDescriptorType * Descriptor)
{
    const uint8 * source = (Writes[Index].Buffer != NULL) ? Writes[Index].Buffer
                                                        : Descriptor->NvMNvramBlockDataAddress;
    if (source == NULL)
    {
        Status[Index] = NVM_REQ_NOT_OK;
    }
    else if ((Fee_Write((Fee_BlockNumberType)(Index + 1U), source, Descriptor->NvMBlockLength) != E_OK)
             || (Fee_GetJobResult() != MEMIF_JOB_OK))
    {
        Status[Index] = NVM_REQ_NOT_OK;
    }
    else if ((Descriptor->NvMRedundantBlock != 0U)
             && ((Fee_Write(Descriptor->NvMRedundantBlock, source, Descriptor->NvMBlockLength) != E_OK)
                 || (Fee_GetJobResult() != MEMIF_JOB_OK)))
    {
        Status[Index] = NVM_REQ_NOT_OK;
    }
    else
    {
        Written[Index] = 1U;
        Status[Index] = NVM_REQ_OK;
    }
    Writes[Index].Queued = 0U;
    NvM_Notify(Status[Index]);
}

/**
 * @brief Read one Fee block into the buffer and judge its result.
 * @param[in] Number Fee block number.
 * @param[in] Descriptor Descriptor of the NvM block (its length).
 * @param[out] Target Buffer that receives the bytes.
 * @return 1 when consistent data was read, 0 otherwise.
 */
static uint8 NvM_ReadFee(Fee_BlockNumberType Number, const NvM_BlockDescriptorType * Descriptor, uint8 * Target)
{
    const uint16 length = Descriptor->NvMBlockLength;
    if (Fee_Read(Number, Target, length) != E_OK)
    {
        return 0U;
    }
    return (Fee_GetJobResult() == MEMIF_JOB_OK) ? 1U : 0U;
}

/**
 * @brief Run the queued read of a block.
 * @param[in] Index Position of the block in the lists.
 * @param[in] Descriptor Descriptor of the block.
 */
static void NvM_DoRead(uint16 Index, const NvM_BlockDescriptorType * Descriptor)
{
    uint8 * target = (Reads[Index].Buffer != NULL) ? Reads[Index].Buffer : Descriptor->NvMNvramBlockDataAddress;
    uint8 ok = 0U;
    if (target != NULL)
    {
        ok = NvM_ReadFee((Fee_BlockNumberType)(Index + 1U), Descriptor, target);
        if ((ok == 0U) && (Descriptor->NvMRedundantBlock != 0U))
        {
            ok = NvM_ReadFee(Descriptor->NvMRedundantBlock, Descriptor, target);
        }
    }
    if (ok != 0U)
    {
        Status[Index] = NVM_REQ_OK;
    }
    else if ((Written[Index] == 0U) && (Descriptor->NvMInitData != NULL) && (target != NULL))
    {
        /* First start-up: the initial values stand in for stored data. */
        uint16 i;
        for (i = 0U; i < Descriptor->NvMBlockLength; i++)
        {
            target[i] = Descriptor->NvMInitData[i];
        }
        Status[Index] = NVM_REQ_OK;
    }
    else
    {
        Status[Index] = NVM_REQ_INTEGRITY_FAILED;
    }
    Reads[Index].Queued = 0U;
    NvM_Notify(Status[Index]);
}

Std_ReturnType NvM_Init(const NvM_ConfigType * ConfigPtr)
{
    uint16 i;
    if (ConfigPtr == NULL)
    {
        NvM_ReportError(NVM_SID_INIT, NVM_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if ((ConfigPtr->NvMBlocks == NULL) || (ConfigPtr->NvMBlockCount > NVM_BLOCK_COUNT))
    {
        NvM_ReportError(NVM_SID_INIT, NVM_E_INIT_FAILED);
        return E_NOT_OK;
    }
    for (i = 0U; i < ConfigPtr->NvMBlockCount; i++)
    {
        if (((uint16)ConfigPtr->NvMBlocks[i].NvMNvramBlockIdentifier != (i + 1U))
            || ((ConfigPtr->NvMBlocks[i].NvMNvramBlockDataAddress == NULL) && (ConfigPtr->NvMBlocks[i].NvMInitData != NULL)))
        {
            NvM_ReportError(NVM_SID_INIT, NVM_E_INIT_FAILED);
            return E_NOT_OK;
        }
    }
    NvM_Config = ConfigPtr;
    for (i = 0U; i < NVM_BLOCK_COUNT; i++)
    {
        Writes[i].Queued = 0U;
        Reads[i].Queued = 0U;
        Status[i] = NVM_REQ_NOT_OK;
        Written[i] = 0U;
    }
    return E_OK;
}

Std_ReturnType NvM_DeInit(void)
{
    NvM_Config = NULL;
    return E_OK;
}

Std_ReturnType NvM_WriteBlock(NvM_BlockIdType BlockId, const uint8 * SrcPtr)
{
    const NvM_BlockDescriptorType * descriptor = NvM_DescriptorOf(BlockId);
    if (NvM_Config == NULL)
    {
        NvM_ReportError(NVM_SID_WRITE_BLOCK, NVM_E_UNINIT);
        return E_NOT_OK;
    }
    if (descriptor == NULL)
    {
        NvM_ReportError(NVM_SID_WRITE_BLOCK, NVM_E_INVALID_BLOCK_ID);
        return E_NOT_OK;
    }
    if ((descriptor->NvMWriteBlock != STD_ON) || ((SrcPtr == NULL) && (descriptor->NvMNvramBlockDataAddress == NULL)))
    {
        NvM_ReportError(NVM_SID_WRITE_BLOCK, NVM_E_INVALID_PARAM);
        return E_NOT_OK;
    }
    Writes[BlockId - 1U].Buffer = (uint8 *)SrcPtr;
    Writes[BlockId - 1U].Queued = 1U;
    Status[BlockId - 1U] = NVM_REQ_PENDING;
    return E_OK;
}

Std_ReturnType NvM_ReadBlock(NvM_BlockIdType BlockId, uint8 * DestPtr)
{
    const NvM_BlockDescriptorType * descriptor = NvM_DescriptorOf(BlockId);
    if (NvM_Config == NULL)
    {
        NvM_ReportError(NVM_SID_READ_BLOCK, NVM_E_UNINIT);
        return E_NOT_OK;
    }
    if (descriptor == NULL)
    {
        NvM_ReportError(NVM_SID_READ_BLOCK, NVM_E_INVALID_BLOCK_ID);
        return E_NOT_OK;
    }
    if ((DestPtr == NULL) && (descriptor->NvMNvramBlockDataAddress == NULL))
    {
        NvM_ReportError(NVM_SID_READ_BLOCK, NVM_E_INVALID_PARAM);
        return E_NOT_OK;
    }
    Reads[BlockId - 1U].Buffer = DestPtr;
    Reads[BlockId - 1U].Queued = 1U;
    Status[BlockId - 1U] = NVM_REQ_PENDING;
    return E_OK;
}

Std_ReturnType NvM_InvalidateNvBlock(NvM_BlockIdType BlockId)
{
    const NvM_BlockDescriptorType * descriptor = NvM_DescriptorOf(BlockId);
    if (NvM_Config == NULL)
    {
        NvM_ReportError(NVM_SID_INVALIDATE, NVM_E_UNINIT);
        return E_NOT_OK;
    }
    if (descriptor == NULL)
    {
        NvM_ReportError(NVM_SID_INVALIDATE, NVM_E_INVALID_BLOCK_ID);
        return E_NOT_OK;
    }
    if ((Fee_InvalidateBlock((Fee_BlockNumberType)BlockId) != E_OK)
        || ((descriptor->NvMRedundantBlock != 0U) && (Fee_InvalidateBlock(descriptor->NvMRedundantBlock) != E_OK)))
    {
        Status[BlockId - 1U] = NVM_REQ_NOT_OK;
        return E_NOT_OK;
    }
    Written[BlockId - 1U] = 0U;
    Status[BlockId - 1U] = NVM_REQ_OK;
    return E_OK;
}

void NvM_CancelJobs(void)
{
    uint16 i;
    if (NvM_Config == NULL)
    {
        NvM_ReportError(NVM_SID_CANCEL_JOBS, NVM_E_UNINIT);
        return;
    }
    for (i = 0U; i < NVM_BLOCK_COUNT; i++)
    {
        if ((Writes[i].Queued != 0U) || (Reads[i].Queued != 0U))
        {
            Status[i] = NVM_REQ_CANCELED;
        }
        Writes[i].Queued = 0U;
        Reads[i].Queued = 0U;
    }
}

Std_ReturnType NvM_GetErrorStatus(NvM_BlockIdType BlockId, NvM_RequestResultType * RequestResultPtr)
{
    if (NvM_Config == NULL)
    {
        NvM_ReportError(NVM_SID_GET_ERROR_STATUS, NVM_E_UNINIT);
        return E_NOT_OK;
    }
    if ((NvM_DescriptorOf(BlockId) == NULL) || (RequestResultPtr == NULL))
    {
        NvM_ReportError(NVM_SID_GET_ERROR_STATUS, NVM_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    *RequestResultPtr = Status[BlockId - 1U];
    return E_OK;
}

void NvM_MainFunction(void)
{
    uint16 i;
    if (NvM_Config == NULL)
    {
        return;
    }
    /* Writes first; the buffers of the writes are not read by a queued read. */
    for (i = 0U; i < NvM_Config->NvMBlockCount; i++)
    {
        if (Writes[i].Queued != 0U)
        {
            NvM_DoWrite(i, &NvM_Config->NvMBlocks[i]);
            break;
        }
    }
    for (i = 0U; i < NvM_Config->NvMBlockCount; i++)
    {
        if (Reads[i].Queued != 0U)
        {
            NvM_DoRead(i, &NvM_Config->NvMBlocks[i]);
            break;
        }
    }
}

#define NVM_STOP_SEC_CODE
#include "MemMap.h"
