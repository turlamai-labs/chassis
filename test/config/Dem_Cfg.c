/**
 * @file Dem_Cfg.c
 * @module Dem
 * @brief Configuration of the event manager used by the host tests.
 * @description
 *   Stands in for the file the configuration tool (casting) generates for
 *   a project: three events with their DTCs.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include "Std_Types.h"
#include "Dem_Cfg.h"

static const Dem_EventType DemEvents[DEM_EVENT_COUNT] =
{
    { 0x123456UL },  /* under-voltage */
    { 0x123457UL },  /* sensor open */
    { 0x000001UL }   /* sensor short */
};

const Dem_ConfigType Dem_Configuration =
{
    DemEvents
};
