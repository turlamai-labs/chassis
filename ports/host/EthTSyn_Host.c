/**
 * @file EthTSyn_Host.c
 * @module EthTSyn_Host
 * @brief Reference timestamp ports of the Ethernet time synchronization for the host.
 * @description
 *   Every controller has one ingress and one egress time stamp; a stamp
 *   is valid once it was set. The egress port counts its calls.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only reference code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "StbM_Types.h"
#include "EthTSyn.h"
#include "EthTSyn_Host.h"

/** Time stamps of one controller. */
typedef struct
{
    StbM_TimeType Rx;
    StbM_TimeType Tx;
    boolean RxValid;
    boolean TxValid;
} EthTSyn_HostStampType;

static EthTSyn_HostStampType EthTSyn_HostStamps[ETHTSYN_HOST_CONTROLLERS];
static unsigned int EthTSyn_HostTxCount;

void EthTSyn_Host_Reset(void)
{
    uint8 index;

    for (index = 0U; index < (uint8)ETHTSYN_HOST_CONTROLLERS; index++)
    {
        EthTSyn_HostStamps[index].Rx.seconds = 0U;
        EthTSyn_HostStamps[index].Rx.nanoseconds = 0U;
        EthTSyn_HostStamps[index].Tx.seconds = 0U;
        EthTSyn_HostStamps[index].Tx.nanoseconds = 0U;
        EthTSyn_HostStamps[index].RxValid = STD_FALSE;
        EthTSyn_HostStamps[index].TxValid = STD_FALSE;
    }
    EthTSyn_HostTxCount = 0U;
}

void EthTSyn_Host_SetRx(uint8 ctrlIdx, uint32 seconds, uint32 nanoseconds)
{
    if (ctrlIdx < (uint8)ETHTSYN_HOST_CONTROLLERS)
    {
        EthTSyn_HostStamps[ctrlIdx].Rx.seconds = seconds;
        EthTSyn_HostStamps[ctrlIdx].Rx.nanoseconds = nanoseconds;
        EthTSyn_HostStamps[ctrlIdx].RxValid = STD_TRUE;
    }
}

void EthTSyn_Host_SetTx(uint8 ctrlIdx, uint32 seconds, uint32 nanoseconds)
{
    if (ctrlIdx < (uint8)ETHTSYN_HOST_CONTROLLERS)
    {
        EthTSyn_HostStamps[ctrlIdx].Tx.seconds = seconds;
        EthTSyn_HostStamps[ctrlIdx].Tx.nanoseconds = nanoseconds;
        EthTSyn_HostStamps[ctrlIdx].TxValid = STD_TRUE;
    }
}

unsigned int EthTSyn_Host_TxCalls(void)
{
    return EthTSyn_HostTxCount;
}

Std_ReturnType EthTSyn_TimestampGetRx(uint8 CtrlIdx, StbM_TimeType * TimestampPtr)
{
    Std_ReturnType result = E_NOT_OK;

    if ((CtrlIdx < (uint8)ETHTSYN_HOST_CONTROLLERS) && (EthTSyn_HostStamps[CtrlIdx].RxValid != STD_FALSE))
    {
        TimestampPtr->seconds = EthTSyn_HostStamps[CtrlIdx].Rx.seconds;
        TimestampPtr->nanoseconds = EthTSyn_HostStamps[CtrlIdx].Rx.nanoseconds;
        result = E_OK;
    }

    return result;
}

Std_ReturnType EthTSyn_TimestampGetTx(uint8 CtrlIdx, StbM_TimeType * TimestampPtr)
{
    Std_ReturnType result = E_NOT_OK;

    EthTSyn_HostTxCount++;
    if ((CtrlIdx < (uint8)ETHTSYN_HOST_CONTROLLERS) && (EthTSyn_HostStamps[CtrlIdx].TxValid != STD_FALSE))
    {
        TimestampPtr->seconds = EthTSyn_HostStamps[CtrlIdx].Tx.seconds;
        TimestampPtr->nanoseconds = EthTSyn_HostStamps[CtrlIdx].Tx.nanoseconds;
        result = E_OK;
    }

    return result;
}
