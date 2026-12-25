/**
 * @file test_wdgm.c
 * @module Test
 * @brief Host tests of the watchdog manager.
 * @description
 *   Two supervised entities run against the host watchdog. The checks
 *   cover the alive supervision with its margins, the global state and
 *   the deadline, the expired state that stops the trigger, the suspend
 *   and off modes, the explicit deadline update of an entity without
 *   alive supervision, the development errors of the services and of
 *   the configuration and the de-initialization.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"
#include "Det.h"
#include "WdgM.h"
#include "WdgM_Types.h"
#include "WdgM_Cfg.h"
#include "WdgM_Host.h"

extern const WdgM_ConfigType WdgM_Configuration;
extern uint8 WdgM_ExpiredCount;

/**
 * @brief Bring the module up with cleared counters.
 */
static void setup(void)
{
    WdgM_Host_Reset();
    Det_Clear();
    WdgM_ExpiredCount = 0U;
    WdgM_Init(&WdgM_Configuration);
}

/**
 * @brief Report the given number of checkpoints of the application entity.
 * @param[in] count Number of checkpoints.
 */
static void report(unsigned int count)
{
    unsigned int index;

    for (index = 0U; index < count; index++)
    {
        CHECK(WdgM_CheckpointReached(WDGM_SE_APPLICATION, (uint8)(index % 2U)) == E_OK);
    }
}

/**
 * @brief Run one tick: report, count and trigger.
 * @param[in] checkpoints Checkpoints of the application entity in this tick.
 */
static void tick(unsigned int checkpoints)
{
    report(checkpoints);
    WdgM_MainFunction();
}

/**
 * @brief Read the global state.
 * @return Global state.
 */
static WdgM_GlobalStateType state_of(void)
{
    WdgM_GlobalStateType state = WDGM_GLOBAL_STATUS_EXPIRED;

    CHECK(WdgM_GetGlobalState(&state) == E_OK);
    return state;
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
    CHECK(error.ModuleId == WDGM_MODULE_ID);
    CHECK(error.ApiId == (uint8)apiId);
    CHECK(error.ErrorId == (uint8)errorId);
}

/**
 * @brief Check that no development error was reported since the last clear.
 */
static void expect_no_error(void)
{
    Det_ErrorType error;

    (void)Det_GetLastError(&error);
    CHECK(error.Valid == STD_FALSE);
}

TEST_CASE(services_before_init_report_uninit)
{
    WdgM_ModeType mode;
    WdgM_GlobalStateType state;

    Det_Clear();
    WdgM_MainFunction();
    expect_error(0x00U, WDGM_E_UNINIT);
    CHECK(WdgM_SetMode(WDGM_SUSPEND_MODE) == E_NOT_OK);
    expect_error(0x01U, WDGM_E_UNINIT);
    CHECK(WdgM_GetMode(&mode) == E_NOT_OK);
    expect_error(0x02U, WDGM_E_UNINIT);
    CHECK(WdgM_CheckpointReached(WDGM_SE_APPLICATION, 0U) == E_NOT_OK);
    expect_error(0x03U, WDGM_E_UNINIT);
    CHECK(WdgM_UpdateDeadline(WDGM_SE_MANUAL) == E_NOT_OK);
    expect_error(0x04U, WDGM_E_UNINIT);
    CHECK(WdgM_GetGlobalState(&state) == E_NOT_OK);
    expect_error(0x05U, WDGM_E_UNINIT);
    WdgM_DeInit();
    expect_error(0x06U, WDGM_E_UNINIT);
    WdgM_Init(NULL_PTR);
    expect_error(0x07U, WDGM_E_PARAM_POINTER);
}

TEST_CASE(init_sets_the_initial_mode_and_starts_the_supervision)
{
    WdgM_ModeType mode = WDGM_OFF_MODE;

    setup();
    CHECK(WdgM_GetMode(&mode) == E_OK);
    CHECK(mode == WDGM_RESET_MODE);
    CHECK(WdgM_Host_ModeCount() == 1U);
    CHECK(WdgM_Host_LastMode() == WDGM_RESET_MODE);
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    CHECK(WdgM_Host_TriggerCount() == 0U);
    expect_no_error();
}

