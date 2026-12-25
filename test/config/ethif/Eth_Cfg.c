/**
 * @file Eth_Cfg.c
 * @module Eth
 * @brief Configuration of the Ethernet driver for the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host test configuration. Not subject to MISRA C:2012.
 */
#include "Std_Types.h"
#include "Eth.h"

static const Eth_ControllerConfigType Eth_Ctrls[2] =
{
    { 0U, { 0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x01U }, ETH_FULL_DUPLEX, ETH_SPEED_100MBIT, 4U, 1518U },
    { 1U, { 0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x02U }, ETH_FULL_DUPLEX, ETH_SPEED_100MBIT, 4U, 1518U }
};

const Eth_ConfigType Eth_Configuration =
{
    2U,
    Eth_Ctrls
};
