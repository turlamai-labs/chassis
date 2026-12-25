/**
 * @file DoIP.c
 * @module DoIP
 * @brief Implementation of the DoIP server.
 * @description Reassembly of the messages of every connection, the
 *   services of ISO 13400-2 on UDP and TCP, the timers of the connections
 *   and the path of the diagnostic messages to and from Dcm.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define DOIP_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Dcm.h"
#include "PduR.h"
#include "SoAd.h"
#include "DoIP.h"
#include "DoIP_Cfg.h"

#ifndef DOIP_DEV_ERROR_DETECT
#define DOIP_DEV_ERROR_DETECT STD_OFF
#endif

/* State of one TCP connection of the server. */
typedef struct
{
    DoIP_ConnStateType State;
    uint16 TesterAddr;                /* Logical address of the tester, 0 when not activated. */
    uint16 TimerMs;                  /* Initial inactivity, general inactivity or alive check time. */
    uint16 RxLen;                    /* Bytes of the message being reassembled. */
    uint8 Rx[DOIP_HEADER_LEN + 4U + DOIP_MAX_DIAG_LEN_CFG];
} DoIP_ConnType;

/* Configuration in use. NULL_PTR while the module is not initialized. */
static const DoIP_ConfigType * DoIP_Config = NULL_PTR;

/* Connections of the TCP group, the listening socket excluded. */
static DoIP_ConnType DoIP_Conns[DOIP_MAX_CONNS_CFG];

/* Connection the last diagnostic message came from; answers leave there. */
static SoAd_SwConnIdType DoIP_ActiveConn = SOAD_INVALID_SW_CONN;

/**
 * @brief Report a development error.
 * @param[in] ServiceId Service that failed.
 * @param[in] Error Error code.
 * @return void
 */
static void DoIP_ReportError(uint8 ServiceId, uint8 Error)
{
#if (DOIP_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError(DOIP_MODULE_ID, 0U, ServiceId, Error);
#else
    (void)ServiceId;
    (void)Error;
#endif
}

/**
 * @brief Read a 16-bit value in network byte order.
 * @param[in] Bytes Bytes to read. Must not be NULL_PTR.
 * @return The value.
 */
static uint16 DoIP_Get16(const uint8 * Bytes)
{
    return (uint16)(((uint16)Bytes[0] << 8) | (uint16)Bytes[1]);
}

/**
 * @brief Read a 32-bit value in network byte order.
 * @param[in] Bytes Bytes to read. Must not be NULL_PTR.
 * @return The value.
 */
static uint32 DoIP_Get32(const uint8 * Bytes)
{
    return (((uint32)Bytes[0] << 24) | ((uint32)Bytes[1] << 16) | ((uint32)Bytes[2] << 8) | (uint32)Bytes[3]);
}

/**
 * @brief Write a 16-bit value in network byte order.
 * @param[out] Bytes Where to write. Must not be NULL_PTR.
 * @param[in] Value The value.
 * @return void
 */
static void DoIP_Put16(uint8 * Bytes, uint16 Value)
{
    Bytes[0] = (uint8)(Value >> 8);
    Bytes[1] = (uint8)Value;
}

/**
 * @brief Write a 32-bit value in network byte order.
 * @param[out] Bytes Where to write. Must not be NULL_PTR.
 * @param[in] Value The value.
 * @return void
 */
static void DoIP_Put32(uint8 * Bytes, uint32 Value)
{
    Bytes[0] = (uint8)(Value >> 24);
    Bytes[1] = (uint8)(Value >> 16);
    Bytes[2] = (uint8)(Value >> 8);
    Bytes[3] = (uint8)Value;
}

/**
 * @brief Copy bytes.
 * @param[out] Dst Destination. Must not be NULL_PTR.
 * @param[in] Src Source. Must not be NULL_PTR.
 * @param[in] Length Number of bytes.
 * @return void
 */
static void DoIP_Copy(uint8 * Dst, const uint8 * Src, uint16 Length)
{
    uint16 Index;

    for (Index = 0U; Index < Length; Index++)
    {
        Dst[Index] = Src[Index];
    }
}

/**
 * @brief Build a message in the transmit buffer and send it.
 * @param[in] SwConnId Connection the message leaves on.
 * @param[in] PayloadType Payload type of the message.
 * @param[in] Payload Payload; may be NULL_PTR when Length is 0.
 * @param[in] Length Number of payload bytes.
 * @return E_OK when SoAd took the message, E_NOT_OK otherwise.
 */
