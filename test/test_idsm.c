/**
 * @file test_idsm.c
 * @module Test
 * @brief Host tests of the intrusion detection system manager.
 * @description
 *   Every rule of the test configuration is driven through the sensors the
 *   stack calls: the bus-off of the controller, a frame without a receive
 *   PDU, the frames of a receive PDU, a rejected key and a rejected
 *   secured I-PDU. The checks cover the event (kind, rule, qualifier,
 *   count), the restart of the window after an event, the clearing of a
 *   quiet window, the sensors that do not count and the development
 *   errors of the services and of the configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "CanIf.h"
#include "Can.h"
#include "PduR.h"
#include "IdsM.h"
#include "Can_Cfg.h"
#include "CanIf_Cfg.h"
#include "PduR_Cfg.h"
#include "SecOC_Types.h"
#include "IdsM_Cfg.h"
#include "IdsM_Test_Cbk.h"
#include "Can_Host.h"
#include "CanSm_Stub.h"
#include "Det.h"

#define RX_PHYSICAL            (0x7E1U)
#define UNEXPECTED_ID          (0x123U)

/* Events handed to the reaction, in order. */
#define MAX_EVENTS             (8U)
static IdsM_EventType Events[MAX_EVENTS];
static unsigned int EventCount;

void IdsM_Test_Reaction(const IdsM_EventType * Event)
{
    if (EventCount < MAX_EVENTS)
    {
        Events[EventCount] = *Event;
    }
    EventCount++;
}

/**
 * @brief Bring the manager up with the test configuration.
 */
static void setup(void)
{
    Can_Host_Reset();
    Can_Host_Start();
    CanIf_Init(&CanIf_Configuration);
    PduR_Init(&PduR_Configuration);
    CanSm_Stub_Reset();
    Det_Clear();
    (void)CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED);
    EventCount = 0U;
    IdsM_Init(&IdsM_Configuration);
}

/**
 * @brief Call the main function the given number of times.
 * @param[in] cycles Number of calls.
 */
static void run(unsigned int cycles)
{
    unsigned int i;

    for (i = 0U; i < cycles; i++)
    {
        IdsM_MainFunction();
    }
}

/**
 * @brief Check that the last event has the given content.
 * @param[in] kind Expected kind.
 * @param[in] rule Expected rule.
 * @param[in] qualifier Expected qualifier.
 * @param[in] count Expected count.
 */
static void expect_event(IdsM_EventKindType kind, uint8 rule, uint32 qualifier, uint16 count)
{
    IdsM_EventType event;

    CHECK(IdsM_GetLastEvent(&event) == E_OK);
    CHECK(event.Kind == (uint8)kind);
    CHECK(event.Rule == rule);
    CHECK(event.Qualifier == qualifier);
    CHECK(event.Count == count);
    CHECK(EventCount == 1U);
    CHECK(Events[0].Kind == (uint8)kind);
    CHECK(Events[0].Count == count);
}

TEST_CASE(bus_off_storm_raises_an_event_per_limit)
{
    IdsM_EventType event;

    setup();
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    CHECK(IdsM_GetLastEvent(&event) == E_NOT_OK);
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    expect_event(IDSM_EVENT_BUS_OFF, IDSM_BUS_OFF_RULE_STORM, CANIF_CONTROLLER_CANC, 3U);
    /* The window restarted: two more bus-offs are below the limit again. */
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    CHECK(EventCount == 1U);
    run(10U);
    /* Ten quiet cycles clear the counter: three more are needed for an event. */
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    CHECK(EventCount == 1U);
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    CHECK(EventCount == 2U);
    CHECK(Events[1].Kind == (uint8)IDSM_EVENT_BUS_OFF);
}

TEST_CASE(unexpected_frames_carry_the_identifier)
{
    const unsigned char request[4] = {0x03U, 0x22U, 0xF1U, 0x90U};

    setup();
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, UNEXPECTED_ID, request, 4U);
    CHECK(EventCount == 0U);
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, UNEXPECTED_ID + 1U, request, 4U);
    /* The event tells the identifier of the frame that completed the limit. */
    expect_event(IDSM_EVENT_UNEXPECTED_FRAME, IDSM_UNEXPECTED_FRAME_RULE_STRAY, UNEXPECTED_ID + 1U, 2U);
}

TEST_CASE(frames_of_a_pdu_raise_a_rate_event)
{
    const unsigned char request[4] = {0x03U, 0x22U, 0xF1U, 0x90U};
    unsigned int i;

    setup();
    for (i = 0U; i < 3U; i++)
    {
        Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, RX_PHYSICAL, request, 4U);
    }
    CHECK(EventCount == 0U);
    /* A quiet window clears the counter of the PDU. */
    run(10U);
    for (i = 0U; i < 3U; i++)
    {
        Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, RX_PHYSICAL, request, 4U);
    }
    CHECK(EventCount == 0U);
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, RX_PHYSICAL, request, 4U);
    expect_event(IDSM_EVENT_RATE_EXCEEDED, IDSM_RATE_RULE_DIAG_REQUEST, CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL, 4U);
}

