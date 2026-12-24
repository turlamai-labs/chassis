/**
 * @file PduR_Stub.c
 * @module Test
 * @brief Simulation of the upper layer and of time for the host tests.
 * @description
 *   Plays the upper layer of the transport layer: offers a receive buffer
 *   of a given size, provides transmit data, records the indications and
 *   confirmations. Also drives the simulated time: every main function
 *   period it confirms the frames the CAN interface accepted and then
 *   calls CanTp_MainFunction.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "PduR_Stub.h"
#include "CanTp.h"
#include "ComStack_Types.h"

#define PDUR_STUB_MAX_RECORDS        (16U)
#define PDUR_STUB_PERIOD_MS          (10U)

static const unsigned char * TxSource;
static unsigned int TxSourceLength;
static unsigned int TxSourceOffset;
static unsigned char * RxBuffer;
static unsigned int RxBufferCapacity;
static unsigned int RxBufferUsed;
static int RefuseReception;
static int FailCopyTx;
static int FailNextConfirmation;

static PduR_Stub_Indication RxRecords[PDUR_STUB_MAX_RECORDS];
static unsigned int RxRecordCount;
static PduR_Stub_Indication TxRecords[PDUR_STUB_MAX_RECORDS];
static unsigned int TxRecordCount;

static unsigned int PendingConfirmations[PDUR_STUB_MAX_RECORDS];
static unsigned int PendingConfirmationCount;

static void copyBytes(unsigned char * to, const unsigned char * from, unsigned int length)
{
    unsigned int index;

    for (index = 0U; index < length; index++)
    {
        to[index] = from[index];
    }
}

void PduR_Stub_Reset(void)
{
    unsigned int index;

    TxSource = 0;
    TxSourceLength = 0U;
    TxSourceOffset = 0U;
    RxBuffer = 0;
    RxBufferCapacity = 0U;
    RxBufferUsed = 0U;
    RefuseReception = 0;
    FailCopyTx = 0;
    FailNextConfirmation = 0;
    RxRecordCount = 0U;
    TxRecordCount = 0U;
    PendingConfirmationCount = 0U;
    for (index = 0U; index < PDUR_STUB_MAX_RECORDS; index++)
    {
        RxRecords[index].Valid = 0;
        TxRecords[index].Valid = 0;
    }
}

void PduR_Stub_SetTxSource(const unsigned char * data, unsigned int length)
{
    TxSource = data;
    TxSourceLength = length;
    TxSourceOffset = 0U;
}

void PduR_Stub_SetRxBuffer(unsigned char * buffer, unsigned int capacity)
{
    RxBuffer = buffer;
    RxBufferCapacity = capacity;
    RxBufferUsed = 0U;
}

void PduR_Stub_RefuseReception(int refuse)
{
    RefuseReception = refuse;
}

void PduR_Stub_FailCopyTx(int fail)
{
    FailCopyTx = fail;
}

unsigned int PduR_Stub_RxLength(void)
{
    return RxBufferUsed;
}

unsigned int PduR_Stub_RxIndicationCount(void)
{
    return RxRecordCount;
}

PduR_Stub_Indication PduR_Stub_RxIndication(unsigned int index)
{
    return (index < PDUR_STUB_MAX_RECORDS) ? RxRecords[index] : RxRecords[0];
}

unsigned int PduR_Stub_TxConfirmationCount(void)
{
    return TxRecordCount;
}

PduR_Stub_Indication PduR_Stub_TxConfirmation(unsigned int index)
{
    return (index < PDUR_STUB_MAX_RECORDS) ? TxRecords[index] : TxRecords[0];
}

void PduR_Stub_NotePendingConfirmation(unsigned int canIfTxPduId)
{
    if (PendingConfirmationCount < PDUR_STUB_MAX_RECORDS)
    {
        PendingConfirmations[PendingConfirmationCount] = canIfTxPduId;
        PendingConfirmationCount++;
    }
}

void PduR_Stub_FailNextConfirmation(int fail)
{
    FailNextConfirmation = fail;
}

void PduR_Stub_Run(unsigned int milliseconds)
{
    unsigned int cycles = (milliseconds + PDUR_STUB_PERIOD_MS - 1U) / PDUR_STUB_PERIOD_MS;
    unsigned int cycle;
    unsigned int index;

    for (cycle = 0U; cycle < cycles; cycle++)
    {
        for (index = 0U; index < PendingConfirmationCount; index++)
        {
            CanTp_TxConfirmation((PduIdType)PendingConfirmations[index], (FailNextConfirmation != 0) ? E_NOT_OK : E_OK);
        }
        PendingConfirmationCount = 0U;
        FailNextConfirmation = 0;
        CanTp_MainFunction();
    }
}

/* Upper layer services called by the transport layer. */
BufReq_ReturnType PduR_CanTpStartOfReception(PduIdType id, const PduInfoType * info, RetryType result, PduLengthType * availablePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    unsigned int space;

    (void)id;
    (void)result;
    if (RefuseReception != 0)
    {
        answer = BUFREQ_NOT_OK;
    }
    else if ((RxBuffer == 0) || (info->SduLength > RxBufferCapacity - RxBufferUsed))
    {
        answer = BUFREQ_OVFL;
    }
    else
    {
        space = RxBufferCapacity - RxBufferUsed - (unsigned int)info->SduLength;
        *availablePtr = (PduLengthType)space;
        answer = (space == 0U) ? BUFREQ_BUSY : BUFREQ_OK;
    }
    return answer;
}

