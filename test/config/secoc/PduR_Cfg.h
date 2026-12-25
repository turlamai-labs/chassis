/**
 * @file PduR_Cfg.h
 * @module PduR
 * @brief PDU router configuration of the SecOC test program.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#ifndef PDUR_CFG_H
#define PDUR_CFG_H

#include "Std_Types.h"

#define PDUR_DEV_ERROR_DETECT         (STD_ON)

/* Configuration of the module, defined in PduR_Cfg.c. */
extern const PduR_ConfigType PduR_Configuration;

#endif /* PDUR_CFG_H */
