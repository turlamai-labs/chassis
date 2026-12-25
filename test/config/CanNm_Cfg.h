/**
 * @file CanNm_Cfg.h
 * @module CanNm_Cfg
 * @brief Preprocessor configuration of the CAN network management.
 * @description
 *   The project provides this header. The values below are the ones of the
 *   test configuration: one network channel, timers in main function ticks.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef CANNM_CFG_H
#define CANNM_CFG_H

#include "Std_Types.h"

/** Development error detection: the services report to the Det. */
#define CANNM_DEV_ERROR_DETECT       (STD_ON)

/** Instance identifier in development error reports. */
#define CANNM_INSTANCE_ID            (0U)

/** Longest channel table. */
#define CANNM_CHANNEL_MAX            (4U)

/** Identifier of the network channel of the test. */
#define CANNM_CHANNEL_NETWORK        (0U)

#endif /* CANNM_CFG_H */
