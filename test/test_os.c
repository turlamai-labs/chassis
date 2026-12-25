/**
 * @file test_os.c
 * @module Test
 * @brief Host tests of the schedule tables and the task timing monitor.
 * @description
 *   The counter is advanced by hand, one tick per call, and the main
 *   function runs after the ticks the case needs. The checks cover the
 *   validation of the configuration, the activation at the expiry points,
 *   the repetition of a table, the order of pending tasks by priority, the
 *   take-over of the next table at the end of a cycle, the sync start at
 *   an absolute tick, WCET overruns and late runs, activations beyond the
 *   maximum, the stop and status services, the counter and timing reads
 *   and the development errors.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "Os.h"
#include "Os_Cfg.h"
#include "Det.h"

/* Bodies of the tasks of the sample configuration. */
void Os_Task_Fast(void);
void Os_Task_Control(void);
void Os_Task_Monitor(void);
void Os_Task_Background(void);

/* What the task bodies did. */
static unsigned int Runs[OS_TASK_COUNT];
static char Order[OS_TASK_COUNT * 4U];
static unsigned int OrderLength;
static unsigned int FastTicksDuringRun; /* Ticks the fast task lets pass while it runs. */

/* What the timing hook saw. */
static Os_TimingViolationType SeenKind[8];
static Os_TaskType SeenTask[8];
static Os_TickType SeenTicks[8];
static unsigned int SeenCount;

void Os_Task_Fast(void)
{
    unsigned int index;

    Runs[OS_TASK_FAST]++;
    Order[OrderLength++] = 'F';
    for (index = 0U; index < FastTicksDuringRun; index++)
    {
        Os_IncrementCounter();
    }
}

void Os_Task_Control(void)
{
    Runs[OS_TASK_CONTROL]++;
    Order[OrderLength++] = 'C';
}

void Os_Task_Monitor(void)
{
    Runs[OS_TASK_MONITOR]++;
    Order[OrderLength++] = 'M';
}

void Os_Task_Background(void)
{
    Runs[OS_TASK_BACKGROUND]++;
    Order[OrderLength++] = 'B';
}

/**
 * @brief Timing hook of the test configuration.
 */
static void TimingSeen(Os_TaskType Task, Os_TimingViolationType Kind, Os_TickType Ticks)
{
    if (SeenCount < 8U)
    {
        SeenTask[SeenCount] = Task;
        SeenKind[SeenCount] = Kind;
        SeenTicks[SeenCount] = Ticks;
        SeenCount++;
    }
}

/* The sample configuration: drive table, standby table, four tasks. */
static const Os_TaskConfigType Tasks[OS_TASK_COUNT] =
{
    /* Body                  Priority  WCET (ticks)  Max activations */
    { &Os_Task_Fast,          3U,       2U,            2U },
    { &Os_Task_Control,       2U,       3U,            1U },
    { &Os_Task_Monitor,       1U,       0U,            1U },
    { &Os_Task_Background,    0U,       0U,            4U }
};

static const Os_ExpiryPointType DrivePoints[4] =
{
    {  1U, OS_TASK_FAST    },
    {  2U, OS_TASK_CONTROL },
    {  6U, OS_TASK_FAST    },
    {  7U, OS_TASK_CONTROL }
};

static const Os_ExpiryPointType StandbyPoints[3] =
{
    {  1U, OS_TASK_FAST   },
    {  6U, OS_TASK_FAST   },
    { 10U, OS_TASK_MONITOR }
};

static const Os_ScheduleTableConfigType Tables[OS_TABLE_COUNT] =
{
    { 10U, DrivePoints,   4U },
    { 10U, StandbyPoints, 3U }
};

static const Os_ConfigType Config =
{
    Tasks, OS_TASK_COUNT,
    Tables, OS_TABLE_COUNT,
    2U,
    &TimingSeen
};

/**
 * @brief Initialize with the sample configuration and clear what was seen.
 */
static void Reset(void)
{
    memset(Runs, 0, sizeof(Runs));
    memset(Order, 0, sizeof(Order));
    OrderLength = 0U;
    FastTicksDuringRun = 0U;
    SeenCount = 0U;
    CHECK(Os_Init(&Config) == E_OK);
}

/**
 * @brief Advance the counter by ticks, running the pending tasks after each tick.
 */
static void Ticks(unsigned int count)
{
    unsigned int index;

    for (index = 0U; index < count; index++)
    {
        Os_IncrementCounter();
        Os_MainFunction();
    }
}

