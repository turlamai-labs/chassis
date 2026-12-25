/**
 * @file test_stbm.c
 * @module Test
 * @brief Host tests of the synchronized time base manager.
 * @description
 *   Three time bases run on the host counters: a pure one, a global one
 *   synchronised by the test acting as the time sync module and a local one
 *   with an offset. The checks cover the conversion of counts into time,
 *   the first synchronisation, the rate correction for a small deviation
 *   (with its clamping) and the jump for a large one, the synchronisation
 *   timeout with its notification, the offset services, the difference
 *   service, rating and status and the development errors of the services
 *   and of the configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "Det.h"
#include "StbM.h"
#include "StbM_Cfg.h"
#include "StbM_Host.h"

/** Counters of test/config/StbM_Cfg.c. */
#define COUNTER_FREE             (0U)
#define COUNTER_SYNC             (1U)

#define NANOSECONDS_PER_US       (1000UL)
#define NANOSECONDS_PER_MS       (1000000UL)

extern const StbM_ConfigType StbM_Configuration;
extern uint8 StbM_NotificationCount;
extern StbM_SyncStateType StbM_LastNotifiedState;

/**
 * @brief Bring the module up with cleared counters.
 */
static void setup(void)
{
    StbM_Host_Reset();
    Det_Clear();
    StbM_NotificationCount = 0U;
    StbM_LastNotifiedState = STBM_SYNC;
    StbM_Init(&StbM_Configuration);
}

/**
 * @brief Advance a counter by microseconds of counted time.
 * @param[in] counter Identifier of the host counter.
 * @param[in] microseconds Nominal microseconds the counter counts.
 */
static void advance_us(unsigned int counter, unsigned long microseconds)
{
    /* One tick of the host counters is one nanosecond. */
    StbM_Host_Advance(counter, microseconds * NANOSECONDS_PER_US);
}

/**
 * @brief Build a time value.
 * @param[in] seconds Seconds.
 * @param[in] nanoseconds Nanoseconds.
 * @return The time value.
 */
static StbM_TimeType time_of(uint32 seconds, uint32 nanoseconds)
{
    StbM_TimeType value;

    value.seconds = seconds;
    value.nanoseconds = nanoseconds;
    return value;
}

/**
 * @brief Check that a time value equals the expected one.
 * @param[in] actual Time read from the module.
 * @param[in] seconds Expected seconds.
 * @param[in] nanoseconds Expected nanoseconds.
 */
static void expect_time(StbM_TimeType actual, uint32 seconds, uint32 nanoseconds)
{
    CHECK(actual.seconds == seconds);
    CHECK(actual.nanoseconds == nanoseconds);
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
    CHECK(error.ModuleId == STBM_MODULE_ID);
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

/**
 * @brief Read the rate correction of the counter of the global time base.
 * @return Rate correction in ppm.
 */
static sint32 rate_of_sync_counter(void)
{
    sint32 rate = -1;

    CHECK(StbM_CountGetRateCorrection(COUNTER_SYNC, &rate) == E_OK);
    return rate;
}

TEST_CASE(init_starts_every_time_base_at_its_initial_time)
{
    StbM_TimeType time;
    StbM_UserDataTypeType userData = 1U;

    setup();
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_FREE, &time, NULL_PTR) == E_OK);
    expect_time(time, 100U, 500000000U);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, &userData) == E_OK);
    expect_time(time, 0U, 0U);
    CHECK(userData == 0U);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_LOCAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 50U, 0U);

    /* Both the pure and the local time base run on the free counter. */
    advance_us(COUNTER_FREE, 15U);
    CHECK(StbM_GetCurrentTimeRaw(STBM_TIME_BASE_FREE, &time) == E_OK);
    expect_time(time, 100U, 500015000U);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_LOCAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 50U, 15000U);
    /* The global time base counts on its own counter. */
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 0U, 0U);
    expect_no_error();
}

