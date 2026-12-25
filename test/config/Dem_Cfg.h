/**
 * @file Dem_Cfg.h
 * @module Dem
 * @brief Configuration macros of the event manager used by the host tests.
 * @description
 *   Stands in for the file the configuration tool (casting) generates for
 *   a project. The DTCs match the diagnostic manager's DTC callbacks.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef DEM_CFG_H
#define DEM_CFG_H

#include "Std_Types.h"
#include "Dem_Types.h"

#define DEM_DEV_ERROR_DETECT                  (STD_ON)

/* Events of the ECU; the identifier is the position in the table. */
#define DEM_EVENT_UNDER_VOLTAGE                (0U)     /* Battery voltage low. */
#define DEM_EVENT_SENSOR_OPEN                  (1U)     /* Sensor line open. */
#define DEM_EVENT_SENSOR_SHORT                 (2U)     /* Sensor line shorted. */

#define DEM_EVENT_COUNT                        (3U)

/* Configuration of the module, defined in Dem_Cfg.c. */
extern const Dem_ConfigType Dem_Configuration;

#endif /* DEM_CFG_H */
