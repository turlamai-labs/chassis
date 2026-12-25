/**
 * @file DoIP.h
 * @module DoIP
 * @brief DoIP server (ISO 13400-2).
 * @description
 *   The server accepts TCP connections on the listening socket of its
 *   `SoAd` group, requires a routing activation on every connection and
 *   forwards diagnostic messages to `Dcm` through `PduR`. Diagnostic
 *   answers arrive in DoIP_Transmit and leave on the connection the
 *   request came from. Vehicle identification requests arrive over UDP
 *   and are answered with the announcement of the entity. Connections
 *   that stay silent are closed after an alive check.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DOIP_H
#define DOIP_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "DoIP_Types.h"

/* Development errors of the module. */
#define DOIP_E_UNINIT                  (0x01U)  /* Service called before DoIP_Init. */
#define DOIP_E_PARAM_POINTER            (0x02U)  /* Required pointer is NULL_PTR. */
#define DOIP_E_INVALID_CONN              (0x03U)  /* Connection identifier is not one of the server. */
#define DOIP_E_INVALID_ID                (0x04U)  /* PDU identifier is not the one of the configuration. */
#define DOIP_E_STATE                     (0x05U)  /* No connection the message belongs to. */

/**
 * @brief Initialize the server.
 * @param[in] ConfigPtr Configuration. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @details Every connection is idle; SoAd must be initialized before.
 * @reentrant Not reentrant: initializes the shared state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_DoIP_00001
 */
Std_ReturnType DoIP_Init(const DoIP_ConfigType * ConfigPtr);

/**
 * @brief Run the timers of the server.
 * @param[in] ElapsedMs Milliseconds since the last call. Range: 0 to 65535.
 * @return void
 * @details Connections without routing activation are closed after the
 *      initial inactivity time; registered connections that stay silent
 *      get an alive check and are closed when the tester does not answer.
 * @reentrant Not reentrant.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_DoIP_00002
 */
void DoIP_MainFunction(uint16 ElapsedMs);

/**
 * @brief Hand a received message of SoAd to the server.
 * @param[in] SwConnId Connection the message arrived on.
 * @param[in] PduInfoPtr Received bytes. Must not be NULL_PTR.
 * @return void
 * @details Configure this service as the receive callback of the UDP and
 *      TCP groups of the server. Bytes of one message may arrive in
 *      several calls; the server reassembles them.
 * @reentrant Not reentrant.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_DoIP_00003
 */
void DoIP_RxIndication(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr);

/**
 * @brief Report a closed connection to the server.
 * @param[in] SwConnId Connection that closed.
 * @return void
 * @details Configure this service as the close callback of the TCP group.
 * @reentrant Not reentrant.
 * @isr Callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_DoIP_00004
 */
void DoIP_ConnClosed(SoAd_SwConnIdType SwConnId);

/**
 * @brief Send a diagnostic answer of Dcm.
 * @param[in] DoIPTxPduId Identifier of the route to this server; must be the one of the configuration.
 * @param[in] PduInfoPtr Length of the answer; the bytes are pulled with DoIP_CopyTxData.
 * @return E_OK when the answer was sent, E_NOT_OK after a development
 *      error or when no connection is registered.
 * @details Called by PduR. The answer leaves on the connection the last
 *      diagnostic message came from; the result is reported to Dcm
 *      before the function returns.
 * @reentrant Not reentrant.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_DoIP_00005
 */
Std_ReturnType DoIP_Transmit(PduIdType DoIPTxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Read the state of a connection of the server.
 * @param[in] SwConnId Connection of the server.
 * @param[out] StatePtr State of the connection. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different connections.
 * @isr Callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_DoIP_00001
 */
Std_ReturnType DoIP_GetConnState(SoAd_SwConnIdType SwConnId, DoIP_ConnStateType * StatePtr);

#endif /* DOIP_H */
