/**
 * @file Fee_Types.h
 * @module Fee
 * @brief Types of the flash EEPROM emulation.
 * @description
 *   The emulation owns a region of the flash area. The region is divided
 *   into equal sectors; one of them is the active sector that takes the
 *   records of the block writes. Every configured block is one
 *   FeeBlockNumber with a fixed size.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef FEE_TYPES_H
#define FEE_TYPES_H

#include "Std_Types.h"
#include "Fls_Types.h"

/** Number of a block towards the NvM; 0 is never a block. */
typedef uint16 Fee_BlockNumberType;

/** What one block of the emulation holds. */
typedef struct
{
    /** Number of the block, 1 to FeeBlockCount; the position in the list plus one. */
    Fee_BlockNumberType FeeBlockNumber;
    /** Capacity of the block in bytes; a write must not exceed it. */
    uint16 FeeBlockSize;
} Fee_BlockConfigType;

/** Configuration of the flash EEPROM emulation. */
typedef struct
{
    /** First byte of the region inside the flash area, as an Fls offset. */
    Fls_AddressType FeeBaseAddress;
    /** Size of the region in bytes; FeeSectorCount sectors of FeeRegionSize / FeeSectorCount bytes. */
    Fls_LengthType FeeRegionSize;
    /** Number of sectors of the region; at least two. */
    uint16 FeeSectorCount;
    /** Unit of all writes in bytes; a multiple of the Fls page size, at least 8. */
    uint16 FeeVirtualPageSize;
    /** Number of blocks. */
    uint16 FeeBlockCount;
    /** The blocks, in the order of their numbers. */
    const Fee_BlockConfigType * FeeBlocks;
} Fee_ConfigType;

#endif /* FEE_TYPES_H */
