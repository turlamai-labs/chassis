/**
 * @file test_fim.c
 * @module Test
 * @brief Host tests of the function inhibition manager.
 * @description
 *   Three functions are linked to the three events of the real diagnostic
 *   event manager. The checks cover the inhibition by a failed event, the
 *   notification of a change, the status bits of the links, the behavior
 *   when the event status cannot be read, the development errors of the
 *   services and of the configuration and the de-initialization.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"
#include "Det.h"
#include "Dem.h"
#include "Dem_Cfg.h"
#include "FiM.h"
#include "FiM_Cfg.h"

extern const FiM_ConfigType FiM_Configuration;
extern uint8 FiM_NotificationCount[FIM_FUNCTION_MAX];
extern FiM_InhibitionStateType FiM_LastNotified[FIM_FUNCTION_MAX];

/**
 * @brief Bring the diagnostic event manager and the module up with cleared counters.
 */
static void setup(void)
{
    Det_Clear();
    CHECK(Dem_Init(&Dem_Configuration) == E_OK);
    FiM_NotificationCount[FIM_TRACTION_CONTROL] = 0U;
    FiM_NotificationCount[FIM_COMFORT] = 0U;
    FiM_NotificationCount[FIM_HIGH_SIDE_OUTPUT] = 0U;
    CHECK(FiM_Init(&FiM_Configuration) == E_OK);
}

/**
 * @brief Read the inhibition state of a function.
 * @param[in] functionId Function identifier.
 * @return Inhibition state.
 */
static FiM_InhibitionStateType state_of(uint8 functionId)
{
    FiM_InhibitionStateType state = FIM_RELEASED;

    CHECK(FiM_GetFunctionInhibitionStatus(functionId, &state) == E_OK);
    return state;
}

/**
 * @brief Fail or pass an event and update the states.
 * @param[in] eventId Event identifier.
 * @param[in] status DEM_EVENT_STATUS_FAILED or DEM_EVENT_STATUS_PASSED.
 */
static void set_event(Dem_EventIdType eventId, uint8 status)
{
    CHECK(Dem_SetEventStatus(eventId, status) == E_OK);
    FiM_MainFunction();
}

/**
 * @brief Check that the last development error is the given one.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void expect_error(unsigned int apiId, unsigned int errorId)
{
    Det_ErrorType error;

    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == FIM_MODULE_ID);
    CHECK(error.ApiId == (uint8)apiId);
    CHECK(error.ErrorId == (uint8)errorId);
}

TEST_CASE(services_before_init_report_uninit)
{
    FiM_InhibitionStateType state;

    Det_Clear();
    FiM_MainFunction();
    expect_error(0x00U, FIM_E_UNINIT);
    CHECK(FiM_GetFunctionInhibitionStatus(FIM_TRACTION_CONTROL, &state) == E_NOT_OK);
    expect_error(0x03U, FIM_E_UNINIT);
    FiM_DeInit();
    expect_error(0x02U, FIM_E_UNINIT);
    CHECK(FiM_Init(NULL_PTR) == E_NOT_OK);
    expect_error(0x01U, FIM_E_PARAM_POINTER);
}

TEST_CASE(init_releases_every_function)
{
    setup();
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_RELEASED);
    CHECK(state_of(FIM_COMFORT) == FIM_RELEASED);
    CHECK(state_of(FIM_HIGH_SIDE_OUTPUT) == FIM_RELEASED);
    FiM_MainFunction();
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_RELEASED);
    CHECK(FiM_NotificationCount[FIM_TRACTION_CONTROL] == 0U);
    CHECK(FiM_NotificationCount[FIM_COMFORT] == 0U);
    CHECK(FiM_NotificationCount[FIM_HIGH_SIDE_OUTPUT] == 0U);
}

TEST_CASE(a_failed_event_inhibits_its_function_and_notifies_once)
{
    setup();
    set_event(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED);
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_INHIBITED);
    CHECK(FiM_NotificationCount[FIM_TRACTION_CONTROL] == 1U);
    CHECK(FiM_LastNotified[FIM_TRACTION_CONTROL] == FIM_INHIBITED);
    CHECK(state_of(FIM_COMFORT) == FIM_RELEASED);
    CHECK(state_of(FIM_HIGH_SIDE_OUTPUT) == FIM_RELEASED);
    /* An unchanged state is not notified again. */
    FiM_MainFunction();
    FiM_MainFunction();
    CHECK(FiM_NotificationCount[FIM_TRACTION_CONTROL] == 1U);
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_INHIBITED);
    /* A passed event keeps its pending bit: the function stays inhibited. */
    set_event(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_PASSED);
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_INHIBITED);
    CHECK(FiM_NotificationCount[FIM_TRACTION_CONTROL] == 1U);
    /* Clearing the diagnostic information releases the function. */
    CHECK(Dem_ClearDTC(DEM_GROUP_OF_ALL) == E_OK);
    FiM_MainFunction();
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_RELEASED);
    CHECK(FiM_NotificationCount[FIM_TRACTION_CONTROL] == 2U);
    CHECK(FiM_LastNotified[FIM_TRACTION_CONTROL] == FIM_RELEASED);
}

