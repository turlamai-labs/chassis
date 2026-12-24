/**
 * @file PduR_Cfg.c
 * @module PduR
 * @brief Configuration data of the PDU router used by the host tests.
 * @description
 *   The diagnostic path from the CAN identifier to the diagnostic
 *   manager and back: request frames to the transport layer, received
 *   N-SDUs to the diagnostic manager, the answer the other way round.
 *   One line per route, as casting generates it.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "PduR.h"
#include "PduR_Cfg.h"
#include "CanIf_Cfg.h"
#include "CanTp_Cfg.h"
#include "Dcm_Cfg.h"

/* Routes. */
const PduR_RouteType PduR_Routes[7U] =
{
    { PDUR_SOURCE_CANIF_RX, CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL, CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL, PDUR_DEST_CANTP }, /* Request frame to the transport layer */
    { PDUR_SOURCE_CANIF_RX, CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL, CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL, PDUR_DEST_CANTP }, /* Functional request frame to the transport layer */
    { PDUR_SOURCE_CANIF_TX, CANIF_TX_PDU_DIAG_RESPONSE, CANTP_TX_SDU_DIAG_RESPONSE, PDUR_DEST_CANTP },     /* Answer frame confirmed to the transport layer */
    { PDUR_SOURCE_CANTP_RX, CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL, DCM_RX_SDU_DIAG_REQUEST_PHYSICAL, PDUR_DEST_DCM },         /* Request received to the diagnostic manager */
    { PDUR_SOURCE_CANTP_RX, CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL, DCM_RX_SDU_DIAG_REQUEST_FUNCTIONAL, PDUR_DEST_DCM },         /* Functional request received to the diagnostic manager */
    { PDUR_SOURCE_CANTP_TX, CANTP_TX_SDU_DIAG_RESPONSE, DCM_TX_SDU_DIAG_RESPONSE, PDUR_DEST_DCM },         /* Answer sent to the diagnostic manager */
    { PDUR_SOURCE_DCM_TX, DCM_TX_SDU_DIAG_RESPONSE, CANTP_TX_SDU_DIAG_RESPONSE, PDUR_DEST_CANTP }         /* Answer of the diagnostic manager to the transport layer */
};

/* Top level configuration. */
const PduR_ConfigType PduR_Configuration =
{
    7U,
    PduR_Routes
};
