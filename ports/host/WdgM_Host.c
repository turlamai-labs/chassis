/**
 * @file WdgM_Host.c
 * @module WdgM_Host
 * @brief Reference watchdog of the watchdog manager for host tests.
 * @description
 *   The host watchdog counts the triggers and the mode changes and can be
 *   told to refuse a mode. The file implements the two port functions of
 *   WdgM.h (WdgM_WdgTrigger, WdgM_WdgSetMode) the way a real watchdog
 *   driver does.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "WdgM.h"
#include "WdgM_Host.h"

/** Number of triggers since the last reset. */
static unsigned int TriggerCount;
/** Number of mode changes since the last reset. */
static unsigned int ModeCount;
/** Last mode set. */
static WdgM_ModeType LastMode;
/** Modes the host watchdog refuses: bit per mode. */
static unsigned int RefusedModes;

void WdgM_Host_Reset(void)
{
    TriggerCount = 0U;
    ModeCount = 0U;
    LastMode = WDGM_OFF_MODE;
    RefusedModes = 0U;
}

unsigned int WdgM_Host_TriggerCount(void)
{
    return TriggerCount;
}

unsigned int WdgM_Host_ModeCount(void)
{
    return ModeCount;
}

WdgM_ModeType WdgM_Host_LastMode(void)
{
    return LastMode;
}

void WdgM_Host_RefuseMode(WdgM_ModeType mode, int refuse)
{
    if (refuse != 0)
    {
        RefusedModes |= (1U << (unsigned int)mode);
    }
    else
    {
        RefusedModes &= ~(1U << (unsigned int)mode);
    }
}

void WdgM_WdgTrigger(void)
{
    TriggerCount++;
}

Std_ReturnType WdgM_WdgSetMode(WdgM_ModeType mode)
{
    Std_ReturnType result;

    if ((RefusedModes & (1U << (unsigned int)mode)) != 0U)
    {
        result = E_NOT_OK;
    }
    else
    {
        ModeCount++;
        LastMode = mode;
        result = E_OK;
    }
    return result;
}
