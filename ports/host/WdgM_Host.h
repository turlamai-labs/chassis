/**
 * @file WdgM_Host.h
 * @module WdgM_Host
 * @brief Reference watchdog of the watchdog manager for host tests.
 * @description
 *   The test reads the number of triggers and mode changes, the last mode
 *   and can make the host watchdog refuse a mode. WdgM_Host.c implements
 *   the port of WdgM.h.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#ifndef WDGM_HOST_H
#define WDGM_HOST_H

#include "Std_Types.h"
#include "WdgM_Types.h"

/** Clear the counters and the refusals of the host watchdog. */
void WdgM_Host_Reset(void);

/**
 * @brief Number of triggers since the last reset.
 * @return Trigger count.
 */
unsigned int WdgM_Host_TriggerCount(void);

/**
 * @brief Number of accepted mode changes since the last reset.
 * @return Mode change count.
 */
unsigned int WdgM_Host_ModeCount(void);

/**
 * @brief Mode the host watchdog runs with.
 * @return Last accepted mode.
 */
WdgM_ModeType WdgM_Host_LastMode(void);

/**
 * @brief Make the host watchdog refuse or accept a mode.
 * @param[in] mode Mode to refuse or accept.
 * @param[in] refuse Non-zero to refuse the mode, zero to accept it again.
 */
void WdgM_Host_RefuseMode(WdgM_ModeType mode, int refuse);

#endif /* WDGM_HOST_H */
