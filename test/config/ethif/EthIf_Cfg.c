/**
 * @file EthIf_Cfg.c
 * @module EthIf
 * @brief Configuration of the Ethernet interface for the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host test configuration. Not subject to MISRA C:2012.
 */
#include "Std_Types.h"
#include "EthIf.h"
#include "EthIf_Cfg.h"
#include "EthTSyn.h"

void EthIf_Test_Receive(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr, uint16 LenByte);
void EthIf_Test_Confirm(uint8 CtrlIdx, Eth_BufIdxType BufIdx);
void EthTSyn_RxIndication(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr, uint16 LenByte);

static const EthIf_ControllerConfigType EthIf_Ctrls[2] =
{
    { ETHIF_CTRL_0, 0U, ETHIF_TX_ONLINE },
    { ETHIF_CTRL_1, ETHIF_CTRL_1_VLAN_ID, ETHIF_TX_OFFLINE }
};

static const EthIf_RxDispatchType EthIf_Dispatch[3] =
{
    { ETH_FRAME_TYPE_IPV4, EthIf_Test_Receive },
    { ETH_FRAME_TYPE_ARP, EthIf_Test_Receive },
    { ETHTSYN_FRAME_TYPE, EthTSyn_RxIndication }
};

const EthIf_ConfigType EthIf_Configuration =
{
    2U,
    3U,
    EthIf_Ctrls,
    EthIf_Dispatch,
    EthIf_Test_Confirm
};
