/**
 * @file SecOC_Cfg.c
 * @module SecOC
 * @brief SecOC configuration of the SecOC test program.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#include "SecOC.h"
#include "SecOC_Cfg.h"

const SecOC_TxPduConfigType SecOC_TxPdus[SECOC_TX_PDU_COUNT] =
{
    {
        SECOC_TX_PDU_SENSOR,            /* Authentic I-PDU towards the upper layer */
        SECOC_SECURED_PDU_SENSOR,       /* Secured I-PDU towards PduR */
        8U,                             /* Longest authentic I-PDU */
        0x0102U,                        /* Data identifier */
        0U,                             /* Crypto key slot */
        2U,                             /* Low bytes of the freshness value */
        8U                              /* Bytes of the authenticator */
    }
};

const SecOC_RxPduConfigType SecOC_RxPdus[SECOC_RX_PDU_COUNT] =
{
    {
        SECOC_RX_PDU_SENSOR,            /* Secured I-PDU towards PduR */
        SECOC_AUTHENTIC_PDU_SENSOR,     /* Authentic I-PDU towards PduR */
        8U,                             /* Longest authentic I-PDU */
        0x0102U,                        /* Data identifier */
        0U,                             /* Crypto key slot */
        2U,                             /* Low bytes of the freshness value */
        8U                              /* Bytes of the authenticator */
    }
};

const SecOC_ConfigType SecOC_Configuration =
{
    SECOC_TX_PDU_COUNT,
    SECOC_RX_PDU_COUNT,
    SecOC_TxPdus,
    SecOC_RxPdus
};
