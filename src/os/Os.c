/**
 * @file Os.c
 * @module Os
 * @brief Time-triggered scheduling: schedule tables on a counter, tasks and their timing monitor.
 * @description
 *   The counter is advanced by the interrupt of the system timer. Every
 *   running table keeps its own tick counted from its start; at each tick
 *   the expiry points of that tick activate their task, and at the
 *   duration of the table the cycle ends: the table restarts at tick
 *   zero, or the next table set with Os_NextScheduleTable takes over. A
 *   task holds a number of pending activations; the main function runs
 *   them highest priority first and measures each run in ticks of the
 *   counter against the WCET of the task and the late limit of the
 *   configuration. Nothing is allocated at run time.
 * @srs SRS_Os_00005
 * @srs SRS_Os_00007
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define OS_START_SEC_CODE
#include "MemMap.h"
#include "Os.h"
#include "Os_Cfg.h"
#include "Det.h"

/* Run-time state of one task. */
typedef struct
{
    uint8 Pending; /* Activations waiting for the main function. */
    Os_TickType ActivationTick; /* Counter value when the oldest pending activation arrived. */
    Os_TaskTimingType Timing; /* Counters reported by Os_GetTaskTiming. */
} Os_TaskStateType;

/* Run-time state of one schedule table. */
typedef struct
{
    Os_ScheduleTableStatusType Status;
    Os_TickType Tick; /* Tick of the table counted from its start, 0..Duration. */
    uint16 ExpiryIndex; /* Next expiry point to compare with. */
    uint16 Next; /* Index of the next table when Status is OS_TABLE_WAITING. */
    uint8 Syncing; /* 1 while a sync start waits for its start tick. */
    Os_TickType StartTick; /* Counter value of a sync start. */
    uint32 Cycles; /* Completed cycles of the table. */
} Os_TableStateType;

