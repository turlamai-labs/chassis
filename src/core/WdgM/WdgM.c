/**
 * @file WdgM.c
 * @module WdgM
 * @brief Watchdog manager of chassis.
 * @description
 *   Every supervised entity counts its alive indications per reference
 *   cycle. At the end of a cycle the count is compared with the expected
 *   number and the margins; a failed entity makes the global state FAILED
 *   and shortens the supervision deadline by its reference cycle. When
 *   every entity is correct the deadline starts anew. A deadline of zero
 *   makes the state EXPIRED and stops the trigger, so the watchdog of the
 *   project resets the controller. The suspend mode triggers without
 *   supervision; the off mode does nothing.
 * @srs SRS_WdgM_00001 SRS_WdgM_00002 SRS_WdgM_00003 SRS_WdgM_00004 SRS_WdgM_00005 SRS_WdgM_00006 SRS_WdgM_00007 SRS_WdgM_00008
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define WDGM_START_SEC_CODE
#include "MemMap.h"

#include "WdgM.h"
#include "WdgM_Cfg.h"
#include "Det.h"

/** State of one supervised entity. */
typedef struct
{
    uint16 AliveCounter;                 /* Alive indications in the running reference cycle. */
    uint16 CycleTimer;                    /* Ticks until the end of the reference cycle. */
    WdgM_SupervisionStatusType Status;   /* Result of the last evaluation. */
} WdgM_EntityStateType;

/** The configuration of the last WdgM_Init; NULL_PTR before it. */
static const WdgM_ConfigType * WdgM_ConfigPtr;
static WdgM_EntityStateType WdgM_Entities[WDGM_SUPERVISED_ENTITY_MAX];
static WdgM_ModeType WdgM_Mode;
static WdgM_GlobalStateType WdgM_GlobalState;
static uint16 WdgM_Deadline;

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 * @return void
 */