TEST_CASE(an_alive_entity_keeps_the_state_ok)
{
    unsigned int index;

    setup();
    for (index = 0U; index < 30U; index++)
    {
        tick(10U);
        CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    }
    CHECK(WdgM_Host_TriggerCount() == 30U);
    CHECK(WdgM_ExpiredCount == 0U);
    /* The margins accept eight and thirteen checkpoints per tick. */
    for (index = 0U; index < 10U; index++)
    {
        tick(8U);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    for (index = 0U; index < 10U; index++)
    {
        tick(13U);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    expect_no_error();
}

TEST_CASE(too_few_checkpoints_fail_the_entity_and_expire_the_deadline)
{
    unsigned int index;

    setup();
    /* Seven checkpoints per tick are below the minimum of eight: the first cycle fails. */
    for (index = 0U; index < 9U; index++)
    {
        tick(7U);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    tick(7U);
    CHECK(state_of() == WDGM_GLOBAL_STATUS_FAILED);
    /* Every failed cycle shortens the deadline by ten ticks: thirty, twenty, ten, zero. */
    for (index = 0U; index < 10U; index++)
    {
        tick(7U);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_FAILED);
    for (index = 0U; index < 9U; index++)
    {
        tick(7U);
    }
    CHECK(WdgM_Host_TriggerCount() == 29U);
    /* The thirtieth tick lets the deadline reach zero: expired, notified once, no more triggers. */
    tick(7U);
    CHECK(state_of() == WDGM_GLOBAL_STATUS_EXPIRED);
    CHECK(WdgM_ExpiredCount == 1U);
    CHECK(WdgM_Host_TriggerCount() == 29U);
    for (index = 0U; index < 20U; index++)
    {
        tick(10U);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_EXPIRED);
    CHECK(WdgM_ExpiredCount == 1U);
    CHECK(WdgM_Host_TriggerCount() == 29U);
    expect_no_error();
}

TEST_CASE(too_many_checkpoints_fail_the_entity)
{
    unsigned int index;

    setup();
    for (index = 0U; index < 10U; index++)
    {
        tick(14U);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_FAILED);
    /* A correct cycle restores the state and the deadline. */
    for (index = 0U; index < 10U; index++)
    {
        tick(10U);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    CHECK(WdgM_Host_TriggerCount() == 20U);
    CHECK(WdgM_ExpiredCount == 0U);
    expect_no_error();
}

TEST_CASE(suspend_mode_triggers_without_supervision)
{
    unsigned int index;

    setup();
    CHECK(WdgM_SetMode(WDGM_SUSPEND_MODE) == E_OK);
    for (index = 0U; index < 50U; index++)
    {
        /* No checkpoints at all: the supervision is suspended. */
        WdgM_MainFunction();
        /* Checkpoints are accepted but not counted. */
        CHECK(WdgM_CheckpointReached(WDGM_SE_APPLICATION, 0U) == E_OK);
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    CHECK(WdgM_Host_TriggerCount() == 50U);
    CHECK(WdgM_ExpiredCount == 0U);
    /* Back to the reset mode: the supervision starts anew and fails after one cycle. */
    CHECK(WdgM_SetMode(WDGM_RESET_MODE) == E_OK);
    for (index = 0U; index < 9U; index++)
    {
        WdgM_MainFunction();
    }
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    WdgM_MainFunction();
    CHECK(state_of() == WDGM_GLOBAL_STATUS_FAILED);
    expect_no_error();
}

TEST_CASE(off_mode_stops_the_trigger)
{
    WdgM_ModeType mode = WDGM_RESET_MODE;

    setup();
    CHECK(WdgM_SetMode(WDGM_OFF_MODE) == E_OK);
    CHECK(WdgM_GetMode(&mode) == E_OK);
    CHECK(mode == WDGM_OFF_MODE);
    CHECK(WdgM_Host_LastMode() == WDGM_OFF_MODE);
    WdgM_MainFunction();
    WdgM_MainFunction();
    CHECK(WdgM_Host_TriggerCount() == 0U);
    CHECK(WdgM_CheckpointReached(WDGM_SE_APPLICATION, 0U) == E_OK);
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    CHECK(WdgM_SetMode(WDGM_RESET_MODE) == E_OK);
    WdgM_MainFunction();
    CHECK(WdgM_Host_TriggerCount() == 1U);
    expect_no_error();
}

TEST_CASE(update_deadline_confirms_an_entity_without_alive_supervision)
{
    setup();
    /* The manual entity never fails; the explicit confirmation keeps the deadline full. */
    CHECK(WdgM_UpdateDeadline(WDGM_SE_MANUAL) == E_OK);
    tick(10U);
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
    CHECK(WdgM_CheckpointReached(WDGM_SE_MANUAL, 0U) == E_OK);
    expect_no_error();
}

TEST_CASE(mode_errors_are_reported)
{
    WdgM_ModeType mode;

    setup();
    CHECK(WdgM_SetMode(WDGM_RESET_MODE) == E_NOT_OK);
    expect_error(0x01U, WDGM_E_MODE_ALREADY_SET);
    CHECK(WdgM_SetMode((WdgM_ModeType)9U) == E_NOT_OK);
    expect_error(0x01U, WDGM_E_PARAM_MODE);
    CHECK(WdgM_GetMode(NULL_PTR) == E_NOT_OK);
    expect_error(0x02U, WDGM_E_PARAM_POINTER);
    CHECK(WdgM_GetGlobalState(NULL_PTR) == E_NOT_OK);
    expect_error(0x05U, WDGM_E_PARAM_POINTER);
    Det_Clear();
    /* A watchdog that refuses the mode leaves the manager untouched. */
    WdgM_Host_RefuseMode(WDGM_SUSPEND_MODE, 1);
    CHECK(WdgM_SetMode(WDGM_SUSPEND_MODE) == E_NOT_OK);
    CHECK(WdgM_GetMode(&mode) == E_OK);
    CHECK(mode == WDGM_RESET_MODE);
    expect_no_error();
    WdgM_Host_RefuseMode(WDGM_SUSPEND_MODE, 0);
    CHECK(WdgM_SetMode(WDGM_SUSPEND_MODE) == E_OK);
    expect_no_error();
}

TEST_CASE(checkpoint_and_deadline_errors_are_reported)
{
    setup();
    CHECK(WdgM_CheckpointReached(9U, 0U) == E_NOT_OK);
    expect_error(0x03U, WDGM_E_PARAM_SE);
    CHECK(WdgM_CheckpointReached(WDGM_SE_APPLICATION, 2U) == E_NOT_OK);
    expect_error(0x03U, WDGM_E_PARAM_CHECKPOINT);
    CHECK(WdgM_CheckpointReached(WDGM_SE_MANUAL, 1U) == E_NOT_OK);
    expect_error(0x03U, WDGM_E_PARAM_CHECKPOINT);
    CHECK(WdgM_UpdateDeadline(9U) == E_NOT_OK);
    expect_error(0x04U, WDGM_E_PARAM_SE);
    /* An entity with alive supervision is confirmed by its cycles, not by the service. */
    CHECK(WdgM_UpdateDeadline(WDGM_SE_APPLICATION) == E_NOT_OK);
    expect_error(0x04U, WDGM_E_PARAM_SE);
}

TEST_CASE(init_rejects_inconsistent_configurations)
{
    WdgM_ConfigType broken;
    WdgM_SupervisedEntityConfigType entities[2];

    setup();
    entities[0] = WdgM_Configuration.WdgMSupervisedEntities[0];
    entities[1] = WdgM_Configuration.WdgMSupervisedEntities[1];
    broken = WdgM_Configuration;
    broken.WdgMSupervisedEntities = entities;

    /* The identifier must equal the index. */
    entities[0].WdgMSupervisedEntityId = 1U;
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    entities[0].WdgMSupervisedEntityId = 0U;
    /* The reference cycle must not be zero. */
    entities[0].WdgMSupervisionReferenceCycle = 0U;
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    entities[0].WdgMSupervisionReferenceCycle = 10U;
    /* The minimum margin must not exceed the expected indications. */
    entities[0].WdgMMinMargin = 11U;
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    entities[0].WdgMMinMargin = 2U;
    /* The minimum margin must not exceed the maximum margin. */
    entities[0].WdgMMaxMargin = 1U;
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    entities[0].WdgMMaxMargin = 3U;
    /* The deadline must not be zero. */
    broken.WdgMSupervisionDeadlineInitial = 0U;
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    broken.WdgMSupervisionDeadlineInitial = 30U;
    /* The mode must be inside the enumeration. */
    broken.WdgMInitialMode = (WdgM_ModeType)7U;
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    broken.WdgMInitialMode = WDGM_RESET_MODE;
    /* No entity or too many. */
    broken.WdgMSupervisedEntityCount = 0U;
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    broken.WdgMSupervisedEntityCount = (uint8)(WDGM_SUPERVISED_ENTITY_MAX + 1U);
    WdgM_Init(&broken);
    expect_error(0x07U, WDGM_E_INIT_FAILED);
    /* After a rejected initialization the module is uninitialized. */
    CHECK(WdgM_GetGlobalState(NULL_PTR) == E_NOT_OK);
    expect_error(0x05U, WDGM_E_UNINIT);
    broken = WdgM_Configuration;
    Det_Clear();
    WdgM_Init(&broken);
    expect_no_error();
    CHECK(state_of() == WDGM_GLOBAL_STATUS_OK);
}

TEST_CASE(deinit_switches_the_watchdog_off)
{
    setup();
    CHECK(WdgM_Host_ModeCount() == 1U);
    WdgM_DeInit();
    CHECK(WdgM_Host_ModeCount() == 2U);
    CHECK(WdgM_Host_LastMode() == WDGM_OFF_MODE);
    CHECK(WdgM_SetMode(WDGM_RESET_MODE) == E_NOT_OK);
    expect_error(0x01U, WDGM_E_UNINIT);
    WdgM_DeInit();
    expect_error(0x06U, WDGM_E_UNINIT);
    Det_Clear();
    WdgM_Init(&WdgM_Configuration);
    expect_no_error();
}

TEST_LIST(WdgM, TEST_ENTRY(services_before_init_report_uninit),
              TEST_ENTRY(init_sets_the_initial_mode_and_starts_the_supervision),
              TEST_ENTRY(an_alive_entity_keeps_the_state_ok),
              TEST_ENTRY(too_few_checkpoints_fail_the_entity_and_expire_the_deadline),
              TEST_ENTRY(too_many_checkpoints_fail_the_entity),
              TEST_ENTRY(suspend_mode_triggers_without_supervision),
              TEST_ENTRY(off_mode_stops_the_trigger),
              TEST_ENTRY(update_deadline_confirms_an_entity_without_alive_supervision),
              TEST_ENTRY(mode_errors_are_reported),
              TEST_ENTRY(checkpoint_and_deadline_errors_are_reported),
              TEST_ENTRY(init_rejects_inconsistent_configurations),
              TEST_ENTRY(deinit_switches_the_watchdog_off));
