/**
 * @file SecOC_Cfg.h
 * @module SecOC
 * @brief SecOC configuration of the first test program; that program never
 *        initializes the service, the sizes only satisfy the compiler.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#ifndef SECOC_CFG_H
#include "SecOC.h"

#define SECOC_CFG_H

#include "Std_Types.h"

#define SECOC_DEV_ERROR_DETECT        (STD_ON)

#define SECOC_TX_PDU_COUNT            (1U)
#define SECOC_RX_PDU_COUNT            (1U)
#define SECOC_TX_BUFFER_SIZE          (22U)
#define SECOC_RX_BUFFER_SIZE          (14U)

#endif /* SECOC_CFG_H */
