/**
 * @file Eth_Host.h
 * @module Eth
 * @brief Test interface of the reference Ethernet driver for the host.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only reference code. Not subject to MISRA C:2012.
 */
#ifndef ETH_HOST_H
#define ETH_HOST_H

#include "Std_Types.h"

/** Forget every controller; the next Eth_Init configures them again. */
void Eth_Host_Reset(void);

/** Name the controller that receives the frames one controller sends. */
void Eth_Host_SetPeer(uint8 CtrlIdx, uint8 Peer);

/** Frames one controller has queued for sending. */
unsigned int Eth_Host_TxQueueCount(uint8 CtrlIdx);

/** Frames one controller could not queue for sending. */
unsigned int Eth_Host_TxDropped(uint8 CtrlIdx);

/** Frames the wire dropped for one controller: not for its addresses, or its queue was full. */
unsigned int Eth_Host_RxDropped(uint8 CtrlIdx);

/** Puts a frame into the receive queue of one controller as if it arrived. */
void Eth_Host_InjectRx(uint8 CtrlIdx, unsigned int FrameType, const unsigned char * Data, unsigned int Len);

/** One polling cycle: sends the queued frames on the wire, hands the received
 *  frames to EthIf_RxIndication and confirms the sent buffers. */
void Eth_Host_Process(void);

#endif /* ETH_HOST_H */
