/**
 * @file PduR_Stub.h
 * @module Test
 * @brief Simulation of the upper layer (PduR) and of time for the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef TEST_PDUR_STUB_H
#define TEST_PDUR_STUB_H

#include "Std_Types.h"
#include "ComStack_Types.h"

/** Result of the last reception reported to the upper layer. */
typedef struct
{
    int Valid;
    unsigned int SduId;
    int Result;
} PduR_Stub_Indication;

/**
 * @brief Forget everything recorded and reset the configuration knobs.
 */
void PduR_Stub_Reset(void);

/**
 * @brief Set the data a transmission pulls from the upper layer.
 * @param[in] data Message data.
 * @param[in] length Message length.
 */
void PduR_Stub_SetTxSource(const unsigned char * data, unsigned int length);

/**
 * @brief Set the buffer the upper layer offers for a reception and its size.
 * @param[in] buffer Buffer.
 * @param[in] capacity Capacity in bytes.
 */
void PduR_Stub_SetRxBuffer(unsigned char * buffer, unsigned int capacity);

/**
 * @brief Let the upper layer refuse every reception.
 * @param[in] refuse Non-zero to refuse.
 */
void PduR_Stub_RefuseReception(int refuse);

/**
 * @brief Make the upper layer fail the copy of transmit data.
 * @param[in] fail Non-zero to fail.
 */
void PduR_Stub_FailCopyTx(int fail);

/**
 * @brief Bytes copied into the receive buffer so far.
 * @return Number of bytes.
 */
unsigned int PduR_Stub_RxLength(void);

/**
 * @brief Number of receptions reported since the reset.
 * @return Number of indications.
 */
unsigned int PduR_Stub_RxIndicationCount(void);

/**
 * @brief Result of a reported reception.
 * @param[in] index Index of the indication.
 * @return The reported S-SDU identifier and result.
 */
PduR_Stub_Indication PduR_Stub_RxIndication(unsigned int index);

/**
 * @brief Number of transmissions reported since the reset.
 * @return Number of confirmations.
 */
unsigned int PduR_Stub_TxConfirmationCount(void);

/**
 * @brief Result of a reported transmission.
 * @param[in] index Index of the confirmation.
 * @return The reported S-SDU identifier and result.
 */
PduR_Stub_Indication PduR_Stub_TxConfirmation(unsigned int index);

/**
 * @brief Confirm a frame the CAN interface accepted.
 * @param[in] canIfTxPduId Identifier of the frame.
 */
void PduR_Stub_NotePendingConfirmation(unsigned int canIfTxPduId);

/**
 * @brief Advance the simulated time.
 * @param[in] milliseconds Time to advance. Each main function period the
 *            pending transmit confirmations are given first, then
 *            CanTp_MainFunction is called.
 */
void PduR_Stub_Run(unsigned int milliseconds);

/**
 * @brief Let the next transmit confirmations fail.
 * @param[in] fail Non-zero to fail.
 */
void PduR_Stub_FailNextConfirmation(int fail);

/* Upper layer services the transport layer calls; implemented here. */
BufReq_ReturnType PduR_CanTpStartOfReception(PduIdType id, const PduInfoType * info, RetryType result, PduLengthType * availablePtr);
BufReq_ReturnType PduR_CanTpCopyRxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr);
void PduR_CanTpRxIndication(PduIdType id, Std_ReturnType result);
BufReq_ReturnType PduR_CanTpCopyTxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr, PduLengthType * availablePtr);
void PduR_CanTpTxConfirmation(PduIdType id, Std_ReturnType result);

#endif /* TEST_PDUR_STUB_H */
