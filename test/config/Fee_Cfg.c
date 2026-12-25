/**
 * @file Fee_Cfg.c
 * @module Fee
 * @brief Flash EEPROM emulation configuration of the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Fee.h"
#include "Fee_Cfg.h"

#define FEE_START_SEC_CONFIG
#include "MemMap.h"

static const Fee_BlockConfigType FeeBlocks[FEE_BLOCK_COUNT] =
{
    { FEE_BLOCK_CALIBRATION,  16U },
    { FEE_BLOCK_COUNTERS,      8U },
    { FEE_BLOCK_SETTINGS,    100U },
    { FEE_BLOCK_COUNTERS_COPY, 8U }
};

const Fee_ConfigType Fee_Configuration =
{
    0U,          /* base address */
    4096U,       /* region size */
    4U,          /* sectors */
    FEE_VIRTUAL_PAGE_SIZE,
    FEE_BLOCK_COUNT,
    FeeBlocks
};

#define FEE_STOP_SEC_CONFIG
#include "MemMap.h"
