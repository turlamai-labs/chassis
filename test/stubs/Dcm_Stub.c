/**
 *
 * @file Dcm_Stub.c
 * @module Test
 * @brief Simulation of the diagnostic manager and of time for the host tests.
 * @description
 *   Plays the upper layer of the transport layer the way the diagnostic
 *   manager does: offers a receive buffer, serves the data of a message to
   send and records the indications and confirmations. Time is advanced
 *   with Dcm_Stub_Run, which confirms the frames the stack queued and
 *   calls CanTp_MainFunction every ten milliseconds.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include "Dcm_Stub.h"
#include "Dcm.h"
#include "CanTp.h"
#include "Can_Host.h"
#include "ComStack_Types.h"

#define DCM_STUB_MAX_RECORDS        (16U)
#define DCM_STUB_PERIOD_MS          (10U)

static const unsigned char * TxSource;
static unsigned int TxSourceLength;
static unsigned int TxSourceOffset;
static unsigned char * RxBuffer;
static unsigned int RxBufferCapacity;
static unsigned int RxBufferUsed;
static int RefuseReception;
static int FailCopyTx;

static Dcm_Stub_Indication RxRecords[DCM_STUB_MAX_RECORDS];
static unsigned int RxRecordCount;
static Dcm_Stub_Indication TxRecords[DCM_STUB_MAX_RECORDS];
static unsigned int TxRecordCount;


static void copyBytes(unsigned char * to, const unsigned char * from, unsigned int length)
{
    unsigned int index;

    for (index = 0U; index < length; index++)
    {
        to[index] = from[index];
    }
}

void Dcm_Stub_Reset(void)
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
    RxRecordCount = 0U;
    TxRecordCount = 0U;
    for (index = 0U; index < DCM_STUB_MAX_RECORDS; index++)
    {
        RxRecords[index].Valid = 0;
        TxRecords[index].Valid = 0;
    }
}

void Dcm_Stub_SetTxSource(const unsigned char * data, unsigned int length)
{
    TxSource = data;
    TxSourceLength = length;
    TxSourceOffset = 0U;
}

void Dcm_Stub_SetRxBuffer(unsigned char * buffer, unsigned int capacity)
{
    RxBuffer = buffer;
    RxBufferCapacity = capacity;
    RxBufferUsed = 0U;
}

void Dcm_Stub_RefuseReception(int refuse)
{
    RefuseReception = refuse;
}

void Dcm_Stub_FailCopyTx(int fail)
{
    FailCopyTx = fail;
}

unsigned int Dcm_Stub_RxLength(void)
{
    return RxBufferUsed;
}

unsigned int Dcm_Stub_RxIndicationCount(void)
{
    return RxRecordCount;
}

Dcm_Stub_Indication Dcm_Stub_RxIndication(unsigned int index)
{
    return (index < DCM_STUB_MAX_RECORDS) ? RxRecords[index] : RxRecords[0];
}

unsigned int Dcm_Stub_TxConfirmationCount(void)
{
    return TxRecordCount;
}

Dcm_Stub_Indication Dcm_Stub_TxConfirmation(unsigned int index)
{
    return (index < DCM_STUB_MAX_RECORDS) ? TxRecords[index] : TxRecords[0];
}



void Dcm_Stub_Run(unsigned int milliseconds)
{
    unsigned int cycles = (milliseconds + DCM_STUB_PERIOD_MS - 1U) / DCM_STUB_PERIOD_MS;
    unsigned int cycle;

    for (cycle = 0U; cycle < cycles; cycle++)
    {
        Can_Host_Process();
        CanTp_MainFunction();
    }
}

/* Services of the diagnostic manager called through the PDU router. */
BufReq_ReturnType Dcm_StartOfReception(PduIdType id, const PduInfoType * info, RetryType result, PduLengthType * availablePtr)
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

BufReq_ReturnType Dcm_CopyRxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr)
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

void Dcm_TpRxIndication(PduIdType id, Std_ReturnType result)
{
    if (RxRecordCount < DCM_STUB_MAX_RECORDS)
    {
        RxRecords[RxRecordCount].Valid = 1;
        RxRecords[RxRecordCount].SduId = (unsigned int)id;
        RxRecords[RxRecordCount].Result = (int)result;
        RxRecordCount++;
    }
}

BufReq_ReturnType Dcm_CopyTxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr, PduLengthType * availablePtr)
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

void Dcm_TxConfirmation(PduIdType id, Std_ReturnType result)
{
    if (TxRecordCount < DCM_STUB_MAX_RECORDS)
    {
        TxRecords[TxRecordCount].Valid = 1;
        TxRecords[TxRecordCount].SduId = (unsigned int)id;
        TxRecords[TxRecordCount].Result = (int)result;
        TxRecordCount++;
    }
}

uint8 Dcm_GetActiveSession(void)
{
    return DCM_SESSION_DEFAULT;
}