static Std_ReturnType DoIP_Send(SoAd_SwConnIdType SwConnId, uint16 PayloadType, const uint8 * Payload, uint16 Length)
{
    Std_ReturnType Result = E_NOT_OK;
    uint8 * Buf = DoIP_Config->DoIPTxBuffer;

    if (Length > (uint16)(DoIP_Config->DoIPTxBufferSize - DOIP_HEADER_LEN))
    {
        DoIP_ReportError(0x00U, DOIP_E_STATE);
    }
    else
    {
        Buf[0] = DOIP_PROTOCOL_VERSION;
        Buf[1] = (uint8)(0xFFU - DOIP_PROTOCOL_VERSION);
        DoIP_Put16(&Buf[2], PayloadType);
        DoIP_Put32(&Buf[4], (uint32)Length);
        if ((Payload != NULL_PTR) && (Length > 0U))
        {
            DoIP_Copy(&Buf[DOIP_HEADER_LEN], Payload, Length);
        }
        PduInfoType Info;

        Info.SduDataPtr = Buf;
        Info.SduLength = (PduLengthType)(DOIP_HEADER_LEN + Length);
        Result = SoAd_IfTransmit(SwConnId, &Info);
    }
    return Result;
}

/**
 * @brief Send the generic header negative acknowledgement.
 * @param[in] SwConnId Connection the rejected message arrived on.
 * @param[in] Header Header of the rejected message. Must not be NULL_PTR.
 * @param[in] Code Code of the acknowledgement.
 * @return void
 */
static void DoIP_SendNack(SoAd_SwConnIdType SwConnId, const uint8 * Header, uint8 Code)
{
    uint8 Payload[9U];

    Payload[0] = Code;
    Payload[1] = Header[0];
    Payload[2] = Header[1];
    Payload[3] = Header[2];
    Payload[4] = Header[3];
    Payload[5] = Header[4];
    Payload[6] = Header[5];
    Payload[7] = Header[6];
    Payload[8] = Header[7];
    (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_GENERIC_NACK, Payload, 9U);
}

/**
 * @brief Send the negative acknowledgement of a diagnostic message.
 * @param[in] SwConnId Connection the rejected message arrived on.
 * @param[in] Source Logical address of the sender.
 * @param[in] Code Code of the acknowledgement.
 * @return void
 */
static void DoIP_SendDiagNack(SoAd_SwConnIdType SwConnId, uint16 Source, uint8 Code)
{
    uint8 Payload[7U];

    DoIP_Put16(&Payload[0], Source);
    DoIP_Put16(&Payload[2], DoIP_Config->DoIPEntityLogicalAddress);
    Payload[4] = Code;
    Payload[5] = 0U;
    Payload[6] = 0U;
    (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_DIAG_NEG_ACK, Payload, 7U);
}

/**
 * @brief Check the generic header of a message.
 * @param[in] Header Header to check. Must not be NULL_PTR.
 * @return E_OK when the header is well formed, E_NOT_OK otherwise.
 */
static Std_ReturnType DoIP_CheckHeader(const uint8 * Header)
{
    Std_ReturnType Result = E_NOT_OK;

    if ((Header[0] == DOIP_PROTOCOL_VERSION) && (Header[1] == (uint8)(0xFFU - DOIP_PROTOCOL_VERSION)))
    {
        Result = E_OK;
    }
    return Result;
}

/**
 * @brief Close a connection of the server.
 * @param[in] Index Index of the connection.
 * @return void
 */
static void DoIP_Close(uint8 Index)
{
    (void)SoAd_Close((SoAd_SwConnIdType)((uint16)DoIP_Config->DoIPTcpListenConn + 1U + (uint16)Index), STD_TRUE);
    DoIP_Conns[Index].State = DOIP_CONN_IDLE;
    DoIP_Conns[Index].TesterAddr = 0U;
    if (DoIP_ActiveConn == (SoAd_SwConnIdType)((uint16)DoIP_Config->DoIPTcpListenConn + 1U + (uint16)Index))
    {
        DoIP_ActiveConn = SOAD_INVALID_SW_CONN;
    }
}

/**
 * @brief Answer a vehicle identification request with the announcement.
 * @param[in] SwConnId UDP connection the request arrived on.
 * @return void
 */
