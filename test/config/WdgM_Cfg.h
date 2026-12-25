/**
 * @file WdgM_Cfg.h
 * @module WdgM_Cfg
 * @brief Preprocessor configuration of the watchdog manager.
 * @description
 *   The project provides this header. The values below are the ones of the
 *   test configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef WDGM_CFG_H
#define WDGM_CFG_H

#include "Std_Types.h"

/** Development error detection: the services report to the Det. */
#define WDGM_DEV_ERROR_DETECT         (STD_ON)

/** Instance identifier in development error reports. */
#define WDGM_INSTANCE_ID              (0U)

/** Longest supervised entity table. */
#define WDGM_SUPERVISED_ENTITY_MAX    (4U)

/** Identifier of the supervised application task of the test. */
#define WDGM_SE_APPLICATION           (0U)
/** Identifier of the supervised entity without alive supervision of the test. */
#define WDGM_SE_MANUAL                (1U)

#endif /* WDGM_CFG_H */
