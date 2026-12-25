/**
 * @file Eth_Host.c
 * @module Eth
 * @brief Reference Ethernet driver for the host.
 * @description
 *   A complete driver for the host that shows the behaviour the interface
 *   expects: buffer handover for transmit, a receive queue that is handed
 *   to EthIf_RxIndication in Eth_Host_Process, and a loopback wire between
 *   the controllers, where every controller sends to the controller
 *   Eth_Host_SetPeer names. Frames for a physical address that is neither
 *   the address of the receiving controller, the broadcast address nor in
 *   its filter are dropped on the wire.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only reference code. Not subject to MISRA C:2012.
 */

#include <string.h>

#include "Std_Types.h"
#include "Det.h"
#include "Eth.h"
#include "EthIf.h"
#include "Eth_Host.h"

#define ETH_HOST_MAX_CTRL            (4U)
#define ETH_HOST_MAX_TX_BUFS         (16U)
#define ETH_HOST_MAX_FRAME_LEN       (1518U)
#define ETH_HOST_MAX_FILTER          (8U)
#define ETH_HOST_MAX_QUEUE           (16U)
#define ETH_HOST_MII_REGS            (32U)
#define ETH_HOST_TRCVS               (2U)

typedef struct
{
    unsigned char State;   /* ETH_HOST_BUF_FREE, _USED, _QUEUED or _SENT. */
    unsigned short Len;
    Eth_FrameType Type;
    unsigned char Data[ETH_HOST_MAX_FRAME_LEN];
} Eth_HostTxBuffer;

typedef struct
{
    unsigned char Valid;
    Eth_FrameType Type;
    unsigned short Len;
    unsigned char Data[ETH_HOST_MAX_FRAME_LEN];
} Eth_HostRxFrame;

/* States of a transmit buffer. */
#define ETH_HOST_BUF_FREE   0U
#define ETH_HOST_BUF_USED   1U
#define ETH_HOST_BUF_QUEUED 2U
#define ETH_HOST_BUF_SENT   3U
typedef struct
{
    const Eth_ControllerConfigType * Cfg;
    Eth_ModeType Mode;
    Eth_MiiConfigType Mii;
    unsigned char PhysAddr[ETH_PHYS_ADDR_LEN];
    unsigned char Filter[ETH_HOST_MAX_FILTER][ETH_PHYS_ADDR_LEN];
    unsigned int FilterCount;
    unsigned int Peer;
    Eth_HostTxBuffer Tx[ETH_HOST_MAX_TX_BUFS];
    unsigned char TxQueue[ETH_HOST_MAX_QUEUE];
    unsigned int TxQueueCount;
    unsigned int TxDropped;
    Eth_HostRxFrame Rx[ETH_HOST_MAX_QUEUE];
    unsigned int RxCount;
    unsigned int RxDropped;
    unsigned short MiiRegs[ETH_HOST_TRCVS][ETH_HOST_MII_REGS];
} Eth_HostController;

static Eth_HostController Eth_Host_Ctrls[ETH_HOST_MAX_CTRL];
static unsigned int Eth_Host_CtrlCount = 0U;
static const unsigned char Eth_Host_Broadcast[ETH_PHYS_ADDR_LEN] = {0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU};

static void Eth_Host_reportError(unsigned int apiId, unsigned int errorId)
{
    (void)Det_ReportError((uint16)ETH_MODULE_ID, 0U, (uint8)apiId, (uint8)errorId);
}

/* Returns the controller structure, or NULL when the index is not configured. */
static Eth_HostController * Eth_Host_ctrl(uint8 CtrlIdx)
{
    Eth_HostController * ctrl = NULL;
    if (CtrlIdx < (uint8)ETH_HOST_MAX_CTRL)
    {
        ctrl = &Eth_Host_Ctrls[CtrlIdx];
        if (ctrl->Cfg == NULL)
        {
            ctrl = NULL;
        }
    }
    return ctrl;
}