static void DoIP_Announce(SoAd_SwConnIdType SwConnId)
{
    uint8 Payload[DOIP_VIN_LEN + 16U];
    uint16 Index;

    for (Index = 0U; Index < DOIP_VIN_LEN; Index++)
    {
        Payload[Index] = DoIP_Config->DoIPVIN[Index];
    }
    DoIP_Put16(&Payload[DOIP_VIN_LEN], DoIP_Config->DoIPEntityLogicalAddress);
    for (Index = 0U; Index < DOIP_EID_LEN; Index++)
    {
        Payload[DOIP_VIN_LEN + 2U + Index] = DoIP_Config->DoIPEID[Index];
        Payload[DOIP_VIN_LEN + 8U + Index] = DoIP_Config->DoIPGID[Index];
    }
    Payload[DOIP_VIN_LEN + 14U] = DOIP_FURTHER_ACTION_NONE;
    Payload[DOIP_VIN_LEN + 15U] = DOIP_VIN_GID_SYNCED;
    (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_VEH_ANNOUNCE, Payload, (uint16)(DOIP_VIN_LEN + 16U));
}

/**
 * @brief Handle a message that arrived over UDP.
 * @param[in] SwConnId Connection the message arrived on.
 * @param[in] Msg Complete message with header. Must not be NULL_PTR.
 * @return void
 */
static void DoIP_ProcessUdp(SoAd_SwConnIdType SwConnId, const uint8 * Msg)
{
    uint16 Type = DoIP_Get16(&Msg[2]);

    if (DoIP_CheckHeader(Msg) != E_OK)
    {
        DoIP_SendNack(SwConnId, Msg, DOIP_NACK_INCORRECT_FORMAT);
    }
    else if ((Type == DOIP_PAYLOAD_VEH_ID_REQ) || (Type == DOIP_PAYLOAD_VEH_ID_REQ + 2U))
    {
        /* Vehicle identification request with the VIN or with the EID: both announce the entity. */
        DoIP_Announce(SwConnId);
    }
    else
    {
        DoIP_SendNack(SwConnId, Msg, DOIP_NACK_UNSUPPORTED_TYPE);
    }
}

/**
 * @brief Count the connections with an activated routing.
 * @return The number of registered connections.
 */
static uint8 DoIP_RegisteredCount(void)
{
    uint8 Count = 0U;
    uint8 Index;

    for (Index = 0U; Index < DOIP_MAX_CONNS_CFG; Index++)
    {
        if (DoIP_Conns[Index].State != DOIP_CONN_IDLE)
        {
            Count++;
        }
    }
    return Count;
}

/**
 * @brief Check whether a tester may activate routing.
 * @param[in] Tester Logical address of the tester.
 * @return STD_TRUE when the tester is allowed.
 */
static boolean DoIP_TesterAllowed(uint16 Tester)
{
    boolean Allowed = STD_TRUE;
    uint8 Index;

    if (DoIP_Config->DoIPAllowedTesters != NULL_PTR)
    {
        Allowed = STD_FALSE;
        for (Index = 0U; (Index < DoIP_Config->DoIPAllowedTesterCount) && (Allowed == STD_FALSE); Index++)
        {
            if (DoIP_Config->DoIPAllowedTesters[Index] == Tester)
            {
                Allowed = STD_TRUE;
            }
        }
    }
    return Allowed;
}

/**
 * @brief Check whether a tester is already registered on another connection.
 * @param[in] Tester Logical address of the tester.
 * @param[in] Index Connection the request arrived on.
 * @return STD_TRUE when another connection is registered with that tester.
 */
static boolean DoIP_TesterRegistered(uint16 Tester, uint8 Index)
{
    boolean Found = STD_FALSE;
    uint8 Other;

    for (Other = 0U; (Other < DOIP_MAX_CONNS_CFG) && (Found == STD_FALSE); Other++)
    {
        if ((Other != Index) && (DoIP_Conns[Other].State != DOIP_CONN_IDLE) &&
            (DoIP_Conns[Other].TesterAddr == Tester))
        {
            Found = STD_TRUE;
        }
    }
    return Found;
}

/**
 * @brief Handle a routing activation request.
 * @param[in] Index Index of the TCP connection.
 * @param[in] SwConnId Connection the message arrived on.
 * @param[in] Msg Complete message. Must not be NULL_PTR.
 * @param[in] Length Payload length of the message.
 * @return void
 */