TEST_CASE(first_synchronisation_jumps_and_reports_sync)
{
    StbM_TimeType time;
    StbM_UserDataTypeType userData = 0U;
    StbM_SyncStateType state = STBM_SYNC;
    uint8 rating = 0U;

    setup();
    advance_us(COUNTER_SYNC, 20U);
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(3600U, 250U), 0x12345678U, 0U) == E_OK);
    CHECK(StbM_NotificationCount == 1U);
    CHECK(StbM_LastNotifiedState == STBM_SYNC);
    CHECK(rate_of_sync_counter() == 0);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, &userData) == E_OK);
    expect_time(time, 3600U, 250U);
    CHECK(userData == 0x12345678U);
    CHECK(StbM_GetTimeBaseStatus(STBM_TIME_BASE_GLOBAL, &state, &rating) == E_OK);
    CHECK(state == STBM_SYNC);
    CHECK(rating == 8U);

    /* The time keeps counting from the synchronised value. */
    advance_us(COUNTER_SYNC, 5U);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 3600U, 5250U);
    expect_no_error();
}

TEST_CASE(small_deviation_becomes_a_rate_correction)
{
    StbM_TimeType time;
    StbM_TimeType master;

    setup();
    advance_us(COUNTER_SYNC, 20U);
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(10U, 0U), 0U, 0U) == E_OK);
    CHECK(StbM_NotificationCount == 1U);

    /* 100 us later the master is 50 us ahead: 50 us over 100 us asks for 500000 ppm... */
    advance_us(COUNTER_SYNC, 100U);
    master = time_of(10U, 100000U + 50000U);
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, master, 0U, 0U) == E_OK);
    /* ... clamped to the configured 500 ppm; the time is not jumped and no notification is sent. */
    CHECK(rate_of_sync_counter() == 500);
    CHECK(StbM_NotificationCount == 1U);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 10U, 100000U);

    /* The corrected counter runs faster: one millisecond of nominal time counts 1000.5 us. */
    advance_us(COUNTER_SYNC, 1000U);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 10U, 1100500U);

    /* A master running behind corrects the rate downwards. */
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(10U, 1100000U), 0U, 0U) == E_OK);
    CHECK(rate_of_sync_counter() < 0);
    expect_no_error();
}

TEST_CASE(large_deviation_jumps_the_time)
{
    StbM_TimeType time;

    setup();
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(10U, 0U), 0U, 0U) == E_OK);
    advance_us(COUNTER_SYNC, 100U);
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(10U, 0U), 0U, 0U) == E_OK);
    CHECK(rate_of_sync_counter() == -500);

    /* More than the 100 us deviation: the time jumps and the rate correction is reset. */
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(20U, 500000000U), 7U, 0U) == E_OK);
    CHECK(rate_of_sync_counter() == 0);
    CHECK(StbM_NotificationCount == 2U);
    CHECK(StbM_LastNotifiedState == STBM_SYNC);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 20U, 500000000U);
    expect_no_error();
}

TEST_CASE(sync_timeout_clears_the_state_and_notifies)
{
    StbM_SyncStateType state = STBM_SYNC;
    uint8 rating = 0U;

    setup();
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(10U, 0U), 0U, 2U) == E_OK);
    StbM_MainFunction();
    CHECK(StbM_GetTimeBaseStatus(STBM_TIME_BASE_GLOBAL, &state, &rating) == E_OK);
    CHECK(state == STBM_SYNC);
    StbM_MainFunction();
    CHECK(StbM_GetTimeBaseStatus(STBM_TIME_BASE_GLOBAL, &state, &rating) == E_OK);
    CHECK(state == STBM_NEVER_SYNC);
    CHECK(StbM_NotificationCount == 2U);
    CHECK(StbM_LastNotifiedState == STBM_NEVER_SYNC);
    /* Further ticks do not notify again. */
    StbM_MainFunction();
    CHECK(StbM_NotificationCount == 2U);

    /* A timeout of zero selects the configured one of five ticks. */
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(10U, 0U), 0U, 0U) == E_OK);
    CHECK(StbM_NotificationCount == 3U);
    (void)StbM_CountSetRateCorrection(COUNTER_SYNC, 123);
    StbM_MainFunction();
    StbM_MainFunction();
    StbM_MainFunction();
    StbM_MainFunction();
    CHECK(StbM_NotificationCount == 3U);
    StbM_MainFunction();
    CHECK(StbM_NotificationCount == 4U);
    CHECK(rate_of_sync_counter() == 0);
    expect_no_error();
}