void Eth_Init(const Eth_ConfigType * Config)
{
    unsigned int index;

    for (index = 0U; index < (unsigned int)ETH_HOST_MAX_CTRL; index++)
    {
        Eth_Host_Ctrls[index].Cfg = NULL;
    }
    if ((Config == NULL) || (Config->EthCtrls == NULL) || (Config->EthCtrlCount > ETH_HOST_MAX_CTRL))
    {
        Eth_Host_reportError(0x01U, ETH_E_PARAM_POINTER);
        Eth_Host_CtrlCount = 0U;
    }
    else
    {
        Eth_Host_CtrlCount = Config->EthCtrlCount;
        for (index = 0U; index < Eth_Host_CtrlCount; index++)
        {
            Eth_HostController * ctrl = &Eth_Host_Ctrls[Config->EthCtrls[index].EthCtrlIdx];
            unsigned int reg;
            unsigned int trcv;

            ctrl->Cfg = &Config->EthCtrls[index];
            ctrl->Mode = ETH_MODE_DOWN;
            ctrl->Mii = (Config->EthCtrls[index].EthCtrlBusSpeed == ETH_SPEED_10MBIT) ? ETH_MII_10MBIT_FULL_DUPLEX
                                                                                      : ETH_MII_100MBIT_FULL_DUPLEX;
            for (reg = 0U; reg < ETH_PHYS_ADDR_LEN; reg++)
            {
                ctrl->PhysAddr[reg] = Config->EthCtrls[index].EthCtrlPhysAddr[reg];
            }
            for (reg = 0U; reg < ETH_HOST_MAX_TX_BUFS; reg++)
            {
                ctrl->Tx[reg].State = ETH_HOST_BUF_FREE;
            }
            for (reg = 0U; reg < ETH_HOST_MAX_QUEUE; reg++)
            {
                ctrl->Rx[reg].Valid = 0U;
            }
            ctrl->TxQueueCount = 0U;
            ctrl->RxCount = 0U;
            ctrl->FilterCount = 0U;
            ctrl->TxDropped = 0U;
            ctrl->RxDropped = 0U;
            ctrl->Peer = (index + 1U) % Eth_Host_CtrlCount;
            for (trcv = 0U; trcv < ETH_HOST_TRCVS; trcv++)
            {
                /* Transceiver control: 100 Mbit/s full duplex, link up. */
                ctrl->MiiRegs[trcv][0U] = 0x1140U;
                ctrl->MiiRegs[trcv][1U] = 0x796DU;
            }
        }
    }
}

