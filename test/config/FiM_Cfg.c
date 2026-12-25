/**
 * @file FiM_Cfg.c
 * @module FiM_Cfg
 * @brief Test configuration of the function inhibition manager.
 * @description
 *   Three functions are linked to the three events of the diagnostic
 *   event manager: the traction control watches the open sensor while the
 *   event failed in the cycle or is pending, the comfort functions watch
 *   the undervoltage while it failed in the cycle and the high side output
 *   watches the short circuit only once it is confirmed.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "FiM_Types.h"
#include "Dem_Types.h"
#include "Dem_Cfg.h"
#include "FiM_Cfg.h"

/** Notification counter of the test: one per function. */
uint8 FiM_NotificationCount[FIM_FUNCTION_MAX];

/** Last notified state of the test: one per function. */
FiM_InhibitionStateType FiM_LastNotified[FIM_FUNCTION_MAX];

/**
 * @brief Count the notifications of the configuration.
 * @param[in] functionId Function whose state changed.
 * @param[in] state New state.
 */
static void FiM_TestNotification(uint8 functionId, FiM_InhibitionStateType state)
{
    FiM_NotificationCount[functionId]++;
    FiM_LastNotified[functionId] = state;
}

/** Links of the traction control. */
static const FiM_EventToFunctionType FiM_TractionEvents[1] =
{
    { DEM_EVENT_SENSOR_OPEN, (uint8)(DEM_STATUS_TEST_FAILED | DEM_STATUS_PENDING_DTC) }
};

/** Links of the comfort functions. */
static const FiM_EventToFunctionType FiM_ComfortEvents[1] =
{
    { DEM_EVENT_UNDER_VOLTAGE, DEM_STATUS_TEST_FAILED_THIS_OPERATION_CYCLE }
};

/** Links of the high side output. */
static const FiM_EventToFunctionType FiM_OutputEvents[1] =
{
    { DEM_EVENT_SENSOR_SHORT, DEM_STATUS_CONFIRMED_DTC }
};

/** Inhibited functions. */
static const FiM_FunctionConfigType FiM_Functions[3] =
{
    { FIM_TRACTION_CONTROL,  1U, FiM_TractionEvents },
    { FIM_COMFORT,           1U, FiM_ComfortEvents },
    { FIM_HIGH_SIDE_OUTPUT,  1U, FiM_OutputEvents }
};

/** Configuration of the module. */
const FiM_ConfigType FiM_Configuration =
{
    3U, FiM_Functions, FiM_TestNotification
};
