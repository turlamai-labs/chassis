/**
 * @file CanIf_Cfg.c
 * @module CanIf
 * @brief CAN interface configuration of the SecOC test program.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#include "CanIf.h"
#include "CanIf_Cfg.h"
#include "Can_Cfg.h"

#define CANIF_STD_ID_MASK              (0x1FFFFFFFU)

const CanIf_ControllerConfigType CanIf_Controllers[CANIF_CONTROLLER_COUNT] =
{
    {
        CANIF_CONTROLLER_CANC          /* Controller */
    }
};

const CanIf_TxPduConfigType CanIf_TxPdus[CANIF_TX_PDU_COUNT] =
{
    {
        CANIF_TX_PDU_SECURED,          /* Identifier towards PduR */
        CANIF_CONTROLLER_CANC,          /* Controller */
        CAN_HTH_SECURED,               /* Transmit object */
        CAN_ID_SECURED                 /* Identifier sent */
    },
    {
        CANIF_TX_PDU_GATEWAY,
        CANIF_CONTROLLER_CANC,
        CAN_HTH_GATEWAY,
        CAN_ID_GATEWAY
    }
};

const CanIf_RxPduConfigType CanIf_RxPdus[CANIF_RX_PDU_COUNT] =
{
    {
        CANIF_RX_PDU_SECURED,          /* Identifier towards PduR */
        CANIF_CONTROLLER_CANC,          /* Controller */
        CAN_HRH_SECURED,               /* Receive object */
        CAN_ID_SECURED,                /* Identifier received */
        CANIF_STD_ID_MASK              /* Mask: one identifier */
    }
};

const CanIf_ConfigType CanIf_Configuration =
{
    CANIF_CONTROLLER_COUNT,           /* Controllers */
    CANIF_TX_PDU_COUNT,               /* Transmit PDUs */
    CANIF_RX_PDU_COUNT,               /* Receive PDUs */
    CanIf_Controllers,
    CanIf_TxPdus,
    CanIf_RxPdus
};
