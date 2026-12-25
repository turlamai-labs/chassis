/**
 * @file WdgM_Types.h
 * @module WdgM_Types
 * @brief Types of the watchdog manager.
 * @description
 *   The configuration lists the supervised entities with their alive
 *   supervision parameters and the initial supervision deadline. The
 *   states and modes follow the AUTOSAR SWS WdgM.
 * @srs SRS_WdgM_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef WDGM_TYPES_H
#define WDGM_TYPES_H

#include "Std_Types.h"

/** Identifier of the module in development error reports. */
#define WDGM_MODULE_ID               (0x0035U)

/**
 * @brief Mode of the watchdog manager.
 */
typedef enum
{
    WDGM_OFF_MODE = 0,              /* Watchdog off: no supervision, no trigger. */
    WDGM_RESET_MODE,                /* Watchdog resets the controller: supervision and trigger. */
    WDGM_SUSPEND_MODE               /* Watchdog runs with a long timeout: no supervision, trigger only. */
} WdgM_ModeType;

/**
 * @brief Global supervision state.
 */
typedef enum
{
    WDGM_GLOBAL_STATUS_OK = 0,      /* Every supervised entity behaved as expected. */
    WDGM_GLOBAL_STATUS_FAILED,     /* At least one supervised entity failed; the deadline runs. */
    WDGM_GLOBAL_STATUS_EXPIRED      /* The deadline reached zero; the trigger stops. */
} WdgM_GlobalStateType;

/**
 * @brief Result of one alive supervision evaluation.
 */
typedef enum
{
    WDGM_CORRECT = 0,               /* The number of alive indications was inside the margins. */
    WDGM_INCORRECT                  /* The number of alive indications was outside the margins. */
} WdgM_SupervisionStatusType;

/**
 * @brief Notification: the global state reached EXPIRED.
 * @details The watchdog is no longer triggered; the project may store the reason before the reset.
 * @return void
 */
typedef void (* WdgM_ExpiredNotificationType)(void);

/**
 * @brief Configuration of one supervised entity.
 */
typedef struct
{
    uint8 WdgMSupervisedEntityId;             /* Identifier; equals its index. */
    boolean WdgMAliveSupervisionEnabled;      /* STD_TRUE: the alive indications are counted. */
    uint16 WdgMExpectedAliveIndications;      /* Expected alive indications per reference cycle. */
    uint16 WdgMMinMargin;                     /* Allowed minus margin; the minimum is expected minus this. */
    uint16 WdgMMaxMargin;                     /* Allowed plus margin; the maximum is expected plus this. */
    uint16 WdgMSupervisionReferenceCycle;     /* Reference cycle in main function ticks; not zero. */
    uint8 WdgMCheckpointCount;                /* Number of valid checkpoints: 0 to count minus one. */
} WdgM_SupervisedEntityConfigType;

/**
 * @brief Complete configuration of the watchdog manager.
 */
typedef struct
{
    uint8 WdgMSupervisedEntityCount;              /* Number of entries in WdgMSupervisedEntities. */
    const WdgM_SupervisedEntityConfigType * WdgMSupervisedEntities; /* Supervised entities of the ECU. */
    uint16 WdgMSupervisionDeadlineInitial;       /* Supervision deadline in main function ticks; not zero. */
    WdgM_ModeType WdgMInitialMode;                /* Mode after the initialization. */
    WdgM_ExpiredNotificationType WdgMExpiredNotification; /* Called once when the global state becomes EXPIRED; may be NULL_PTR. */
} WdgM_ConfigType;

#endif /* WDGM_TYPES_H */
