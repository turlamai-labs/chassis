/**
 * @file TcpIp_Loopback.h
 * @module TcpIp_Loopback
 * @brief Loopback engine of the host for the TCP/IP abstraction.
 * @description
 *   Test side of `ports/host/TcpIp_Loopback.c`: the tester connects to a
 *   listening socket of the ECU, accepts a connection of the ECU, sends
 *   and receives datagrams.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef TCPIP_LOOPBACK_H
#define TCPIP_LOOPBACK_H

#include "Std_Types.h"
#include "TcpIp_Types.h"

/** Handle of a tester socket; negative when there is none. */
typedef sint8 TcpIp_LoopTesterType;

/** Engine of the host: plug it into TcpIp_ConfigType. */
extern const TcpIp_EngineType TcpIp_LoopbackEngine;

/**
 * @brief Connect to a listening socket of the ECU.
 * @param[in] Port Port the ECU listens on, host byte order.
 * @return Tester socket, or -1 when nothing listens on the port or the
 *      ECU has no free connection.
 * @details The ECU sees the connection in its next TcpIp_MainFunction.
 */
TcpIp_LoopTesterType TcpIp_Loop_TesterConnect(uint16 Port);

/**
 * @brief Accept a connection the ECU started to a port of the tester.
 * @param[in] Port Port the ECU connected to, host byte order.
 * @return Tester socket, or -1 when no connection waits.
 */
TcpIp_LoopTesterType TcpIp_Loop_TesterAccept(uint16 Port);

/**
 * @brief Open a UDP socket of the tester on a port.
 * @param[in] Port Port of the tester, host byte order.
 * @return Tester socket, or -1 when every tester socket is in use.
 */
TcpIp_LoopTesterType TcpIp_Loop_TesterUdp(uint16 Port);

/**
 * @brief Send data to the ECU.
 * @param[in] Tester Tester socket.
 * @param[in] DataPtr Data. Must not be NULL_PTR.
 * @param[in] Length Number of bytes.
 * @return E_OK when the data was queued, E_NOT_OK when the buffer of the
 *      ECU socket is full.
 */
Std_ReturnType TcpIp_Loop_TesterSend(TcpIp_LoopTesterType Tester, const uint8 * DataPtr, uint16 Length);

/**
 * @brief Send a datagram to a UDP socket of the ECU.
 * @param[in] Port Port of the ECU socket, host byte order.
 * @param[in] DataPtr Data. Must not be NULL_PTR.
 * @param[in] Length Number of bytes.
 * @return E_OK when the datagram was queued, E_NOT_OK when no socket of
 *      the ECU is bound to the port or its buffer is full.
 * @details The sender is the tester socket opened on the same port with
 *      TcpIp_Loop_TesterUdp; the ECU answers there.
 */
Std_ReturnType TcpIp_Loop_TesterSendTo(uint16 Port, const uint8 * DataPtr, uint16 Length);

/**
 * @brief Receive data from the ECU.
 * @param[in] Tester Tester socket.
 * @param[out] DataPtr Buffer. Must not be NULL_PTR.
 * @param[in] Size Capacity of the buffer.
 * @return Number of bytes copied, 0 when nothing is queued.
 */
uint16 TcpIp_Loop_TesterReceive(TcpIp_LoopTesterType Tester, uint8 * DataPtr, uint16 Size);

/**
 * @brief Close a tester socket.
 * @param[in] Tester Tester socket.
 * @return void
 * @details The ECU sees the close in its next TcpIp_MainFunction.
 */
void TcpIp_Loop_TesterClose(TcpIp_LoopTesterType Tester);

#endif /* TCPIP_LOOPBACK_H */
