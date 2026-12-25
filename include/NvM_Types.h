/**
 * @file NvM_Types.h
 * @module NvM
 * @brief Types of the NVRAM manager.
 * @description
 *   Every block of the ECU is one descriptor: the bytes the application
 *   works on (the RAM block), the bytes stored in the Fee (the same
 *   bytes; the Fee keeps the CRC of them with the record), an optional
 *   second Fee block that holds a redundant copy, and optional initial
 *   values for the first start. The identifier of a block towards the
 *   application is its position in the descriptor list plus one.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef NVM_TYPES_H
#define NVM_TYPES_H

#include "Std_Types.h"
#include "Fee_Types.h"

/** Identifier of a block towards the application; 1 to NvMBlockCount. */
typedef uint8 NvM_BlockIdType;

/** Result of the last request of one block. */
typedef enum
{
    /** The request finished and the RAM block or the destination holds valid data. */
    NVM_REQ_OK = 0,
    /** The request finished with an error: the Fee rejected the write or failed to read. */
    NVM_REQ_NOT_OK = 1,
    /** The request waits in the queue. */
    NVM_REQ_PENDING = 2,
    /** The stored data does not match its CRC or is inconsistent. */
    NVM_REQ_INTEGRITY_FAILED = 3,
    /** The request was canceled by NvM_CancelJobs. */
    NVM_REQ_CANCELED = 4
} NvM_RequestResultType;

/** What one block of the NVRAM manager holds. */
typedef struct
{
    /** Block identifier given to the application; it equals the position of the descriptor plus one and names the Fee block. */
    uint8 NvMNvramBlockIdentifier;
    /** Bytes of the block; the Fee block with the same number must hold at least as many bytes. */
    uint16 NvMBlockLength;
    /** Permanent RAM block of the application; may be NULL_PTR when the application always gives the buffer. */
    uint8 * NvMNvramBlockDataAddress;
    /** Initial values copied into the RAM block when the Fee holds no valid data at the first read; may be NULL_PTR. */
    const uint8 * NvMInitData;
    /** STD_ON when NvM_WriteBlock accepts the block; STD_OFF for read-only blocks. */
    uint8 NvMWriteBlock;
    /** Redundant copy: the number of the Fee block that holds the second copy, or 0 when the block has none. */
    Fee_BlockNumberType NvMRedundantBlock;
} NvM_BlockDescriptorType;

/** Configuration of the NVRAM manager. */
typedef struct
{
    /** Number of blocks. */
    uint16 NvMBlockCount;
    /** The blocks, in the order of their identifiers. */
    const NvM_BlockDescriptorType * NvMBlocks;
    /** Called after every job that finished with NVM_REQ_OK; may be NULL_PTR. */
    void (*NvMJobEndNotification)(void);
    /** Called after every job that finished with another result; may be NULL_PTR. */
    void (*NvMJobErrorNotification)(void);
} NvM_ConfigType;

#endif /* NVM_TYPES_H */