TEST_CASE(init_rejects_a_broken_configuration)
{
    Os_ConfigType bad = Config;
    Os_TaskConfigType brokenTasks[OS_TASK_COUNT];
    Os_ExpiryPointType brokenPoint = { 1U, OS_TASK_FAST };
    Os_ScheduleTableConfigType brokenTable = { 10U, &brokenPoint, 1U };
    Det_ErrorType error;

    CHECK(Os_Init(NULL_PTR) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == OS_E_PARAM_POINTER);

    memcpy(brokenTasks, Tasks, sizeof(Tasks));
    brokenTasks[0].Body = NULL_PTR;
    bad.Tasks = brokenTasks;
    CHECK(Os_Init(&bad) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == OS_E_PARAM_CONFIG);

    memcpy(brokenTasks, Tasks, sizeof(Tasks));
    bad.Tasks = brokenTasks;
    bad.Tables = &brokenTable;
    bad.TableCount = 1U;
    brokenPoint.Tick = 0U;
    CHECK(Os_Init(&bad) == E_NOT_OK);
    brokenPoint.Tick = 11U;
    CHECK(Os_Init(&bad) == E_NOT_OK);
    brokenPoint.Tick = 1U;
    brokenPoint.Task = (Os_TaskType)OS_TASK_COUNT;
    CHECK(Os_Init(&bad) == E_NOT_OK);
    brokenPoint.Task = OS_TASK_FAST;
    brokenTable.Duration = 0U;
    CHECK(Os_Init(&bad) == E_NOT_OK);
    Os_DeInit();
}

TEST_CASE(expiry_points_activate_their_tasks)
{
    Os_TaskTimingType timing;

    Reset();
    CHECK(Os_StartScheduleTable(OS_TABLE_DRIVE) == E_OK);
    Ticks(1U);
    CHECK(Runs[OS_TASK_FAST] == 1U);
    CHECK(Runs[OS_TASK_CONTROL] == 0U);
    Ticks(1U);
    CHECK(Runs[OS_TASK_CONTROL] == 1U);
    CHECK(Os_GetTaskTiming(OS_TASK_FAST, &timing) == E_OK);
    CHECK(timing.Activations == 1UL);
    CHECK(timing.Overruns == 0UL);
    /* No expiry point between 3 and 5: nothing runs. */
    Ticks(3U);
    CHECK(Runs[OS_TASK_FAST] == 1U);
    CHECK(Runs[OS_TASK_CONTROL] == 1U);
    Ticks(1U);
    CHECK(Runs[OS_TASK_FAST] == 2U);
    Ticks(1U);
    CHECK(Runs[OS_TASK_CONTROL] == 2U);
    Os_DeInit();
}

TEST_CASE(table_repeats_after_its_duration)
{
    Reset();
    CHECK(Os_StartScheduleTable(OS_TABLE_DRIVE) == E_OK);
    Ticks(30U);
    CHECK(Runs[OS_TASK_FAST] == 6U);
    CHECK(Runs[OS_TASK_CONTROL] == 6U);
    CHECK(Runs[OS_TASK_MONITOR] == 0U);
    Os_DeInit();
}

TEST_CASE(pending_tasks_run_by_priority)
{
    Reset();
    CHECK(Os_ActivateTask(OS_TASK_BACKGROUND) == E_OK);
    CHECK(Os_ActivateTask(OS_TASK_CONTROL) == E_OK);
    CHECK(Os_ActivateTask(OS_TASK_FAST) == E_OK);
    Os_MainFunction();
    CHECK(OrderLength == 3U);
    CHECK(memcmp(Order, "FCB", 3U) == 0);
    CHECK(Runs[OS_TASK_FAST] == 1U);
    Os_DeInit();
}

