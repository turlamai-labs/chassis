/**
 * @file TcpIp_Cfg.h
 * @module TcpIp
 * @brief Test configuration of the TCP/IP abstraction.
 * @description Static address, the loopback engine of the host and the
 *   socket connection groups of the tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef TCPIP_CFG_H
#define TCPIP_CFG_H

#include "Std_Types.h"
#include "TcpIp_Types.h"

#define TCPIP_DEV_ERROR_DETECT        STD_ON
#define TCPIP_MAX_SOCKETS_CFG         (8U)

#define TCPIP_CTRL_0                  (0U)

extern const TcpIp_ConfigType TcpIp_Configuration;

#endif /* TCPIP_CFG_H */