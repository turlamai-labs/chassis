/**
 * @file StbM_Cfg.h
 * @module StbM_Cfg
 * @brief Preprocessor configuration of the synchronized time base manager.
 * @description
 *   The project provides this header. The values below are the ones of the
 *   test configuration: three time bases. One main function tick is one
 *   millisecond.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef STBM_CFG_H
#define STBM_CFG_H

/** Development error detection: the services report to the Det. */
#define STBM_DEV_ERROR_DETECT        (STD_ON)

/** Longest time base table. */
#define STBM_TIME_BASE_MAX          (4U)

/** Indices of the time bases in the table of StbM_Cfg.c. */
#define STBM_TIME_BASE_FREE        (0U)
#define STBM_TIME_BASE_GLOBAL      (1U)
#define STBM_TIME_BASE_LOCAL       (2U)

/** Nanoseconds of one second. */
#define STBM_NANOSECONDS_PER_SECOND  (1000000000UL)

#endif /* STBM_CFG_H */
