/**
 * @file Dcm_Dsl.c
 * @module Dcm
 * @brief Diagnostic session layer: sessions, security, buffers and timing.
 * @description
 *   Owns the state of the diagnostic manager: the active session and
 *   security level, the receive buffer of every protocol row and the one
 *   transmit buffer. The PDU router calls the reception, copy and
 *   confirmation services of this file; Dcm_MainFunction hands a complete
 *   request to the service layer (Dcm_Dsp.c) and starts the transmission
 *   of the response. The S3 time returns the ECU to the default session
 *   when the tester stops requesting.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define DCM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "PduR.h"
#include "Dcm.h"
#include "Dcm_Cbk.h"
#include "Dcm_Cfg.h"
#include "Dcm_Internal.h"

/* Development error detection is on unless the configuration switches it off. */
#ifndef DCM_DEV_ERROR_DETECT
#define DCM_DEV_ERROR_DETECT                (STD_ON)
#endif

/* Period of Dcm_MainFunction in milliseconds when the configuration does not state it. */
#ifndef DCM_MAIN_FUNCTION_PERIOD_MS
#define DCM_MAIN_FUNCTION_PERIOD_MS         (10U)
#endif

/* Service identifiers towards Det. */
#define DCM_SID_INIT                  (0x01U)
#define DCM_SID_MAIN_FUNCTION         (0x02U)
#define DCM_SID_START_OF_RECEPTION    (0x03U)
#define DCM_SID_COPY_RX_DATA          (0x04U)
#define DCM_SID_TP_RX_INDICATION      (0x05U)
#define DCM_SID_COPY_TX_DATA          (0x06U)
#define DCM_SID_TX_CONFIRMATION       (0x07U)

uint8 Dcm_Session = DCM_SESSION_DEFAULT;
uint8 Dcm_Security = 0U;
uint8 Dcm_WrongKeys = 0U;
uint8 Dcm_SeedLevel = 0U;
uint8 Dcm_DownloadActive = 0U;
uint32 Dcm_DownloadAddress = 0U;
uint32 Dcm_DownloadSize = 0U;
uint32 Dcm_DownloadTransferred = 0U;
uint8 Dcm_DownloadBlockCounter = 0U;
uint8 Dcm_AuthPending = 0U;
uint8 Dcm_AuthChallenge[CRYPTO_SHA256_DIGEST_SIZE] = {0U};
/** Largest data part of one block: the smallest receive buffer less the counter and the proof. */
uint16 Dcm_DownloadMaxBlockSize = 0U;

static const Dcm_ConfigType * Dcm_Config = NULL_PTR;
static boolean Dcm_Initialized = STD_FALSE;

/* The protocol row whose buffer holds the request being handled. */
static const Dcm_ProtocolRowType * Dcm_ActiveRow = NULL_PTR;
static boolean Dcm_RequestReady = STD_FALSE;
static uint32 Dcm_RequestLength = 0U;

static boolean Dcm_Transmitting = STD_FALSE;
static uint32 Dcm_ResponseLength = 0U;
static uint32 Dcm_ResponseOffset = 0U;

/* A reset requested by service 0x11, executed after the response. */
static boolean Dcm_ResetPending = STD_FALSE;
static uint8 Dcm_PendingResetType = 0U;

/* Time counters, both in periods of Dcm_MainFunction. */
static uint16 Dcm_S3Remaining = 0U;
static uint16 Dcm_P2Remaining = 0U;

/**
 * @brief Report a development error to the default error tracer.
 * @param[in] apiId Service identifier of the calling function (DCM_SID_*).
 * @param[in] errorId Error code (DCM_E_*).
 */
