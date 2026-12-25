/**
 * @file DoIP_Types.h
 * @module DoIP
 * @brief Types of the DoIP server.
 * @description
 *   The DoIP server (ISO 13400-2) carries diagnostic messages of `Dcm`
 *   over TCP, answers vehicle identification requests over UDP and
 *   requires a routing activation on every TCP connection before
 *   diagnostic messages are accepted. The server runs on the socket
 *   connection groups of `SoAd`; its PDUs reach `Dcm` through `PduR`.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DOIP_TYPES_H
#define DOIP_TYPES_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "SoAd_Types.h"

/** Identifier of the module in development error reports. */
#define DOIP_MODULE_ID                (0x0031U)

/** Length of the generic header of a DoIP message. */
#define DOIP_HEADER_LEN               (8U)
/** Length of a vehicle identification number. */
#define DOIP_VIN_LEN                  (17U)
/** Length of an entity or group identification. */
#define DOIP_EID_LEN                  (6U)

/** Protocol version of the messages the server sends. */
#define DOIP_PROTOCOL_VERSION         (0x02U)

/** Payload types of the messages the server handles (ISO 13400-2:2019). */
#define DOIP_PAYLOAD_GENERIC_NACK     (0x0001U)
#define DOIP_PAYLOAD_VEH_ID_REQ       (0x0002U)
#define DOIP_PAYLOAD_VEH_ANNOUNCE     (0x0003U)
#define DOIP_PAYLOAD_ROUTE_ACT_REQ    (0x0005U)
#define DOIP_PAYLOAD_ROUTE_ACT_RES     (0x0006U)
#define DOIP_PAYLOAD_ALIVE_REQ        (0x0007U)
#define DOIP_PAYLOAD_ALIVE_RES        (0x0008U)
#define DOIP_PAYLOAD_DIAG_MSG         (0x0009U)
#define DOIP_PAYLOAD_DIAG_POS_ACK     (0x000AU)
#define DOIP_PAYLOAD_DIAG_NEG_ACK     (0x000BU)
#define DOIP_PAYLOAD_POWER_MODE_REQ    (0x0010U)
#define DOIP_PAYLOAD_POWER_MODE_RES   (0x0011U)
#define DOIP_PAYLOAD_ENTITY_STATUS_REQ  (0x4001U)
#define DOIP_PAYLOAD_ENTITY_STATUS_RES (0x4002U)

/** Codes of the generic header negative acknowledgement (ISO 13400-2:2019, Table 8). */
#define DOIP_NACK_INCORRECT_FORMAT    (0x00U)  /* Version and inverse version do not match. */
#define DOIP_NACK_MESSAGE_TOO_LARGE   (0x01U)
#define DOIP_NACK_UNSUPPORTED_TYPE    (0x03U)
#define DOIP_NACK_INVALID_LENGTH      (0x04U)  /* Payload length does not fit the payload type. */
#define DOIP_NACK_ROUTE_ACT_REQUIRED  (0x05U)  /* Diagnostic message before routing activation. */

/** Codes of the routing activation response (ISO 13400-2:2019, Table 25). */
#define DOIP_ROUTE_SUCCESS            (0x10U)
#define DOIP_ROUTE_SOURCE_UNKNOWN     (0x00U)  /* Source address not allowed; socket closed. */
#define DOIP_ROUTE_NO_FREE_SOCKET     (0x01U)  /* Every socket registered; socket closed. */
#define DOIP_ROUTE_SA_MISMATCH        (0x02U)  /* Other source on an activated socket; socket closed. */
#define DOIP_ROUTE_SA_ALREADY_ACTIVE  (0x03U)  /* Source registered on another socket; socket closed. */
#define DOIP_ROUTE_UNSUPPORTED_TYPE   (0x06U)  /* Activation type not supported; socket closed. */

/** Codes of the diagnostic message negative acknowledgement (ISO 13400-2:2019, Table 20). */
#define DOIP_DIAG_NACK_INVALID_SOURCE   (0x00U)  /* Source address is not the registered one. */
#define DOIP_DIAG_NACK_SOURCE_UNKNOWN   (0x01U)
#define DOIP_DIAG_NACK_UNKNOWN_TARGET   (0x02U)
#define DOIP_DIAG_NACK_TOO_LARGE        (0x03U)
#define DOIP_DIAG_NACK_OUT_OF_MEMORY    (0x04U)

/** Further action required: none. */
#define DOIP_FURTHER_ACTION_NONE     (0x00U)
/** VIN and GID are synchronized. */
#define DOIP_VIN_GID_SYNCED           (0x10U)

/** State of a TCP connection of the server. */
typedef enum
{
    DOIP_CONN_IDLE = 0,      /* No socket; the connection is free. */
    DOIP_CONN_INIT,          /* Socket open, waiting for the routing activation. */
    DOIP_CONN_REGISTERED,    /* Routing activated; diagnostic messages are accepted. */
    DOIP_CONN_ALIVE_CHECK    /* Alive check sent; the connection is closed when no answer arrives. */
} DoIP_ConnStateType;

/**
 * @brief Complete configuration of the DoIP server.
 */
typedef struct
{
    uint16 DoIPEntityLogicalAddress;   /* Logical address of this DoIP entity. */
    uint8 DoIPVIN[DOIP_VIN_LEN];       /* Vehicle identification number announced. */
    uint8 DoIPEID[DOIP_EID_LEN];       /* Entity identification. */
    uint8 DoIPGID[DOIP_EID_LEN];       /* Group identification. */
    SoAd_SwConnIdType DoIPTcpListenConn; /* First connection of the TCP group of the server: the listening socket. */
    uint8 DoIPTcpConnCount;            /* Connections of that group, the listening socket included. */
    SoAd_SwConnIdType DoIPUdpConn;     /* UDP connection vehicle identification requests arrive on. */
    uint16 DoIPMaxDiagLength;          /* Longest diagnostic message accepted, header excluded. */
    uint16 DoIPInitialInactivityMs;    /* Time a connection may stay without routing activation. */
    uint16 DoIPGeneralInactivityMs;    /* Time a registered connection may stay silent before the alive check. */
    uint16 DoIPAliveCheckMs;           /* Time the tester has to answer the alive check. */
    const uint16 * DoIPAllowedTesters; /* Logical addresses of the testers allowed to activate routing; NULL_PTR for any. */
    uint8 DoIPAllowedTesterCount;      /* Number of entries in DoIPAllowedTesters. */
    PduIdType DoIPRxPduId;             /* Receive PDU the diagnostic messages are handed to Dcm with. */
    PduIdType DoIPTxPduId;             /* Transmit PDU the diagnostic answers are pulled from Dcm with. */
    uint8 * DoIPTxBuffer;              /* Buffer for one message of the server: header and payload. */
    uint16 DoIPTxBufferSize;           /* Capacity of the buffer; at least DOIP_HEADER_LEN + 4 + DoIPMaxDiagLength. */
} DoIP_ConfigType;

#endif /* DOIP_TYPES_H */