TEST_CASE(next_table_takes_over_at_the_end_of_the_cycle)
{
    Os_ScheduleTableStatusType status;

    Reset();
    CHECK(Os_StartScheduleTable(OS_TABLE_DRIVE) == E_OK);
    CHECK(Os_NextScheduleTable(OS_TABLE_DRIVE, OS_TABLE_STANDBY) == E_OK);
    CHECK(Os_GetScheduleTableStatus(OS_TABLE_DRIVE, &status) == E_OK);
    CHECK(status == OS_TABLE_WAITING);
    CHECK(Os_GetScheduleTableStatus(OS_TABLE_STANDBY, &status) == E_OK);
    CHECK(status == OS_TABLE_NEXT);
    /* The rest of the drive cycle still runs the drive table. */
    Ticks(10U);
    CHECK(Runs[OS_TASK_CONTROL] == 2U);
    CHECK(Runs[OS_TASK_MONITOR] == 0U);
    /* The next cycle belongs to the standby table. */
    Ticks(10U);
    CHECK(Runs[OS_TASK_CONTROL] == 2U);
    CHECK(Runs[OS_TASK_MONITOR] == 1U);
    CHECK(Os_GetScheduleTableStatus(OS_TABLE_DRIVE, &status) == E_OK);
    CHECK(status == OS_TABLE_STOPPED);
    CHECK(Os_GetScheduleTableStatus(OS_TABLE_STANDBY, &status) == E_OK);
    CHECK(status == OS_TABLE_RUNNING);
    Os_DeInit();
}

TEST_CASE(sync_start_waits_for_the_start_tick)
{
    Os_TickType now = 0U;

    Reset();
    Ticks(3U);
    CHECK(Os_GetCounterValue(&now) == E_OK);
    CHECK(Os_StartScheduleTableSync(OS_TABLE_DRIVE, now + 5U) == E_OK);
    /* Four ticks before the start tick: nothing runs. */
    Ticks(4U);
    CHECK(Runs[OS_TASK_FAST] == 0U);
    /* The start tick itself is the start of the table; the first expiry
     * point follows one tick later. */
    Ticks(1U);
    CHECK(Runs[OS_TASK_FAST] == 0U);
    Ticks(1U);
    CHECK(Runs[OS_TASK_FAST] == 1U);
    Os_DeInit();
}

TEST_CASE(overrun_and_late_runs_are_reported)
{
    Os_TaskTimingType timing;

    Reset();
    /* The fast task lets four ticks pass while it runs: more than its WCET
     * of two. */
    FastTicksDuringRun = 4U;
    CHECK(Os_ActivateTask(OS_TASK_FAST) == E_OK);
    Os_MainFunction();
    FastTicksDuringRun = 0U;
    CHECK(Os_GetTaskTiming(OS_TASK_FAST, &timing) == E_OK);
    CHECK(timing.Overruns == 1UL);
    CHECK(timing.MaxTicks == 4UL);
    CHECK(SeenCount == 1U);
    CHECK(SeenTask[0] == OS_TASK_FAST);
    CHECK(SeenKind[0] == OS_TIMING_OVERRUN);
    CHECK(SeenTicks[0] == 4U);
    /* The background task waits four ticks before it runs: more than the
     * limit of two. */
    CHECK(Os_ActivateTask(OS_TASK_BACKGROUND) == E_OK);
    Os_IncrementCounter();
    Os_IncrementCounter();
    Os_IncrementCounter();
    Os_IncrementCounter();
    Os_MainFunction();
    CHECK(Os_GetTaskTiming(OS_TASK_BACKGROUND, &timing) == E_OK);
    CHECK(timing.LateActivations == 1UL);
    CHECK(SeenCount == 2U);
    CHECK(SeenKind[1] == OS_TIMING_LATE);
    CHECK(SeenTicks[1] == 4U);
    Os_DeInit();
}

TEST_CASE(activations_beyond_the_maximum_are_lost)
{
    Os_TaskTimingType timing;

    Reset();
    /* The control task holds one activation at most. */
    CHECK(Os_ActivateTask(OS_TASK_CONTROL) == E_OK);
    CHECK(Os_ActivateTask(OS_TASK_CONTROL) == E_OK);
    CHECK(SeenCount == 1U);
    CHECK(SeenKind[0] == OS_TIMING_LOST);
    Os_MainFunction();
    CHECK(Runs[OS_TASK_CONTROL] == 1U);
    CHECK(Os_GetTaskTiming(OS_TASK_CONTROL, &timing) == E_OK);
    CHECK(timing.LostActivations == 1UL);
    Os_DeInit();
}

