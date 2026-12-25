/**
 * @file EthTSyn_Host.h
 * @module EthTSyn_Host
 * @brief Reference timestamp ports of the Ethernet time synchronization for the host.
 * @description
 *   The host keeps one ingress and one egress time stamp per controller;
 *   the tests set them before a frame is injected or sent.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only reference code. Not subject to MISRA C:2012.
 */

#ifndef ETHTSYN_HOST_H
#define ETHTSYN_HOST_H

#include "Std_Types.h"
#include "StbM_Types.h"

/** Controllers with a time stamp of the host. */
#define ETHTSYN_HOST_CONTROLLERS   (2U)

/**
 * @brief Clear the time stamps and the counters.
 */
void EthTSyn_Host_Reset(void);

/**
 * @brief Set the ingress time stamp of the next received frame of a controller.
 * @param[in] ctrlIdx Controller.
 * @param[in] seconds Seconds.
 * @param[in] nanoseconds Nanoseconds.
 */
void EthTSyn_Host_SetRx(uint8 ctrlIdx, uint32 seconds, uint32 nanoseconds);

/**
 * @brief Set the egress time stamp of the next transmitted frame of a controller.
 * @param[in] ctrlIdx Controller.
 * @param[in] seconds Seconds.
 * @param[in] nanoseconds Nanoseconds.
 */
void EthTSyn_Host_SetTx(uint8 ctrlIdx, uint32 seconds, uint32 nanoseconds);

/**
 * @brief Read how often the egress port was asked for a time.
 * @return Number of calls.
 */
unsigned int EthTSyn_Host_TxCalls(void);

#endif /* ETHTSYN_HOST_H */
