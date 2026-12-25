/**
 * @file SecOC_Cfg.h
 * @module SecOC
 * @brief SecOC configuration of the SecOC test program: one transmit PDU and one
 *        receive PDU with a 2-byte freshness value and an 8-byte authenticator.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#ifndef SECOC_CFG_H
#include "SecOC.h"

#define SECOC_CFG_H

#include "Std_Types.h"

#define SECOC_DEV_ERROR_DETECT        (STD_ON)

#define SECOC_TX_PDU_COUNT            (1U)
#define SECOC_RX_PDU_COUNT            (1U)
#define SECOC_TX_BUFFER_SIZE          (22U)   /* 8 payload bytes, freshness value, authenticator, MAC prefix. */
#define SECOC_RX_BUFFER_SIZE          (14U)   /* MAC prefix and 8 payload bytes. */

#define SECOC_TX_PDU_SENSOR            (1U)    /* Identifier the upper layer uses. */
#define SECOC_SECURED_PDU_SENSOR       (0U)    /* Identifier towards PduR. */
#define SECOC_RX_PDU_SENSOR            (0U)    /* Identifier towards PduR. */
#define SECOC_AUTHENTIC_PDU_SENSOR      (0U)    /* Identifier towards PduR. */

/* Configuration of the module, defined in SecOC_Cfg.c. */
extern const SecOC_ConfigType SecOC_Configuration;

#endif /* SECOC_CFG_H */
