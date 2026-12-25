/**
 * @file StbM_Cfg.c
 * @module StbM_Cfg
 * @brief Configuration of the synchronized time base manager of the host tests.
 * @description
 *   Three time bases share two host counters that count nanoseconds: a pure
 *   time base starting at 100.5 s, a global time base with a 100 us
 *   deviation limit, a 500 ppm rate correction limit and a five tick
 *   synchronisation timeout, and a local time base starting at 50 s.
 *
 *   The file is written by hand: the casting schema of StbM does not
 *   exist yet.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "StbM_Types.h"

/** Counters of the host model. */
#define COUNTER_FREE             (0U)
#define COUNTER_SYNC             (1U)

/** Nanoseconds per tick of the host counters: one tick is one nanosecond. */
#define INCREMENT                (1U)

/** Global time base: deviation limit, rate correction limit and timeout. */
#define SYNC_DEVIATION_NS        (100000U)
#define RATE_CORRECTION_MAX      (500)
#define SYNC_TIMEOUT_TICKS       (5U)

/** Number of notifications of the global time base. */
uint8 StbM_NotificationCount = 0U;
/** State of the last notification of the global time base. */
StbM_SyncStateType StbM_LastNotifiedState = STBM_NEVER_SYNC;

/** Called when the synchronisation state of the global time base changes. */
static void StbM_GlobalNotification(StbM_TimeBaseTypeType timeBaseId, StbM_SyncStateType syncState)
{
    if (timeBaseId == STBM_TIME_BASE_GLOBAL)
    {
        StbM_NotificationCount++;
        StbM_LastNotifiedState = syncState;
    }
}

static const StbM_TimeBaseConfigType StbMTimeBases[3] =
{
    {
        STBM_TIME_BASE_FREE,             /* StbMTimeBaseId */
        STBM_PURE_TIME_BASE,             /* StbMTimeBaseType */
        COUNTER_FREE,                    /* StbMCountId */
        INCREMENT,                       /* StbMNominalIncrementInNs */
        { 100U, 500000000U },            /* StbMInitTime */
        0U,                              /* StbMSyncDeviationInNs */
        0,                               /* StbMRateCorrectionMax */
        0U,                              /* StbMSyncTimeoutInTicks */
        1U,                              /* StbMTimeBaseRating */
        NULL_PTR                         /* StbMNotification */
    },
    {
        STBM_TIME_BASE_GLOBAL,           /* StbMTimeBaseId */
        STBM_GLOBAL_TIME_BASE,           /* StbMTimeBaseType */
        COUNTER_SYNC,                    /* StbMCountId */
        INCREMENT,                       /* StbMNominalIncrementInNs */
        { 0U, 0U },                      /* StbMInitTime */
        SYNC_DEVIATION_NS,               /* StbMSyncDeviationInNs */
        RATE_CORRECTION_MAX,             /* StbMRateCorrectionMax */
        SYNC_TIMEOUT_TICKS,              /* StbMSyncTimeoutInTicks */
        8U,                              /* StbMTimeBaseRating */
        StbM_GlobalNotification           /* StbMNotification */
    },
    {
        STBM_TIME_BASE_LOCAL,            /* StbMTimeBaseId */
        STBM_LOCAL_TIME_BASE,            /* StbMTimeBaseType */
        COUNTER_FREE,                    /* StbMCountId */
        INCREMENT,                       /* StbMNominalIncrementInNs */
        { 50U, 0U },                     /* StbMInitTime */
        0U,                              /* StbMSyncDeviationInNs */
        0,                               /* StbMRateCorrectionMax */
        0U,                              /* StbMSyncTimeoutInTicks */
        2U,                              /* StbMTimeBaseRating */
        NULL_PTR                         /* StbMNotification */
    }
};

/** Configuration handed to StbM_Init. */
const StbM_ConfigType StbM_Configuration =
{
    3U,                                /* StbMTimeBaseCount */
    StbMTimeBases                      /* StbMTimeBases */
};