Std_ReturnType Eth_SetControllerMode(uint8 CtrlIdx, Eth_ModeType CtrlMode)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if (ctrl == NULL)
    {
        Eth_Host_reportError(0x02U, ETH_E_INVALID_CTRL);
    }
    else
    {
        if (CtrlMode == ETH_MODE_DOWN)
        {
            /* Frames still queued are dropped without confirmation. */
            unsigned int index;
            for (index = 0U; index < ETH_HOST_MAX_TX_BUFS; index++)
            {
                ctrl->Tx[index].State = ETH_HOST_BUF_FREE;
            }
            ctrl->TxQueueCount = 0U;
        }
        ctrl->Mode = CtrlMode;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_GetControllerMode(uint8 CtrlIdx, Eth_ModeType * CtrlModePtr)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (CtrlModePtr == NULL))
    {
        Eth_Host_reportError(0x03U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        *CtrlModePtr = ctrl->Mode;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_GetDuplexMode(uint8 CtrlIdx, Eth_DuplexModeType * DuplexModePtr)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (DuplexModePtr == NULL))
    {
        Eth_Host_reportError(0x04U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        *DuplexModePtr = ctrl->Cfg->EthCtrlDuplexMode;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_GetBusSpeed(uint8 CtrlIdx, Eth_BusSpeedType * BusSpeedPtr)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (BusSpeedPtr == NULL))
    {
        Eth_Host_reportError(0x05U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        *BusSpeedPtr = ctrl->Cfg->EthCtrlBusSpeed;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_SetMiiConfig(uint8 CtrlIdx, Eth_MiiConfigType MiiConfig)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if (ctrl == NULL)
    {
        Eth_Host_reportError(0x06U, ETH_E_INVALID_CTRL);
    }
    else
    {
        ctrl->Mii = MiiConfig;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_ReadMii(uint8 CtrlIdx, uint8 TrcvIdx, uint8 RegIdx, uint16 * RegValPtr)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (TrcvIdx >= ETH_HOST_TRCVS) || (RegIdx >= ETH_HOST_MII_REGS) || (RegValPtr == NULL))
    {
        Eth_Host_reportError(0x07U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        *RegValPtr = ctrl->MiiRegs[TrcvIdx][RegIdx];
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_WriteMii(uint8 CtrlIdx, uint8 TrcvIdx, uint8 RegIdx, uint16 RegVal)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (TrcvIdx >= ETH_HOST_TRCVS) || (RegIdx >= ETH_HOST_MII_REGS))
    {
        Eth_Host_reportError(0x08U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        ctrl->MiiRegs[TrcvIdx][RegIdx] = RegVal;
        result = E_OK;
    }
    return result;
}

BufReq_ReturnType Eth_ProvideTxBuffer(uint8 CtrlIdx, Eth_BufIdxType * BufIdxPtr, uint16 * LenPtr,
                                   Eth_DataType ** BufPtrPtr)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    BufReq_ReturnType result = BUFREQ_NOT_OK;

    if ((ctrl == NULL) || (BufIdxPtr == NULL) || (LenPtr == NULL) || (BufPtrPtr == NULL))
    {
        Eth_Host_reportError(0x09U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else if (ctrl->Mode != ETH_MODE_ACTIVE)
    {
        result = BUFREQ_NOT_OK;
    }
    else
    {
        unsigned int index;
        for (index = 0U; (index < ctrl->Cfg->EthCtrlMaxTxBufs) && (index < ETH_HOST_MAX_TX_BUFS); index++)
        {
            if (ctrl->Tx[index].State == ETH_HOST_BUF_FREE)
            {
                break;
            }
        }
        if (index < ctrl->Cfg->EthCtrlMaxTxBufs)
        {
            ctrl->Tx[index].State = ETH_HOST_BUF_USED;
            *BufIdxPtr = (Eth_BufIdxType)index;
            *LenPtr = ETH_HOST_MAX_FRAME_LEN;
            *BufPtrPtr = ctrl->Tx[index].Data;
            result = BUFREQ_OK;
        }
        else
        {
            result = BUFREQ_BUSY;
        }
    }
    return result;
}

Std_ReturnType Eth_DropTxBuffer(uint8 CtrlIdx, Eth_BufIdxType BufIdx)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (BufIdx >= ctrl->Cfg->EthCtrlMaxTxBufs) || (ctrl->Tx[BufIdx].State == ETH_HOST_BUF_FREE))
    {
        Eth_Host_reportError(0x10U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_INVALID_BUFIDX);
    }
    else
    {
        ctrl->Tx[BufIdx].State = ETH_HOST_BUF_FREE;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_Transmit(uint8 CtrlIdx, Eth_BufIdxType BufIdx, Eth_FrameType FrameType,
                            boolean TxThreshold, uint16 LenByte, Eth_CrcModeType CrcMode)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    (void)TxThreshold;
    if ((ctrl == NULL) || (BufIdx >= ctrl->Cfg->EthCtrlMaxTxBufs) || (ctrl->Tx[BufIdx].State != ETH_HOST_BUF_USED))
    {
        Eth_Host_reportError(0x11U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_INVALID_BUFIDX);
    }
    else if ((LenByte > ETH_HOST_MAX_FRAME_LEN) || (LenByte < 14U) || (CrcMode != ETH_CRC_END))
    {
        Eth_Host_reportError(0x11U, ETH_E_PARAM_DATA_LENGTH);
    }
    else if (ctrl->Mode != ETH_MODE_ACTIVE)
    {
        Eth_Host_reportError(0x11U, ETH_E_TRANSITION);
    }
    else if (ctrl->TxQueueCount >= ETH_HOST_MAX_QUEUE)
    {
        ctrl->TxDropped++;
    }
    else
    {
        ctrl->Tx[BufIdx].State = ETH_HOST_BUF_QUEUED;
        ctrl->Tx[BufIdx].Len = LenByte;
        ctrl->Tx[BufIdx].Type = FrameType;
        ctrl->TxQueue[ctrl->TxQueueCount] = BufIdx;
        ctrl->TxQueueCount++;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_GetPhysAddr(uint8 CtrlIdx, uint8 * PhysAddrPtr)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (PhysAddrPtr == NULL))
    {
        Eth_Host_reportError(0x12U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        unsigned int index;
        for (index = 0U; index < ETH_PHYS_ADDR_LEN; index++)
        {
            PhysAddrPtr[index] = ctrl->PhysAddr[index];
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_SetPhysAddr(uint8 CtrlIdx, const uint8 * PhysAddrPtr)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (PhysAddrPtr == NULL))
    {
        Eth_Host_reportError(0x13U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        unsigned int index;
        for (index = 0U; index < ETH_PHYS_ADDR_LEN; index++)
        {
            ctrl->PhysAddr[index] = PhysAddrPtr[index];
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType Eth_UpdatePhysAddrFilter(uint8 CtrlIdx, const uint8 * PhysAddrPtr, Eth_FilterActionType FilterAction)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    Std_ReturnType result = E_NOT_OK;

    if ((ctrl == NULL) || (PhysAddrPtr == NULL))
    {
        Eth_Host_reportError(0x14U, (ctrl == NULL) ? ETH_E_INVALID_CTRL : ETH_E_PARAM_POINTER);
    }
    else
    {
        unsigned int index;
        for (index = 0U; index < ctrl->FilterCount; index++)
        {
            if (memcmp(ctrl->Filter[index], PhysAddrPtr, ETH_PHYS_ADDR_LEN) == 0)
            {
                break;
            }
        }
        if (FilterAction == ETH_ADD_TO_FILTER)
        {
            if (index == ctrl->FilterCount)
            {
                if (ctrl->FilterCount < ETH_HOST_MAX_FILTER)
                {
                    memcpy(ctrl->Filter[ctrl->FilterCount], PhysAddrPtr, ETH_PHYS_ADDR_LEN);
                    ctrl->FilterCount++;
                }
                else
                {
                    Eth_Host_reportError(0x14U, ETH_E_PARAM_DATA_LENGTH);
                }
            }
            result = (index < ETH_HOST_MAX_FILTER) ? E_OK : E_NOT_OK;
        }
        else
        {
            if (index < ctrl->FilterCount)
            {
                unsigned int move;
                for (move = index; (move + 1U) < ctrl->FilterCount; move++)
                {
                    memcpy(ctrl->Filter[move], ctrl->Filter[move + 1U], ETH_PHYS_ADDR_LEN);
                }
                ctrl->FilterCount--;
            }
            result = E_OK;
        }
    }
    return result;
}

/* ---------------------------------------------------------- Test interface */

void Eth_Host_Reset(void)
{
    unsigned int index;
    for (index = 0U; index < (unsigned int)ETH_HOST_MAX_CTRL; index++)
    {
        Eth_Host_Ctrls[index].Cfg = NULL;
    }
    Eth_Host_CtrlCount = 0U;
}

void Eth_Host_SetPeer(uint8 CtrlIdx, uint8 Peer)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    if ((ctrl != NULL) && (Peer < (uint8)ETH_HOST_MAX_CTRL))
    {
        ctrl->Peer = Peer;
    }
}

unsigned int Eth_Host_TxQueueCount(uint8 CtrlIdx)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    return (ctrl == NULL) ? 0U : ctrl->TxQueueCount;
}

unsigned int Eth_Host_TxDropped(uint8 CtrlIdx)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    return (ctrl == NULL) ? 0U : ctrl->TxDropped;
}

unsigned int Eth_Host_RxDropped(uint8 CtrlIdx)
{
    Eth_HostController * ctrl = Eth_Host_ctrl(CtrlIdx);
    return (ctrl == NULL) ? 0U : ctrl->RxDropped;
}

/* Puts a frame into the receive queue of one controller as if it arrived. */
static void Eth_Host_deliver(uint8 CtrlIdx, Eth_FrameType Type, const unsigned char * Data, unsigned int Len)
{
    Eth_HostController * rx = Eth_Host_ctrl(CtrlIdx);
    int accepted = 0;

    if ((rx == NULL) || (rx->Mode != ETH_MODE_ACTIVE))
    {
        return;
    }
    if ((memcmp(Data, rx->PhysAddr, ETH_PHYS_ADDR_LEN) == 0) || (memcmp(Data, Eth_Host_Broadcast, ETH_PHYS_ADDR_LEN) == 0))
    {
        accepted = 1;
    }
    else
    {
        unsigned int index;
        for (index = 0U; index < rx->FilterCount; index++)
        {
            if (memcmp(rx->Filter[index], Data, ETH_PHYS_ADDR_LEN) == 0)
            {
                accepted = 1;
            }
        }
    }
    if (accepted == 0)
    {
        rx->RxDropped++;
    }
    else if (rx->RxCount >= ETH_HOST_MAX_QUEUE)
    {
        rx->RxDropped++;
    }
    else
    {
        rx->Rx[rx->RxCount].Valid = 1U;
        rx->Rx[rx->RxCount].Type = Type;
        rx->Rx[rx->RxCount].Len = (unsigned short)Len;
        memcpy(rx->Rx[rx->RxCount].Data, Data, Len);
        rx->RxCount++;
    }
}

void Eth_Host_InjectRx(uint8 CtrlIdx, unsigned int FrameType, const unsigned char * Data, unsigned int Len)
{
    if ((Data != NULL) && (Len <= ETH_HOST_MAX_FRAME_LEN))
    {
        Eth_Host_deliver(CtrlIdx, (Eth_FrameType)FrameType, Data, Len);
    }
}

/* One polling cycle: the queues of the controllers are sent on the wire,
 * the receive queues are handed to EthIf, the sent buffers are confirmed. */
void Eth_Host_Process(void)
{
    unsigned int index;
    for (index = 0U; index < ETH_HOST_MAX_CTRL; index++)
    {
        Eth_HostController * ctrl = &Eth_Host_Ctrls[index];
        unsigned int frame;
        Eth_HostController * peer;

        if (ctrl->Cfg == NULL)
        {
            continue;
        }
        peer = Eth_Host_ctrl((uint8)ctrl->Peer);
        for (frame = 0U; frame < ctrl->TxQueueCount; frame++)
        {
            unsigned char buf = ctrl->TxQueue[frame];
            ctrl->Tx[buf].State = ETH_HOST_BUF_SENT;
            /* The source address of a frame on the wire is the address of the sender. */
            memcpy(&ctrl->Tx[buf].Data[ETH_PHYS_ADDR_LEN], ctrl->PhysAddr, ETH_PHYS_ADDR_LEN);
            if (peer != NULL)
            {
                Eth_Host_deliver((uint8)ctrl->Peer, ctrl->Tx[buf].Type, ctrl->Tx[buf].Data, ctrl->Tx[buf].Len);
            }
        }
        ctrl->TxQueueCount = 0U;
    }
    for (index = 0U; index < ETH_HOST_MAX_CTRL; index++)
    {
        Eth_HostController * ctrl = &Eth_Host_Ctrls[index];
        unsigned int frame;

        if (ctrl->Cfg == NULL)
        {
            continue;
        }
        for (frame = 0U; frame < ctrl->RxCount; frame++)
        {
            EthIf_RxIndication((uint8)index, ctrl->Rx[frame].Type, STD_FALSE, ctrl->Rx[frame].Data,
                               ctrl->Rx[frame].Len);
        }
        ctrl->RxCount = 0U;
    }
    for (index = 0U; index < ETH_HOST_MAX_CTRL; index++)
    {
        Eth_HostController * ctrl = &Eth_Host_Ctrls[index];
        unsigned int buf;

        if (ctrl->Cfg == NULL)
        {
            continue;
        }
        for (buf = 0U; buf < ETH_HOST_MAX_TX_BUFS; buf++)
        {
            if (ctrl->Tx[buf].State == ETH_HOST_BUF_SENT)
            {
                EthIf_TxConfirmation((uint8)index, (Eth_BufIdxType)buf);
                ctrl->Tx[buf].State = ETH_HOST_BUF_FREE;
            }
        }
    }
}
