/**
 * @file SoAd.h
 * @module SoAd
 * @brief Socket adaptor.
 * @description
 *   SoAd connects the users of sockets (such as `DoIP`) and the PDUs of
 *   `PduR` to `TcpIp`. Every socket connection of the configuration has
 *   an identifier; the user sends on it with SoAd_IfTransmit or
 *   SoAd_TpTransmit and receives on the callback configured for its group.
 *   The callbacks SoAd_TcpConnected, SoAd_TcpAccepted, SoAd_TcpClosed,
 *   SoAd_TcpIpRxIndication and SoAd_TcpTxDoneConfirmation are the ones
 *   TcpIp calls (AUTOSAR SWS SoAd).
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef SOAD_H
#define SOAD_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "SoAd_Types.h"

/* Development errors of the module. */
#define SOAD_E_UNINIT                  (0x01U)  /* Service called before SoAd_Init. */
#define SOAD_E_INVALID_CONN              (0x02U)  /* Connection identifier is out of range or not in use. */
#define SOAD_E_PARAM_POINTER              (0x03U)  /* Required pointer is NULL_PTR. */
#define SOAD_E_STATE                     (0x04U)  /* Connection is not connected. */

/**
 * @brief Initialize the adaptor and open its sockets.
 * @param[in] ConfigPtr Configuration. Must not be NULL_PTR.
 * @return E_OK when every socket was opened and bound, E_NOT_OK otherwise.
 * @details Sockets of listen groups and UDP groups are opened and bound;
 *      sockets of client groups are opened and bound and connect on
 *      SoAd_Connect. TcpIp must be initialized and configured before.
 * @reentrant Not reentrant: initializes the shared state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_SoAd_00001
 */
Std_ReturnType SoAd_Init(const SoAd_ConfigType * ConfigPtr);

/**
 * @brief Open the connections of a client group.
 * @param[in] SwConnId Any connection of the group.
 * @return E_OK when the connections were started, E_NOT_OK after a
 *      development error or for a group that is not a client group.
 * @reentrant Reentrant for different groups.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_SoAd_00002
 */
Std_ReturnType SoAd_Connect(SoAd_SwConnIdType SwConnId);

/**
 * @brief Close a connection.
 * @param[in] SwConnId Connection to close.
 * @param[in] Abort Whether the connection is dropped instead of closed orderly.
 * @return E_OK when the connection was closed, E_NOT_OK after a development error.
 * @details A closed connection of a listen group can be accepted again.
 * @reentrant Reentrant for different connections.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_SoAd_00003
 */
Std_ReturnType SoAd_Close(SoAd_SwConnIdType SwConnId, boolean Abort);

/**
 * @brief Send data on a connection without segmentation.
 * @param[in] SwConnId Connection to send on.
 * @param[in] PduInfoPtr Data to send. Must not be NULL_PTR.
 * @return E_OK when TcpIp took the data, E_NOT_OK otherwise.
 * @reentrant Reentrant for different connections.
 * @isr Callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_SoAd_00004
 */
Std_ReturnType SoAd_IfTransmit(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr);

/**
 * @brief Send a segment of segmented data on a connection.
 * @param[in] SwConnId Connection to send on.
 * @param[in] PduInfoPtr Segment to send. Must not be NULL_PTR.
 * @return E_OK when TcpIp took the segment, E_NOT_OK otherwise.
 * @details SoAd does not segment; the caller does, as it would over CanTp.
 * @reentrant Reentrant for different connections.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_SoAd_00004
 */
Std_ReturnType SoAd_TpTransmit(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr);

/**
 * @brief Read the remote address of a connection.
 * @param[in] SwConnId Connection to read.
 * @param[out] RemotePtr Remote address. Must not be NULL_PTR.
 * @return E_OK, E_NOT_OK after a development error or for a connection
 *      without a peer.
 * @reentrant Reentrant for different connections.
 * @isr Callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_SoAd_00005
 */
Std_ReturnType SoAd_GetRemoteAddr(SoAd_SwConnIdType SwConnId, TcpIp_SockAddrInetType * RemotePtr);

/**
 * @brief Run the adaptor: hand the events of TcpIp to the users.
 * @param[in] CtrlIdx Controller whose sockets are served. Range: 0 to
 *      TcpIpCtrlCount minus one.
 * @return void
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_SoAd_00006
 */
void SoAd_MainFunction(uint8 CtrlIdx);

/**
 * @brief Report a connection that was established.
 * @param[in] SocketId Socket of TcpIp.
 * @param[in] RemotePtr Address of the peer. Must not be NULL_PTR.
 * @return void
 * @details Called by TcpIp.
 */
void SoAd_TcpConnected(TcpIp_SocketIdType SocketId, const TcpIp_SockAddrInetType * RemotePtr);

/**
 * @brief Report a connection that was accepted on a listening socket.
 * @param[in] SocketId Listening socket of TcpIp.
 * @param[in] AcceptedSocketId Socket TcpIp opened for the accepted connection.
 * @param[in] RemotePtr Address of the peer. Must not be NULL_PTR.
 * @return void
 * @details Called by TcpIp. SoAd takes the next free connection of the
 *      group of the listening socket for the accepted socket.
 */
void SoAd_TcpAccepted(TcpIp_SocketIdType SocketId, TcpIp_SocketIdType AcceptedSocketId,
                      const TcpIp_SockAddrInetType * RemotePtr);

/**
 * @brief Report a connection that was closed.
 * @param[in] SocketId Socket of TcpIp.
 * @return void
 * @details Called by TcpIp.
 */
void SoAd_TcpClosed(TcpIp_SocketIdType SocketId);

/**
 * @brief Report received data.
 * @param[in] SocketId Socket of TcpIp.
 * @param[in] RemotePtr Address of the sender. Must not be NULL_PTR.
 * @param[in] BufPtr Data. Must not be NULL_PTR.
 * @param[in] LengthByte Number of bytes.
 * @return void
 * @details Called by TcpIp. The data is handed to the callback of the
 *      group of the socket.
 */
void SoAd_TcpIpRxIndication(TcpIp_SocketIdType SocketId, const TcpIp_SockAddrInetType * RemotePtr,
                             const uint8 * BufPtr, uint16 LengthByte);

/**
 * @brief Report the result of a transmission.
 * @param[in] SocketId Socket of TcpIp.
 * @param[in] Result Result of TcpIp.
 * @return void
 * @details Called by TcpIp for a failed transmission.
 */
void SoAd_TcpTxDoneConfirmation(TcpIp_SocketIdType SocketId, Std_ReturnType Result);

#endif /* SOAD_H */