static void Dcm_reportDetError(uint8 apiId, uint8 errorId)
{
#if (DCM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)DCM_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Switch the session and reset what the previous session allowed.
 * @param[in] session New session.
 * @return void
 */
void Dcm_DslEnterSession(uint8 session)
{
    Dcm_Session = session;
    Dcm_Security = 0U;
    Dcm_WrongKeys = 0U;
    Dcm_SeedLevel = 0U;
    Dcm_DownloadActive = 0U;
    Dcm_AuthPending = 0U;
    Dcm_DslRestartS3();
    Dcm_Cbk_SessionChanged(session);
}

const Dcm_SessionRowType * Dcm_DslFindSession(uint8 Session)
{
    const Dcm_SessionRowType * found = NULL_PTR;
    uint8 index;

    for (index = 0U; index < Dcm_Config->DcmSessionRowCount; index++)
    {
        if (Dcm_Config->DcmSessionRows[index].DcmSessionId == Session)
        {
            found = &Dcm_Config->DcmSessionRows[index];
        }
    }
    return found;
}

const Dcm_SecurityRowType * Dcm_DslFindSecurity(uint8 Level)
{
    const Dcm_SecurityRowType * found = NULL_PTR;
    uint8 index;

    for (index = 0U; index < Dcm_Config->DcmSecurityRowCount; index++)
    {
        if (Dcm_Config->DcmSecurityRows[index].DcmLevel == Level)
        {
            found = &Dcm_Config->DcmSecurityRows[index];
        }
    }
    return found;
}

const Dcm_ConfigType * Dcm_DslConfig(void)
{
    return Dcm_Config;
}

void Dcm_DslRestartS3(void)
{
    Dcm_S3Remaining = (uint16)(Dcm_Config->DcmS3ServerMs / DCM_MAIN_FUNCTION_PERIOD_MS);
}

void Dcm_DslRequestReset(uint8 ResetType)
{
    Dcm_ResetPending = STD_TRUE;
    Dcm_PendingResetType = ResetType;
}

/**
 * @brief Find the protocol row of a receive or transmit PDU.
 * @param[in] pduId PDU identifier.
 * @param[in] transmit Match the transmit PDU instead of the receive PDU.
 * @return The row or NULL_PTR.
 */
static const Dcm_ProtocolRowType * Dcm_findRow(PduIdType pduId, boolean transmit)
{
    const Dcm_ProtocolRowType * found = NULL_PTR;
    uint8 index;

    for (index = 0U; index < Dcm_Config->DcmProtocolRowCount; index++)
    {
        const Dcm_ProtocolRowType * row = &Dcm_Config->DcmProtocolRows[index];

        if ((transmit && (row->DcmTxPduId == pduId)) || (!transmit && (row->DcmRxPduId == pduId)))
        {
            found = row;
        }
    }
    return found;
}

/**
 * @brief Start the transmission of the response in the transmit buffer.
 * @return void
 */
static void Dcm_startTransmission(void)
{
    PduInfoType info;
    const PduIdType txPduId = (Dcm_ActiveRow != NULL_PTR) ? Dcm_ActiveRow->DcmTxPduId : 0U;

    info.SduDataPtr = NULL_PTR;
    info.SduLength = (PduLengthType)Dcm_ResponseLength;
    /* The transport layer copies the data inside the transmit call: the flag must be set first. */
    Dcm_Transmitting = STD_TRUE;
    if (PduR_DcmTransmit(txPduId, &info) != E_OK)
    {
        Dcm_Transmitting = STD_FALSE;
        Dcm_reportDetError(DCM_SID_MAIN_FUNCTION, DCM_E_TX_FAILED);
        Dcm_ResponseLength = 0U;
    }
    Dcm_ResponseOffset = 0U;
}

void Dcm_Init(const Dcm_ConfigType * ConfigPtr)
{
    uint8 index;

    if (ConfigPtr == NULL_PTR)
    {
        Dcm_reportDetError(DCM_SID_INIT, DCM_E_PARAM_POINTER);
    }
    else if ((ConfigPtr->DcmTxBufferSize == 0U) || (ConfigPtr->DcmTxBuffer == NULL_PTR)
             || (ConfigPtr->DcmProtocolRowCount == 0U) || (ConfigPtr->DcmS3ServerMs == 0U)
             || (ConfigPtr->DcmDownloadProtection > DCM_DOWNLOAD_PROTECTION_SIGNATURE)
             || ((ConfigPtr->DcmDownloadProtection == DCM_DOWNLOAD_PROTECTION_CMAC)
                 && ((ConfigPtr->DcmDownloadMacLength == 0U) || (ConfigPtr->DcmDownloadMacLength > 16U)))
             || ((ConfigPtr->DcmDownloadProtection != DCM_DOWNLOAD_PROTECTION_NONE)
                 && (ConfigPtr->DcmDownloadKeyId == 0U))
             || ((ConfigPtr->DcmAuthLevel > 0U)
                 && ((ConfigPtr->DcmAuthCaKeyId == 0U) || (ConfigPtr->DcmAuthTesterKeyId == 0U)
                     || (ConfigPtr->DcmAuthCaKeyId == ConfigPtr->DcmAuthTesterKeyId))))
    {
        Dcm_reportDetError(DCM_SID_INIT, DCM_E_INIT_FAILED);
    }
    else
    {
        Dcm_DownloadMaxBlockSize = 0xFFFFU;
        /* Functional requests never carry a download, so only the physical rows bound the block. */
        for (index = 0U; index < ConfigPtr->DcmProtocolRowCount; index++)
        {
            if ((ConfigPtr->DcmProtocolRows[index].DcmRxBuffer == NULL_PTR)
                || (ConfigPtr->DcmProtocolRows[index].DcmRxBufferSize == 0U))
            {
                Dcm_reportDetError(DCM_SID_INIT, DCM_E_INIT_FAILED);
                return;
            }
            if ((ConfigPtr->DcmProtocolRows[index].DcmFunctional == STD_FALSE)
                && (ConfigPtr->DcmProtocolRows[index].DcmRxBufferSize < (uint16)(3U + Dcm_DspDownloadProofLength(ConfigPtr))))
            {
                Dcm_reportDetError(DCM_SID_INIT, DCM_E_INIT_FAILED);
                return;
            }
            if ((ConfigPtr->DcmProtocolRows[index].DcmFunctional == STD_FALSE)
                && (ConfigPtr->DcmProtocolRows[index].DcmRxBufferSize < Dcm_DownloadMaxBlockSize))
            {
                Dcm_DownloadMaxBlockSize = ConfigPtr->DcmProtocolRows[index].DcmRxBufferSize;
            }
        }
        Dcm_DownloadMaxBlockSize = (uint16)(Dcm_DownloadMaxBlockSize - 2U - Dcm_DspDownloadProofLength(ConfigPtr));
        Dcm_Config = ConfigPtr;
        Dcm_ActiveRow = NULL_PTR;
        Dcm_RequestReady = STD_FALSE;
        Dcm_RequestLength = 0U;
        Dcm_Transmitting = STD_FALSE;
        Dcm_ResponseLength = 0U;
        Dcm_ResponseOffset = 0U;
        Dcm_ResetPending = STD_FALSE;
        Dcm_Initialized = STD_TRUE;
        Dcm_DslEnterSession(DCM_SESSION_DEFAULT);
    }
}

void Dcm_MainFunction(void)
{
    if (Dcm_Initialized)
    {
        /* S3: the tester stopped requesting, the default session returns. */
        if (Dcm_Session != DCM_SESSION_DEFAULT)
        {
            if (Dcm_S3Remaining > 1U)
            {
                Dcm_S3Remaining--;
            }
            else
            {
                Dcm_DslEnterSession(DCM_SESSION_DEFAULT);
            }
        }

        if (Dcm_RequestReady && !Dcm_Transmitting && (Dcm_P2Remaining == 0U))
        {
            uint32 length = 0U;
            uint8 nrc;

            nrc = Dcm_DspProcessRequest(Dcm_ActiveRow->DcmRxBuffer, Dcm_RequestLength, Dcm_ActiveRow->DcmFunctional,
                                        Dcm_Config->DcmTxBuffer, &length, (uint32)Dcm_Config->DcmTxBufferSize);
            Dcm_RequestReady = STD_FALSE;
            Dcm_RequestLength = 0U;
            if (nrc == DCM_NRC_NO_RESPONSE)
            {
                Dcm_ResponseLength = 0U;
                Dcm_ActiveRow = NULL_PTR;
            }
            else if ((nrc == 0U) && (length > 0U))
            {
                Dcm_ResponseLength = length;
                Dcm_startTransmission();
            }
            else if (Dcm_Config->DcmTxBufferSize >= 3U)
            {
                Dcm_Config->DcmTxBuffer[0] = 0x7FU;
                Dcm_Config->DcmTxBuffer[1] = Dcm_ActiveRow->DcmRxBuffer[0];
                Dcm_Config->DcmTxBuffer[2] = nrc;
                Dcm_ResponseLength = 3U;
                Dcm_startTransmission();
            }
            else
            {
                Dcm_ResponseLength = 0U;
                Dcm_ActiveRow = NULL_PTR;
            }
        }
    }
}

uint8 Dcm_GetActiveSession(void)
{
    return Dcm_Session;
}

uint8 Dcm_GetSecurityLevel(void)
{
    return Dcm_Security;
}

BufReq_ReturnType Dcm_StartOfReception(PduIdType DcmRxPduId, const PduInfoType * Info, RetryType Result,
                                       PduLengthType * AvailableBufferSizePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const Dcm_ProtocolRowType * row;

    (void)Result;
    if (!Dcm_Initialized)
    {
        Dcm_reportDetError(DCM_SID_START_OF_RECEPTION, DCM_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (AvailableBufferSizePtr == NULL_PTR))
    {
        Dcm_reportDetError(DCM_SID_START_OF_RECEPTION, DCM_E_PARAM_POINTER);
    }
    else
    {
        row = Dcm_findRow(DcmRxPduId, STD_FALSE);
        if (row == NULL_PTR)
        {
            Dcm_reportDetError(DCM_SID_START_OF_RECEPTION, DCM_E_INVALID_ID);
        }
        else if (Dcm_RequestReady || Dcm_Transmitting || (Dcm_ResponseLength > 0U))
        {
            answer = BUFREQ_BUSY;
        }
        else if (Info->SduLength > (PduLengthType)row->DcmRxBufferSize)
        {
            answer = BUFREQ_OVFL;
        }
        else
        {
            Dcm_ActiveRow = row;
            Dcm_RequestLength = 0U;
            *AvailableBufferSizePtr = (PduLengthType)row->DcmRxBufferSize;
            answer = BUFREQ_OK;
        }
    }
    return answer;
}

BufReq_ReturnType Dcm_CopyRxData(PduIdType DcmRxPduId, const PduInfoType * Info, RetryType * RetryPtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const Dcm_ProtocolRowType * row;

    if (!Dcm_Initialized)
    {
        Dcm_reportDetError(DCM_SID_COPY_RX_DATA, DCM_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (RetryPtr == NULL_PTR))
    {
        Dcm_reportDetError(DCM_SID_COPY_RX_DATA, DCM_E_PARAM_POINTER);
    }
    else if ((Dcm_ActiveRow == NULL_PTR) || (Dcm_ActiveRow->DcmRxPduId != DcmRxPduId))
    {
        Dcm_reportDetError(DCM_SID_COPY_RX_DATA, DCM_E_INVALID_ID);
    }
    else
    {
        row = Dcm_ActiveRow;
        *RetryPtr = TP_NORETRY;
        if ((Dcm_RequestLength + Info->SduLength) <= (PduLengthType)row->DcmRxBufferSize)
        {
            uint32 index;

            for (index = 0U; index < Info->SduLength; index++)
            {
                row->DcmRxBuffer[Dcm_RequestLength + index] = Info->SduDataPtr[index];
            }
            Dcm_RequestLength += Info->SduLength;
            answer = (Dcm_RequestLength == (PduLengthType)row->DcmRxBufferSize) ? BUFREQ_BUSY : BUFREQ_OK;
        }
        else
        {
            answer = BUFREQ_OVFL;
        }
    }
    return answer;
}

void Dcm_TpRxIndication(PduIdType DcmRxPduId, Std_ReturnType Result)
{
    if (!Dcm_Initialized)
    {
        Dcm_reportDetError(DCM_SID_TP_RX_INDICATION, DCM_E_UNINIT);
    }
    else if ((Dcm_ActiveRow != NULL_PTR) && (Dcm_ActiveRow->DcmRxPduId == DcmRxPduId))
    {
        if ((Result == E_OK) && (Dcm_RequestLength > 0U))
        {
            Dcm_RequestReady = STD_TRUE;
            Dcm_DslRestartS3();
        }
        else
        {
            Dcm_RequestLength = 0U;
            Dcm_ActiveRow = NULL_PTR;
        }
    }
    else
    {
        Dcm_reportDetError(DCM_SID_TP_RX_INDICATION, DCM_E_INVALID_ID);
    }
}

BufReq_ReturnType Dcm_CopyTxData(PduIdType DcmTxPduId, const PduInfoType * Info, RetryType * RetryPtr,
                                  PduLengthType * AvailableBufferSizePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;

    if (!Dcm_Initialized)
    {
        Dcm_reportDetError(DCM_SID_COPY_TX_DATA, DCM_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (RetryPtr == NULL_PTR) || (AvailableBufferSizePtr == NULL_PTR))
    {
        Dcm_reportDetError(DCM_SID_COPY_TX_DATA, DCM_E_PARAM_POINTER);
    }
    else if (!Dcm_Transmitting || (Dcm_findRow(DcmTxPduId, STD_TRUE) == NULL_PTR))
    {
        Dcm_reportDetError(DCM_SID_COPY_TX_DATA, DCM_E_INVALID_ID);
    }
    else
    {
        uint32 remaining = Dcm_ResponseLength - Dcm_ResponseOffset;

        *RetryPtr = TP_NORETRY;
        if ((Info->SduLength <= remaining) && (Dcm_ResponseOffset < Dcm_ResponseLength))
        {
            uint32 index;

            for (index = 0U; index < Info->SduLength; index++)
            {
                Info->SduDataPtr[index] = Dcm_Config->DcmTxBuffer[Dcm_ResponseOffset + index];
            }
            Dcm_ResponseOffset += Info->SduLength;
            remaining = Dcm_ResponseLength - Dcm_ResponseOffset;
            *AvailableBufferSizePtr = (PduLengthType)remaining;
            answer = (remaining == 0U) ? BUFREQ_BUSY : BUFREQ_OK;
        }
    }
    return answer;
}

void Dcm_TxConfirmation(PduIdType DcmTxPduId, Std_ReturnType Result)
{
    (void)Result;
    if (!Dcm_Initialized)
    {
        Dcm_reportDetError(DCM_SID_TX_CONFIRMATION, DCM_E_UNINIT);
    }
    else if (Dcm_findRow(DcmTxPduId, STD_TRUE) == NULL_PTR)
    {
        Dcm_reportDetError(DCM_SID_TX_CONFIRMATION, DCM_E_INVALID_ID);
    }
    else
    {
        Dcm_Transmitting = STD_FALSE;
        Dcm_ResponseLength = 0U;
        Dcm_ResponseOffset = 0U;
        Dcm_ActiveRow = NULL_PTR;
        if (Dcm_ResetPending)
        {
            Dcm_ResetPending = STD_FALSE;
            Dcm_Cbk_EcuReset(Dcm_PendingResetType);
        }
    }
}

#define DCM_STOP_SEC_CODE
#include "MemMap.h"
