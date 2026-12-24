/**
 * @file CanIf_Cfg.c
 * @module CanIf
 * @brief Configuration data of the CAN interface used by the host tests.
 * @description
 *   The diagnostic PDUs of one controller: the physical and the
 *   functional request received on one hardware object by their CAN
 *   identifiers, and the answer sent on one transmit object. The
 *   structure is the one casting generates for a real ECU.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "CanIf.h"
#include "CanIf_Cfg.h"
#include "Can_Cfg.h"

/* CAN identifiers of the diagnostic PDUs. */
#define CAN_ID_DIAG_PHYS_REQUEST       (0x7E1U)
#define CAN_ID_DIAG_FUNC_REQUEST       (0x7DFU)

/* Bits of a standard identifier that have to match for a PDU. */
#define CANIF_STD_ID_MASK              (0x1FFFFFFFU)

/* Controllers. */
const CanIf_ControllerConfigType CanIf_Controllers[CANIF_CONTROLLER_COUNT] =
{
    {
        CANIF_CONTROLLER_CANC           /* Controller */
    }
};

/* PDUs the ECU transmits. */
const CanIf_TxPduConfigType CanIf_TxPdus[1U] =
{
    {
        CANIF_TX_PDU_DIAG_RESPONSE,        /* Identifier towards PduR */
        CANIF_CONTROLLER_CANC,         /* Controller */
        CAN_HTH_DIAG_RESPONSE,         /* Transmit object */
        CAN_ID_DIAG_RESPONSE           /* Identifier sent */
    }
};

/* PDUs the ECU receives. */
const CanIf_RxPduConfigType CanIf_RxPdus[2U] =
{
    {
        CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL,     /* Identifier towards PduR */
        CANIF_CONTROLLER_CANC,          /* Controller */
        CAN_HRH_DIAG,                   /* Receive object */
        CAN_ID_DIAG_PHYS_REQUEST,       /* Identifier received */
        CANIF_STD_ID_MASK               /* Mask: one identifier */
    },
    {
        CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL,
        CANIF_CONTROLLER_CANC,
        CAN_HRH_DIAG,
        CAN_ID_DIAG_FUNC_REQUEST,
        CANIF_STD_ID_MASK
    }
};

/* Top level configuration. */
const CanIf_ConfigType CanIf_Configuration =
{
    1U,                               /* Controllers */
    1U,                               /* Transmit PDUs */
    2U,                               /* Receive PDUs */
    CanIf_Controllers,
    CanIf_TxPdus,
    CanIf_RxPdus
};
