/**
 * @file DoIP_Cfg.h
 * @module DoIP
 * @brief Test configuration of the DoIP server.
 * @description Entity address, tester address, the PDUs routed to Dcm and the buffers of the tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DOIP_CFG_H
#define DOIP_CFG_H

#include "Std_Types.h"
#include "DoIP_Types.h"

#define DOIP_DEV_ERROR_DETECT         STD_ON
#define DOIP_MAX_CONNS_CFG            (2U)
#define DOIP_MAX_DIAG_LEN_CFG         (128U)

#define DOIP_ENTITY_ADDR              (0x0E00U)
#define DOIP_TESTER_ADDR              (0x0E80U)

/* Identifiers of the PDUs on the DoIP side of the routes of PduR. */
#define DOIP_RX_PDU_DIAG_REQUEST      (0U)
#define DOIP_TX_PDU_DIAG_RESPONSE     (0U)

extern const DoIP_ConfigType DoIP_Configuration;

#endif /* DOIP_CFG_H */