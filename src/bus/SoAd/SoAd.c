/**
 * @file SoAd.c
 * @module SoAd
 * @brief Implementation of the socket adaptor.
 * @description Sockets of the configuration opened on TcpIp, connections
 *   of the listen groups assigned to accepted sockets, data sent on the
 *   connection the user chose and received data handed to its callback.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define SOAD_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "TcpIp.h"
#include "SoAd.h"
#include "SoAd_Cfg.h"

#ifndef SOAD_DEV_ERROR_DETECT
#define SOAD_DEV_ERROR_DETECT STD_OFF
#endif

/* One connection: a socket of TcpIp and its peer. */
typedef struct
{
    TcpIp_SocketIdType Socket;                /* Socket of TcpIp, TCPIP_INVALID_SOCKET when closed. */
    boolean InUse;                           /* Connection is in use. */
    TcpIp_SockAddrInetType Remote;           /* Peer address; Port 0 when unknown. */
} SoAd_ConnType;

/* Configuration in use. NULL_PTR while the module is not initialized. */
static const SoAd_ConfigType * SoAd_Config = NULL_PTR;

/* Connections of every group, in the order of the configuration. */
static SoAd_ConnType SoAd_Conns[SOAD_MAX_CONNS_CFG];

/* Controller the sockets of the groups run on; every group uses controller 0. */
#define SOAD_CTRL                 (0U)

/**
 * @brief Report a development error.
 * @param[in] ServiceId Service that failed.
 * @param[in] Error Error code.
 * @return void
 */
static void SoAd_ReportError(uint8 ServiceId, uint8 Error)
{
#if (SOAD_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError(SOAD_MODULE_ID, 0U, ServiceId, Error);
#else
    (void)ServiceId;
    (void)Error;
#endif
}

/**
 * @brief Locate a connection by its identifier.
 * @param[in] SwConnId Identifier of the connection.
 * @param[out] GroupPtrPtr Group of the connection. May be NULL_PTR.
 * @return Pointer to the connection, NULL_PTR when the identifier is out of range.
 */
static SoAd_ConnType * SoAd_Find(SoAd_SwConnIdType SwConnId, const SoAd_SocketConnGroupType ** GroupPtrPtr)
{
    SoAd_ConnType * Conn = NULL_PTR;
    uint16 Base = 0U;
    uint8 GroupIdx;

    if (SoAd_Config != NULL_PTR)
    {
        for (GroupIdx = 0U; (GroupIdx < SoAd_Config->SoAdGroupCount) && (Conn == NULL_PTR); GroupIdx++)
        {
            const SoAd_SocketConnGroupType * Group = &SoAd_Config->SoAdGroups[GroupIdx];

            if (SwConnId < (Base + (uint16)Group->SoAdConnCount))
            {
                Conn = &SoAd_Conns[Base + (SwConnId - Base)];
                if (GroupPtrPtr != NULL_PTR)
                {
                    *GroupPtrPtr = Group;
                }
            }
            Base = (uint16)(Base + (uint16)Group->SoAdConnCount);
        }
    }
    return Conn;
}

/**
 * @brief Locate a connection by the socket of TcpIp it owns.
 * @param[in] Socket Socket of TcpIp.
 * @return Pointer to the connection, NULL_PTR when no connection owns the socket.
 */
static SoAd_ConnType * SoAd_FindBySocket(TcpIp_SocketIdType Socket)
{
    SoAd_ConnType * Found = NULL_PTR;
    uint16 Index;

    for (Index = 0U; (Index < SOAD_MAX_CONNS_CFG) && (Found == NULL_PTR); Index++)
    {
        if ((SoAd_Conns[Index].InUse == STD_TRUE) && (SoAd_Conns[Index].Socket == Socket))
        {
            Found = &SoAd_Conns[Index];
        }
    }
    return Found;
}

/**
 * @brief Build the local address of a group.
 * @param[in] Group Group of the connection.
 * @param[out] AddrPtr Local address: any address of the family and the local port.
 * @return void
 */
