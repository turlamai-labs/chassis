/**
 * @file Eth_Types.h
 * @module Eth
 * @brief Configuration types of the Ethernet driver interface.
 * @description
 *   The configuration names every controller of the ECU with its physical
 *   address, link properties and the size of its transmit buffer pool.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef ETH_TYPES_H
#define ETH_TYPES_H

#include "Std_Types.h"
#include "Eth_GeneralTypes.h"

/** Identifier of the module in development error reports. */
#define ETH_MODULE_ID                 (0x002DU)

/**
 * @brief Configuration of one Ethernet controller.
 */
typedef struct
{
    uint8 EthCtrlIdx;                        /* Identifier of the controller. Index in the list. */
    uint8 EthCtrlPhysAddr[ETH_PHYS_ADDR_LEN]; /* Physical address of the controller. */
    Eth_DuplexModeType EthCtrlDuplexMode;   /* Duplex mode of the link. */
    Eth_BusSpeedType EthCtrlBusSpeed;       /* Speed of the link. */
    uint8 EthCtrlMaxTxBufs;                  /* Transmit buffers the driver keeps for the controller. 1 to 255. */
    uint16 EthCtrlMaxFrameLen;               /* Longest frame the controller sends or receives, without FCS. */
} Eth_ControllerConfigType;

/**
 * @brief Complete Ethernet driver configuration of one ECU.
 */
typedef struct
{
    uint8 EthCtrlCount;                     /* Number of entries in EthCtrls. */
    const Eth_ControllerConfigType * EthCtrls;
} Eth_ConfigType;

#endif /* ETH_TYPES_H */