static void WdgM_ReportError(uint8 apiId, uint8 errorId)
{
#if (WDGM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)WDGM_MODULE_ID, (uint8)WDGM_INSTANCE_ID, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Check that a supervised entity identifier is inside the configuration.
 * @param[in] seId Identifier of the supervised entity.
 * @return STD_TRUE when the entity exists, STD_FALSE otherwise.
 */
static boolean WdgM_EntityValid(uint8 seId)
{
    return (seId < WdgM_ConfigPtr->WdgMSupervisedEntityCount) ? (boolean)STD_TRUE : (boolean)STD_FALSE;
}

/**
 * @brief Check the configuration of one supervised entity.
 * @param[in] config Configuration of the entity.
 * @return STD_TRUE when the entity can be used, STD_FALSE otherwise.
 */
static boolean WdgM_EntityConfigValid(const WdgM_SupervisedEntityConfigType * config)
{
    boolean valid = STD_TRUE;

    if ((config->WdgMSupervisedEntityId >= WDGM_SUPERVISED_ENTITY_MAX) ||
        (config->WdgMSupervisionReferenceCycle == 0U) ||
        (config->WdgMMinMargin > config->WdgMExpectedAliveIndications) ||
        (config->WdgMMinMargin > config->WdgMMaxMargin))
    {
        valid = STD_FALSE;
    }
    return valid;
}

/**
 * @brief Start the supervision of every entity anew with the full deadline.
 * @return void
 */
static void WdgM_RestartSupervision(void)
{
    uint8 index;

    for (index = 0U; index < WdgM_ConfigPtr->WdgMSupervisedEntityCount; index++)
    {
        WdgM_Entities[index].AliveCounter = 0U;
        WdgM_Entities[index].CycleTimer = WdgM_ConfigPtr->WdgMSupervisedEntities[index].WdgMSupervisionReferenceCycle;
        WdgM_Entities[index].Status = WDGM_CORRECT;
    }
    WdgM_Deadline = WdgM_ConfigPtr->WdgMSupervisionDeadlineInitial;
    WdgM_GlobalState = WDGM_GLOBAL_STATUS_OK;
}

/**
 * @brief Evaluate the reference cycle of one entity that just ended.
 * @param[in] config Configuration of the entity.
 * @param[in] state State of the entity.
 * @return void
 */
static void WdgM_Evaluate(const WdgM_SupervisedEntityConfigType * config, WdgM_EntityStateType * state)
{
    const uint16 minimum = (uint16)(config->WdgMExpectedAliveIndications - config->WdgMMinMargin);
    const uint16 maximum = (uint16)(config->WdgMExpectedAliveIndications + config->WdgMMaxMargin);

    if ((state->AliveCounter >= minimum) && (state->AliveCounter <= maximum))
    {
        state->Status = WDGM_CORRECT;
    }
    else
    {
        state->Status = WDGM_INCORRECT;
        /* A failed cycle shortens the deadline by one reference cycle of the entity. */
        if (WdgM_Deadline > config->WdgMSupervisionReferenceCycle)
        {
            WdgM_Deadline = (uint16)(WdgM_Deadline - config->WdgMSupervisionReferenceCycle);
        }
        else
        {
            WdgM_Deadline = 0U;
        }
    }
    state->AliveCounter = 0U;
    state->CycleTimer = config->WdgMSupervisionReferenceCycle;
}

/**
 * @brief Count one tick of the supervision.
 * @return void
 */
static void WdgM_Tick(void)
{
    uint8 index;
    boolean allCorrect = STD_TRUE;

    for (index = 0U; index < WdgM_ConfigPtr->WdgMSupervisedEntityCount; index++)
    {
        const WdgM_SupervisedEntityConfigType * config = &WdgM_ConfigPtr->WdgMSupervisedEntities[index];

        if (config->WdgMAliveSupervisionEnabled != STD_FALSE)
        {
            if (WdgM_Entities[index].CycleTimer > 1U)
            {
                WdgM_Entities[index].CycleTimer--;
            }
            else
            {
                WdgM_Evaluate(config, &WdgM_Entities[index]);
            }
        }
        if (WdgM_Entities[index].Status != WDGM_CORRECT)
        {
            allCorrect = STD_FALSE;
        }
    }

    if (WdgM_GlobalState != WDGM_GLOBAL_STATUS_EXPIRED)
    {
        if (allCorrect != STD_FALSE)
        {
            /* Every entity is correct: the deadline starts anew. */
            WdgM_Deadline = WdgM_ConfigPtr->WdgMSupervisionDeadlineInitial;
            WdgM_GlobalState = WDGM_GLOBAL_STATUS_OK;
        }
        else
        {
            WdgM_GlobalState = WDGM_GLOBAL_STATUS_FAILED;
            if (WdgM_Deadline == 0U)
            {
                WdgM_GlobalState = WDGM_GLOBAL_STATUS_EXPIRED;
                if (WdgM_ConfigPtr->WdgMExpiredNotification != NULL_PTR)
                {
                    WdgM_ConfigPtr->WdgMExpiredNotification();
                }
            }
        }
    }
}

/*
 * ------------------------------------------------------------- services
 */

void WdgM_Init(const WdgM_ConfigType * ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_INIT, WDGM_E_PARAM_POINTER);
    }
    else
    {
        uint8 index;
        boolean valid = STD_TRUE;

        if ((ConfigPtr->WdgMSupervisedEntityCount == 0U) ||
            (ConfigPtr->WdgMSupervisedEntityCount > WDGM_SUPERVISED_ENTITY_MAX) ||
            (ConfigPtr->WdgMSupervisedEntities == NULL_PTR) || (ConfigPtr->WdgMSupervisionDeadlineInitial == 0U) ||
            (ConfigPtr->WdgMInitialMode > WDGM_SUSPEND_MODE))
        {
            valid = STD_FALSE;
        }
        for (index = 0U; (index < ConfigPtr->WdgMSupervisedEntityCount) && (valid != STD_FALSE); index++)
        {
            if ((ConfigPtr->WdgMSupervisedEntities[index].WdgMSupervisedEntityId != index) ||
                (WdgM_EntityConfigValid(&ConfigPtr->WdgMSupervisedEntities[index]) == STD_FALSE))
            {
                valid = STD_FALSE;
            }
        }

        if (valid == STD_FALSE)
        {
            WdgM_ReportError(WDGM_SID_INIT, WDGM_E_INIT_FAILED);
            WdgM_ConfigPtr = NULL_PTR;
        }
        else
        {
            WdgM_ConfigPtr = ConfigPtr;
            WdgM_Mode = ConfigPtr->WdgMInitialMode;
            WdgM_RestartSupervision();
            (void)WdgM_WdgSetMode(WdgM_Mode);
        }
    }
}

void WdgM_DeInit(void)
{
    if (WdgM_ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_DE_INIT, WDGM_E_UNINIT);
    }
    else
    {
        WdgM_Mode = WDGM_OFF_MODE;
        (void)WdgM_WdgSetMode(WDGM_OFF_MODE);
        WdgM_ConfigPtr = NULL_PTR;
    }
}