static void SoAd_LocalAddr(const SoAd_SocketConnGroupType * Group, TcpIp_SockAddrInetType * AddrPtr)
{
    uint8 Index;

    AddrPtr->Domain = Group->SoAdDomain;
    AddrPtr->Port = Group->SoAdLocalPort;
    for (Index = 0U; Index < TCPIP_IP_ADDR_LEN; Index++)
    {
        AddrPtr->Addr[Index] = 0U;
    }
}

/**
 * @brief Build the remote address of a group.
 * @param[in] Group Group of the connection.
 * @param[out] AddrPtr Remote address.
 * @return void
 */
static void SoAd_RemoteAddr(const SoAd_SocketConnGroupType * Group, TcpIp_SockAddrInetType * AddrPtr)
{
    uint8 Index;

    AddrPtr->Domain = Group->SoAdDomain;
    AddrPtr->Port = Group->SoAdRemotePort;
    for (Index = 0U; Index < TCPIP_IP_ADDR_LEN; Index++)
    {
        AddrPtr->Addr[Index] = Group->SoAdRemoteAddr[Index];
    }
}

/**
 * @brief Hand a transmission result to the user.
 * @param[in] SwConnId Connection the data was sent on.
 * @param[in] Result Result of TcpIp.
 * @return void
 */
static void SoAd_Confirm(SoAd_SwConnIdType SwConnId, Std_ReturnType Result)
{
    const SoAd_SocketConnGroupType * Group = NULL_PTR;

    (void)SoAd_Find(SwConnId, &Group);
    if (Group->SoAdTxConfirmation != NULL_PTR)
    {
        Group->SoAdTxConfirmation(SwConnId, Result);
    }
}

/* ======================================================================== */

Std_ReturnType SoAd_Init(const SoAd_ConfigType * ConfigPtr)
{
    Std_ReturnType Result = E_OK;
    uint16 Base = 0U;
    uint8 GroupIdx;
    uint8 ConnIdx;

    for (GroupIdx = 0U; GroupIdx < SOAD_MAX_CONNS_CFG; GroupIdx++)
    {
        SoAd_Conns[GroupIdx].InUse = STD_FALSE;
        SoAd_Conns[GroupIdx].Socket = TCPIP_INVALID_SOCKET;
    }
    SoAd_Config = NULL_PTR;

    if (ConfigPtr == NULL_PTR)
    {
        SoAd_ReportError(0x01U, SOAD_E_PARAM_POINTER);
        Result = E_NOT_OK;
    }
    else
    {
        SoAd_Config = ConfigPtr;
        for (GroupIdx = 0U; (GroupIdx < ConfigPtr->SoAdGroupCount) && (Result == E_OK); GroupIdx++)
        {
            const SoAd_SocketConnGroupType * Group = &ConfigPtr->SoAdGroups[GroupIdx];
            uint8 Open = (Group->SoAdConnType == SOAD_TCP_LISTEN) ? 1U : Group->SoAdConnCount;

            for (ConnIdx = 0U; (ConnIdx < Open) && (Result == E_OK); ConnIdx++)
            {
                TcpIp_SockAddrInetType Local;
                SoAd_ConnType * Conn = &SoAd_Conns[Base + ConnIdx];

                SoAd_LocalAddr(Group, &Local);
                if (TcpIp_Socket(Group->SoAdDomain, (Group->SoAdConnType == SOAD_UDP) ? TCPIP_PROT_UDP : TCPIP_PROT_TCP,
                                 &Conn->Socket) == E_OK)
                {
                    Conn->InUse = STD_TRUE;
                    Conn->Remote.Port = 0U;
                    Result = TcpIp_Bind(Conn->Socket, &Local);
                    if ((Result == E_OK) && (Group->SoAdConnType == SOAD_TCP_LISTEN))
                    {
                        Result = TcpIp_Listen(Conn->Socket, (uint16)(Group->SoAdConnCount - 1U));
                    }
                    if (Result != E_OK)
                    {
                        (void)TcpIp_Close(Conn->Socket, STD_TRUE);
                        Conn->InUse = STD_FALSE;
                        Conn->Socket = TCPIP_INVALID_SOCKET;
                    }
                }
                else
                {
                    Result = E_NOT_OK;
                }
            }
            Base = (uint16)(Base + (uint16)Group->SoAdConnCount);
        }
    }
    return Result;
}

