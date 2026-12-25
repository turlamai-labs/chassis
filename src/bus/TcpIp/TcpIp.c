/**
 * @file TcpIp.c
 * @module TcpIp
 * @brief Implementation of the TCP/IP abstraction.
 * @description Sockets of SoAd mapped to the sockets of the engine of the
 *   project, controller states, and forwarding of the engine events to SoAd.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define TCPIP_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "SoAd.h"
#include "TcpIp.h"
#include "TcpIp_Cfg.h"

#ifndef TCPIP_DEV_ERROR_DETECT
#define TCPIP_DEV_ERROR_DETECT STD_OFF
#endif

/* One socket of SoAd. */
typedef struct
{
    boolean Used;                                   /* Socket is open. */
    TcpIp_SocketDomainType Domain;                  /* Address family. */
    TcpIp_ProtocolType Protocol;                    /* Protocol. */
    TcpIp_EngineHandleType EngineHandle;            /* Socket of the engine. */
    boolean Peer;                                   /* Remote address is known. */
    TcpIp_SockAddrInetType Remote;                  /* Remote address, filled when Peer is STD_TRUE. */
} TcpIp_SocketType;

/* Configuration in use. NULL_PTR while the module is not initialized. */
static const TcpIp_ConfigType * TcpIp_Config = NULL_PTR;

/* State of every controller. */
static TcpIp_StateType TcpIp_States[TCPIP_MAX_CTRL_COUNT];

/* Sockets of SoAd; the configuration gives their number. */
static TcpIp_SocketType TcpIp_Sockets[TCPIP_MAX_SOCKETS_CFG];

/**
 * @brief Report a development error.
 * @param[in] ServiceId Service that failed.
 * @param[in] Error Error code.
 * @return void
 * @details Compiled in when TCPIP_DEV_ERROR_DETECT is STD_ON.
 */
static void TcpIp_ReportError(uint8 ServiceId, uint8 Error)
{
#if (TCPIP_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError(TCPIP_MODULE_ID, 0U, ServiceId, Error);
#else
    (void)ServiceId;
    (void)Error;
#endif
}

/**
 * @brief Find the socket that owns a handle of the engine.
 * @param[in] Handle Handle of the engine.
 * @return Pointer to the socket, NULL_PTR when the handle is unknown.
 */
static TcpIp_SocketType * TcpIp_FindByHandle(TcpIp_EngineHandleType Handle)
{
    TcpIp_SocketType * Found = NULL_PTR;
    uint16 Index;

    for (Index = 0U; (Index < TcpIp_Config->TcpIpMaxSockets) && (Found == NULL_PTR); Index++)
    {
        if ((TcpIp_Sockets[Index].Used == STD_TRUE) && (TcpIp_Sockets[Index].EngineHandle == Handle))
        {
            Found = &TcpIp_Sockets[Index];
        }
    }
    return Found;
}

/**
 * @brief Check that a controller identifier is in range.
 * @param[in] CtrlIdx Identifier of the controller.
 * @return STD_TRUE when the controller is configured.
 */
static boolean TcpIp_CtrlIsValid(uint8 CtrlIdx)
{
    return ((TcpIp_Config != NULL_PTR) && (CtrlIdx < TcpIp_Config->TcpIpCtrlCount)) ? STD_TRUE : STD_FALSE;
}

/**
 * @brief Hand a received datagram or stream segment to SoAd.
 * @param[in] Handle Socket of the engine.
 * @param[in] RemotePtr Address the data came from. Must not be NULL_PTR.
 * @param[in] DataPtr Data. Must not be NULL_PTR.
 * @param[in] Length Number of bytes.
 * @return void
 * @details Callback of the engine.
 */
static void TcpIp_EngineRxIndication(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * RemotePtr,
                                     const uint8 * DataPtr, uint16 Length)
{
    TcpIp_SocketType * Sock = TcpIp_FindByHandle(Handle);

    if ((Sock != NULL_PTR) && (RemotePtr != NULL_PTR) && (DataPtr != NULL_PTR))
    {
        /* The sender of the last datagram or segment is where the answer goes. */
        Sock->Remote = *RemotePtr;
        Sock->Peer = STD_TRUE;
        SoAd_TcpIpRxIndication((uint16)(Sock - &TcpIp_Sockets[0]), RemotePtr, DataPtr, Length);
    }
}

/**
 * @brief Hand a completed connection to SoAd.
 * @param[in] Handle Socket of the engine.
 * @param[in] RemotePtr Address of the peer. Must not be NULL_PTR.
 * @return void
 * @details Callback of the engine.
 */
