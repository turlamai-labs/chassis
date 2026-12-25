/**
 * @file test_dem.c
 * @module Test
 * @brief Host unit tests of the diagnostic event manager.
 * @description
 *   Reports events and checks the bits of the status byte of ISO 14229-1,
 *   the operation cycle, the clear request by group and the three queries
 *   of the diagnostic manager.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"
#include "Det.h"
#include "Dem.h"
#include "Dem_Cfg.h"

static uint8 statusOf(Dem_EventIdType eventId)
{
    uint8 status = 0U;

    CHECK(Dem_GetEventStatus(eventId, &status) == E_OK);
    return status;
}

TEST_CASE(init_marks_every_event_untested)
{
    const uint8 untested = DEM_STATUS_TEST_NOT_COMPLETED_SINCE_LAST_CLEAR | DEM_STATUS_TEST_NOT_COMPLETED_THIS_OPERATION_CYCLE;

    CHECK(Dem_Init(&Dem_Configuration) == E_OK);
    CHECK(statusOf(DEM_EVENT_UNDER_VOLTAGE) == untested);
    CHECK(statusOf(DEM_EVENT_SENSOR_OPEN) == untested);
    CHECK(statusOf(DEM_EVENT_SENSOR_SHORT) == untested);
}

TEST_CASE(failed_report_sets_failure_bits)
{
    const uint8 expected = DEM_STATUS_TEST_FAILED | DEM_STATUS_TEST_FAILED_THIS_OPERATION_CYCLE
                           | DEM_STATUS_PENDING_DTC | DEM_STATUS_CONFIRMED_DTC | DEM_STATUS_TEST_FAILED_SINCE_LAST_CLEAR;

    (void)Dem_Init(&Dem_Configuration);
    CHECK(Dem_SetEventStatus(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED) == E_OK);
    CHECK(statusOf(DEM_EVENT_SENSOR_OPEN) == expected);
    /* The other events are untouched. */
    CHECK((statusOf(DEM_EVENT_UNDER_VOLTAGE) & DEM_STATUS_TEST_FAILED) == 0U);
}

TEST_CASE(passed_report_clears_test_failed)
{
    (void)Dem_Init(&Dem_Configuration);
    (void)Dem_SetEventStatus(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_FAILED);
    CHECK(Dem_SetEventStatus(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_PASSED) == E_OK);
    /* testFailed is gone; the failures of this cycle and since the last clear stay. */
    CHECK((statusOf(DEM_EVENT_UNDER_VOLTAGE) & DEM_STATUS_TEST_FAILED) == 0U);
    CHECK((statusOf(DEM_EVENT_UNDER_VOLTAGE) & DEM_STATUS_TEST_FAILED_THIS_OPERATION_CYCLE) != 0U);
    CHECK((statusOf(DEM_EVENT_UNDER_VOLTAGE) & DEM_STATUS_CONFIRMED_DTC) != 0U);
}

TEST_CASE(passed_report_of_healthy_event_clears_untested_bits)
{
    (void)Dem_Init(&Dem_Configuration);
    CHECK(Dem_SetEventStatus(DEM_EVENT_SENSOR_SHORT, DEM_EVENT_STATUS_PASSED) == E_OK);
    CHECK(statusOf(DEM_EVENT_SENSOR_SHORT) == 0U);
}

TEST_CASE(operation_cycle_clears_cycle_bits)
{
    (void)Dem_Init(&Dem_Configuration);
    (void)Dem_SetEventStatus(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_FAILED);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_SHORT, DEM_EVENT_STATUS_PASSED);
    CHECK(Dem_OperationCycleStart(DEM_OPERATION_CYCLE_POWER) == E_OK);
    /* testFailedThisOperationCycle is gone, the confirmed failure stays. */
    CHECK((statusOf(DEM_EVENT_UNDER_VOLTAGE) & DEM_STATUS_TEST_FAILED_THIS_OPERATION_CYCLE) == 0U);
    CHECK((statusOf(DEM_EVENT_UNDER_VOLTAGE) & DEM_STATUS_CONFIRMED_DTC) != 0U);
    /* A healthy event is untested again in the new cycle. */
    CHECK((statusOf(DEM_EVENT_SENSOR_SHORT) & DEM_STATUS_TEST_NOT_COMPLETED_THIS_OPERATION_CYCLE) != 0U);
}

TEST_CASE(clear_by_group_clears_matching_events_only)
{
    (void)Dem_Init(&Dem_Configuration);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_SHORT, DEM_EVENT_STATUS_FAILED);
    /* Upper bytes 0x1234 match the two sensor events, mask 0x07 selects 0x57 only. */
    CHECK(Dem_ClearDTC(0x123407UL) == E_OK);
    CHECK((statusOf(DEM_EVENT_SENSOR_OPEN) & DEM_STATUS_CONFIRMED_DTC) == 0U);
    CHECK((statusOf(DEM_EVENT_SENSOR_SHORT) & DEM_STATUS_CONFIRMED_DTC) != 0U);
}

TEST_CASE(clear_all_clears_every_event)
{
    (void)Dem_Init(&Dem_Configuration);
    (void)Dem_SetEventStatus(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_FAILED);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED);
    CHECK(Dem_ClearDTC(DEM_GROUP_OF_ALL) == E_OK);
    CHECK((statusOf(DEM_EVENT_UNDER_VOLTAGE) & DEM_STATUS_CONFIRMED_DTC) == 0U);
    CHECK((statusOf(DEM_EVENT_SENSOR_OPEN) & DEM_STATUS_CONFIRMED_DTC) == 0U);
}

TEST_CASE(clear_without_match_fails)
{
    (void)Dem_Init(&Dem_Configuration);
    CHECK(Dem_ClearDTC(0x990000UL) == E_NOT_OK);
}

