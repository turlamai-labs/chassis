/**
 * @file NvM_Cfg.h
 * @module NvM
 * @brief NVRAM manager configuration of the host tests.
 * @description Handwritten until casting generates the NvM table.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#ifndef NVM_CFG_H
#define NVM_CFG_H

#include "NvM_Types.h"

/* Number of blocks. */
#define NVM_BLOCK_COUNT                      (3U)

/* Block identifiers. */
#define NVM_BLOCK_CALIBRATION                (1U)
#define NVM_BLOCK_COUNTERS                   (2U)
#define NVM_BLOCK_SETTINGS                   (3U)

extern const NvM_ConfigType NvM_Configuration;
extern uint8 Calibration[16];
extern uint8 Counters[8];
extern uint8 Settings[100];

#endif /* NVM_CFG_H */