Std_ReturnType SoAd_Connect(SoAd_SwConnIdType SwConnId)
{
    Std_ReturnType Result = E_NOT_OK;
    const SoAd_SocketConnGroupType * Group = NULL_PTR;
    SoAd_ConnType * Conn = SoAd_Find(SwConnId, &Group);
    TcpIp_SockAddrInetType Remote;

    if (Conn == NULL_PTR)
    {
        SoAd_ReportError(0x02U, SOAD_E_INVALID_CONN);
    }
    else if (Group->SoAdConnType != SOAD_TCP_CLIENT)
    {
        SoAd_ReportError(0x02U, SOAD_E_STATE);
    }
    else
    {
        SoAd_RemoteAddr(Group, &Remote);
        Result = TcpIp_Connect(Conn->Socket, &Remote);
    }
    return Result;
}

Std_ReturnType SoAd_Close(SoAd_SwConnIdType SwConnId, boolean Abort)
{
    Std_ReturnType Result = E_NOT_OK;
    SoAd_ConnType * Conn = SoAd_Find(SwConnId, NULL_PTR);

    if (Conn == NULL_PTR)
    {
        SoAd_ReportError(0x03U, SOAD_E_INVALID_CONN);
    }
    else if (Conn->InUse == STD_FALSE)
    {
        SoAd_ReportError(0x03U, SOAD_E_INVALID_CONN);
    }
    else
    {
        Result = TcpIp_Close(Conn->Socket, Abort);
        if (Result == E_OK)
        {
            Conn->InUse = STD_FALSE;
            Conn->Socket = TCPIP_INVALID_SOCKET;
            Conn->Remote.Port = 0U;
        }
    }
    return Result;
}

Std_ReturnType SoAd_IfTransmit(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType Result = E_NOT_OK;
    SoAd_ConnType * Conn = SoAd_Find(SwConnId, NULL_PTR);

    if (SoAd_Config == NULL_PTR)
    {
        SoAd_ReportError(0x04U, SOAD_E_UNINIT);
    }
    else if ((Conn == NULL_PTR) || (Conn->InUse == STD_FALSE))
    {
        SoAd_ReportError(0x04U, SOAD_E_INVALID_CONN);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        SoAd_ReportError(0x04U, SOAD_E_PARAM_POINTER);
    }
    else
    {
        Result = TcpIp_Send(Conn->Socket, PduInfoPtr->SduDataPtr, (uint16)PduInfoPtr->SduLength, NULL_PTR);
        if (Result == E_NOT_OK)
        {
            SoAd_Confirm(SwConnId, E_NOT_OK);
        }
    }
    return Result;
}

Std_ReturnType SoAd_TpTransmit(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr)
{
    return SoAd_IfTransmit(SwConnId, PduInfoPtr);
}

Std_ReturnType SoAd_GetRemoteAddr(SoAd_SwConnIdType SwConnId, TcpIp_SockAddrInetType * RemotePtr)
{
    Std_ReturnType Result = E_NOT_OK;
    const SoAd_SocketConnGroupType * Group = NULL_PTR;
    SoAd_ConnType * Conn = SoAd_Find(SwConnId, &Group);

    if (Conn == NULL_PTR)
    {
        SoAd_ReportError(0x06U, SOAD_E_INVALID_CONN);
    }
    else if (RemotePtr == NULL_PTR)
    {
        SoAd_ReportError(0x06U, SOAD_E_PARAM_POINTER);
    }
    else if (Conn->Remote.Port != 0U)
    {
        *RemotePtr = Conn->Remote;
        Result = E_OK;
    }
    else if ((Group->SoAdRemotePort != 0U) && (Conn->InUse == STD_TRUE))
    {
        SoAd_RemoteAddr(Group, RemotePtr);
        Result = E_OK;
    }
    else
    {
        SoAd_ReportError(0x06U, SOAD_E_STATE);
    }
    return Result;
}

