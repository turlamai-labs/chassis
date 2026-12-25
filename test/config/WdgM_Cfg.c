/**
 * @file WdgM_Cfg.c
 * @module WdgM_Cfg
 * @brief Configuration of the watchdog manager of the host tests.
 * @description
 *   Two supervised entities: the application task is expected to reach
 *   one hundred checkpoints per ten ticks (one per tick on average) with
 *   margins of twenty and thirty, the
 *   manual entity has no alive supervision and is confirmed with
 *   WdgM_UpdateDeadline. The supervision deadline starts at thirty
 *   ticks; the initial mode is the reset mode. The expired notification
 *   counts into a variable the tests read.
 *
 *   The file is written by hand: the casting schema of WdgM does not
 *   exist yet.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "WdgM_Types.h"
#include "WdgM_Cfg.h"

/** Number of expired notifications. */
uint8 WdgM_ExpiredCount = 0U;

/** Count an expired notification. */
static void ExpiredNotification(void)
{
    WdgM_ExpiredCount++;
}

static const WdgM_SupervisedEntityConfigType WdgMSupervisedEntities[2] =
{
    {
        WDGM_SE_APPLICATION,           /* WdgMSupervisedEntityId */
        STD_TRUE,                      /* WdgMAliveSupervisionEnabled */
        100U,                          /* WdgMExpectedAliveIndications */
        20U,                           /* WdgMMinMargin */
        30U,                           /* WdgMMaxMargin */
        10U,                           /* WdgMSupervisionReferenceCycle */
        2U                             /* WdgMCheckpointCount */
    },
    {
        WDGM_SE_MANUAL,                /* WdgMSupervisedEntityId */
        STD_FALSE,                     /* WdgMAliveSupervisionEnabled */
        0U,                            /* WdgMExpectedAliveIndications */
        0U,                            /* WdgMMinMargin */
        0U,                            /* WdgMMaxMargin */
        20U,                           /* WdgMSupervisionReferenceCycle */
        1U                             /* WdgMCheckpointCount */
    }
};

/** Configuration handed to WdgM_Init. */
const WdgM_ConfigType WdgM_Configuration =
{
    2U,                               /* WdgMSupervisedEntityCount */
    WdgMSupervisedEntities,           /* WdgMSupervisedEntities */
    30U,                              /* WdgMSupervisionDeadlineInitial */
    WDGM_RESET_MODE,                  /* WdgMInitialMode */
    ExpiredNotification               /* WdgMExpiredNotification */
};
