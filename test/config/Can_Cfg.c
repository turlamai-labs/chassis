/**
 * @file Can_Cfg.c
 * @module Can
 * @brief Configuration data of the CAN driver used by the host tests.
 * @description
 *   One controller at 500 kbit/s with a transmit queue of eight frames,
 *   one receive object for the diagnostic requests and one transmit
 *   object for the diagnostic answer. The structure is the one casting
 *   generates for a real ECU.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Can.h"
#include "Can_Cfg.h"


/* Controllers. */
const Can_ControllerConfigType Can_Controllers[1U] =
{
    {
        CAN_CONTROLLER_CANC,           /* Controller */
        500000U,                       /* Baud rate, bit/s */
        8U                             /* Transmit queue, frames */
    }
};

/* Transmit objects. */
const Can_HwObjectType Can_Hths[1U] =
{
    {
        CAN_CONTROLLER_CANC,           /* Controller */
        CAN_HTH_DIAG_RESPONSE,         /* Handle */
        CAN_ID_DIAG_RESPONSE           /* Identifier sent */
    }
};

/* Receive objects. */
const Can_HwObjectType Can_Hrhs[1U] =
{
    {
        CAN_CONTROLLER_CANC,           /* Controller */
        CAN_HRH_DIAG,                  /* Handle */
        0U                             /* Identifier: every frame the object accepts */
    }
};

/* Top level configuration. */
const Can_ConfigType Can_Configuration =
{
    1U,
    1U,
    1U,
    Can_Controllers,
    Can_Hths,
    Can_Hrhs
};