static void TcpIp_EngineConnected(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * RemotePtr)
{
    TcpIp_SocketType * Sock = TcpIp_FindByHandle(Handle);

    if ((Sock != NULL_PTR) && (RemotePtr != NULL_PTR))
    {
        Sock->Remote = *RemotePtr;
        Sock->Peer = STD_TRUE;
        SoAd_TcpConnected((uint16)(Sock - &TcpIp_Sockets[0]), RemotePtr);
    }
}

/**
 * @brief Hand an accepted connection to SoAd.
 * @param[in] Handle Listening socket of the engine.
 * @param[in] AcceptedHandle Socket of the engine for the accepted connection.
 * @param[in] RemotePtr Address of the peer. Must not be NULL_PTR.
 * @return void
 * @details Callback of the engine.
 */
static void TcpIp_EngineAccepted(TcpIp_EngineHandleType Handle, TcpIp_EngineHandleType AcceptedHandle,
                                 const TcpIp_SockAddrInetType * RemotePtr)
{
    const TcpIp_SocketType * Listener = TcpIp_FindByHandle(Handle);
    uint16 Index;
    boolean Handed = STD_FALSE;

    if ((Listener != NULL_PTR) && (RemotePtr != NULL_PTR))
    {
        for (Index = 0U; (Index < TcpIp_Config->TcpIpMaxSockets) && (Handed == STD_FALSE); Index++)
        {
            if (TcpIp_Sockets[Index].Used == STD_FALSE)
            {
                TcpIp_Sockets[Index].Used = STD_TRUE;
                TcpIp_Sockets[Index].Domain = Listener->Domain;
                TcpIp_Sockets[Index].Protocol = Listener->Protocol;
                TcpIp_Sockets[Index].EngineHandle = AcceptedHandle;
                TcpIp_Sockets[Index].Remote = *RemotePtr;
                TcpIp_Sockets[Index].Peer = STD_TRUE;
                SoAd_TcpAccepted((uint16)(Listener - &TcpIp_Sockets[0]), Index, RemotePtr);
                Handed = STD_TRUE;
            }
        }
        if (Handed == STD_FALSE)
        {
            (void)TcpIp_Config->TcpIpEngine->TcpIp_EngineClose(AcceptedHandle, STD_TRUE);
        }
    }
}

/**
 * @brief Hand a closed connection to SoAd.
 * @param[in] Handle Socket of the engine.
 * @return void
 * @details Callback of the engine.
 */
static void TcpIp_EngineClosed(TcpIp_EngineHandleType Handle)
{
    TcpIp_SocketType * Sock = TcpIp_FindByHandle(Handle);

    if (Sock != NULL_PTR)
    {
        SoAd_TcpClosed((uint16)(Sock - &TcpIp_Sockets[0]));
        Sock->Used = STD_FALSE;
        Sock->EngineHandle = TCPIP_ENGINE_INVALID_HANDLE;
    }
}

/**
 * @brief Hand the result of a transmission to SoAd.
 * @param[in] Handle Socket of the engine.
 * @param[in] Result Result of the transmission.
 * @return void
 * @details Callback of the engine.
 */
static void TcpIp_EngineTxDone(TcpIp_EngineHandleType Handle, Std_ReturnType Result)
{
    const TcpIp_SocketType * Sock = TcpIp_FindByHandle(Handle);

    if ((Sock != NULL_PTR) && (Result != E_OK))
    {
        SoAd_TcpTxDoneConfirmation((uint16)(Sock - &TcpIp_Sockets[0]), Result);
    }
}

/* Callbacks handed to the engine. */
static const TcpIp_EngineCallbacksType TcpIp_EngineCallbacks =
{
    &TcpIp_EngineConnected,
    &TcpIp_EngineAccepted,
    &TcpIp_EngineClosed,
    &TcpIp_EngineRxIndication,
    &TcpIp_EngineTxDone
};

/* ======================================================================== */

