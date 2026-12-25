/**
 * @file TcpIp.h
 * @module TcpIp
 * @brief TCP/IP abstraction.
 * @description
 *   Socket services for `SoAd` over a protocol stack the project plugs in.
 *   The API follows the AUTOSAR SWS TcpIp. The engine of the project owns
 *   the sockets and the frames: it takes frames from `EthIf` (it is the
 *   user of the IP EtherTypes in the Ethernet interface configuration),
 *   reports its events in `TcpIp_MainFunction`, and `TcpIp` forwards them
 *   to `SoAd` with the socket identifier. Received data is pushed; there is
 *   no receive service.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef TCPIP_H
#define TCPIP_H

#include "Std_Types.h"
#include "TcpIp_Types.h"

/* Development errors of the module. */
#define TCPIP_E_UNINIT                 (0x01U)  /* Service called before TcpIp_Init. */
#define TCPIP_E_INVALID_CTRL           (0x02U)  /* Controller identifier out of range. */
#define TCPIP_E_INVALID_SOCKET          (0x03U)  /* Socket identifier is not an open socket. */
#define TCPIP_E_PARAM_POINTER            (0x04U)  /* Required pointer is NULL_PTR. */
#define TCPIP_E_INVALID_ADDR             (0x05U)  /* Address family does not fit the socket. */
#define TCPIP_E_SOCKET_LIMIT             (0x06U)  /* Every socket of the configuration is in use. */
#define TCPIP_E_STATE                    (0x07U)  /* Service is not allowed in the state of the socket. */
#define TCPIP_E_PARAM_DATA_LENGTH        (0x08U)  /* Length exceeds what the engine accepts. */

/**
 * @brief Initialize the abstraction and its engine.
 * @param[in] ConfigPtr Configuration. Must not be NULL_PTR.
 * @return E_OK when the engine was initialized, E_NOT_OK otherwise.
 * @details Every socket is closed; addresses are assigned with TcpIp_IpConfig.
 * @reentrant Not reentrant: initializes the shared state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_TcpIp_00001
 */
Std_ReturnType TcpIp_Init(const TcpIp_ConfigType * ConfigPtr);

/**
 * @brief Assign the configured address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to TcpIpCtrlCount minus one.
 * @return E_OK when the address was assigned, E_NOT_OK after a development
 *      error or when the engine did not accept it.
 * @post State of the controller is TCPIP_STATE_ONLINE.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_TcpIp_00002
 */
Std_ReturnType TcpIp_IpConfig(uint8 CtrlIdx);

/**
 * @brief Read the state of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to TcpIpCtrlCount minus one.
 * @param[out] StatePtr State of the controller. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_TcpIp_00002
 */
Std_ReturnType TcpIp_GetState(uint8 CtrlIdx, TcpIp_StateType * StatePtr);

/**
 * @brief Read the address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to TcpIpCtrlCount minus one.
 * @param[in] Index 0: the static address.
 * @param[out] AddrPtr Address of the controller. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error or for an unknown index.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_TcpIp_00002
 */
Std_ReturnType TcpIp_GetLocalAddr(uint8 CtrlIdx, uint8 Index, TcpIp_SockAddrInetType * AddrPtr);

/**
 * @brief Open a socket.
 * @param[in] Domain Address family of the socket.
 * @param[in] Protocol Protocol of the socket.
 * @param[out] SockPtr Identifier of the socket. Must not be NULL_PTR.
 * @return E_OK when the socket was opened, E_NOT_OK when every socket is
 *      in use or after a development error.
 * @reentrant Reentrant.
 * @isr Not callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_TcpIp_00003
 */
Std_ReturnType TcpIp_Socket(TcpIp_SocketDomainType Domain, TcpIp_ProtocolType Protocol, TcpIp_SocketIdType * SockPtr);

/**
 * @brief Bind a socket to a local address and port.
 * @param[in] SockId Identifier of the socket.
 * @param[in] LocalPtr Local address; the address may be the any address. Must not be NULL_PTR.
 * @return E_OK when the socket was bound, E_NOT_OK after a development
 *      error or when the engine refused the address.
 * @reentrant Reentrant for different sockets.
 * @isr Not callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_TcpIp_00003
 */
Std_ReturnType TcpIp_Bind(TcpIp_SocketIdType SockId, const TcpIp_SockAddrInetType * LocalPtr);

