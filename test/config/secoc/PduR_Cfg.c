/**
 * @file PduR_Cfg.c
 * @module PduR
 * @brief PDU router configuration of the SecOC test program: secured frames go to
 *        SecOC, verified frames leave as gateway frames.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#include "PduR.h"
#include "PduR_Cfg.h"
#include "CanIf_Cfg.h"
#include "SecOC_Cfg.h"

const PduR_RouteType PduR_Routes[4U] =
{
    { PDUR_SOURCE_SECOC_TX, SECOC_TX_PDU_SENSOR, CANIF_TX_PDU_SECURED, PDUR_DEST_CANIF },      /* Secured frame to the CAN interface */
    { PDUR_SOURCE_SECOC_RX, SECOC_RX_PDU_SENSOR, CANIF_TX_PDU_GATEWAY, PDUR_DEST_CANIF },    /* Verified frame leaves as a gateway frame */
    { PDUR_SOURCE_CANIF_RX, CANIF_RX_PDU_SECURED, SECOC_RX_PDU_SENSOR, PDUR_DEST_SECOC },            /* Received secured frame to SecOC */
    { PDUR_SOURCE_CANIF_TX, CANIF_TX_PDU_SECURED, SECOC_TX_PDU_SENSOR, PDUR_DEST_SECOC }       /* Secured frame confirmed to SecOC */
};

const PduR_ConfigType PduR_Configuration =
{
    4U,
    PduR_Routes
};
