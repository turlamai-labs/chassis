/**
 * @file Os_Cfg.c
 * @module Os_Cfg
 * @brief Tasks and schedule tables of the sample ECU (output of casting).
 * @description
 *   One tick is one millisecond. The drive table runs the fast task every
 *   5 ms and the control task every 10 ms; the standby table runs the fast
 *   task every 5 ms and the monitor task once per cycle.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "Os_Types.h"
#include "Os_Cfg.h"

/* Bodies of the tasks, implemented by the project (the test here). */
extern void Os_Task_Fast(void);
extern void Os_Task_Control(void);
extern void Os_Task_Monitor(void);
extern void Os_Task_Background(void);

#define OS_START_SEC_CONST_UNSPECIFIED
#include "MemMap.h"

/** Tasks of the sample ECU, by decreasing priority. */
static const Os_TaskConfigType Os_Tasks[OS_TASK_COUNT] =
{
    /* Body                  Priority  WCET (ticks)  Max activations */
    { &Os_Task_Fast,          3U,       2U,            2U },
    { &Os_Task_Control,       2U,       3U,            1U },
    { &Os_Task_Monitor,       1U,       1U,            1U },
    { &Os_Task_Background,    0U,       0U,            4U }
};

/** Expiry points of the drive table: fast every 5 ms, control at 2 ms and 7 ms. */
static const Os_ExpiryPointType Os_DrivePoints[4] =
{
    {  1U, OS_TASK_FAST    },
    {  2U, OS_TASK_CONTROL },
    {  6U, OS_TASK_FAST    },
    {  7U, OS_TASK_CONTROL }
};

/** Expiry points of the standby table: fast every 5 ms, monitor at 10 ms. */
static const Os_ExpiryPointType Os_StandbyPoints[3] =
{
    {  1U, OS_TASK_FAST   },
    {  6U, OS_TASK_FAST   },
    { 10U, OS_TASK_MONITOR }
};

/** Schedule tables of the sample ECU, each 10 ms long. */
static const Os_ScheduleTableConfigType Os_Tables[OS_TABLE_COUNT] =
{
    { 10U, Os_DrivePoints,   4U },
    { 10U, Os_StandbyPoints, 3U }
};

/** A run that starts more than 2 ms after its activation is late. */
static void Os_TimingReported(Os_TaskType Task, Os_TimingViolationType Kind, Os_TickType Ticks);

const Os_ConfigType Os_Config =
{
    Os_Tasks, OS_TASK_COUNT,
    Os_Tables, OS_TABLE_COUNT,
    2U,
    &Os_TimingReported
};

#define OS_STOP_SEC_CONST_UNSPECIFIED
#include "MemMap.h"

/**
 * @brief Timing hook of the sample ECU: the project maps this to Dem or FiM.
 */
static void Os_TimingReported(Os_TaskType Task, Os_TimingViolationType Kind, Os_TickType Ticks)
{
    (void)Task;
    (void)Kind;
    (void)Ticks;
}
