/**
 * @file Fls_Types.h
 * @module Fls
 * @brief Types of the flash driver.
 * @description
 *   The driver works on one flash area described by its base address and
 *   size. The area is divided into sectors that only Fls_Erase can reset
 *   to 0xFF and into virtual pages that Fls_Write programs in one go.
 *   Programming can only clear bits; a byte that is 0 stays 0.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef FLS_TYPES_H
#define FLS_TYPES_H

#include "Std_Types.h"

/** Offset from the base address of the configured flash area. */
typedef uint32 Fls_AddressType;

/** Number of bytes of one job. */
typedef uint32 Fls_LengthType;

/** Result of the job the driver accepted last. */
typedef enum
{
    /** No job was accepted since the driver was initialised. */
    MEMIF_JOB_PENDING = 0,
    /** The job finished and the data was read, written or compared as requested. */
    MEMIF_JOB_OK = 1,
    /** The job finished with an error: a write could not be programmed, a compare found a difference. */
    MEMIF_JOB_FAILED = 2,
    /** The job was canceled by Fls_Cancel before it finished. */
    MEMIF_JOB_CANCELED = 3,
    /** The user of the flash (Fee, NvM) found no consistent data for the requested block. */
    MEMIF_BLOCK_INCONSISTENT = 4
} MemIf_JobResultType;

/** State of the driver towards the user. */
typedef enum
{
    MEMIF_IDLE = 0,
    MEMIF_BUSY = 1
} MemIf_StatusType;

/** Geometry of the flash area one driver instance manages. */
typedef struct
{
    /** Address of the first byte of the area, as the chip port numbers addresses. */
    Fls_AddressType FlsBaseAddress;
    /** Size of the area in bytes. */
    Fls_LengthType FlsTotalSize;
    /** Size of one erase unit (sector) in bytes; the area holds an integral number of them. */
    Fls_LengthType FlsSectorSize;
    /** Size of one programming unit (virtual page) in bytes; a write starts at a page boundary. */
    Fls_LengthType FlsPageSize;
    /** Maximum number of bytes one Fls_Write may program. */
    Fls_LengthType FlsMaxWriteLength;
} Fls_ConfigType;

#endif /* FLS_TYPES_H */