TEST_CASE(only_the_configured_status_bits_inhibit)
{
    setup();
    /* The short circuit is confirmed at once: only the output is inhibited. */
    set_event(DEM_EVENT_SENSOR_SHORT, DEM_EVENT_STATUS_FAILED);
    CHECK(state_of(FIM_HIGH_SIDE_OUTPUT) == FIM_INHIBITED);
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_RELEASED);
    /* A passed event keeps its confirmation: the output stays inhibited. */
    set_event(DEM_EVENT_SENSOR_SHORT, DEM_EVENT_STATUS_PASSED);
    CHECK(state_of(FIM_HIGH_SIDE_OUTPUT) == FIM_INHIBITED);
    CHECK(FiM_NotificationCount[FIM_HIGH_SIDE_OUTPUT] == 1U);
    /* The comfort functions watch the failure of the cycle only. */
    set_event(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_FAILED);
    CHECK(state_of(FIM_COMFORT) == FIM_INHIBITED);
    set_event(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_PASSED);
    /* The failure of the cycle remains until the next cycle starts. */
    CHECK(state_of(FIM_COMFORT) == FIM_INHIBITED);
    CHECK(Dem_OperationCycleStart(DEM_OPERATION_CYCLE_POWER) == E_OK);
    FiM_MainFunction();
    CHECK(state_of(FIM_COMFORT) == FIM_RELEASED);
    CHECK(FiM_NotificationCount[FIM_COMFORT] == 2U);
    /* The traction control never reacted: it watches another event. */
    CHECK(FiM_NotificationCount[FIM_TRACTION_CONTROL] == 0U);
}

TEST_CASE(an_unreadable_event_status_inhibits_every_function)
{
    setup();
    /* Without the diagnostic event manager no status can be read: the safe state. */
    CHECK(Dem_DeInit() == E_OK);
    FiM_MainFunction();
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_INHIBITED);
    CHECK(state_of(FIM_COMFORT) == FIM_INHIBITED);
    CHECK(state_of(FIM_HIGH_SIDE_OUTPUT) == FIM_INHIBITED);
    expect_error(0x00U, FIM_E_EVENT_STATUS);
    CHECK(FiM_NotificationCount[FIM_TRACTION_CONTROL] == 1U);
}

TEST_CASE(the_read_service_checks_its_parameters)
{
    FiM_InhibitionStateType state;

    setup();
    CHECK(FiM_GetFunctionInhibitionStatus(FIM_HIGH_SIDE_OUTPUT, &state) == E_OK);
    CHECK(FiM_GetFunctionInhibitionStatus(3U, &state) == E_NOT_OK);
    expect_error(0x03U, FIM_E_PARAM_FID);
    CHECK(FiM_GetFunctionInhibitionStatus(FIM_TRACTION_CONTROL, NULL_PTR) == E_NOT_OK);
    expect_error(0x03U, FIM_E_PARAM_POINTER);
}