void SoAd_MainFunction(uint8 CtrlIdx)
{
    (void)CtrlIdx;
    /* TcpIp_MainFunction hands the events of the engine to the callbacks below. */
}

void SoAd_TcpConnected(TcpIp_SocketIdType SocketId, const TcpIp_SockAddrInetType * RemotePtr)
{
    SoAd_ConnType * Conn = SoAd_FindBySocket(SocketId);

    if ((Conn != NULL_PTR) && (RemotePtr != NULL_PTR))
    {
        Conn->Remote = *RemotePtr;
    }
}

void SoAd_TcpAccepted(TcpIp_SocketIdType SocketId, TcpIp_SocketIdType AcceptedSocketId,
                      const TcpIp_SockAddrInetType * RemotePtr)
{
    SoAd_ConnType * Listener = SoAd_FindBySocket(SocketId);
    uint16 Index;
    boolean Placed = STD_FALSE;

    if ((Listener != NULL_PTR) && (RemotePtr != NULL_PTR))
    {
        for (Index = (uint16)(Listener - &SoAd_Conns[0]); (Index < SOAD_MAX_CONNS_CFG) && (Placed == STD_FALSE); Index++)
        {
            SoAd_ConnType * Conn = &SoAd_Conns[Index];

            if ((Conn->InUse == STD_FALSE) && (Conn->Socket == TCPIP_INVALID_SOCKET) && (Index > (uint16)(Listener - &SoAd_Conns[0])))
            {
                Conn->InUse = STD_TRUE;
                Conn->Socket = AcceptedSocketId;
                Conn->Remote = *RemotePtr;
                Placed = STD_TRUE;
            }
        }
        if (Placed == STD_FALSE)
        {
            (void)TcpIp_Close(AcceptedSocketId, STD_TRUE);
        }
    }
}

void SoAd_TcpClosed(TcpIp_SocketIdType SocketId)
{
    SoAd_ConnType * Conn = SoAd_FindBySocket(SocketId);

    if (Conn != NULL_PTR)
    {
        const SoAd_SocketConnGroupType * Group = NULL_PTR;
        SoAd_SwConnIdType SwConnId = (SoAd_SwConnIdType)(Conn - &SoAd_Conns[0]);

        (void)SoAd_Find(SwConnId, &Group);
        Conn->InUse = STD_FALSE;
        Conn->Socket = TCPIP_INVALID_SOCKET;
        Conn->Remote.Port = 0U;
        if ((Group != NULL_PTR) && (Group->SoAdConnClosed != NULL_PTR))
        {
            Group->SoAdConnClosed(SwConnId);
        }
    }
}

void SoAd_TcpIpRxIndication(TcpIp_SocketIdType SocketId, const TcpIp_SockAddrInetType * RemotePtr,
                             const uint8 * BufPtr, uint16 LengthByte)
{
    SoAd_ConnType * Conn = SoAd_FindBySocket(SocketId);
    PduInfoType Info;

    if ((Conn != NULL_PTR) && (RemotePtr != NULL_PTR) && (BufPtr != NULL_PTR))
    {
        const SoAd_SocketConnGroupType * Group = NULL_PTR;
        uint16 SwConnId = (uint16)(Conn - &SoAd_Conns[0]);

        (void)SoAd_Find(SwConnId, &Group);
        if (Group != NULL_PTR)
        {
            Conn->Remote = *RemotePtr;
            Info.SduDataPtr = (uint8 *)BufPtr;
            Info.SduLength = (PduLengthType)LengthByte;
            if (Group->SoAdRxIndication != NULL_PTR)
            {
                Group->SoAdRxIndication(SwConnId, &Info);
            }
        }
    }
}

void SoAd_TcpTxDoneConfirmation(TcpIp_SocketIdType SocketId, Std_ReturnType Result)
{
    SoAd_ConnType * Conn = SoAd_FindBySocket(SocketId);

    if (Conn != NULL_PTR)
    {
        SoAd_Confirm((uint16)(Conn - &SoAd_Conns[0]), Result);
    }
}

#define SOAD_STOP_SEC_CODE
#include "MemMap.h"
