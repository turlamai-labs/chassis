/**
 * @file Os_Cfg.h
 * @module Os_Cfg
 * @brief Preprocessor configuration of the OS subset.
 * @description
 *   The project provides this header. The values below are the ones of the
 *   test configuration: a sample ECU with four tasks and two schedule
 *   tables. One tick of the system timer is one millisecond.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef OS_CFG_H
#define OS_CFG_H

#include "Os_Types.h"

/** Development errors are reported to Det. */
#define OS_DEV_ERROR_DETECT             (STD_ON)

/** Longest task table and longest list of schedule tables. */
#define OS_TASK_COUNT                   (4U)
#define OS_TABLE_COUNT                  (2U)

/** Tasks of the sample configuration. */
#define OS_TASK_FAST                    ((Os_TaskType)0U)
#define OS_TASK_CONTROL                 ((Os_TaskType)1U)
#define OS_TASK_MONITOR                 ((Os_TaskType)2U)
#define OS_TASK_BACKGROUND              ((Os_TaskType)3U)

/** Schedule tables of the sample configuration. */
#define OS_TABLE_DRIVE                  ((Os_ScheduleTableType)0U)
#define OS_TABLE_STANDBY                ((Os_ScheduleTableType)1U)

/** The configuration of the sample ECU. Defined in Os_Cfg.c. */
extern const Os_ConfigType Os_Config;

#endif /* OS_CFG_H */