static const Os_ConfigType * Os_ConfigPtr = NULL_PTR;
static Os_TickType Os_Counter;
static Os_TaskStateType Os_TaskState[OS_TASK_COUNT];
static Os_TableStateType Os_TableState[OS_TABLE_COUNT];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void Os_ReportError(uint8 apiId, uint8 errorId)
{
#if (OS_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)OS_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Report a timing violation to the hook of the configuration.
 * @param[in] task Task whose timing was violated.
 * @param[in] kind Kind of the violation.
 * @param[in] ticks Ticks of the run, of the delay, or zero.
 */
static void Os_ReportTiming(Os_TaskType task, Os_TimingViolationType kind, Os_TickType ticks)
{
    if (Os_ConfigPtr->TimingHook != NULL_PTR)
    {
        Os_ConfigPtr->TimingHook(task, kind, ticks);
    }
}

/**
 * @brief Record one activation of a task.
 * @param[in] task Index of the task, in range.
 */
static void Os_Activate(Os_TaskType task)
{
    Os_TaskStateType * state = &Os_TaskState[task];

    if (state->Pending >= Os_ConfigPtr->Tasks[task].MaxActivations)
    {
        state->Timing.LostActivations++;
        Os_ReportTiming(task, OS_TIMING_LOST, 0U);
    }
    else
    {
        if (state->Pending == 0U)
        {
            state->ActivationTick = Os_Counter;
        }
        state->Pending++;
    }
}

/**
 * @brief Whether a task identifier names a task of the configuration.
 */
static boolean Os_TaskValid(Os_TaskType task)
{
    return (task < Os_ConfigPtr->TaskCount) ? STD_TRUE : STD_FALSE;
}

/**
 * @brief Whether a table identifier names a table of the configuration.
 */
static boolean Os_TableValid(Os_ScheduleTableType table)
{
    return (table < Os_ConfigPtr->TableCount) ? STD_TRUE : STD_FALSE;
}

/**
 * @brief Check that the configuration holds.
 * @return E_OK when every task and table is well formed.
 */
static Std_ReturnType Os_CheckConfig(void)
{
    Std_ReturnType result = E_OK;
    uint16 index;

    for (index = 0U; (index < Os_ConfigPtr->TaskCount) && (result == E_OK); index++)
    {
        if ((Os_ConfigPtr->Tasks[index].Body == NULL_PTR) || (Os_ConfigPtr->Tasks[index].MaxActivations == 0U))
        {
            result = E_NOT_OK;
        }
    }
    for (index = 0U; (index < Os_ConfigPtr->TableCount) && (result == E_OK); index++)
    {
        const Os_ScheduleTableConfigType * table = &Os_ConfigPtr->Tables[index];
        uint16 point;

        if ((table->Duration == 0U) || (table->ExpiryPoints == NULL_PTR) || (table->ExpiryPointCount == 0U))
        {
            result = E_NOT_OK;
        }
        for (point = 0U; (point < table->ExpiryPointCount) && (result == E_OK); point++)
        {
            const Os_ExpiryPointType * expiry = &table->ExpiryPoints[point];

            if ((expiry->Tick == 0U) || (expiry->Tick > table->Duration) ||
                ((point > 0U) && (expiry->Tick <= table->ExpiryPoints[point - 1U].Tick)) ||
                (Os_TaskValid(expiry->Task) == STD_FALSE))
            {
                result = E_NOT_OK;
            }
        }
    }
    return result;
}

/**
 * @brief Start a table from its first tick.
 * @param[in] table Index of the table, in range.
 */
static void Os_StartTable(Os_ScheduleTableType table)
{
    Os_TableStateType * state = &Os_TableState[table];

    state->Status = OS_TABLE_RUNNING;
    state->Tick = 0U;
    state->ExpiryIndex = 0U;
    state->Next = 0U;
    state->Syncing = 0U;
}

/**
 * @brief Advance one running table by one counter tick.
 * @param[in] table Index of the table, in range.
 */
static void Os_AdvanceTable(Os_ScheduleTableType table)
{
    Os_TableStateType * state = &Os_TableState[table];
    const Os_ScheduleTableConfigType * config = &Os_ConfigPtr->Tables[table];

    if (state->Syncing != 0U)
    {
        if (Os_Counter == state->StartTick)
        {
            state->Syncing = 0U;
            state->Tick = 0U;
            state->ExpiryIndex = 0U;
        }
    }
    else
    {
        state->Tick++;
        while ((state->ExpiryIndex < config->ExpiryPointCount) &&
               (config->ExpiryPoints[state->ExpiryIndex].Tick == state->Tick))
        {
            Os_Activate(config->ExpiryPoints[state->ExpiryIndex].Task);
            state->ExpiryIndex++;
        }
        if (state->Tick >= config->Duration)
        {
            state->Cycles++;
            if (state->Status == OS_TABLE_WAITING)
            {
                const Os_ScheduleTableType next = state->Next;

                state->Status = OS_TABLE_STOPPED;
                state->Next = 0U;
                Os_StartTable(next);
            }
            else
            {
                state->Tick = 0U;
                state->ExpiryIndex = 0U;
            }
        }
    }
}

/**
 * @brief Find the pending task with the highest priority.
 * @return The index of the task, or the task count when nothing is pending.
 */
static Os_TaskType Os_HighestPending(void)
{
    Os_TaskType result = (Os_TaskType)Os_ConfigPtr->TaskCount;
    Os_TaskType index;

    for (index = 0U; index < Os_ConfigPtr->TaskCount; index++)
    {
        if ((Os_TaskState[index].Pending > 0U) &&
            ((result == (Os_TaskType)Os_ConfigPtr->TaskCount) ||
             (Os_ConfigPtr->Tasks[index].Priority > Os_ConfigPtr->Tasks[result].Priority)))
        {
            result = index;
        }
    }
    return result;
}

/* ----------------------------------------------------------------------- */
/* Public services                                                         */
/* ----------------------------------------------------------------------- */

Std_ReturnType Os_Init(const Os_ConfigType * ConfigPtr)
{
    Std_ReturnType result;

    if ((ConfigPtr == NULL_PTR) || (ConfigPtr->Tasks == NULL_PTR) || (ConfigPtr->Tables == NULL_PTR))
    {
        result = E_NOT_OK;
        Os_ReportError(0x01U, OS_E_PARAM_POINTER);
    }
    else if ((ConfigPtr->TaskCount == 0U) || (ConfigPtr->TaskCount > OS_TASK_COUNT) ||
             (ConfigPtr->TableCount == 0U) || (ConfigPtr->TableCount > OS_TABLE_COUNT))
    {
        result = E_NOT_OK;
        Os_ReportError(0x01U, OS_E_PARAM_CONFIG);
    }
    else
    {
        Os_ConfigPtr = ConfigPtr;
        result = Os_CheckConfig();
        if (result == E_NOT_OK)
        {
            Os_ReportError(0x01U, OS_E_PARAM_CONFIG);
            Os_ConfigPtr = NULL_PTR;
        }
        else
        {
            uint16 index;

            Os_Counter = 0U;
            for (index = 0U; index < OS_TASK_COUNT; index++)
            {
                Os_TaskState[index].Pending = 0U;
                Os_TaskState[index].ActivationTick = 0U;
                Os_TaskState[index].Timing.Activations = 0UL;
                Os_TaskState[index].Timing.MaxTicks = 0UL;
                Os_TaskState[index].Timing.Overruns = 0UL;
                Os_TaskState[index].Timing.LateActivations = 0UL;
                Os_TaskState[index].Timing.LostActivations = 0UL;
            }
            for (index = 0U; index < OS_TABLE_COUNT; index++)
            {
                Os_TableState[index].Status = OS_TABLE_STOPPED;
                Os_TableState[index].Tick = 0U;
                Os_TableState[index].ExpiryIndex = 0U;
                Os_TableState[index].Next = 0U;
                Os_TableState[index].Syncing = 0U;
                Os_TableState[index].StartTick = 0U;
                Os_TableState[index].Cycles = 0UL;
            }
        }
    }
    return result;
}

void Os_DeInit(void)
{
    Os_ConfigPtr = NULL_PTR;
}

void Os_IncrementCounter(void)
{
    uint16 index;

    if (Os_ConfigPtr != NULL_PTR)
    {
        Os_Counter++;
        for (index = 0U; index < Os_ConfigPtr->TableCount; index++)
        {
            if ((Os_TableState[index].Status == OS_TABLE_RUNNING) || (Os_TableState[index].Status == OS_TABLE_WAITING))
            {
                Os_AdvanceTable((Os_ScheduleTableType)index);
            }
        }
    }
}

void Os_MainFunction(void)
{
    if (Os_ConfigPtr != NULL_PTR)
    {
        Os_TaskType task = Os_HighestPending();

        while (task < Os_ConfigPtr->TaskCount)
        {
            Os_TaskStateType * state = &Os_TaskState[task];
            const Os_TickType start = Os_Counter;
            const Os_TickType delay = start - state->ActivationTick;

            state->Pending--;
            if (delay > Os_ConfigPtr->LateLimitTicks)
            {
                state->Timing.LateActivations++;
                Os_ReportTiming(task, OS_TIMING_LATE, delay);
            }
            Os_ConfigPtr->Tasks[task].Body();
            {
                const Os_TickType run = Os_Counter - start;

                state->Timing.Activations++;
                if (run > state->Timing.MaxTicks)
                {
                    state->Timing.MaxTicks = run;
                }
                if ((Os_ConfigPtr->Tasks[task].WcetTicks > 0U) && (run > Os_ConfigPtr->Tasks[task].WcetTicks))
                {
                    state->Timing.Overruns++;
                    Os_ReportTiming(task, OS_TIMING_OVERRUN, run);
                }
            }
            if (state->Pending > 0U)
            {
                state->ActivationTick = Os_Counter;
            }
            task = Os_HighestPending();
        }
    }
}

Std_ReturnType Os_StartScheduleTable(Os_ScheduleTableType Table)
{
    Std_ReturnType result;

    if (Os_ConfigPtr == NULL_PTR)
    {
        result = E_NOT_OK;
        Os_ReportError(0x05U, OS_E_UNINIT);
    }
    else if (Os_TableValid(Table) == STD_FALSE)
    {
        result = E_NOT_OK;
        Os_ReportError(0x05U, OS_E_PARAM_TABLE);
    }
    else if (Os_TableState[Table].Status != OS_TABLE_STOPPED)
    {
        result = E_NOT_OK;
        Os_ReportError(0x05U, OS_E_STATE);
    }
    else
    {
        Os_StartTable(Table);
        result = E_OK;
    }
    return result;
}

Std_ReturnType Os_StartScheduleTableSync(Os_ScheduleTableType Table, Os_TickType StartTick)
{
    Std_ReturnType result;

    if (Os_ConfigPtr == NULL_PTR)
    {
        result = E_NOT_OK;
        Os_ReportError(0x06U, OS_E_UNINIT);
    }
    else if (Os_TableValid(Table) == STD_FALSE)
    {
        result = E_NOT_OK;
        Os_ReportError(0x06U, OS_E_PARAM_TABLE);
    }
    else if (Os_TableState[Table].Status != OS_TABLE_STOPPED)
    {
        result = E_NOT_OK;
        Os_ReportError(0x06U, OS_E_STATE);
    }
    else
    {
        Os_TableStateType * state = &Os_TableState[Table];

        state->Status = OS_TABLE_RUNNING;
        state->Tick = 0U;
        state->ExpiryIndex = 0U;
        state->Next = 0U;
        state->Syncing = 1U;
        state->StartTick = StartTick;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Os_StopScheduleTable(Os_ScheduleTableType Table)
{
    Std_ReturnType result;

    if (Os_ConfigPtr == NULL_PTR)
    {
        result = E_NOT_OK;
        Os_ReportError(0x07U, OS_E_UNINIT);
    }
    else if (Os_TableValid(Table) == STD_FALSE)
    {
        result = E_NOT_OK;
        Os_ReportError(0x07U, OS_E_PARAM_TABLE);
    }
    else
    {
        Os_TableStateType * state = &Os_TableState[Table];

        if (state->Status == OS_TABLE_WAITING)
        {
            Os_TableState[state->Next].Status = OS_TABLE_STOPPED;
        }
        state->Status = OS_TABLE_STOPPED;
        state->Next = 0U;
        state->Syncing = 0U;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Os_NextScheduleTable(Os_ScheduleTableType Current, Os_ScheduleTableType Next)
{
    Std_ReturnType result;

    if (Os_ConfigPtr == NULL_PTR)
    {
        result = E_NOT_OK;
        Os_ReportError(0x08U, OS_E_UNINIT);
    }
    else if ((Os_TableValid(Current) == STD_FALSE) || (Os_TableValid(Next) == STD_FALSE))
    {
        result = E_NOT_OK;
        Os_ReportError(0x08U, OS_E_PARAM_TABLE);
    }
    else if ((Current == Next) || (Os_TableState[Current].Status != OS_TABLE_RUNNING) ||
             (Os_TableState[Next].Status != OS_TABLE_STOPPED))
    {
        result = E_NOT_OK;
        Os_ReportError(0x08U, OS_E_STATE);
    }
    else
    {
        Os_TableState[Current].Status = OS_TABLE_WAITING;
        Os_TableState[Current].Next = Next;
        Os_TableState[Next].Status = OS_TABLE_NEXT;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Os_GetScheduleTableStatus(Os_ScheduleTableType Table, Os_ScheduleTableStatusType * Status)
{
    Std_ReturnType result;

    if ((Os_ConfigPtr == NULL_PTR) || (Status == NULL_PTR))
    {
        result = E_NOT_OK;
        Os_ReportError(0x09U, (Os_ConfigPtr == NULL_PTR) ? OS_E_UNINIT : OS_E_PARAM_POINTER);
    }
    else if (Os_TableValid(Table) == STD_FALSE)
    {
        result = E_NOT_OK;
        Os_ReportError(0x09U, OS_E_PARAM_TABLE);
    }
    else
    {
        *Status = Os_TableState[Table].Status;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Os_ActivateTask(Os_TaskType Task)
{
    Std_ReturnType result;

    if (Os_ConfigPtr == NULL_PTR)
    {
        result = E_NOT_OK;
        Os_ReportError(0x0AU, OS_E_UNINIT);
    }
    else if (Os_TaskValid(Task) == STD_FALSE)
    {
        result = E_NOT_OK;
        Os_ReportError(0x0AU, OS_E_PARAM_TASK);
    }
    else
    {
        Os_Activate(Task);
        result = E_OK;
    }
    return result;
}

Std_ReturnType Os_GetCounterValue(Os_TickType * Value)
{
    Std_ReturnType result;

    if (Os_ConfigPtr == NULL_PTR)
    {
        result = E_NOT_OK;
        Os_ReportError(0x0BU, OS_E_UNINIT);
    }
    else if (Value == NULL_PTR)
    {
        result = E_NOT_OK;
        Os_ReportError(0x0BU, OS_E_PARAM_POINTER);
    }
    else
    {
        *Value = Os_Counter;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Os_GetTaskTiming(Os_TaskType Task, Os_TaskTimingType * Timing)
{
    Std_ReturnType result;

    if ((Os_ConfigPtr == NULL_PTR) || (Timing == NULL_PTR))
    {
        result = E_NOT_OK;
        Os_ReportError(0x0CU, (Os_ConfigPtr == NULL_PTR) ? OS_E_UNINIT : OS_E_PARAM_POINTER);
    }
    else if (Os_TaskValid(Task) == STD_FALSE)
    {
        result = E_NOT_OK;
        Os_ReportError(0x0CU, OS_E_PARAM_TASK);
    }
    else
    {
        *Timing = Os_TaskState[Task].Timing;
        result = E_OK;
    }
    return result;
}

#define OS_STOP_SEC_CODE
#include "MemMap.h"
