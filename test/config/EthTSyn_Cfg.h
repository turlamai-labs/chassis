/**
 * @file EthTSyn_Cfg.h
 * @module EthTSyn_Cfg
 * @brief Preprocessor configuration of the Ethernet time synchronization.
 * @description
 *   The project provides this header. The values below are the ones of the
 *   test configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef ETHTSYN_CFG_H
#define ETHTSYN_CFG_H

#include "Std_Types.h"

/** Development error detection: the services report to the Det. */
#define ETHTSYN_DEV_ERROR_DETECT       (STD_ON)

/** Instance identifier in development error reports. */
#define ETHTSYN_INSTANCE_ID            (0U)

/** Longest time domain table. */
#define ETHTSYN_DOMAIN_MAX             (4U)

#endif /* ETHTSYN_CFG_H */
