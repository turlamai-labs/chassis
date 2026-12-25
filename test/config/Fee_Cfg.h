/**
 * @file Fee_Cfg.h
 * @module Fee
 * @brief Flash EEPROM emulation configuration of the host tests.
 * @description Handwritten until casting generates the Fee table.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#ifndef FEE_CFG_H
#define FEE_CFG_H

#include "Fee_Types.h"

/* Number of blocks. */
#define FEE_BLOCK_COUNT                     (4U)

/* Bytes of one write. */
#define FEE_VIRTUAL_PAGE_SIZE               (8U)

/* Block numbers. */
#define FEE_BLOCK_CALIBRATION               (1U)
#define FEE_BLOCK_COUNTERS                  (2U)
#define FEE_BLOCK_SETTINGS                  (3U)
#define FEE_BLOCK_COUNTERS_COPY             (4U)

extern const Fee_ConfigType Fee_Configuration;

#endif /* FEE_CFG_H */
