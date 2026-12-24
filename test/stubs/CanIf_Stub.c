/**
 * @file CanIf_Stub.c
 * @module Test
 * @brief Simulation of the CAN interface for the host tests.
 * @description
 *   Records the frames the transport layer sends and lets a test deliver
 *   received frames and transmit confirmations. The confirmations are
 *   given by the test driver in PduR_Stub.c when the simulated time
 *   advances, one per main function cycle.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "CanIf_Stub.h"
#include "PduR_Stub.h"
#include "CanTp.h"

#define CANIF_STUB_MAX_FRAMES        (64U)

static CanIf_Stub_Frame Frames[CANIF_STUB_MAX_FRAMES];
static unsigned int FrameCount;
static unsigned int CancelRequests;
static int RejectTransmit;

void CanIf_Stub_Reset(void)
{
    unsigned int index;

    for (index = 0U; index < CANIF_STUB_MAX_FRAMES; index++)
    {
        Frames[index].Valid = 0U;
        Frames[index].CanIfTxPduId = 0U;
        Frames[index].Length = 0U;
    }
    FrameCount = 0U;
    CancelRequests = 0U;
    RejectTransmit = 0;
}

unsigned int CanIf_Stub_TransmitCount(void)
{
    return FrameCount;
}

unsigned int CanIf_Stub_CancelCount(void)
{
    return CancelRequests;
}

const CanIf_Stub_Frame * CanIf_Stub_GetFrame(unsigned int index)
{
    return (index < CANIF_STUB_MAX_FRAMES) ? &Frames[index] : &Frames[0];
}

void CanIf_Stub_Deliver(unsigned int canIfRxPduId, const unsigned char * data, unsigned int length)
{
    PduInfoType info;
    unsigned char buffer[64];
    unsigned int index;

    for (index = 0U; index < length; index++)
    {
        buffer[index] = data[index];
    }
    info.SduDataPtr = buffer;
    info.SduLength = length;
    CanTp_RxIndication((PduIdType)canIfRxPduId, &info);
}

void CanIf_Stub_RejectTransmit(int rejected)
{
    RejectTransmit = rejected;
}

/* Lower layer service called by the transport layer. */
Std_ReturnType CanIf_Transmit(PduIdType TxPduId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType result = E_NOT_OK;
    unsigned int index;

    if ((RejectTransmit == 0) && (FrameCount < CANIF_STUB_MAX_FRAMES))
    {
        Frames[FrameCount].Valid = 1U;
        Frames[FrameCount].CanIfTxPduId = (unsigned int)TxPduId;
        for (index = 0U; (index < PduInfoPtr->SduLength) && (index < 64U); index++)
        {
            Frames[FrameCount].Data[index] = PduInfoPtr->SduDataPtr[index];
        }
        Frames[FrameCount].Length = (unsigned int)PduInfoPtr->SduLength;
        FrameCount++;
        PduR_Stub_NotePendingConfirmation((PduIdType)TxPduId);
        result = E_OK;
    }
    return result;
}

/* Lower layer service called by the transport layer. */
Std_ReturnType CanIf_CancelTransmit(PduIdType TxPduId)
{
    (void)TxPduId;
    CancelRequests++;
    return E_OK;
}
