/**
 * @file SecOC.h
 * @module SecOC
 * @brief Service interface of the secure onboard communication.
 * @description
 *   The upper layer hands an authentic I-PDU to SecOC_IfTransmit. The
 *   service appends the freshness value and the authenticator and hands
 *   the secured I-PDU to the PDU router (PduR_SecOCTransmit). The PDU
 *   router hands a received secured I-PDU to SecOC_RxIndication; the
 *   service copies it and verifies it in the next SecOC_MainFunction. A
 *   secured I-PDU that passes the verification is handed to the PDU
 *   router as an authentic I-PDU (PduR_SecOCIfRxIndication); one that
 *   fails is dropped and the failure is visible through
 *   SecOC_VerificationStatus.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef SECOC_H
#define SECOC_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "SecOC_Types.h"

#define SECOC_E_UNINIT                   (0x01U)  /* Service called before SecOC_Init. */
#define SECOC_E_PARAM_POINTER            (0x02U)  /* Required pointer is NULL_PTR. */
#define SECOC_E_INVALID_ID               (0x03U)  /* The tables have no entry for the PDU identifier. */
#define SECOC_E_INIT_FAILED              (0x04U)  /* A table has a duplicate key or an impossible value. */
#define SECOC_E_INVALID_LENGTH           (0x05U)  /* The I-PDU does not fit its configured length. */
#define SECOC_E_CRYPTO_FAILURE          (0x06U)  /* The crypto service did not produce a MAC. */

/**
 * @brief Bind the configuration, reset the freshness counters and clear the receive buffers.
 * @param[in] ConfigPtr Configuration of the service.
 * @srs SRS_SecOC_00001
 */
void SecOC_Init(const SecOC_ConfigType * ConfigPtr);

/**
 * @brief Release the configuration; the service refuses every call until the next SecOC_Init.
 * @srs SRS_SecOC_00001
 */
void SecOC_DeInit(void);

/**
 * @brief Secure an authentic I-PDU and hand the secured I-PDU to the PDU router.
 * @param[in] SecOCTxPduId Identifier of the authentic I-PDU (SecOCTxPduId of the table).
 * @param[in] PduInfoPtr The authentic I-PDU.
 * @return E_OK when the PDU router accepted the secured I-PDU, E_NOT_OK otherwise.
 * @srs SRS_SecOC_00002
 */
Std_ReturnType SecOC_IfTransmit(PduIdType SecOCTxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Copy a received secured I-PDU into the receive buffer of its PDU.
 * @param[in] SecOCRxPduId Identifier the PDU router uses for the secured I-PDU.
 * @param[in] PduInfoPtr The secured I-PDU.
 * @srs SRS_SecOC_00003
 */
void SecOC_RxIndication(PduIdType SecOCRxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Note the result of a secured I-PDU transmission; nothing is forwarded yet.
 * @param[in] SecOCTxPduId Identifier of the secured I-PDU (SecOCSecuredTxPduId of the table).
 * @param[in] Result E_OK when the secured I-PDU was sent, E_NOT_OK otherwise.
 * @srs SRS_SecOC_00002
 */
void SecOC_TxConfirmation(PduIdType SecOCTxPduId, Std_ReturnType Result);

/**
 * @brief Verify every received secured I-PDU: the freshness value is rebuilt, the
 *        authenticator is compared in constant time and an authentic I-PDU that
 *        passes is handed to the PDU router.
 * @srs SRS_SecOC_00003 SRS_SecOC_00004
 */
void SecOC_MainFunction(void);

/**
 * @brief Read the result of the last verification of a receive PDU.
 * @param[in] SecOCRxPduId Identifier the PDU router uses for the secured I-PDU.
 * @return The verification status; SECOC_VERIFICATION_NOT_VERIFIED before any reception.
 * @srs SRS_SecOC_00005
 */
SecOC_VerificationStatusType SecOC_VerificationStatus(PduIdType SecOCRxPduId);

#endif /* SECOC_H */