static void DoIP_ProcessActivation(uint8 Index, SoAd_SwConnIdType SwConnId, const uint8 * Msg, uint32 Length)
{
    uint16 Tester = DoIP_Get16(&Msg[DOIP_HEADER_LEN]);
    uint8 Type = Msg[DOIP_HEADER_LEN + 2U];
    uint8 Code = DOIP_ROUTE_SUCCESS;
    uint8 Payload[9U];

    if ((Length != 7U) && (Length != 11U))
    {
        DoIP_SendNack(SwConnId, Msg, DOIP_NACK_INVALID_LENGTH);
    }
    else
    {
        boolean Close = STD_FALSE;

        if (Type != 0x00U)
        {
            Code = DOIP_ROUTE_UNSUPPORTED_TYPE;
            Close = STD_TRUE;
        }
        else if (DoIP_TesterAllowed(Tester) == STD_FALSE)
        {
            Code = DOIP_ROUTE_SOURCE_UNKNOWN;
            Close = STD_TRUE;
        }
        else if (DoIP_Conns[Index].State != DOIP_CONN_INIT)
        {
            /* An activated socket only confirms its own registration; another source is refused. */
            if (DoIP_Conns[Index].TesterAddr != Tester)
            {
                Code = DOIP_ROUTE_SA_MISMATCH;
                Close = STD_TRUE;
            }
        }
        else if (DoIP_TesterRegistered(Tester, Index) != STD_FALSE)
        {
            Code = DOIP_ROUTE_SA_ALREADY_ACTIVE;
            Close = STD_TRUE;
        }
        else if (DoIP_RegisteredCount() >= DOIP_MAX_CONNS_CFG)
        {
            Code = DOIP_ROUTE_NO_FREE_SOCKET;
            Close = STD_TRUE;
        }
        else
        {
            DoIP_Conns[Index].State = DOIP_CONN_REGISTERED;
            DoIP_Conns[Index].TesterAddr = Tester;
        }
        DoIP_Put16(&Payload[0], Tester);
        DoIP_Put16(&Payload[2], DoIP_Config->DoIPEntityLogicalAddress);
        Payload[4] = Code;
        Payload[5] = 0U;
        Payload[6] = 0U;
        Payload[7] = 0U;
        Payload[8] = 0U;
        (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_ROUTE_ACT_RES, Payload, 9U);
        if (Close != STD_FALSE)
        {
            DoIP_Close(Index);
        }
    }
}

/**
 * @brief Hand a diagnostic message to Dcm.
 * @param[in] Index Index of the TCP connection.
 * @param[in] SwConnId Connection the message arrived on.
 * @param[in] Msg Complete message. Must not be NULL_PTR.
 * @param[in] Length Payload length of the message.
 * @return void
 */
static void DoIP_ProcessDiag(uint8 Index, SoAd_SwConnIdType SwConnId, const uint8 * Msg, uint32 Length)
{
    uint16 Source = DoIP_Get16(&Msg[DOIP_HEADER_LEN]);
    uint16 Target = DoIP_Get16(&Msg[DOIP_HEADER_LEN + 2U]);
    uint32 DataLen = Length - 4U;
    uint8 Ack[5U];

    if (DoIP_Conns[Index].State != DOIP_CONN_REGISTERED)
    {
        DoIP_SendNack(SwConnId, Msg, DOIP_NACK_ROUTE_ACT_REQUIRED);
    }
    else if (Source != DoIP_Conns[Index].TesterAddr)
    {
        DoIP_SendDiagNack(SwConnId, Source, DOIP_DIAG_NACK_INVALID_SOURCE);
    }
    else if (Target != DoIP_Config->DoIPEntityLogicalAddress)
    {
        DoIP_SendDiagNack(SwConnId, Source, DOIP_DIAG_NACK_UNKNOWN_TARGET);
    }
    else if (DataLen > (uint32)DoIP_Config->DoIPMaxDiagLength)
    {
        DoIP_SendDiagNack(SwConnId, Source, DOIP_DIAG_NACK_TOO_LARGE);
    }
    else
    {
        PduInfoType Info;
        RetryType Retry;
        PduLengthType Available = 0U;
        BufReq_ReturnType BufResult;

        DoIP_Put16(&Ack[0], Source);
        DoIP_Put16(&Ack[2], DoIP_Config->DoIPEntityLogicalAddress);
        Ack[4] = 0x00U; /* Acknowledgement code: the message was accepted. */
        (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_DIAG_POS_ACK, Ack, 5U);
        Info.SduDataPtr = (uint8 *)&Msg[DOIP_HEADER_LEN + 4U];
        Info.SduLength = (PduLengthType)DataLen;
        BufResult = PduR_DoIPStartOfReception(DoIP_Config->DoIPRxPduId, &Info, TP_NORETRY, &Available);
        if (BufResult == BUFREQ_OK)
        {
            BufResult = PduR_DoIPCopyRxData(DoIP_Config->DoIPRxPduId, &Info, &Retry);
        }
        if (BufResult == BUFREQ_OK)
        {
            PduR_DoIPRxIndication(DoIP_Config->DoIPRxPduId, E_OK);
            DoIP_ActiveConn = SwConnId;
        }
        else
        {
            PduR_DoIPRxIndication(DoIP_Config->DoIPRxPduId, E_NOT_OK);
            DoIP_SendDiagNack(SwConnId, Source, DOIP_DIAG_NACK_OUT_OF_MEMORY);
        }
    }
}

