/**
 * @file TcpIp_Cfg.c
 * @module TcpIp
 * @brief Test configuration of the TCP/IP abstraction.
 * @description Static address, the loopback engine of the host and the
 *   socket connection groups of the tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#include "TcpIp_Types.h"
#include "TcpIp_Loopback.h"
#include "TcpIp_Cfg.h"

static const TcpIp_CtrlConfigType TcpIp_Ctrls[1] =
{
    {
        TCPIP_CTRL_0,
        { TCPIP_AF_INET, 0U, { 192U, 168U, 0U, 10U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U } },
        { 255U, 255U, 255U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U },
        { 192U, 168U, 0U, 1U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U }
    }
};

const TcpIp_ConfigType TcpIp_Configuration =
{
    1U,
    TCPIP_MAX_SOCKETS_CFG,
    TcpIp_Ctrls,
    &TcpIp_LoopbackEngine
};