Std_ReturnType TcpIp_Init(const TcpIp_ConfigType * ConfigPtr)
{
    Std_ReturnType Result = E_NOT_OK;
    uint16 Index;
    uint8 CtrlIdx;

    TcpIp_Config = NULL_PTR;

    if (ConfigPtr == NULL_PTR)
    {
        TcpIp_ReportError(0x01U, TCPIP_E_PARAM_POINTER);
    }
    else if ((ConfigPtr->TcpIpEngine == NULL_PTR) || (ConfigPtr->TcpIpMaxSockets == 0U) ||
             (ConfigPtr->TcpIpMaxSockets > TCPIP_MAX_SOCKETS_CFG) || (ConfigPtr->TcpIpCtrlCount > TCPIP_MAX_CTRL_COUNT))
    {
        TcpIp_ReportError(0x01U, TCPIP_E_PARAM_POINTER);
    }
    else
    {
        for (Index = 0U; Index < TCPIP_MAX_SOCKETS_CFG; Index++)
        {
            TcpIp_Sockets[Index].Used = STD_FALSE;
            TcpIp_Sockets[Index].EngineHandle = TCPIP_ENGINE_INVALID_HANDLE;
            TcpIp_Sockets[Index].Peer = STD_FALSE;
        }
        for (CtrlIdx = 0U; CtrlIdx < TCPIP_MAX_CTRL_COUNT; CtrlIdx++)
        {
            TcpIp_States[CtrlIdx] = TCPIP_STATE_UNINIT;
        }
        for (CtrlIdx = 0U; CtrlIdx < ConfigPtr->TcpIpCtrlCount; CtrlIdx++)
        {
            TcpIp_States[CtrlIdx] = TCPIP_STATE_OFFLINE;
        }
        TcpIp_Config = ConfigPtr;
        Result = ConfigPtr->TcpIpEngine->TcpIp_EngineInit(ConfigPtr);
    }
    return Result;
}

Std_ReturnType TcpIp_IpConfig(uint8 CtrlIdx)
{
    Std_ReturnType Result = E_NOT_OK;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x02U, TCPIP_E_UNINIT);
    }
    else if (TcpIp_CtrlIsValid(CtrlIdx) == STD_FALSE)
    {
        TcpIp_ReportError(0x02U, TCPIP_E_INVALID_CTRL);
    }
    else
    {
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineIpConfig(CtrlIdx, &TcpIp_Config->TcpIpCtrls[CtrlIdx]);
        if (Result == E_OK)
        {
            TcpIp_States[CtrlIdx] = TCPIP_STATE_ONLINE;
        }
    }
    return Result;
}

Std_ReturnType TcpIp_GetState(uint8 CtrlIdx, TcpIp_StateType * StatePtr)
{
    Std_ReturnType Result = E_NOT_OK;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x03U, TCPIP_E_UNINIT);
    }
    else if (TcpIp_CtrlIsValid(CtrlIdx) == STD_FALSE)
    {
        TcpIp_ReportError(0x03U, TCPIP_E_INVALID_CTRL);
    }
    else if (StatePtr == NULL_PTR)
    {
        TcpIp_ReportError(0x03U, TCPIP_E_PARAM_POINTER);
    }
    else
    {
        *StatePtr = TcpIp_States[CtrlIdx];
        Result = E_OK;
    }
    return Result;
}

Std_ReturnType TcpIp_GetLocalAddr(uint8 CtrlIdx, uint8 Index, TcpIp_SockAddrInetType * AddrPtr)
{
    Std_ReturnType Result = E_NOT_OK;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x04U, TCPIP_E_UNINIT);
    }
    else if (TcpIp_CtrlIsValid(CtrlIdx) == STD_FALSE)
    {
        TcpIp_ReportError(0x04U, TCPIP_E_INVALID_CTRL);
    }
    else if (AddrPtr == NULL_PTR)
    {
        TcpIp_ReportError(0x04U, TCPIP_E_PARAM_POINTER);
    }
    else if (Index != 0U)
    {
        TcpIp_ReportError(0x04U, TCPIP_E_INVALID_ADDR);
    }
    else
    {
        *AddrPtr = TcpIp_Config->TcpIpCtrls[CtrlIdx].TcpIpCtrlAddr;
        Result = E_OK;
    }
    return Result;
}

