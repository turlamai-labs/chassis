/**
 * @file Can_Cfg.h
 * @module Can
 * @brief Configuration macros of the CAN driver used by the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef CAN_CFG_H
#define CAN_CFG_H

#include "Std_Types.h"
#include "Can_Types.h"

#define CAN_DEV_ERROR_DETECT           (STD_ON)

/* Number of controllers the host model has to hold; checked by Can_Init. */
#define CAN_HOST_CONTROLLER_COUNT      (1U)

/* Controller of the ECU. */
#define CAN_CONTROLLER_CANC            (0U)

/* Hardware objects of the controller. */
#define CAN_HRH_DIAG                   (0U)    /* Receive object for the diagnostic requests. */
#define CAN_HTH_DIAG_RESPONSE          (0U)    /* Transmit object for the diagnostic answer. */
#define CAN_ID_DIAG_RESPONSE           (0x7E8U)

/* Configuration of the module, defined in Can_Cfg.c. */
extern const Can_ConfigType Can_Configuration;

#endif /* CAN_CFG_H */
