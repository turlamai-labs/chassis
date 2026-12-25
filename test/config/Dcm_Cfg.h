/**
 * @file Dcm_Cfg.h
 * @module Dcm
 * @brief Configuration macros of the diagnostic manager used by the host tests.
 * @description
 *   Stands in for the file the configuration tool (casting) generates for
 *   a project. One physical and one functional request PDU feed the
 *   manager, every answer leaves on one response PDU.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef DCM_CFG_H
#define DCM_CFG_H

#include "Std_Types.h"
#include "Dcm_Types.h"

#define DCM_DEV_ERROR_DETECT                  (STD_ON)

/* Period of Dcm_MainFunction in milliseconds. */
#define DCM_MAIN_FUNCTION_PERIOD_MS           (10U)

/* Receive PDUs: PDUs the diagnostic manager receives. */
#define DCM_RX_SDU_DIAG_REQUEST_PHYSICAL           (0U)    /* Physical request. */
#define DCM_RX_SDU_DIAG_REQUEST_FUNCTIONAL           (1U)    /* Functional request. */

/* Transmit PDUs: PDUs the diagnostic manager sends. */
#define DCM_TX_SDU_DIAG_RESPONSE           (0U)    /* Answer to a physical request. */

/* Configuration of the module, defined in Dcm_Cfg.c. */
extern const Dcm_ConfigType Dcm_Configuration;

#endif /* DCM_CFG_H */