TEST_CASE(local_time_base_adds_its_offset)
{
    StbM_TimeType time;
    StbM_TimeType offset = time_of(1U, 500000000U);

    setup();
    CHECK(StbM_GetOffset(STBM_TIME_BASE_LOCAL, &time) == E_OK);
    expect_time(time, 0U, 0U);
    CHECK(StbM_SetOffset(STBM_TIME_BASE_LOCAL, &offset) == E_OK);
    CHECK(StbM_GetOffset(STBM_TIME_BASE_LOCAL, &time) == E_OK);
    expect_time(time, 1U, 500000000U);
    advance_us(COUNTER_FREE, 10U);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_LOCAL, &time, NULL_PTR) == E_OK);
    expect_time(time, 51U, 500010000U);
    /* The raw time has no offset. */
    CHECK(StbM_GetCurrentTimeRaw(STBM_TIME_BASE_LOCAL, &time) == E_OK);
    expect_time(time, 50U, 10000U);

    /* The other kinds of time base have no offset. */
    CHECK(StbM_SetOffset(STBM_TIME_BASE_GLOBAL, &offset) == E_NOT_OK);
    expect_error(0x06U, STBM_E_PARAM);
    CHECK(StbM_GetOffset(STBM_TIME_BASE_FREE, &time) == E_NOT_OK);
    expect_error(0x07U, STBM_E_PARAM);
}

TEST_CASE(difference_and_rating_services)
{
    StbM_DiffTimeType difference = 0;
    uint8 rating = 0U;
    StbM_SyncStateType state = STBM_SYNC;

    setup();
    CHECK(StbM_GetCurrentTimeDiff(time_of(1U, 999999999U), time_of(2U, 1U), &difference) == E_OK);
    CHECK(difference == 2);
    CHECK(StbM_GetCurrentTimeDiff(time_of(5U, 0U), time_of(4U, 999999999U), &difference) == E_OK);
    CHECK(difference == -1);
    CHECK(StbM_GetCurrentTimeDiff(time_of(0U, 0U), time_of(4294967295U, 999999999U), &difference) == E_OK);
    CHECK(difference > 0);
    CHECK(StbM_GetTimeBaseRating(STBM_TIME_BASE_LOCAL, &rating) == E_OK);
    CHECK(rating == 2U);
    /* A pure time base is never synchronised whatever its rating says. */
    CHECK(StbM_GetTimeBaseStatus(STBM_TIME_BASE_FREE, &state, &rating) == E_OK);
    CHECK(state == STBM_NEVER_SYNC);
    CHECK(rating == 1U);
    expect_no_error();
}

TEST_CASE(only_global_time_bases_are_synchronised)
{
    setup();
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_FREE, time_of(1U, 0U), 0U, 0U) == E_NOT_OK);
    expect_error(0x05U, STBM_E_PARAM);
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_LOCAL, time_of(1U, 0U), 0U, 0U) == E_NOT_OK);
    expect_error(0x05U, STBM_E_PARAM);
    CHECK(StbM_NotificationCount == 0U);
}