TEST_CASE(availability_reports_kept_bits)
{
    uint8 mask = 0U;

    (void)Dem_Init(&Dem_Configuration);
    CHECK(Dem_GetDTCStatusAvailability(&mask) == E_OK);
    CHECK((mask & DEM_STATUS_CONFIRMED_DTC) != 0U);
    CHECK((mask & DEM_STATUS_WARNING_INDICATOR_REQUESTED) == 0U);
}

TEST_CASE(count_by_status_mask_counts_matching_events)
{
    uint16 count = 0U;

    (void)Dem_Init(&Dem_Configuration);
    (void)Dem_SetEventStatus(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_FAILED);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED);
    CHECK(Dem_GetNumberOfDTCByStatusMask(DEM_STATUS_TEST_FAILED, &count) == E_OK);
    CHECK(count == 2U);
    /* Every event has the two untested or failed bits set since the last clear. */
    CHECK(Dem_GetNumberOfDTCByStatusMask(0U, &count) == E_OK);
    CHECK(count == 3U);
    CHECK(Dem_GetNumberOfDTCByStatusMask(DEM_STATUS_WARNING_INDICATOR_REQUESTED, &count) == E_OK);
    CHECK(count == 0U);
}

TEST_CASE(read_by_status_mask_walks_matching_events)
{
    uint32 dtc = 0U;
    uint8 status = 0U;

    (void)Dem_Init(&Dem_Configuration);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_SHORT, DEM_EVENT_STATUS_FAILED);
    CHECK(Dem_GetDTCByStatusMask(DEM_STATUS_CONFIRMED_DTC, 0U, &dtc, &status) == E_OK);
    CHECK(dtc == 0x123457UL);
    CHECK((status & DEM_STATUS_CONFIRMED_DTC) != 0U);
    CHECK(Dem_GetDTCByStatusMask(DEM_STATUS_CONFIRMED_DTC, 1U, &dtc, &status) == E_OK);
    CHECK(dtc == 0x000001UL);
    CHECK(Dem_GetDTCByStatusMask(DEM_STATUS_CONFIRMED_DTC, 2U, &dtc, &status) == E_NOT_OK);
}

TEST_CASE(event_dtc_is_read_from_the_table)
{
    uint32 dtc = 0U;

    (void)Dem_Init(&Dem_Configuration);
    CHECK(Dem_GetEventDtc(DEM_EVENT_UNDER_VOLTAGE, &dtc) == E_OK);
    CHECK(dtc == 0x123456UL);
}

TEST_CASE(services_before_init_report_uninit)
{
    Det_ErrorType error;
    uint8 status = 0U;

    CHECK(Dem_DeInit() == E_OK);
    Det_Clear();
    CHECK(Dem_SetEventStatus(DEM_EVENT_UNDER_VOLTAGE, DEM_EVENT_STATUS_FAILED) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == DEM_MODULE_ID);
    CHECK(error.ErrorId == DEM_E_UNINIT);
    CHECK(Dem_GetEventStatus(DEM_EVENT_UNDER_VOLTAGE, &status) == E_NOT_OK);
    CHECK(Dem_ClearDTC(DEM_GROUP_OF_ALL) == E_NOT_OK);
}

TEST_CASE(unknown_event_is_rejected)
{
    Det_ErrorType error;

    (void)Dem_Init(&Dem_Configuration);
    Det_Clear();
    CHECK(Dem_SetEventStatus(DEM_EVENT_COUNT, DEM_EVENT_STATUS_FAILED) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == DEM_E_INVALID_EVENT_ID);
}

TEST_CASE(null_pointer_is_rejected)
{
    uint8 status = 0U;

    CHECK(Dem_Init(NULL_PTR) == E_NOT_OK);
    (void)Dem_Init(&Dem_Configuration);
    CHECK(Dem_GetEventStatus(DEM_EVENT_UNDER_VOLTAGE, NULL_PTR) == E_NOT_OK);
    CHECK(Dem_GetEventStatus(DEM_EVENT_UNDER_VOLTAGE, &status) == E_OK);
    CHECK(Dem_GetNumberOfDTCByStatusMask(0U, NULL_PTR) == E_NOT_OK);
    CHECK(Dem_GetDTCByStatusMask(0U, 0U, NULL_PTR, &status) == E_NOT_OK);
}

TEST_CASE(unknown_operation_cycle_is_rejected)
{
    Det_ErrorType error;

    (void)Dem_Init(&Dem_Configuration);
    Det_Clear();
    CHECK(Dem_OperationCycleStart(0x02U) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == DEM_E_INVALID_CYCLE);
}

TEST_LIST(Dem,
    TEST_ENTRY(init_marks_every_event_untested),
    TEST_ENTRY(failed_report_sets_failure_bits),
    TEST_ENTRY(passed_report_clears_test_failed),
    TEST_ENTRY(passed_report_of_healthy_event_clears_untested_bits),
    TEST_ENTRY(operation_cycle_clears_cycle_bits),
    TEST_ENTRY(clear_by_group_clears_matching_events_only),
    TEST_ENTRY(clear_all_clears_every_event),
    TEST_ENTRY(clear_without_match_fails),
    TEST_ENTRY(availability_reports_kept_bits),
    TEST_ENTRY(count_by_status_mask_counts_matching_events),
    TEST_ENTRY(read_by_status_mask_walks_matching_events),
    TEST_ENTRY(event_dtc_is_read_from_the_table),
    TEST_ENTRY(services_before_init_report_uninit),
    TEST_ENTRY(unknown_event_is_rejected),
    TEST_ENTRY(null_pointer_is_rejected),
    TEST_ENTRY(unknown_operation_cycle_is_rejected)
);
