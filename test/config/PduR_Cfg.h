/**
 * @file PduR_Cfg.h
 * @module PduR
 * @brief Configuration macros of the PDU router used by the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef PDUR_CFG_H
#define PDUR_CFG_H

#include "Std_Types.h"
#include "PduR_Types.h"
#include "Dcm_Cfg.h"

#define PDUR_DEV_ERROR_DETECT         (STD_ON)

/* Configuration of the module, defined in PduR_Cfg.c. */
extern const PduR_ConfigType PduR_Configuration;

#endif /* PDUR_CFG_H */
