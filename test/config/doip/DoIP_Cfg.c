/**
 * @file DoIP_Cfg.c
 * @module DoIP
 * @brief Test configuration of the DoIP server.
 * @description Entity address, tester address, the PDUs routed to Dcm and the buffers of the tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#include "DoIP_Types.h"
#include "SoAd_Cfg.h"
#include "DoIP_Cfg.h"

static uint8 DoIP_TxBuffer[DOIP_HEADER_LEN + 4U + DOIP_MAX_DIAG_LEN_CFG];
static const uint16 DoIP_Testers[2] = { DOIP_TESTER_ADDR, (DOIP_TESTER_ADDR + 1U) };

const DoIP_ConfigType DoIP_Configuration =
{
    DOIP_ENTITY_ADDR,
    { 'W', 'P', '0', 'Z', 'Z', 'Z', '9', '9', '9', 'Z', 'B', 'A', '0', '0', '1', '2', '3' },
    { 0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U },
    { 0x11U, 0x12U, 0x13U, 0x14U, 0x15U, 0x16U },
    SOAD_CONN_TCP_LISTEN,
    3U,
    SOAD_CONN_UDP,
    DOIP_MAX_DIAG_LEN_CFG,
    2000U,
    5000U,
    500U,
    DoIP_Testers,
    2U,
    DOIP_RX_PDU_DIAG_REQUEST,
    DOIP_TX_PDU_DIAG_RESPONSE,
    DoIP_TxBuffer,
    DOIP_HEADER_LEN + 4U + DOIP_MAX_DIAG_LEN_CFG
};