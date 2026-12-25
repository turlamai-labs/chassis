/**
 * @file SoAd_Types.h
 * @module SoAd
 * @brief Types of the socket adaptor.
 * @description
 *   SoAd routes the PDUs of PduR and the users of sockets (such as DoIP)
 *   to TcpIp. The configuration follows the AUTOSAR SWS SoAd: a socket
 *   connection group has one local port and a protocol; a TCP group in
 *   the listen state holds one listening socket and a number of accepted
 *   connections, a client group or a UDP group holds one socket.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef SOAD_TYPES_H
#define SOAD_TYPES_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "TcpIp_Types.h"

/** Identifier of the module in development error reports. */
#define SOAD_MODULE_ID                (0x0030U)

/** Identifier of a socket connection of the configuration. */
typedef uint16 SoAd_SwConnIdType;
#define SOAD_INVALID_SW_CONN          (0xFFFFU)

/** How a group reaches its peer. */
typedef enum
{
    SOAD_TCP_LISTEN = 0,  /* TCP server: accept connections on the local port. */
    SOAD_TCP_CLIENT,     /* TCP client: connect to the configured remote address. */
    SOAD_UDP              /* UDP: send to the configured remote address, or to the sender of the last datagram. */
} SoAd_ConnectionType;

/**
 * @brief Callback of the user for received data.
 * @param[in] SwConnId Connection the data arrived on.
 * @param[in] PduInfoPtr Received data; the sender is read with SoAd_GetRemoteAddr.
 */
typedef void (* SoAd_RxIndicationType)(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr);

/**
 * @brief Callback of the user for the result of a transmission.
 * @param[in] SwConnId Connection the data was sent on.
 * @param[in] Result E_OK when the engine took the data.
 */
typedef void (* SoAd_TxConfirmationType)(SoAd_SwConnIdType SwConnId, Std_ReturnType Result);

/**
 * @brief Callback of the user for a connection the peer closed or the stack dropped.
 * @param[in] SwConnId Connection that closed.
 */
typedef void (* SoAd_CloseIndicationType)(SoAd_SwConnIdType SwConnId);

/**
 * @brief One socket connection group and its connections.
 */
typedef struct
{
    SoAd_ConnectionType SoAdConnType;        /* How the group reaches its peer. */
    TcpIp_SocketDomainType SoAdDomain;       /* Address family. */
    uint16 SoAdLocalPort;                    /* Local port in host byte order. */
    uint8 SoAdRemoteAddr[TCPIP_IP_ADDR_LEN]; /* Remote address; all zero for none. */
    uint16 SoAdRemotePort;                   /* Remote port in host byte order. */
    uint8 SoAdConnCount;                     /* Connections of the group: listening socket plus accepted ones. */
    SoAd_RxIndicationType SoAdRxIndication;   /* Callback of the user for received data. */
    SoAd_TxConfirmationType SoAdTxConfirmation; /* Callback of the user for transmitted data. */
    SoAd_CloseIndicationType SoAdConnClosed;     /* Callback of the user for a closed connection, NULL_PTR for none. */
    const char * SoAdName;                   /* Name for traces and tests. */
} SoAd_SocketConnGroupType;

/**
 * @brief Complete configuration of the socket adaptor.
 */
typedef struct
{
    uint8 SoAdGroupCount;                    /* Number of entries in SoAdGroups. */
    const SoAd_SocketConnGroupType * SoAdGroups;
} SoAd_ConfigType;

#endif /* SOAD_TYPES_H */
