/**
 * @file CanTp_Cfg.c
 * @module CanTp
 * @brief Configuration data of the transport layer used by the host tests.
 * @description
 *   One diagnostic channel with the structure casting generates for a
 *   real ECU: the receive and transmit N-SDUs, the channel parameters and
 *   the top level configuration. Identifiers of the CAN interface are
 *   symbolic so that the table reads like the communication matrix.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "CanTp.h"
#include "CanTp_Cfg.h"

/* Frames of the CAN interface. */
#define CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL      (0U)
#define CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL      (1U)
#define CANIF_TX_PDU_DIAG_RESPONSE          (2U)

/* N-SDUs of the transport layer. */
#define CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL          (0U)
#define CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL          (1U)
#define CANTP_TX_SDU_DIAG_RESPONSE          (0U)

/* N-SDUs the ECU receives. */
const CanTp_RxNPduType CanTp_RxSdus[CANTP_RX_SDU_COUNT] =
{
    {
        CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL,         /* Identifier towards PduR */
        CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL,     /* Frame of the CAN interface */
        0U,                             /* Channel */
        CANTP_PHYSICAL,                 /* Addressing */
        0U,                             /* Address byte, unused */
        8U                              /* Padded frame length */
    },
    {
        CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL,
        CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL,
        0U,
        CANTP_FUNCTIONAL,
        0U,
        8U
    }
};

/* N-SDUs the ECU sends. */
const CanTp_TxNPduType CanTp_TxSdus[CANTP_TX_SDU_COUNT] =
{
    {
        CANTP_TX_SDU_DIAG_RESPONSE,
        CANIF_TX_PDU_DIAG_RESPONSE,
        0U,
        CANTP_PHYSICAL,
        0U,
        8U
    }
};

/* Channels. */
const CanTp_ChannelType CanTp_Channels[CANTP_CHANNEL_COUNT] =
{
    {
        CANTP_SEND_RECEIVE,            /* Direction */
        CANTP_NORMAL_ADDRESSING,       /* Addressing format */
        CANTP_TX_SDU_DIAG_RESPONSE,        /* N-SDU of flow control frames */
        2U,                            /* Accepted and sent FC.WAIT frames */
        5U,                            /* STmin announced in FC frames, ms */
        2U,                            /* Block size announced in FC frames */
        100U,                          /* N_As, ms */
        100U,                          /* N_Ar, ms */
        1000U,                         /* N_Bs, ms */
        1000U                          /* N_Cr, ms */
    }
};

/* Top level configuration. */
const CanTp_ConfigType CanTp_Configuration =
{
    10U,                               /* Main function period, ms */
    0xAAU,                             /* Padding byte */
    CANTP_CHANNEL_COUNT,
    CANTP_RX_SDU_COUNT,
    CANTP_TX_SDU_COUNT,
    CanTp_Channels,
    CanTp_RxSdus,
    CanTp_TxSdus
};