/**
 * @brief Handle a complete message that arrived over TCP.
 * @param[in] Index Index of the TCP connection.
 * @param[in] SwConnId Connection the message arrived on.
 * @param[in] Msg Complete message. Must not be NULL_PTR.
 * @param[in] Length Payload length of the message.
 * @return void
 */
static void DoIP_ProcessTcp(uint8 Index, SoAd_SwConnIdType SwConnId, const uint8 * Msg, uint32 Length)
{
    uint16 Type = DoIP_Get16(&Msg[2]);
    uint8 Payload[8U];

    if (DoIP_CheckHeader(Msg) != E_OK)
    {
        DoIP_SendNack(SwConnId, Msg, DOIP_NACK_INCORRECT_FORMAT);
    }
    else
    {
        /* Any well formed message keeps the connection alive. */
        if (DoIP_Conns[Index].State == DOIP_CONN_ALIVE_CHECK)
        {
            DoIP_Conns[Index].State = DOIP_CONN_REGISTERED;
        }
        DoIP_Conns[Index].TimerMs = 0U;
        switch (Type)
        {
            case DOIP_PAYLOAD_ROUTE_ACT_REQ:
                DoIP_ProcessActivation(Index, SwConnId, Msg, Length);
                break;
            case DOIP_PAYLOAD_DIAG_MSG:
                DoIP_ProcessDiag(Index, SwConnId, Msg, Length);
                break;
            case DOIP_PAYLOAD_ALIVE_REQ:
                DoIP_Put16(&Payload[0], DoIP_Get16(&Msg[DOIP_HEADER_LEN]));
                DoIP_Put16(&Payload[2], DoIP_Config->DoIPEntityLogicalAddress);
                (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_ALIVE_RES, Payload, 4U);
                break;
            case DOIP_PAYLOAD_ALIVE_RES:
                /* The answer to the alive check of the server: the connection stays. */
                break;
            case DOIP_PAYLOAD_POWER_MODE_REQ:
                Payload[0] = (Dcm_GetActiveSession() == DCM_SESSION_DEFAULT) ? 0x01U : 0x00U;
                (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_POWER_MODE_RES, Payload, 1U);
                break;
            case DOIP_PAYLOAD_ENTITY_STATUS_REQ:
                Payload[0] = 0x00U; /* Node type: DoIP node. */
                Payload[1] = (uint8)(DoIP_Config->DoIPTcpConnCount - 1U);
                Payload[2] = (uint8)DoIP_RegisteredCount();
                (void)DoIP_Send(SwConnId, DOIP_PAYLOAD_ENTITY_STATUS_RES, Payload, 3U);
                break;
            default:
                DoIP_SendNack(SwConnId, Msg, DOIP_NACK_UNSUPPORTED_TYPE);
                break;
        }
    }
}

/**
 * @brief Feed the reassembly of a connection and process complete messages.
 * @param[in] Index Index of the TCP connection.
 * @param[in] DataPtr Received bytes. Must not be NULL_PTR.
 * @param[in] Length Number of bytes.
 * @return void
 */