TEST_CASE(services_report_their_development_errors)
{
    StbM_TimeType time;
    uint8 rating = 0U;
    StbM_SyncStateType state = STBM_NEVER_SYNC;

    setup();
    CHECK(StbM_GetCurrentTime(9U, &time, NULL_PTR) == E_NOT_OK);
    expect_error(0x02U, STBM_E_PARAM);
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_FREE, NULL_PTR, NULL_PTR) == E_NOT_OK);
    expect_error(0x02U, STBM_E_PARAM_POINTER);
    CHECK(StbM_GetCurrentTimeRaw(9U, &time) == E_NOT_OK);
    expect_error(0x03U, STBM_E_PARAM);
    CHECK(StbM_GetCurrentTimeRaw(STBM_TIME_BASE_FREE, NULL_PTR) == E_NOT_OK);
    expect_error(0x03U, STBM_E_PARAM_POINTER);
    CHECK(StbM_GetCurrentTimeDiff(time_of(0U, 0U), time_of(0U, 0U), NULL_PTR) == E_NOT_OK);
    expect_error(0x04U, STBM_E_PARAM_POINTER);
    CHECK(StbM_BusSetGlobalTime(9U, time_of(0U, 0U), 0U, 0U) == E_NOT_OK);
    expect_error(0x05U, STBM_E_PARAM);
    CHECK(StbM_SetOffset(STBM_TIME_BASE_LOCAL, NULL_PTR) == E_NOT_OK);
    expect_error(0x06U, STBM_E_PARAM_POINTER);
    CHECK(StbM_SetOffset(9U, &time) == E_NOT_OK);
    expect_error(0x06U, STBM_E_PARAM);
    CHECK(StbM_GetOffset(STBM_TIME_BASE_LOCAL, NULL_PTR) == E_NOT_OK);
    expect_error(0x07U, STBM_E_PARAM_POINTER);
    CHECK(StbM_GetTimeBaseRating(9U, &rating) == E_NOT_OK);
    expect_error(0x08U, STBM_E_PARAM);
    CHECK(StbM_GetTimeBaseRating(STBM_TIME_BASE_FREE, NULL_PTR) == E_NOT_OK);
    expect_error(0x08U, STBM_E_PARAM_POINTER);
    CHECK(StbM_GetTimeBaseStatus(9U, &state, &rating) == E_NOT_OK);
    expect_error(0x09U, STBM_E_PARAM);
    CHECK(StbM_GetTimeBaseStatus(STBM_TIME_BASE_FREE, NULL_PTR, &rating) == E_NOT_OK);
    expect_error(0x09U, STBM_E_PARAM_POINTER);
    CHECK(StbM_GetTimeBaseStatus(STBM_TIME_BASE_FREE, &state, NULL_PTR) == E_NOT_OK);
    expect_error(0x09U, STBM_E_PARAM_POINTER);

    /* A failed initialization reports the error and keeps the previous configuration. */
    StbM_Init(NULL_PTR);
    expect_error(0x01U, STBM_E_PARAM_POINTER);
    Det_Clear();
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_FREE, &time, NULL_PTR) == E_OK);
    StbM_MainFunction();
    expect_no_error();
}

