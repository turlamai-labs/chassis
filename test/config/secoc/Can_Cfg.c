/**
 * @file Can_Cfg.c
 * @module Can
 * @brief CAN configuration of the SecOC test program.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#include "Can.h"
#include "Can_Cfg.h"

const Can_ControllerConfigType Can_Controllers[CAN_CONTROLLER_COUNT] =
{
    {
        CAN_CONTROLLER_CANC,           /* Controller */
        500000U,                       /* Baud rate, bit/s */
        8U                             /* Transmit queue, frames */
    }
};

const Can_HwObjectType Can_Hths[CAN_HTH_COUNT] =
{
    {
        CAN_CONTROLLER_CANC,           /* Controller */
        CAN_HTH_SECURED,               /* Handle */
        CAN_ID_SECURED                 /* Identifier sent */
    },
    {
        CAN_CONTROLLER_CANC,
        CAN_HTH_GATEWAY,
        CAN_ID_GATEWAY
    }
};

const Can_HwObjectType Can_Hrhs[CAN_HRH_COUNT] =
{
    {
        CAN_CONTROLLER_CANC,           /* Controller */
        CAN_HRH_SECURED,               /* Handle */
        0U                             /* Identifier: every frame the object accepts */
    }
};

const Can_ConfigType Can_Configuration =
{
    CAN_CONTROLLER_COUNT,
    CAN_HTH_COUNT,
    CAN_HRH_COUNT,
    Can_Controllers,
    Can_Hths,
    Can_Hrhs
};