TEST_CASE(init_rejects_inconsistent_configurations)
{
    FiM_ConfigType broken;
    FiM_FunctionConfigType functions[3];
    FiM_EventToFunctionType events[3];

    setup();
    functions[0] = FiM_Configuration.FiMFunctions[0];
    functions[1] = FiM_Configuration.FiMFunctions[1];
    functions[2] = FiM_Configuration.FiMFunctions[2];
    events[0] = functions[0].FiMEvents[0];
    functions[0].FiMEvents = &events[0];
    broken = FiM_Configuration;
    broken.FiMFunctions = functions;

    /* The identifier must equal the index. */
    functions[0].FiMFunctionId = 1U;
    CHECK(FiM_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, FIM_E_INIT_FAILED);
    functions[0].FiMFunctionId = FIM_TRACTION_CONTROL;
    /* A function without events makes no sense. */
    functions[0].FiMEventCount = 0U;
    CHECK(FiM_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, FIM_E_INIT_FAILED);
    functions[0].FiMEventCount = 1U;
    functions[0].FiMEvents = NULL_PTR;
    CHECK(FiM_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, FIM_E_INIT_FAILED);
    functions[0].FiMEvents = &events[0];
    /* An empty mask would never inhibit. */
    events[0].FiMInhibitMask = 0U;
    CHECK(FiM_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, FIM_E_INIT_FAILED);
    events[0].FiMInhibitMask = DEM_STATUS_TEST_FAILED;
    /* The event must exist. */
    events[0].FiMEventId = (Dem_EventIdType)DEM_EVENT_COUNT;
    CHECK(FiM_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, FIM_E_INIT_FAILED);
    events[0].FiMEventId = DEM_EVENT_SENSOR_OPEN;
    /* No function or too many. */
    broken.FiMFunctionCount = 0U;
    CHECK(FiM_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, FIM_E_INIT_FAILED);
    broken.FiMFunctionCount = (uint8)(FIM_FUNCTION_MAX + 1U);
    CHECK(FiM_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, FIM_E_INIT_FAILED);
    /* A rejected configuration leaves the module uninitialized. */
    CHECK(FiM_GetFunctionInhibitionStatus(FIM_TRACTION_CONTROL, NULL_PTR) == E_NOT_OK);
    expect_error(0x03U, FIM_E_UNINIT);
    Det_Clear();
    CHECK(FiM_Init(&FiM_Configuration) == E_OK);
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_RELEASED);
}

TEST_CASE(deinit_reports_uninit_and_a_new_init_starts_released)
{
    setup();
    set_event(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED);
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_INHIBITED);
    FiM_DeInit();
    CHECK(FiM_GetFunctionInhibitionStatus(FIM_TRACTION_CONTROL, NULL_PTR) == E_NOT_OK);
    expect_error(0x03U, FIM_E_UNINIT);
    FiM_DeInit();
    expect_error(0x02U, FIM_E_UNINIT);
    CHECK(FiM_Init(&FiM_Configuration) == E_OK);
    /* The states start released until the next main function. */
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_RELEASED);
    FiM_MainFunction();
    CHECK(state_of(FIM_TRACTION_CONTROL) == FIM_INHIBITED);
}

TEST_LIST(FiM, TEST_ENTRY(services_before_init_report_uninit),
              TEST_ENTRY(init_releases_every_function),
              TEST_ENTRY(a_failed_event_inhibits_its_function_and_notifies_once),
              TEST_ENTRY(only_the_configured_status_bits_inhibit),
              TEST_ENTRY(an_unreadable_event_status_inhibits_every_function),
              TEST_ENTRY(the_read_service_checks_its_parameters),
              TEST_ENTRY(init_rejects_inconsistent_configurations),
              TEST_ENTRY(deinit_reports_uninit_and_a_new_init_starts_released));