/**
 * @brief Put a TCP socket into the listen state.
 * @param[in] SockId Identifier of a TCP socket.
 * @param[in] MaxConnections Connections the engine holds for the socket at most.
 * @return E_OK when the socket listens, E_NOT_OK after a development
 *      error or for a UDP socket.
 * @reentrant Reentrant for different sockets.
 * @isr Not callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_TcpIp_00004
 */
Std_ReturnType TcpIp_Listen(TcpIp_SocketIdType SockId, uint16 MaxConnections);

/**
 * @brief Connect a TCP socket to a remote address.
 * @param[in] SockId Identifier of a TCP socket.
 * @param[in] RemotePtr Remote address. Must not be NULL_PTR.
 * @return E_OK when the connection was started, E_NOT_OK after a
 *      development error or when the engine refused it.
 * @details The result arrives as SoAd_TcpConnected or SoAd_TcpClosed.
 * @reentrant Reentrant for different sockets.
 * @isr Not callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_TcpIp_00004
 */
Std_ReturnType TcpIp_Connect(TcpIp_SocketIdType SockId, const TcpIp_SockAddrInetType * RemotePtr);

/**
 * @brief Join a multicast group on a UDP socket.
 * @param[in] SockId Identifier of a UDP socket.
 * @param[in] GroupPtr Multicast group address. Must not be NULL_PTR.
 * @return E_OK when the group was joined, E_NOT_OK after a development
 *      error or when the engine refused it.
 * @reentrant Reentrant for different sockets.
 * @isr Not callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_TcpIp_00005
 */
Std_ReturnType TcpIp_JoinMulticast(TcpIp_SocketIdType SockId, const uint8 * GroupPtr);

/**
 * @brief Send data on a socket.
 * @param[in] SockId Identifier of the socket.
 * @param[in] DataPtr Data to send. Must not be NULL_PTR.
 * @param[in] Length Number of bytes to send. Range: 1 to 65535.
 * @param[out] AvailableLengthPtr Bytes of the data the engine took; NULL_PTR when not needed.
 * @return E_OK when the engine took all data, E_OK with a shorter count
 *      when its buffer is full, E_NOT_OK after a development error or
 *      when the socket is not connected.
 * @details For a TCP socket the data goes to the connected peer; for a
 *      UDP socket to the address the socket was bound to or connected with.
 *      A UDP socket without a peer sends with TcpIp_SendTo.
 * @reentrant Reentrant for different sockets.
 * @isr Callable from interrupt context.
 * @serviceId 0x10
 * @srs SRS_TcpIp_00005
 */
Std_ReturnType TcpIp_Send(TcpIp_SocketIdType SockId, const uint8 * DataPtr, uint16 Length,
                          uint16 * AvailableLengthPtr);

/**
 * @brief Send data on a UDP socket to one address.
 * @param[in] SockId Identifier of a UDP socket.
 * @param[in] RemotePtr Destination address. Must not be NULL_PTR.
 * @param[in] DataPtr Data to send. Must not be NULL_PTR.
 * @param[in] Length Number of bytes to send. Range: 1 to 65535.
 * @return E_OK when the engine took the data, E_NOT_OK otherwise.
 * @reentrant Reentrant for different sockets.
 * @isr Callable from interrupt context.
 * @serviceId 0x11
 * @srs SRS_TcpIp_00005
 */
Std_ReturnType TcpIp_SendTo(TcpIp_SocketIdType SockId, const TcpIp_SockAddrInetType * RemotePtr,
                             const uint8 * DataPtr, uint16 Length);

/**
 * @brief Close a socket.
 * @param[in] SockId Identifier of the socket.
 * @param[in] Abort Whether the engine drops the connection instead of closing it orderly.
 * @return E_OK when the socket was closed, E_NOT_OK after a development error.
 * @details A TCP connection closed orderly ends with SoAd_TcpClosed when
 *      the peer has closed too.
 * @reentrant Reentrant for different sockets.
 * @isr Callable from interrupt context.
 * @serviceId 0x12
 * @srs SRS_TcpIp_00006
 */
Std_ReturnType TcpIp_Close(TcpIp_SocketIdType SockId, boolean Abort);

/**
 * @brief Run the engine of one controller and forward its events.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to TcpIpCtrlCount minus one.
 * @return void
 * @details Every event the engine reports is handed to SoAd before the
 *      function returns.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x13
 * @srs SRS_TcpIp_00007
 */
void TcpIp_MainFunction(uint8 CtrlIdx);

#endif /* TCPIP_H */