static void DoIP_Reassemble(uint8 Index, const uint8 * DataPtr, uint16 Length)
{
    SoAd_SwConnIdType SwConnId = (SoAd_SwConnIdType)((uint16)DoIP_Config->DoIPTcpListenConn + 1U + (uint16)Index);
    uint16 Offset = 0U;

    while (Offset < Length)
    {
        uint32 Total;
        uint32 PayloadLen;
        uint16 Take;

        if (DoIP_Conns[Index].RxLen < DOIP_HEADER_LEN)
        {
            Take = (uint16)(DOIP_HEADER_LEN - DoIP_Conns[Index].RxLen);
            if (Take > (Length - Offset))
            {
                Take = (uint16)(Length - Offset);
            }
            DoIP_Copy(&DoIP_Conns[Index].Rx[DoIP_Conns[Index].RxLen], &DataPtr[Offset], Take);
            DoIP_Conns[Index].RxLen = (uint16)(DoIP_Conns[Index].RxLen + Take);
            Offset = (uint16)(Offset + Take);
            if (DoIP_Conns[Index].RxLen < DOIP_HEADER_LEN)
            {
                break;
            }
        }
        /* The header is complete: check it before the payload is collected. */
        if (DoIP_CheckHeader(DoIP_Conns[Index].Rx) != E_OK)
        {
            DoIP_SendNack(SwConnId, DoIP_Conns[Index].Rx, DOIP_NACK_INCORRECT_FORMAT);
            DoIP_Close(Index);
            break;
        }
        PayloadLen = DoIP_Get32(&DoIP_Conns[Index].Rx[4]);
        Total = DOIP_HEADER_LEN + PayloadLen;
        if (Total > (uint32)sizeof(DoIP_Conns[Index].Rx))
        {
            DoIP_SendNack(SwConnId, DoIP_Conns[Index].Rx, DOIP_NACK_MESSAGE_TOO_LARGE);
            DoIP_Close(Index);
            break;
        }
        Take = (uint16)(Total - DoIP_Conns[Index].RxLen);
        if (Take > (uint16)(Length - Offset))
        {
            Take = (uint16)(Length - Offset);
        }
        if (Take > 0U)
        {
            DoIP_Copy(&DoIP_Conns[Index].Rx[DoIP_Conns[Index].RxLen], &DataPtr[Offset], Take);
            DoIP_Conns[Index].RxLen = (uint16)(DoIP_Conns[Index].RxLen + Take);
            Offset = (uint16)(Offset + Take);
        }
        if (DoIP_Conns[Index].RxLen == (uint16)Total)
        {
            DoIP_ProcessTcp(Index, SwConnId, DoIP_Conns[Index].Rx, PayloadLen);
            DoIP_Conns[Index].RxLen = 0U;
        }
    }
}

/* ======================================================================== */

Std_ReturnType DoIP_Init(const DoIP_ConfigType * ConfigPtr)
{
    Std_ReturnType Result = E_NOT_OK;
    uint8 Index;

    for (Index = 0U; Index < DOIP_MAX_CONNS_CFG; Index++)
    {
        DoIP_Conns[Index].State = DOIP_CONN_IDLE;
        DoIP_Conns[Index].TesterAddr = 0U;
        DoIP_Conns[Index].TimerMs = 0U;
        DoIP_Conns[Index].RxLen = 0U;
    }
    DoIP_ActiveConn = SOAD_INVALID_SW_CONN;
    DoIP_Config = NULL_PTR;

    if (ConfigPtr == NULL_PTR)
    {
        DoIP_ReportError(0x01U, DOIP_E_PARAM_POINTER);
    }
    else if ((ConfigPtr->DoIPTxBuffer == NULL_PTR) ||
             (ConfigPtr->DoIPTxBufferSize < (uint16)(DOIP_HEADER_LEN + 4U + ConfigPtr->DoIPMaxDiagLength)))
    {
        DoIP_ReportError(0x01U, DOIP_E_PARAM_POINTER);
    }
    else
    {
        DoIP_Config = ConfigPtr;
        Result = E_OK;
    }
    return Result;
}

