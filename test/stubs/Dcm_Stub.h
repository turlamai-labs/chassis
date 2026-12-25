/**
 *
 * @file Dcm_Stub.h
 * @module Test
 * @brief Simulation of the diagnostic manager and of time for the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */#ifndef TEST_DCM_STUB_H
#define TEST_DCM_STUB_H

#include "Std_Types.h"
#include "ComStack_Types.h"

/** Result of the last reception reported to the upper layer. */
typedef struct
{
    int Valid;
    unsigned int SduId;
    int Result;
} Dcm_Stub_Indication;

/**
 * @brief Forget everything recorded and reset the configuration knobs.
 */
void Dcm_Stub_Reset(void);

/**
 * @brief Set the data a transmission pulls from the upper layer.
 * @param[in] data Message data.
 * @param[in] length Message length.
 */
void Dcm_Stub_SetTxSource(const unsigned char * data, unsigned int length);

/**
 * @brief Set the buffer the upper layer offers for a reception and its size.
 * @param[in] buffer Buffer.
 * @param[in] capacity Capacity in bytes.
 */
void Dcm_Stub_SetRxBuffer(unsigned char * buffer, unsigned int capacity);

/**
 * @brief Let the upper layer refuse every reception.
 * @param[in] refuse Non-zero to refuse.
 */
void Dcm_Stub_RefuseReception(int refuse);

/**
 * @brief Make the upper layer fail the copy of transmit data.
 * @param[in] fail Non-zero to fail.
 */
void Dcm_Stub_FailCopyTx(int fail);

/**
 * @brief Bytes copied into the receive buffer so far.
 * @return Number of bytes.
 */
unsigned int Dcm_Stub_RxLength(void);

/**
 * @brief Number of receptions reported since the reset.
 * @return Number of indications.
 */
unsigned int Dcm_Stub_RxIndicationCount(void);

/**
 * @brief Result of a reported reception.
 * @param[in] index Index of the indication.
 * @return The reported S-SDU identifier and result.
 */
Dcm_Stub_Indication Dcm_Stub_RxIndication(unsigned int index);

/**
 * @brief Number of transmissions reported since the reset.
 * @return Number of confirmations.
 */
unsigned int Dcm_Stub_TxConfirmationCount(void);

/**
 * @brief Result of a reported transmission.
 * @param[in] index Index of the confirmation.
 * @return The reported S-SDU identifier and result.
 */
Dcm_Stub_Indication Dcm_Stub_TxConfirmation(unsigned int index);

/**
 * @brief Advance the simulated time.
 * @param[in] milliseconds Time to advance. Each main function period the
 *            frames the stack queued are confirmed first, then
 *            CanTp_MainFunction is called.
 */
void Dcm_Stub_Run(unsigned int milliseconds);

/* Services of the diagnostic manager called through the PDU router; implemented here. */

BufReq_ReturnType Dcm_StartOfReception(PduIdType id, const PduInfoType * info, RetryType result, PduLengthType * availablePtr);
BufReq_ReturnType Dcm_CopyRxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr);
void Dcm_TpRxIndication(PduIdType id, Std_ReturnType result);
BufReq_ReturnType Dcm_CopyTxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr, PduLengthType * availablePtr);
void Dcm_TxConfirmation(PduIdType id, Std_ReturnType result);

#endif /* TEST_DCM_STUB_H */
