/**
 * @file TcpIp_Types.h
 * @module TcpIp
 * @brief Types and the engine interface of the TCP/IP abstraction.
 * @description
 *   TcpIp offers sockets to SoAd; the protocol stack itself is an engine the
 *   project plugs in. The engine follows the AUTOSAR SWS TcpIp
 *   "TCP/IP Stack adaptation" boundary: it owns the sockets, gets its
 *   frames from EthIf and reports its events in TcpIp_MainFunction. The
 *   production engine binds lwIP; `ports/host/TcpIp_Loopback.c` is the
 *   reference engine of the host.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef TCPIP_TYPES_H
#define TCPIP_TYPES_H

#include "Std_Types.h"

/** Identifier of the module in development error reports. */
#define TCPIP_MODULE_ID               (0x002FU)

/** Address families the abstraction handles. */
typedef enum
{
    TCPIP_AF_INET = 0,   /* IPv4: the first four bytes of an address are used. */
    TCPIP_AF_INET6      /* IPv6: all sixteen bytes of an address are used. */
} TcpIp_SocketDomainType;

/** Protocols the abstraction handles. */
typedef enum
{
    TCPIP_PROT_TCP = 0,
    TCPIP_PROT_UDP
} TcpIp_ProtocolType;

/** State of a controller of the abstraction. */
typedef enum
{
    TCPIP_STATE_UNINIT = 0,
    TCPIP_STATE_OFFLINE,  /* No address assigned. */
    TCPIP_STATE_ONLINE   /* Address assigned. */
} TcpIp_StateType;

/** Identifier of a socket of the abstraction. */
typedef uint16 TcpIp_SocketIdType;
#define TCPIP_INVALID_SOCKET          (0xFFFFU)

/** Length in bytes of an address of either family. */
#define TCPIP_IP_ADDR_LEN             (16U)

/**
 * @brief Internet address: family, port and address.
 */
typedef struct
{
    TcpIp_SocketDomainType Domain;      /* Address family. */
    uint16 Port;                        /* Port number in host byte order, 0 for any. */
    uint8 Addr[TCPIP_IP_ADDR_LEN];      /* Address in network byte order. */
} TcpIp_SockAddrInetType;

/**
 * @brief Handle of a socket of the engine.
 */
struct TcpIp_ConfigType;

/** Controllers the abstraction handles at most. */
#define TCPIP_MAX_CTRL_COUNT        (4U)

typedef uint8 TcpIp_EngineHandleType;
#define TCPIP_ENGINE_INVALID_HANDLE   (0xFFU)

/**
 * @brief One controller of the TCP/IP stack with its static address.
 */
typedef struct
{
    uint8 TcpIpCtrlIdx;                 /* Identifier of the EthIf controller the stack runs on. */
    TcpIp_SockAddrInetType TcpIpCtrlAddr; /* Static address; port unused. */
    uint8 TcpIpCtrlNetmask[TCPIP_IP_ADDR_LEN];  /* Netmask of the static address, network byte order. */
    uint8 TcpIpCtrlDefaultRouter[TCPIP_IP_ADDR_LEN]; /* Default router, network byte order; all zero for none. */
} TcpIp_CtrlConfigType;

/**
 * @brief Events the engine reports for its sockets.
 * @description Every callback receives the handle of the socket of the
 *   engine; TcpIp maps it to the socket identifier SoAd knows. An accepted
 *   connection arrives with a new handle for the accepted socket; TcpIp
 *   opens a socket for it and hands both identifiers to SoAd.
 */
typedef struct
{
    void (* TcpIp_EngineConnected)(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * RemotePtr);
    void (* TcpIp_EngineAccepted)(TcpIp_EngineHandleType Handle, TcpIp_EngineHandleType AcceptedHandle,
                                  const TcpIp_SockAddrInetType * RemotePtr);
    void (* TcpIp_EngineClosed)(TcpIp_EngineHandleType Handle);
    void (* TcpIp_EngineRxIndication)(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * RemotePtr,
                                      const uint8 * DataPtr, uint16 Length);
    void (* TcpIp_EngineTxDone)(TcpIp_EngineHandleType Handle, Std_ReturnType Result);
} TcpIp_EngineCallbacksType;

/**
 * @brief The protocol stack below TcpIp.
 */
typedef struct
{
    Std_ReturnType (* TcpIp_EngineInit)(const struct TcpIp_ConfigType * ConfigPtr);
    Std_ReturnType (* TcpIp_EngineIpConfig)(uint8 CtrlIdx, const TcpIp_CtrlConfigType * CtrlPtr);
    TcpIp_EngineHandleType (* TcpIp_EngineSocket)(TcpIp_SocketDomainType Domain, TcpIp_ProtocolType Protocol);
    Std_ReturnType (* TcpIp_EngineBind)(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * LocalPtr);
    Std_ReturnType (* TcpIp_EngineListen)(TcpIp_EngineHandleType Handle, uint16 MaxConnections);
    Std_ReturnType (* TcpIp_EngineConnect)(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * RemotePtr);
    Std_ReturnType (* TcpIp_EngineJoinMulticast)(TcpIp_EngineHandleType Handle, const uint8 * GroupPtr);
    Std_ReturnType (* TcpIp_EngineSend)(TcpIp_EngineHandleType Handle, const uint8 * DataPtr, uint16 Length,
                                        const TcpIp_SockAddrInetType * RemotePtr);
    Std_ReturnType (* TcpIp_EngineClose)(TcpIp_EngineHandleType Handle, boolean Abort);
    void (* TcpIp_EngineMainFunction)(uint8 CtrlIdx, const TcpIp_EngineCallbacksType * CallbacksPtr);
} TcpIp_EngineType;

/**
 * @brief Complete configuration of the TCP/IP abstraction.
 */
typedef struct TcpIp_ConfigType
{
    uint8 TcpIpCtrlCount;               /* Number of entries in TcpIpCtrls. */
    uint16 TcpIpMaxSockets;             /* Sockets SoAd can hold at the same time. */
    const TcpIp_CtrlConfigType * TcpIpCtrls;
    const TcpIp_EngineType * TcpIpEngine; /* Protocol stack of the project. */
} TcpIp_ConfigType;

#endif /* TCPIP_TYPES_H */