TEST_CASE(stop_and_status_services)
{
    Os_ScheduleTableStatusType status;

    Reset();
    CHECK(Os_StartScheduleTable(OS_TABLE_DRIVE) == E_OK);
    CHECK(Os_StartScheduleTable(OS_TABLE_DRIVE) == E_NOT_OK);
    CHECK(Os_StopScheduleTable(OS_TABLE_DRIVE) == E_OK);
    CHECK(Os_GetScheduleTableStatus(OS_TABLE_DRIVE, &status) == E_OK);
    CHECK(status == OS_TABLE_STOPPED);
    /* Stopping a waiting table stops its next table too. */
    CHECK(Os_StartScheduleTable(OS_TABLE_DRIVE) == E_OK);
    CHECK(Os_NextScheduleTable(OS_TABLE_DRIVE, OS_TABLE_STANDBY) == E_OK);
    CHECK(Os_StopScheduleTable(OS_TABLE_DRIVE) == E_OK);
    CHECK(Os_GetScheduleTableStatus(OS_TABLE_STANDBY, &status) == E_OK);
    CHECK(status == OS_TABLE_STOPPED);
    /* A table cannot follow itself, nor a table that does not run. */
    CHECK(Os_NextScheduleTable(OS_TABLE_DRIVE, OS_TABLE_DRIVE) == E_NOT_OK);
    CHECK(Os_NextScheduleTable(OS_TABLE_DRIVE, OS_TABLE_STANDBY) == E_NOT_OK);
    CHECK(Os_StopScheduleTable(OS_TABLE_DRIVE) == E_OK);
    Os_DeInit();
}

TEST_CASE(counter_and_timing_reads)
{
    Os_TickType value = 0U;
    Os_TaskTimingType timing;

    Reset();
    CHECK(Os_GetCounterValue(&value) == E_OK);
    CHECK(value == 0U);
    Os_IncrementCounter();
    CHECK(Os_GetCounterValue(&value) == E_OK);
    CHECK(value == 1U);
    CHECK(Os_GetTaskTiming(OS_TASK_MONITOR, &timing) == E_OK);
    CHECK(timing.Activations == 0UL);
    CHECK(Os_GetTaskTiming(OS_TASK_MONITOR, NULL_PTR) == E_NOT_OK);
    CHECK(Os_GetCounterValue(NULL_PTR) == E_NOT_OK);
    Os_DeInit();
}

TEST_CASE(development_errors_are_reported)
{
    Os_ScheduleTableStatusType status;
    Os_TaskTimingType timing;

    Os_DeInit();
    CHECK(Os_StartScheduleTable(OS_TABLE_DRIVE) == E_NOT_OK);
    CHECK(Os_StopScheduleTable(OS_TABLE_DRIVE) == E_NOT_OK);
    CHECK(Os_NextScheduleTable(OS_TABLE_DRIVE, OS_TABLE_STANDBY) == E_NOT_OK);
    CHECK(Os_GetScheduleTableStatus(OS_TABLE_DRIVE, &status) == E_NOT_OK);
    CHECK(Os_ActivateTask(OS_TASK_FAST) == E_NOT_OK);
    CHECK(Os_GetCounterValue(NULL_PTR) == E_NOT_OK);
    /* Without a configuration the interrupt and the main function do nothing. */
    Os_IncrementCounter();
    Os_MainFunction();
    Reset();
    CHECK(Os_ActivateTask((Os_TaskType)OS_TASK_COUNT) == E_NOT_OK);
    CHECK(Os_GetTaskTiming((Os_TaskType)OS_TASK_COUNT, &timing) == E_NOT_OK);
    CHECK(Os_StartScheduleTable((Os_ScheduleTableType)OS_TABLE_COUNT) == E_NOT_OK);
    CHECK(Os_StopScheduleTable((Os_ScheduleTableType)OS_TABLE_COUNT) == E_NOT_OK);
    CHECK(Os_NextScheduleTable(OS_TABLE_DRIVE, (Os_ScheduleTableType)OS_TABLE_COUNT) == E_NOT_OK);
    CHECK(Os_GetScheduleTableStatus((Os_ScheduleTableType)OS_TABLE_COUNT, &status) == E_NOT_OK);
    Os_DeInit();
}

TEST_LIST(Os,
    TEST_ENTRY(init_rejects_a_broken_configuration),
    TEST_ENTRY(expiry_points_activate_their_tasks),
    TEST_ENTRY(table_repeats_after_its_duration),
    TEST_ENTRY(pending_tasks_run_by_priority),
    TEST_ENTRY(next_table_takes_over_at_the_end_of_the_cycle),
    TEST_ENTRY(sync_start_waits_for_the_start_tick),
    TEST_ENTRY(overrun_and_late_runs_are_reported),
    TEST_ENTRY(activations_beyond_the_maximum_are_lost),
    TEST_ENTRY(stop_and_status_services),
    TEST_ENTRY(counter_and_timing_reads),
    TEST_ENTRY(development_errors_are_reported)
);
