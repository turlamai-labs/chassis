/**
 * @file Bridge_Udp.h
 * @module Bridge
 * @brief Host reference transport of the ECU-internal link over UDP.
 * @description
 *   The development host has no shared memory, SPI or UART between the
 *   two ends of the link; both bind a UDP port on the loopback interface
 *   and send their frames to the peer port. The callbacks plug into the
 *   Bridge configuration: Write sends one datagram per frame, Read hands
 *   one received datagram back. Project transports implement the same two
 *   callbacks over their byte pipe.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef BRIDGE_UDP_H
#define BRIDGE_UDP_H

#include "Std_Types.h"
#include "Bridge_Types.h"

/** One UDP endpoint of the link: its socket and the peer address. */
typedef struct
{
    int Socket;
    unsigned int PeerAddress;
    unsigned int PeerPort;
} Bridge_UdpType;

/**
 * @brief Binds a UDP socket and remembers the peer.
 * @param[out] udp Endpoint owned by the caller.
 * @param[in] localPort Port to bind, 0 picks a free port.
 * @param[in] peerAddress Peer address in network byte order.
 * @param[in] peerPort Peer port.
 * @return E_OK when the socket is bound, E_NOT_OK otherwise.
 */
Std_ReturnType Bridge_UdpOpen(Bridge_UdpType * udp, unsigned int localPort, unsigned int peerAddress, unsigned int peerPort);

/**
 * @brief Returns the port the socket is bound to.
 * @param[in] udp Open endpoint.
 * @return The port, 0 when the endpoint is not open.
 */
unsigned int Bridge_UdpLocalPort(const Bridge_UdpType * udp);

/**
 * @brief Closes the socket.
 * @param[in] udp Open endpoint.
 * @return void
 */
void Bridge_UdpClose(Bridge_UdpType * udp);

/**
 * @brief Write callback: sends one frame as one datagram.
 * @param[in] context A Bridge_UdpType.
 * @param[in] data Frame bytes.
 * @param[in] length Number of bytes.
 * @return E_OK when the datagram was sent.
 */
Std_ReturnType Bridge_UdpWrite(void * context, const uint8 * data, uint16 length);

/**
 * @brief Read callback: returns one received datagram.
 * @param[in] context A Bridge_UdpType.
 * @param[out] buffer Where the datagram goes.
 * @param[in] capacity Size of the buffer.
 * @return Number of bytes, zero when nothing is pending.
 */
uint16 Bridge_UdpRead(void * context, uint8 * buffer, uint16 capacity);

#endif /* BRIDGE_UDP_H */