TEST_CASE(init_rejects_inconsistent_configurations)
{
    StbM_ConfigType broken;
    StbM_TimeBaseConfigType bases[3];

    setup();
    (void)memcpy(bases, StbM_Configuration.StbMTimeBases, sizeof(bases));
    broken = StbM_Configuration;
    broken.StbMTimeBases = bases;

    /* The identifier must equal the index. */
    bases[1].StbMTimeBaseId = 2U;
    StbM_Init(&broken);
    expect_error(0x01U, STBM_E_INIT_FAILED);
    bases[1].StbMTimeBaseId = STBM_TIME_BASE_GLOBAL;

    /* The increment must not be zero. */
    bases[0].StbMNominalIncrementInNs = 0U;
    StbM_Init(&broken);
    expect_error(0x01U, STBM_E_INIT_FAILED);
    bases[0].StbMNominalIncrementInNs = 100U;

    /* Initial nanoseconds must stay below one second. */
    bases[0].StbMInitTime.nanoseconds = 1000000000U;
    StbM_Init(&broken);
    expect_error(0x01U, STBM_E_INIT_FAILED);
    bases[0].StbMInitTime.nanoseconds = 500000000U;

    /* A global time base needs a positive rate correction limit. */
    bases[1].StbMRateCorrectionMax = 0;
    StbM_Init(&broken);
    expect_error(0x01U, STBM_E_INIT_FAILED);
    bases[1].StbMRateCorrectionMax = 500;

    /* The rating is at most 15. */
    bases[2].StbMTimeBaseRating = 16U;
    StbM_Init(&broken);
    expect_error(0x01U, STBM_E_INIT_FAILED);
    bases[2].StbMTimeBaseRating = 2U;

    /* More time bases than the module keeps. */
    broken.StbMTimeBaseCount = (uint8)(STBM_TIME_BASE_MAX + 1U);
    StbM_Init(&broken);
    expect_error(0x01U, STBM_E_INIT_FAILED);
    broken.StbMTimeBaseCount = 1U;
    broken.StbMTimeBases = NULL_PTR;
    StbM_Init(&broken);
    expect_error(0x01U, STBM_E_INIT_FAILED);

    broken = StbM_Configuration;
    Det_Clear();
    StbM_Init(&broken);
    expect_no_error();
}

TEST_CASE(services_before_init_report_uninit)
{
    StbM_TimeType time;
    StbM_DiffTimeType difference = 0;
    uint8 rating = 0U;
    StbM_SyncStateType state = STBM_NEVER_SYNC;

    Det_Clear();
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_FREE, &time, NULL_PTR) == E_NOT_OK);
    expect_error(0x02U, STBM_E_UNINIT);
    CHECK(StbM_GetCurrentTimeRaw(STBM_TIME_BASE_FREE, &time) == E_NOT_OK);
    expect_error(0x03U, STBM_E_UNINIT);
    CHECK(StbM_BusSetGlobalTime(STBM_TIME_BASE_GLOBAL, time_of(0U, 0U), 0U, 0U) == E_NOT_OK);
    expect_error(0x05U, STBM_E_UNINIT);
    CHECK(StbM_SetOffset(STBM_TIME_BASE_LOCAL, &time) == E_NOT_OK);
    expect_error(0x06U, STBM_E_UNINIT);
    CHECK(StbM_GetOffset(STBM_TIME_BASE_LOCAL, &time) == E_NOT_OK);
    expect_error(0x07U, STBM_E_UNINIT);
    CHECK(StbM_GetTimeBaseRating(STBM_TIME_BASE_FREE, &rating) == E_NOT_OK);
    expect_error(0x08U, STBM_E_UNINIT);
    CHECK(StbM_GetTimeBaseStatus(STBM_TIME_BASE_FREE, &state, &rating) == E_NOT_OK);
    expect_error(0x09U, STBM_E_UNINIT);
    StbM_MainFunction();
    expect_error(0x0AU, STBM_E_UNINIT);
    /* The difference service needs no time base and works. */
    CHECK(StbM_GetCurrentTimeDiff(time_of(0U, 0U), time_of(0U, 5U), &difference) == E_OK);
    CHECK(difference == 5);
}

TEST_LIST(StbM, TEST_ENTRY(services_before_init_report_uninit),
              TEST_ENTRY(init_starts_every_time_base_at_its_initial_time),
              TEST_ENTRY(first_synchronisation_jumps_and_reports_sync),
              TEST_ENTRY(small_deviation_becomes_a_rate_correction),
              TEST_ENTRY(large_deviation_jumps_the_time),
              TEST_ENTRY(sync_timeout_clears_the_state_and_notifies),
              TEST_ENTRY(local_time_base_adds_its_offset),
              TEST_ENTRY(difference_and_rating_services),
              TEST_ENTRY(only_global_time_bases_are_synchronised),
              TEST_ENTRY(services_report_their_development_errors),
              TEST_ENTRY(init_rejects_inconsistent_configurations))
;