BufReq_ReturnType PduR_CanTpCopyRxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    unsigned int space;

    (void)id;
    *resultPtr = TP_NORETRY;
    if (RxBuffer != 0)
    {
        space = RxBufferCapacity - RxBufferUsed;
        if (info->SduLength <= space)
        {
            copyBytes(&RxBuffer[RxBufferUsed], info->SduDataPtr, (unsigned int)info->SduLength);
            RxBufferUsed += (unsigned int)info->SduLength;
            answer = (RxBufferUsed == RxBufferCapacity) ? BUFREQ_BUSY : BUFREQ_OK;
        }
        else
        {
            answer = BUFREQ_OVFL;
        }
    }
    return answer;
}

void PduR_CanTpRxIndication(PduIdType id, Std_ReturnType result)
{
    if (RxRecordCount < PDUR_STUB_MAX_RECORDS)
    {
        RxRecords[RxRecordCount].Valid = 1;
        RxRecords[RxRecordCount].SduId = (unsigned int)id;
        RxRecords[RxRecordCount].Result = (int)result;
        RxRecordCount++;
    }
}

BufReq_ReturnType PduR_CanTpCopyTxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr, PduLengthType * availablePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    unsigned int remaining;

    (void)id;
    *resultPtr = TP_NORETRY;
    *availablePtr = 0U;
    if (FailCopyTx != 0)
    {
        answer = BUFREQ_NOT_OK;
    }
    else if ((TxSource != 0) && (info->SduLength <= TxSourceLength - TxSourceOffset))
    {
        copyBytes(info->SduDataPtr, &TxSource[TxSourceOffset], (unsigned int)info->SduLength);
        TxSourceOffset += (unsigned int)info->SduLength;
        remaining = TxSourceLength - TxSourceOffset;
        *availablePtr = (PduLengthType)remaining;
        answer = (remaining == 0U) ? BUFREQ_BUSY : BUFREQ_OK;
    }
    return answer;
}

void PduR_CanTpTxConfirmation(PduIdType id, Std_ReturnType result)
{
    if (TxRecordCount < PDUR_STUB_MAX_RECORDS)
    {
        TxRecords[TxRecordCount].Valid = 1;
        TxRecords[TxRecordCount].SduId = (unsigned int)id;
        TxRecords[TxRecordCount].Result = (int)result;
        TxRecordCount++;
    }
}
