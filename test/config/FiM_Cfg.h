/**
 * @file FiM_Cfg.h
 * @module FiM_Cfg
 * @brief Preprocessor configuration of the function inhibition manager.
 * @description
 *   The project provides this header. The values below are the ones of the
 *   test configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef FIM_CFG_H
#define FIM_CFG_H

#include "Std_Types.h"

/** Development error detection: the services report to the Det. */
#define FIM_DEV_ERROR_DETECT         (STD_ON)

/** Instance identifier in development error reports. */
#define FIM_INSTANCE_ID              (0U)

/** Longest function table. */
#define FIM_FUNCTION_MAX             (4U)

/** Inhibited while a sensor event failed in this cycle or is pending. */
#define FIM_TRACTION_CONTROL         (0U)
/** Inhibited while the supply voltage event failed in this cycle. */
#define FIM_COMFORT                  (1U)
/** Inhibited while the short circuit event is confirmed. */
#define FIM_HIGH_SIDE_OUTPUT         (2U)

#endif /* FIM_CFG_H */