Std_ReturnType WdgM_SetMode(WdgM_ModeType mode)
{
    Std_ReturnType result;

    if (WdgM_ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_SET_MODE, WDGM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (mode > WDGM_SUSPEND_MODE)
    {
        WdgM_ReportError(WDGM_SID_SET_MODE, WDGM_E_PARAM_MODE);
        result = E_NOT_OK;
    }
    else if (mode == WdgM_Mode)
    {
        WdgM_ReportError(WDGM_SID_SET_MODE, WDGM_E_MODE_ALREADY_SET);
        result = E_NOT_OK;
    }
    else if (WdgM_WdgSetMode(mode) != E_OK)
    {
        /* The watchdog refused the mode; the manager keeps its current one. */
        result = E_NOT_OK;
    }
    else
    {
        WdgM_Mode = mode;
        if (mode != WDGM_OFF_MODE)
        {
            WdgM_RestartSupervision();
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType WdgM_GetMode(WdgM_ModeType * modePtr)
{
    Std_ReturnType result;

    if (WdgM_ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_GET_MODE, WDGM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (modePtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_GET_MODE, WDGM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *modePtr = WdgM_Mode;
        result = E_OK;
    }
    return result;
}

Std_ReturnType WdgM_CheckpointReached(uint8 SEId, uint8 CheckpointId)
{
    Std_ReturnType result;

    if (WdgM_ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_CHECKPOINT_REACHED, WDGM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (WdgM_EntityValid(SEId) == STD_FALSE)
    {
        WdgM_ReportError(WDGM_SID_CHECKPOINT_REACHED, WDGM_E_PARAM_SE);
        result = E_NOT_OK;
    }
    else if (CheckpointId >= WdgM_ConfigPtr->WdgMSupervisedEntities[SEId].WdgMCheckpointCount)
    {
        WdgM_ReportError(WDGM_SID_CHECKPOINT_REACHED, WDGM_E_PARAM_CHECKPOINT);
        result = E_NOT_OK;
    }
    else if ((WdgM_Mode == WDGM_RESET_MODE) &&
             (WdgM_ConfigPtr->WdgMSupervisedEntities[SEId].WdgMAliveSupervisionEnabled != STD_FALSE))
    {
        if (WdgM_Entities[SEId].AliveCounter < 0xFFFFU)
        {
            WdgM_Entities[SEId].AliveCounter++;
        }
        result = E_OK;
    }
    else
    {
        /* No supervision in this mode: the checkpoint is accepted and not counted. */
        result = E_OK;
    }
    return result;
}

Std_ReturnType WdgM_UpdateDeadline(uint8 SEId)
{
    Std_ReturnType result;

    if (WdgM_ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_UPDATE_DEADLINE, WDGM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (WdgM_EntityValid(SEId) == STD_FALSE)
    {
        WdgM_ReportError(WDGM_SID_UPDATE_DEADLINE, WDGM_E_PARAM_SE);
        result = E_NOT_OK;
    }
    else if (WdgM_ConfigPtr->WdgMSupervisedEntities[SEId].WdgMAliveSupervisionEnabled != STD_FALSE)
    {
        /* Alive supervision of this entity is on; the deadline follows the cycles. */
        WdgM_ReportError(WDGM_SID_UPDATE_DEADLINE, WDGM_E_PARAM_SE);
        result = E_NOT_OK;
    }
    else
    {
        WdgM_Deadline = WdgM_ConfigPtr->WdgMSupervisionDeadlineInitial;
        WdgM_GlobalState = WDGM_GLOBAL_STATUS_OK;
        result = E_OK;
    }
    return result;
}

Std_ReturnType WdgM_GetGlobalState(WdgM_GlobalStateType * statePtr)
{
    Std_ReturnType result;

    if (WdgM_ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_GET_GLOBAL_STATE, WDGM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (statePtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_GET_GLOBAL_STATE, WDGM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *statePtr = WdgM_GlobalState;
        result = E_OK;
    }
    return result;
}

void WdgM_MainFunction(void)
{
    if (WdgM_ConfigPtr == NULL_PTR)
    {
        WdgM_ReportError(WDGM_SID_MAIN_FUNCTION, WDGM_E_UNINIT);
    }
    else if (WdgM_Mode == WDGM_RESET_MODE)
    {
        WdgM_Tick();
        if (WdgM_GlobalState != WDGM_GLOBAL_STATUS_EXPIRED)
        {
            /* The trigger stops when the supervision expired; the watchdog resets the controller. */
            WdgM_WdgTrigger();
        }
    }
    else if (WdgM_Mode == WDGM_SUSPEND_MODE)
    {
        WdgM_WdgTrigger();
    }
    else
    {
        /* Off mode: no supervision and no trigger. */
    }
}

#define WDGM_STOP_SEC_CODE
#include "MemMap.h"