Std_ReturnType TcpIp_Socket(TcpIp_SocketDomainType Domain, TcpIp_ProtocolType Protocol, TcpIp_SocketIdType * SockPtr)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_EngineHandleType Handle;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x05U, TCPIP_E_UNINIT);
    }
    else if (SockPtr == NULL_PTR)
    {
        TcpIp_ReportError(0x05U, TCPIP_E_PARAM_POINTER);
    }
    else
    {
        uint16 Index;

        *SockPtr = TCPIP_INVALID_SOCKET;
        Result = E_OK;
        for (Index = 0U; Index < TcpIp_Config->TcpIpMaxSockets; Index++)
        {
            if (TcpIp_Sockets[Index].Used == STD_FALSE)
            {
                Handle = TcpIp_Config->TcpIpEngine->TcpIp_EngineSocket(Domain, Protocol);
                if (Handle != TCPIP_ENGINE_INVALID_HANDLE)
                {
                    TcpIp_Sockets[Index].Used = STD_TRUE;
                    TcpIp_Sockets[Index].Domain = Domain;
                    TcpIp_Sockets[Index].Protocol = Protocol;
                    TcpIp_Sockets[Index].EngineHandle = Handle;
                    TcpIp_Sockets[Index].Peer = STD_FALSE;
                    *SockPtr = Index;
                    break;
                }
                else
                {
                    TcpIp_ReportError(0x05U, TCPIP_E_STATE);
                    break;
                }
            }
        }
        if (*SockPtr == TCPIP_INVALID_SOCKET)
        {
            TcpIp_ReportError(0x05U, TCPIP_E_SOCKET_LIMIT);
            Result = E_NOT_OK;
        }
    }
    return Result;
}

Std_ReturnType TcpIp_Bind(TcpIp_SocketIdType SockId, const TcpIp_SockAddrInetType * LocalPtr)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_SocketType * Sock;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x06U, TCPIP_E_UNINIT);
    }
    else if ((SockId >= TcpIp_Config->TcpIpMaxSockets) || (TcpIp_Sockets[SockId].Used == STD_FALSE))
    {
        TcpIp_ReportError(0x06U, TCPIP_E_INVALID_SOCKET);
    }
    else if (LocalPtr == NULL_PTR)
    {
        TcpIp_ReportError(0x06U, TCPIP_E_PARAM_POINTER);
    }
    else if (LocalPtr->Domain != TcpIp_Sockets[SockId].Domain)
    {
        TcpIp_ReportError(0x06U, TCPIP_E_INVALID_ADDR);
    }
    else
    {
        Sock = &TcpIp_Sockets[SockId];
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineBind(Sock->EngineHandle, LocalPtr);
    }
    return Result;
}

Std_ReturnType TcpIp_Listen(TcpIp_SocketIdType SockId, uint16 MaxConnections)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_SocketType * Sock;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x07U, TCPIP_E_UNINIT);
    }
    else if ((SockId >= TcpIp_Config->TcpIpMaxSockets) || (TcpIp_Sockets[SockId].Used == STD_FALSE))
    {
        TcpIp_ReportError(0x07U, TCPIP_E_INVALID_SOCKET);
    }
    else if (TcpIp_Sockets[SockId].Protocol != TCPIP_PROT_TCP)
    {
        TcpIp_ReportError(0x07U, TCPIP_E_STATE);
    }
    else
    {
        Sock = &TcpIp_Sockets[SockId];
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineListen(Sock->EngineHandle, MaxConnections);
    }
    return Result;
}

Std_ReturnType TcpIp_Connect(TcpIp_SocketIdType SockId, const TcpIp_SockAddrInetType * RemotePtr)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_SocketType * Sock;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x08U, TCPIP_E_UNINIT);
    }
    else if ((SockId >= TcpIp_Config->TcpIpMaxSockets) || (TcpIp_Sockets[SockId].Used == STD_FALSE))
    {
        TcpIp_ReportError(0x08U, TCPIP_E_INVALID_SOCKET);
    }
    else if (TcpIp_Sockets[SockId].Protocol != TCPIP_PROT_TCP)
    {
        TcpIp_ReportError(0x08U, TCPIP_E_STATE);
    }
    else if (RemotePtr == NULL_PTR)
    {
        TcpIp_ReportError(0x08U, TCPIP_E_PARAM_POINTER);
    }
    else if (RemotePtr->Domain != TcpIp_Sockets[SockId].Domain)
    {
        TcpIp_ReportError(0x08U, TCPIP_E_INVALID_ADDR);
    }
    else
    {
        Sock = &TcpIp_Sockets[SockId];
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineConnect(Sock->EngineHandle, RemotePtr);
    }
    return Result;
}

