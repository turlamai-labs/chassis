/**
 * @file SecOC_Types.h
 * @module SecOC
 * @brief Types of the secure onboard communication service.
 * @description
 *   A secured I-PDU carries the authentic I-PDU, the truncated freshness
 *   value and the truncated authenticator, in this order. The freshness
 *   value is a 32-bit counter in big endian order; the authenticator is
 *   the AES-CMAC over the data identifier, the full freshness value and
 *   the authentic I-PDU. The configuration is one table of transmit PDUs
 *   and one table of receive PDUs. The freshness counters of the
 *   transmit PDUs and the last accepted counters of the receive PDUs are
 *   kept by the module itself.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef SECOC_TYPES_H
#define SECOC_TYPES_H

#define SECOC_MODULE_ID                  (0x0027U)

#include "Std_Types.h"
#include "ComStack_Types.h"

#define SECOC_FRESHNESS_VALUE_LENGTH    (4U)   /* Bytes of the full freshness value. */
#define SECOC_FRESHNESS_MAX              (0xFFFFFFFFUL) /* Largest freshness value. */
#define SECOC_AUTH_INFO_MAX              (16U)  /* Longest authenticator: the full CMAC. */
#define SECOC_MAC_PREFIX_LENGTH         (6U)   /* Data identifier and freshness value before the payload. */

/**
 * @brief Result of the last verification of a receive PDU.
 */
typedef enum
{
    SECOC_VERIFICATION_NOT_VERIFIED = 0, /* Nothing was received since SecOC_Init. */
    SECOC_VERIFICATION_SUCCESS,          /* The last secured I-PDU passed the verification. */
    SECOC_VERIFICATION_FAILED            /* The last secured I-PDU was malformed or did not pass. */
} SecOC_VerificationStatusType;

/**
 * @brief Configuration of one secured transmit PDU.
 */
typedef struct
{
    PduIdType SecOCTxPduId;              /* Identifier the upper layer uses in SecOC_IfTransmit. */
    PduIdType SecOCSecuredTxPduId;       /* Identifier the PDU router uses for the secured I-PDU. */
    PduLengthType SecOCAuthPduMaxLength; /* Longest authentic I-PDU accepted from the upper layer. */
    uint16 SecOCDataId;                  /* Data identifier; enters the authenticator. */
    uint8 SecOCKeyId;                    /* Crypto key slot of the authenticator key. */
    uint8 SecOCFreshnessValueLength;     /* Low bytes of the freshness value sent (1..4). */
    uint8 SecOCAuthInfoLength;           /* First bytes of the CMAC sent (4..16, even). */
} SecOC_TxPduConfigType;

/**
 * @brief Configuration of one secured receive PDU.
 */
typedef struct
{
    PduIdType SecOCRxPduId;              /* Identifier the PDU router uses in SecOC_RxIndication. */
    PduIdType SecOCAuthenticRxPduId;      /* Identifier of the authentic I-PDU towards the PDU router. */
    PduLengthType SecOCAuthPduMaxLength; /* Longest authentic I-PDU accepted. */
    uint16 SecOCDataId;                  /* Data identifier; enters the authenticator. */
    uint8 SecOCKeyId;                    /* Crypto key slot of the authenticator key. */
    uint8 SecOCFreshnessValueLength;     /* Low bytes of the freshness value expected (1..4). */
    uint8 SecOCAuthInfoLength;           /* First bytes of the CMAC compared (4..16, even). */
} SecOC_RxPduConfigType;

/**
 * @brief Complete configuration of the service.
 */
typedef struct
{
    uint8 SecOCTxPduCount;               /* Number of entries in SecOCTxPdus. */
    uint8 SecOCRxPduCount;               /* Number of entries in SecOCRxPdus. */
    const SecOC_TxPduConfigType * SecOCTxPdus;
    const SecOC_RxPduConfigType * SecOCRxPdus;
} SecOC_ConfigType;

#endif /* SECOC_TYPES_H */
