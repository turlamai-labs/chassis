/**
 * @file SoAd_Cfg.h
 * @module SoAd
 * @brief Test configuration of the socket adaptor.
 * @description Static address, the loopback engine of the host and the
 *   socket connection groups of the tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef SOAD_CFG_H
#define SOAD_CFG_H

#include "Std_Types.h"
#include "SoAd_Types.h"

#define SOAD_DEV_ERROR_DETECT         STD_ON
#define SOAD_MAX_CONNS_CFG            (4U)

#define SOAD_CTRL_0                   (0U)

/* Connections of the test: a UDP group, a TCP group listening with two accepted connections. */
#define SOAD_CONN_UDP                (0U)
#define SOAD_CONN_TCP_LISTEN         (1U)
#define SOAD_CONN_TCP_1              (2U)
#define SOAD_CONN_TCP_2              (3U)

#define SOAD_PORT_DOIP               (13400U)

void SoAd_Test_RxIndication(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr);
void SoAd_Test_TxConfirmation(SoAd_SwConnIdType SwConnId, Std_ReturnType Result);
void SoAd_Test_ConnClosed(SoAd_SwConnIdType SwConnId);

extern const SoAd_ConfigType SoAd_Configuration;

#endif /* SOAD_CFG_H */