Std_ReturnType TcpIp_JoinMulticast(TcpIp_SocketIdType SockId, const uint8 * GroupPtr)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_SocketType * Sock;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x09U, TCPIP_E_UNINIT);
    }
    else if ((SockId >= TcpIp_Config->TcpIpMaxSockets) || (TcpIp_Sockets[SockId].Used == STD_FALSE))
    {
        TcpIp_ReportError(0x09U, TCPIP_E_INVALID_SOCKET);
    }
    else if (TcpIp_Sockets[SockId].Protocol != TCPIP_PROT_UDP)
    {
        TcpIp_ReportError(0x09U, TCPIP_E_STATE);
    }
    else if (GroupPtr == NULL_PTR)
    {
        TcpIp_ReportError(0x09U, TCPIP_E_PARAM_POINTER);
    }
    else
    {
        Sock = &TcpIp_Sockets[SockId];
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineJoinMulticast(Sock->EngineHandle, GroupPtr);
    }
    return Result;
}

Std_ReturnType TcpIp_Send(TcpIp_SocketIdType SockId, const uint8 * DataPtr, uint16 Length,
                          uint16 * AvailableLengthPtr)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_SocketType * Sock;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x10U, TCPIP_E_UNINIT);
    }
    else if ((SockId >= TcpIp_Config->TcpIpMaxSockets) || (TcpIp_Sockets[SockId].Used == STD_FALSE))
    {
        TcpIp_ReportError(0x10U, TCPIP_E_INVALID_SOCKET);
    }
    else if ((DataPtr == NULL_PTR) || (Length == 0U))
    {
        TcpIp_ReportError(0x10U, TCPIP_E_PARAM_DATA_LENGTH);
    }
    else
    {
        Sock = &TcpIp_Sockets[SockId];
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineSend(Sock->EngineHandle, DataPtr, Length,
                                                           (Sock->Peer == STD_TRUE) ? &Sock->Remote : NULL_PTR);
        if (AvailableLengthPtr != NULL_PTR)
        {
            *AvailableLengthPtr = (Result == E_OK) ? Length : 0U;
        }
    }
    return Result;
}

Std_ReturnType TcpIp_SendTo(TcpIp_SocketIdType SockId, const TcpIp_SockAddrInetType * RemotePtr,
                             const uint8 * DataPtr, uint16 Length)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_SocketType * Sock;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x11U, TCPIP_E_UNINIT);
    }
    else if ((SockId >= TcpIp_Config->TcpIpMaxSockets) || (TcpIp_Sockets[SockId].Used == STD_FALSE))
    {
        TcpIp_ReportError(0x11U, TCPIP_E_INVALID_SOCKET);
    }
    else if (TcpIp_Sockets[SockId].Protocol != TCPIP_PROT_UDP)
    {
        TcpIp_ReportError(0x11U, TCPIP_E_STATE);
    }
    else if ((RemotePtr == NULL_PTR) || (DataPtr == NULL_PTR) || (Length == 0U))
    {
        TcpIp_ReportError(0x11U, TCPIP_E_PARAM_POINTER);
    }
    else if (RemotePtr->Domain != TcpIp_Sockets[SockId].Domain)
    {
        TcpIp_ReportError(0x11U, TCPIP_E_INVALID_ADDR);
    }
    else
    {
        Sock = &TcpIp_Sockets[SockId];
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineSend(Sock->EngineHandle, DataPtr, Length, RemotePtr);
    }
    return Result;
}

Std_ReturnType TcpIp_Close(TcpIp_SocketIdType SockId, boolean Abort)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_SocketType * Sock;

    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x12U, TCPIP_E_UNINIT);
    }
    else if ((SockId >= TcpIp_Config->TcpIpMaxSockets) || (TcpIp_Sockets[SockId].Used == STD_FALSE))
    {
        TcpIp_ReportError(0x12U, TCPIP_E_INVALID_SOCKET);
    }
    else
    {
        Sock = &TcpIp_Sockets[SockId];
        Result = TcpIp_Config->TcpIpEngine->TcpIp_EngineClose(Sock->EngineHandle, Abort);
        if (Result == E_OK)
        {
            Sock->Used = STD_FALSE;
            Sock->EngineHandle = TCPIP_ENGINE_INVALID_HANDLE;
        }
    }
    return Result;
}

void TcpIp_MainFunction(uint8 CtrlIdx)
{
    if (TcpIp_Config == NULL_PTR)
    {
        TcpIp_ReportError(0x13U, TCPIP_E_UNINIT);
    }
    else if (TcpIp_CtrlIsValid(CtrlIdx) == STD_FALSE)
    {
        TcpIp_ReportError(0x13U, TCPIP_E_INVALID_CTRL);
    }
    else
    {
        TcpIp_Config->TcpIpEngine->TcpIp_EngineMainFunction(CtrlIdx, &TcpIp_EngineCallbacks);
    }
}

#define TCPIP_STOP_SEC_CODE
#include "MemMap.h"
