/**
 * @file Dcm_Cfg.h
 * @module Dcm
 * @brief Identifiers of the PDUs of the diagnostic manager used by the host tests.
 * @description
 *   The diagnostic manager is simulated by test/stubs/Dcm_Stub.c. Its PDU
 *   identifiers are the destination keys of the routing table, so they are
 *   kept in a header the way a generated Dcm_Cfg.h would provide them.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef DCM_CFG_H
#define DCM_CFG_H

/* Receive PDUs: PDUs the diagnostic manager receives. */
#define DCM_RX_SDU_DIAG_REQUEST_PHYSICAL           (0U)    /* Physical request. */
#define DCM_RX_SDU_DIAG_REQUEST_FUNCTIONAL           (1U)    /* Functional request. */

/* Transmit PDUs: PDUs the diagnostic manager sends. */
#define DCM_TX_SDU_DIAG_RESPONSE           (0U)    /* Answer to a physical request. */

#endif /* DCM_CFG_H */
