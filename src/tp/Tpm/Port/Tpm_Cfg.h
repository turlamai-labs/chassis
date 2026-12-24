/**
 * @file Tpm_Cfg.h
 * @module Tpm
 * @brief Configuration declarations of the transport layer.
 * @description
 *   Pre-processor configuration of the transport layer for one ECU. Together
 *   with Tpm_Cfg.c it is written by the configuration tool (blueprint) and
 *   is the only part of the module an integration changes by hand while no
 *   tool is available.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef TPM_CFG_H
#define TPM_CFG_H

#include "s_tpm.h"

/* Version of the configuration. */
#define TPM_CFG_VERSION           TPM_CFG00004

/* CAN identifiers of the diagnostic connections. */
#define BCM_RX_ID                 0x00000707u
#define BCM_TX_ID                 0x0000070Fu
#define BCM_FUN_RX_ID             0x000007DFu

/* DefaultChannel: DiagPhysAddrResp */
#define S_TPM_CHANNEL_0_UUDT_0     (0x0u)

/* DefaultChannel handle */
#define S_TPM_CHANNEL_0_HANDLE   (s_tpm_channel_handle)(&s_tpm_channel_list[0])

/* channel used for DSM */
#define S_TPM_CHL_DSM_USED_0     S_TPM_CHANNEL_0_HANDLE

#endif /* TPM_CFG_H */
