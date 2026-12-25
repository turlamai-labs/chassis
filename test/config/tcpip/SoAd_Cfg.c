/**
 * @file SoAd_Cfg.c
 * @module SoAd
 * @brief Test configuration of the socket adaptor.
 * @description Static address, the loopback engine of the host and the
 *   socket connection groups of the tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#include "SoAd_Types.h"
#include "SoAd_Cfg.h"

static const SoAd_SocketConnGroupType SoAd_Groups[2] =
{
    {
        SOAD_UDP, TCPIP_AF_INET, SOAD_PORT_DOIP,
        { 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U }, 0U,
        1U, &SoAd_Test_RxIndication, &SoAd_Test_TxConfirmation, NULL_PTR, "doip-udp"
    },
    {
        SOAD_TCP_LISTEN, TCPIP_AF_INET, SOAD_PORT_DOIP,
        { 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U }, 0U,
        3U, &SoAd_Test_RxIndication, &SoAd_Test_TxConfirmation, &SoAd_Test_ConnClosed, "doip-tcp"
    }
};

const SoAd_ConfigType SoAd_Configuration =
{
    2U,
    SoAd_Groups
};