void DoIP_MainFunction(uint16 ElapsedMs)
{
    uint8 Index;

    if (DoIP_Config == NULL_PTR)
    {
        DoIP_ReportError(0x02U, DOIP_E_UNINIT);
    }
    else
    {
        for (Index = 0U; Index < DOIP_MAX_CONNS_CFG; Index++)
        {
            DoIP_ConnType * Conn = &DoIP_Conns[Index];

            if (Conn->State != DOIP_CONN_IDLE)
            {
                if ((uint32)Conn->TimerMs + (uint32)ElapsedMs > 0xFFFFU)
                {
                    Conn->TimerMs = 0xFFFFU;
                }
                else
                {
                    Conn->TimerMs = (uint16)(Conn->TimerMs + ElapsedMs);
                }
                if ((Conn->State == DOIP_CONN_INIT) && (Conn->TimerMs >= DoIP_Config->DoIPInitialInactivityMs))
                {
                    /* No routing activation in time: the socket is released. */
                    DoIP_Close(Index);
                }
                else if ((Conn->State == DOIP_CONN_REGISTERED) && (Conn->TimerMs >= DoIP_Config->DoIPGeneralInactivityMs))
                {
                    uint8 Payload[4U];

                    DoIP_Put16(&Payload[0], Conn->TesterAddr);
                    DoIP_Put16(&Payload[2], DoIP_Config->DoIPEntityLogicalAddress);
                    (void)DoIP_Send((SoAd_SwConnIdType)((uint16)DoIP_Config->DoIPTcpListenConn + 1U + (uint16)Index),
                                    DOIP_PAYLOAD_ALIVE_REQ, Payload, 4U);
                    Conn->State = DOIP_CONN_ALIVE_CHECK;
                    Conn->TimerMs = 0U;
                }
                else if ((Conn->State == DOIP_CONN_ALIVE_CHECK) && (Conn->TimerMs >= DoIP_Config->DoIPAliveCheckMs))
                {
                    DoIP_Close(Index);
                }
                else
                {
                    /* Nothing to do for this connection in this cycle. */
                }
            }
        }
    }
}

