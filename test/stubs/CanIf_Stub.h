/**
 * @file CanIf_Stub.h
 * @module Test
 * @brief Simulation of the CAN interface for the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef TEST_CANIF_STUB_H
#define TEST_CANIF_STUB_H

#include "Std_Types.h"
#include "ComStack_Types.h"

/** Frame the CAN interface last accepted. */
typedef struct
{
    unsigned int Valid;
    unsigned int CanIfTxPduId;
    unsigned char Data[64];
    unsigned int Length;
} CanIf_Stub_Frame;

/**
 * @brief Forget every recorded frame and reset the counters.
 */
void CanIf_Stub_Reset(void);

/**
 * @brief Number of frames handed to the CAN interface since the reset.
 * @return Number of frames.
 */
unsigned int CanIf_Stub_TransmitCount(void);

/**
 * @brief Number of transmit cancel requests since the reset.
 * @return Number of requests.
 */
unsigned int CanIf_Stub_CancelCount(void);

/**
 * @brief Read the frame with the given index.
 * @param[in] index Index of the frame. Range: 0 to transmit count minus one.
 * @return Pointer to the frame. Valid until the next reset.
 */
const CanIf_Stub_Frame * CanIf_Stub_GetFrame(unsigned int index);

/**
 * @brief Deliver a received frame to the transport layer.
 * @param[in] canIfRxPduId Identifier of the receive frame.
 * @param[in] data Frame data.
 * @param[in] length Data length.
 */
void CanIf_Stub_Deliver(unsigned int canIfRxPduId, const unsigned char * data, unsigned int length);

/**
 * @brief Make the CAN interface reject the next transmit requests.
 * @param[in] rejected Non-zero to reject.
 */
void CanIf_Stub_RejectTransmit(int rejected);

/* Lower layer services the transport layer calls; implemented here. */
Std_ReturnType CanIf_Transmit(PduIdType TxPduId, const PduInfoType * PduInfoPtr);
Std_ReturnType CanIf_CancelTransmit(PduIdType TxPduId);

#endif /* TEST_CANIF_STUB_H */
