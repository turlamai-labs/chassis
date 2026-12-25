/**
 * @file Can_Cfg.h
 * @module Can
 * @brief CAN configuration of the SecOC test program: one controller, one receive
 *        object and two transmit objects.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#ifndef CAN_CFG_H
#include "Can.h"

#define CAN_CFG_H

#define CAN_DEV_ERROR_DETECT           (STD_ON)

#define CAN_CONTROLLER_COUNT          (1U)
#define CAN_HTH_COUNT                 (2U)
#define CAN_HRH_COUNT                 (1U)

#define CAN_CONTROLLER_CANC            (0U)
#define CAN_HRH_SECURED               (0U)    /* Receive object for the secured frames. */
#define CAN_HTH_SECURED               (0U)    /* Transmit object for the secured frames. */
#define CAN_HTH_GATEWAY               (1U)    /* Transmit object for the frames the gateway forwards. */
#define CAN_ID_SECURED                 (0x321U) /* Identifier of the secured frames. */
#define CAN_ID_GATEWAY                 (0x322U) /* Identifier of the forwarded frames. */

/* Configuration of the module, defined in Can_Cfg.c. */
extern const Can_ConfigType Can_Configuration;

#endif /* CAN_CFG_H */