void DoIP_RxIndication(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr)
{
    if (DoIP_Config == NULL_PTR)
    {
        DoIP_ReportError(0x03U, DOIP_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        DoIP_ReportError(0x03U, DOIP_E_PARAM_POINTER);
    }
    else if (SwConnId == DoIP_Config->DoIPUdpConn)
    {
        if (PduInfoPtr->SduLength >= DOIP_HEADER_LEN)
        {
            DoIP_ProcessUdp(SwConnId, PduInfoPtr->SduDataPtr);
        }
    }
    else if ((SwConnId > DoIP_Config->DoIPTcpListenConn) &&
             (SwConnId < (SoAd_SwConnIdType)((uint16)DoIP_Config->DoIPTcpListenConn + (uint16)DoIP_Config->DoIPTcpConnCount)))
    {
        uint8 Index = (uint8)(SwConnId - DoIP_Config->DoIPTcpListenConn - 1U);

        if (Index < DOIP_MAX_CONNS_CFG)
        {
            if (DoIP_Conns[Index].State == DOIP_CONN_IDLE)
            {
                /* First bytes on a fresh socket: the routing activation timer starts. */
                DoIP_Conns[Index].State = DOIP_CONN_INIT;
                DoIP_Conns[Index].TimerMs = 0U;
                DoIP_Conns[Index].RxLen = 0U;
            }
            DoIP_Reassemble(Index, PduInfoPtr->SduDataPtr, (uint16)PduInfoPtr->SduLength);
        }
    }
    else
    {
        DoIP_ReportError(0x03U, DOIP_E_INVALID_CONN);
    }
}

void DoIP_ConnClosed(SoAd_SwConnIdType SwConnId)
{
    if (DoIP_Config != NULL_PTR)
    {
        if ((SwConnId > DoIP_Config->DoIPTcpListenConn) &&
            (SwConnId < (SoAd_SwConnIdType)((uint16)DoIP_Config->DoIPTcpListenConn + (uint16)DoIP_Config->DoIPTcpConnCount)))
        {
            uint8 Index = (uint8)(SwConnId - DoIP_Config->DoIPTcpListenConn - 1U);

            if (Index < DOIP_MAX_CONNS_CFG)
            {
                DoIP_Conns[Index].State = DOIP_CONN_IDLE;
                DoIP_Conns[Index].TesterAddr = 0U;
                DoIP_Conns[Index].RxLen = 0U;
            }
            if (DoIP_ActiveConn == SwConnId)
            {
                DoIP_ActiveConn = SOAD_INVALID_SW_CONN;
            }
        }
    }
}

Std_ReturnType DoIP_Transmit(PduIdType DoIPTxPduId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType Result = E_NOT_OK;

    if (DoIP_Config == NULL_PTR)
    {
        DoIP_ReportError(0x05U, DOIP_E_UNINIT);
    }
    else if ((DoIPTxPduId != DoIP_Config->DoIPTxPduId) || (PduInfoPtr == NULL_PTR))
    {
        DoIP_ReportError(0x05U, (DoIPTxPduId != DoIP_Config->DoIPTxPduId) ? DOIP_E_INVALID_ID : DOIP_E_PARAM_POINTER);
    }
    else if (DoIP_ActiveConn == SOAD_INVALID_SW_CONN)
    {
        DoIP_ReportError(0x05U, DOIP_E_STATE);
    }
    else
    {
        uint32 Total = DOIP_HEADER_LEN + 4U + (uint32)PduInfoPtr->SduLength;
        uint8 * Buf = DoIP_Config->DoIPTxBuffer;
        uint8 Index = (uint8)(DoIP_ActiveConn - DoIP_Config->DoIPTcpListenConn - 1U);

        if (Total > (uint32)DoIP_Config->DoIPTxBufferSize)
        {
            DoIP_ReportError(0x05U, DOIP_E_STATE);
        }
        else
        {
            PduInfoType Chunk;
            RetryType Retry;
            PduLengthType Available = 0U;
            BufReq_ReturnType BufResult = BUFREQ_OK;
            uint32 Offset = 0U;

            Buf[0] = DOIP_PROTOCOL_VERSION;
            Buf[1] = (uint8)(0xFFU - DOIP_PROTOCOL_VERSION);
            DoIP_Put16(&Buf[2], DOIP_PAYLOAD_DIAG_MSG);
            DoIP_Put32(&Buf[4], 4U + (uint32)PduInfoPtr->SduLength);
            DoIP_Put16(&Buf[DOIP_HEADER_LEN], DoIP_Config->DoIPEntityLogicalAddress);
            DoIP_Put16(&Buf[DOIP_HEADER_LEN + 2U], DoIP_Conns[Index].TesterAddr);
            while ((Offset < (uint32)PduInfoPtr->SduLength) && (BufResult == BUFREQ_OK))
            {
                Chunk.SduDataPtr = &Buf[DOIP_HEADER_LEN + 4U + Offset];
                Chunk.SduLength = (PduLengthType)((uint32)PduInfoPtr->SduLength - Offset);
                BufResult = PduR_DoIPCopyTxData(DoIPTxPduId, &Chunk, &Retry, &Available);
                Offset += Chunk.SduLength;
            }
            /* Dcm answers BUFREQ_BUSY once the whole answer is copied; that is the end, not an error. */
            if ((BufResult == BUFREQ_OK) || (BufResult == BUFREQ_BUSY))
            {
                PduInfoType Msg;

                Msg.SduDataPtr = Buf;
                Msg.SduLength = (PduLengthType)Total;
                Result = SoAd_IfTransmit(DoIP_ActiveConn, &Msg);
            }
            else
            {
                Result = E_NOT_OK;
            }
            PduR_DoIPTxConfirmation(DoIPTxPduId, (Result == E_OK) ? E_OK : E_NOT_OK);
        }
    }
    return Result;
}

Std_ReturnType DoIP_GetConnState(SoAd_SwConnIdType SwConnId, DoIP_ConnStateType * StatePtr)
{
    Std_ReturnType Result = E_NOT_OK;

    if (DoIP_Config == NULL_PTR)
    {
        DoIP_ReportError(0x06U, DOIP_E_UNINIT);
    }
    else if ((SwConnId <= DoIP_Config->DoIPTcpListenConn) ||
             (SwConnId >= (SoAd_SwConnIdType)((uint16)DoIP_Config->DoIPTcpListenConn + (uint16)DoIP_Config->DoIPTcpConnCount)))
    {
        DoIP_ReportError(0x06U, DOIP_E_INVALID_CONN);
    }
    else if (StatePtr == NULL_PTR)
    {
        DoIP_ReportError(0x06U, DOIP_E_PARAM_POINTER);
    }
    else
    {
        uint8 Index = (uint8)(SwConnId - DoIP_Config->DoIPTcpListenConn - 1U);

        *StatePtr = (Index < DOIP_MAX_CONNS_CFG) ? DoIP_Conns[Index].State : DOIP_CONN_IDLE;
        Result = E_OK;
    }
    return Result;
}

#define DOIP_STOP_SEC_CODE
#include "MemMap.h"
