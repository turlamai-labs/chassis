/**
 * @file Bridge_Cfg.c
 * @module Bridge
 * @brief Sample routing table of the ECU-internal link (output of casting).
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "Bridge_Types.h"
#include "Bridge_Cfg.h"

#define BRIDGE_START_SEC_CONST_UNSPECIFIED
#include "MemMap.h"

/** The two services the SoC offers and the two channels this MCU offers. */
const Bridge_RouteType Bridge_RoutesConfig[BRIDGE_ROUTE_COUNT] =
{
    { BRIDGE_SERVICE_DIAG,   STD_TRUE  },
    { BRIDGE_SERVICE_STATUS, STD_TRUE  },
    { BRIDGE_SERVICE_FBL,    STD_FALSE },
    { BRIDGE_CHANNEL_IMAGE,  STD_FALSE }
};

#define BRIDGE_STOP_SEC_CONST_UNSPECIFIED
#include "MemMap.h"
