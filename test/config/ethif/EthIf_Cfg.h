/**
 * @file EthIf_Cfg.h
 * @module EthIf
 * @brief Configuration of the Ethernet interface for the host tests.
 * @description
 *   Sample configuration of two controllers on one wire: controller 0
 *   sends untagged frames, controller 1 tags its frames with VLAN 7 and
 *   starts offline. IPv4 and ARP frames go to the test users; IPv6 frames
 *   have no user. Hand-written until casting generates this module.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef ETHIF_CFG_H
#define ETHIF_CFG_H

#include "Std_Types.h"
#include "EthIf_Types.h"

#define ETHIF_DEV_ERROR_DETECT         STD_ON
#define ETHIF_VLAN_SUPPORT             STD_ON

#define ETHIF_CTRL_0                   (0U)
#define ETHIF_CTRL_1                   (1U)
#define ETHIF_CTRL_1_VLAN_ID           (7U)

extern const EthIf_ConfigType EthIf_Configuration;

#endif /* ETHIF_CFG_H */
