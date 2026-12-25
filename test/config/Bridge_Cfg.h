/**
 * @file Bridge_Cfg.h
 * @module Bridge
 * @brief Sample configuration of the ECU-internal link (output of casting).
 * @description
 *   The sample ECU routes two SOME/IP services to the SoC and one raw data
 *   channel (the MCU image the FBL receives from the SoC's Ucm). This
 *   file mirrors the structure casting generates for the same ECU; the
 *   project must not edit it by hand.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef BRIDGE_CFG_H
#define BRIDGE_CFG_H

#include "Std_Types.h"
#include "Bridge_Types.h"

#define BRIDGE_DEV_ERROR_DETECT            (STD_ON)
#define BRIDGE_PAYLOAD_MAX                 (64U)

/** Service the SoC offers: diagnostics over the SoC (proxy on the MCU). */
#define BRIDGE_SERVICE_DIAG                (0x8200U)
/** Service the SoC offers: time and status of the SoC. */
#define BRIDGE_SERVICE_STATUS              (0x8201U)
/** Service the MCU offers: the FBL image transfer (skeleton on the MCU). */
#define BRIDGE_SERVICE_FBL                 (0x8100U)
/** Raw data channel of the MCU image, not a SOME/IP message. */
#define BRIDGE_CHANNEL_IMAGE              (0x0001U)

#endif /* BRIDGE_CFG_H */

/** Number of routes in Bridge_RoutesConfig. */
#define BRIDGE_ROUTE_COUNT                 (4U)

/** Static routing table of the sample ECU. Defined in Bridge_Cfg.c. */
extern const Bridge_RouteType Bridge_RoutesConfig[BRIDGE_ROUTE_COUNT];