TEST_CASE(rejected_keys_raise_an_event_and_accepted_keys_do_not_count)
{
    setup();
    IdsM_SecurityAccess(1U, STD_FALSE);
    IdsM_SecurityAccess(1U, STD_TRUE);
    IdsM_SecurityAccess(2U, STD_FALSE);
    CHECK(EventCount == 0U);
    IdsM_SecurityAccess(1U, STD_FALSE);
    expect_event(IDSM_EVENT_SECURITY_ACCESS, IDSM_SECURITY_ACCESS_RULE_LEVEL_1, 1U, 2U);
}

TEST_CASE(rejected_secured_pdus_raise_an_event)
{
    setup();
    IdsM_SecOCResult(0U, (uint8)SECOC_VERIFICATION_FAILED);
    IdsM_SecOCResult(0U, (uint8)SECOC_VERIFICATION_SUCCESS);
    IdsM_SecOCResult(1U, (uint8)SECOC_VERIFICATION_FAILED);
    CHECK(EventCount == 0U);
    IdsM_SecOCResult(0U, (uint8)SECOC_VERIFICATION_FAILED);
    IdsM_SecOCResult(0U, (uint8)SECOC_VERIFICATION_FAILED);
    expect_event(IDSM_EVENT_SECOC_FAILURE, IDSM_SECOC_RULE_SENSOR, 0U, 3U);
}

TEST_CASE(sensors_are_ignored_before_init)
{
    Det_ErrorType error;

    IdsM_DeInit();
    Det_Clear();
    EventCount = 0U;
    IdsM_BusOffNotification(0U);
    IdsM_UnexpectedFrame(0U, 0U);
    IdsM_RxIndication(0U);
    IdsM_SecurityAccess(1U, STD_FALSE);
    IdsM_SecOCResult(0U, (uint8)SECOC_VERIFICATION_FAILED);
    CHECK(EventCount == 0U);
    (void)Det_GetLastError(&error);
    CHECK(error.Valid == STD_FALSE);
}

TEST_CASE(services_report_development_errors)
{
    IdsM_EventType event;
    Det_ErrorType error;

    IdsM_DeInit();
    Det_Clear();
    IdsM_Init(NULL_PTR);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == IDSM_MODULE_ID);
    CHECK(error.ErrorId == IDSM_E_PARAM_POINTER);
    IdsM_MainFunction();
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == IDSM_E_UNINIT);
    CHECK(IdsM_GetLastEvent(&event) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == IDSM_E_UNINIT);
    setup();
    CHECK(IdsM_GetLastEvent(NULL_PTR) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == IDSM_E_PARAM_POINTER);
    CHECK(IdsM_GetLastEvent(&event) == E_NOT_OK);
}

TEST_CASE(configuration_rules_are_checked_at_init)
{
    static IdsM_ControllerRuleType duplicate[2] = {{0U, 3U, 10U}, {0U, 3U, 10U}};
    static const IdsM_ControllerRuleType zeroWindow[1] = {{0U, 3U, 0U}};
    IdsM_ConfigType config = IdsM_Configuration;
    Det_ErrorType error;

    config.IdsMBusOffRuleCount = 2U;
    config.IdsMBusOffRules = duplicate;
    Det_Clear();
    IdsM_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == IDSM_E_INIT_FAILED);
    /* A refused configuration leaves the manager uninitialized. */
    IdsM_MainFunction();
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == IDSM_E_UNINIT);

    config = IdsM_Configuration;
    config.IdsMBusOffRules = zeroWindow;
    IdsM_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == IDSM_E_INIT_FAILED);

    /* The counts of the configuration must match the sizes of the state. */
    config = IdsM_Configuration;
    config.IdsMRateRuleCount = 2U;
    IdsM_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == IDSM_E_INIT_FAILED);
}

TEST_LIST(IdsM,
    TEST_ENTRY(bus_off_storm_raises_an_event_per_limit),
    TEST_ENTRY(unexpected_frames_carry_the_identifier),
    TEST_ENTRY(frames_of_a_pdu_raise_a_rate_event),
    TEST_ENTRY(rejected_keys_raise_an_event_and_accepted_keys_do_not_count),
    TEST_ENTRY(rejected_secured_pdus_raise_an_event),
    TEST_ENTRY(sensors_are_ignored_before_init),
    TEST_ENTRY(services_report_development_errors),
    TEST_ENTRY(configuration_rules_are_checked_at_init));
