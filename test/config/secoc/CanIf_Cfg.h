/**
 * @file CanIf_Cfg.h
 * @module CanIf
 * @brief CAN interface configuration of the SecOC test program: one secured
 *        receive PDU and two transmit PDUs.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#ifndef CANIF_CFG_H
#include "CanIf.h"

#define CANIF_CFG_H

#include "Std_Types.h"

#define CANIF_DEV_ERROR_DETECT        (STD_ON)

#define CANIF_CONTROLLER_COUNT         (1U)
#define CANIF_TX_PDU_COUNT            (2U)
#define CANIF_RX_PDU_COUNT            (1U)

#define CANIF_RX_PDU_SECURED           (0U)
#define CANIF_TX_PDU_SECURED           (0U)
#define CANIF_TX_PDU_GATEWAY           (1U)
#define CANIF_CONTROLLER_CANC          (0U)

/* Configuration of the module, defined in CanIf_Cfg.c. */
extern const CanIf_ConfigType CanIf_Configuration;

#endif /* CANIF_CFG_H */
