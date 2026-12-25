/**
 * @file FiM.c
 * @module FiM
 * @brief Function inhibition manager: inhibits functions whose linked events failed.
 * @description
 *   The main function evaluates every configured function: the function
 *   is inhibited when at least one linked event has one of the status
 *   bits of the link's inhibit mask. An event status that cannot be read
 *   from the diagnostic event manager is reported and inhibits the
 *   function. A change of the state of a function is passed to the
 *   configured notification. The states are updated only by the main
 *   function; the read service returns the last evaluated state. The module
 *   is initialized after the diagnostic event manager, whose answer proves
 *   that every linked event exists.
 * @srs SRS_FiM_00001 SRS_FiM_00002 SRS_FiM_00003 SRS_FiM_00004 SRS_FiM_00005 SRS_FiM_00006
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define FIM_START_SEC_CODE
#include "MemMap.h"

#include "FiM.h"
#include "FiM_Cfg.h"
#include "Dem.h"
#include "Det.h"

/** The configuration of the last FiM_Init; NULL_PTR before it. */
static const FiM_ConfigType * FiM_ConfigPtr;
static FiM_InhibitionStateType FiM_States[FIM_FUNCTION_MAX];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void FiM_ReportError(uint8 apiId, uint8 errorId)
{
#if (FIM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)FIM_MODULE_ID, (uint8)FIM_INSTANCE_ID, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Check the configuration for consistency.
 * @param[in] config Configuration to check.
 * @return STD_TRUE when the configuration can be used.
 */
static boolean FiM_CheckConfig(const FiM_ConfigType * config)
{
    boolean valid = STD_TRUE;
    uint8 index;
    uint8 event;

    if ((config->FiMFunctions == NULL_PTR) || (config->FiMFunctionCount == 0U)
        || (config->FiMFunctionCount > (uint8)FIM_FUNCTION_MAX))
    {
        valid = STD_FALSE;
    }

    for (index = 0U; (index < config->FiMFunctionCount) && (valid == STD_TRUE); index++)
    {
        const FiM_FunctionConfigType * function = &config->FiMFunctions[index];

        /* The identifier must equal the index, so the states can be kept in an array. */
        if ((function->FiMFunctionId != index) || (function->FiMEventCount == 0U)
            || (function->FiMEvents == NULL_PTR))
        {
            valid = STD_FALSE;
        }
        for (event = 0U; (event < function->FiMEventCount) && (valid == STD_TRUE) && (function->FiMEvents != NULL_PTR); event++)
        {
            uint8 status = 0U;

            /* The event must exist: the diagnostic event manager answers for it. */
            if ((function->FiMEvents[event].FiMInhibitMask == 0U)
                || (Dem_GetEventStatus(function->FiMEvents[event].FiMEventId, &status) != E_OK))
            {
                valid = STD_FALSE;
            }
        }
    }

    return valid;
}

/**
 * @brief Evaluate one function from the event statuses.
 * @param[in] function Configuration of the function.
 * @return The new inhibition state.
 */
static FiM_InhibitionStateType FiM_Evaluate(const FiM_FunctionConfigType * function)
{
    FiM_InhibitionStateType state = FIM_RELEASED;
    uint8 event;

    for (event = 0U; event < function->FiMEventCount; event++)
    {
        uint8 status = 0U;

        if (Dem_GetEventStatus(function->FiMEvents[event].FiMEventId, &status) != E_OK)
        {
            /* The status is unknown: the function must not run. */
            FiM_ReportError(FIM_SID_MAIN_FUNCTION, FIM_E_EVENT_STATUS);
            state = FIM_INHIBITED;
        }
        else if ((status & function->FiMEvents[event].FiMInhibitMask) != 0U)
        {
            state = FIM_INHIBITED;
        }
        else
        {
            /* The event does not inhibit the function. */
        }
    }

    return state;
}

/**
 * @brief Apply a new state and notify a change.
 * @param[in] functionId Function identifier.
 * @param[in] state New inhibition state.
 */
static void FiM_Apply(uint8 functionId, FiM_InhibitionStateType state)
{
    if (FiM_States[functionId] != state)
    {
        FiM_States[functionId] = state;
        if (FiM_ConfigPtr->FiMNotification != NULL_PTR)
        {
            FiM_ConfigPtr->FiMNotification(functionId, state);
        }
    }
}

Std_ReturnType FiM_Init(const FiM_ConfigType * ConfigPtr)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 index;

    if (ConfigPtr == NULL_PTR)
    {
        FiM_ReportError(FIM_SID_INIT, FIM_E_PARAM_POINTER);
    }
    else if (FiM_CheckConfig(ConfigPtr) == STD_FALSE)
    {
        /* A rejected configuration leaves the module uninitialized. */
        FiM_ConfigPtr = NULL_PTR;
        FiM_ReportError(FIM_SID_INIT, FIM_E_INIT_FAILED);
    }
    else
    {
        FiM_ConfigPtr = ConfigPtr;
        for (index = 0U; index < ConfigPtr->FiMFunctionCount; index++)
        {
            FiM_States[index] = FIM_RELEASED;
        }
        result = E_OK;
    }

    return result;
}

void FiM_DeInit(void)
{
    if (FiM_ConfigPtr == NULL_PTR)
    {
        FiM_ReportError(FIM_SID_DE_INIT, FIM_E_UNINIT);
    }
    else
    {
        FiM_ConfigPtr = NULL_PTR;
    }
}

Std_ReturnType FiM_GetFunctionInhibitionStatus(uint8 FunctionId, FiM_InhibitionStateType * State)
{
    Std_ReturnType result = E_NOT_OK;

    if (FiM_ConfigPtr == NULL_PTR)
    {
        FiM_ReportError(FIM_SID_GET_FUNCTION_INHIBITION_STATUS, FIM_E_UNINIT);
    }
    else if (State == NULL_PTR)
    {
        FiM_ReportError(FIM_SID_GET_FUNCTION_INHIBITION_STATUS, FIM_E_PARAM_POINTER);
    }
    else if (FunctionId >= FiM_ConfigPtr->FiMFunctionCount)
    {
        FiM_ReportError(FIM_SID_GET_FUNCTION_INHIBITION_STATUS, FIM_E_PARAM_FID);
    }
    else
    {
        *State = FiM_States[FunctionId];
        result = E_OK;
    }

    return result;
}

void FiM_MainFunction(void)
{
    uint8 index;

    if (FiM_ConfigPtr == NULL_PTR)
    {
        FiM_ReportError(FIM_SID_MAIN_FUNCTION, FIM_E_UNINIT);
    }
    else
    {
        for (index = 0U; index < FiM_ConfigPtr->FiMFunctionCount; index++)
        {
            FiM_Apply(index, FiM_Evaluate(&FiM_ConfigPtr->FiMFunctions[index]));
        }
    }
}

#define FIM_STOP_SEC_CODE
#include "MemMap.h"
