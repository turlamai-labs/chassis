/**
 * @file EthTSyn.h
 * @module EthTSyn
 * @brief Ethernet time synchronization: IEEE 802.1AS messages over the Ethernet interface.
 * @description
 *   Every time domain listens to the PTP messages of its domain on its
 *   Ethernet controller. A Sync message, with the precise origin time
 *   of its Follow_Up when the sender uses two steps, is corrected by
 *   the correction fields and by the measured link delay and handed to
 *   the synchronized time base manager with StbM_BusSetGlobalTime. The
 *   link delay is measured with Pdelay requests: the module sends a
 *   Pdelay_Req, takes its egress time t1 from the transmit timestamp
 *   port, and answers to the Pdelay_Resp (receive time t2 of the peer,
 *   own receive time t4 from the receive timestamp port) and
 *   Pdelay_Resp_Follow_Up (peer egress time t3) with the delay
 *   ((t2 - t1) + (t3 - t4)) / 2. The two timestamp ports at the end of
 *   this file are implemented by the project; ports/host/EthTSyn_Host.c
 *   is the reference for the host tests.
 * @srs SRS_EthTSyn_00001 SRS_EthTSyn_00002 SRS_EthTSyn_00003 SRS_EthTSyn_00004 SRS_EthTSyn_00005 SRS_EthTSyn_00006
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef ETHTSYN_H
#define ETHTSYN_H

#include "Std_Types.h"
#include "Eth.h"
#include "EthTSyn_Types.h"

/** Identifier of the module for the development error reports. */
#define ETHTSYN_MODULE_ID              (0x0037U)

/** Service identifiers of the development error reports. */
#define ETHTSYN_SID_MAIN_FUNCTION      (0x00U)
#define ETHTSYN_SID_INIT               (0x01U)
#define ETHTSYN_SID_DE_INIT            (0x02U)
#define ETHTSYN_SID_RX_INDICATION      (0x03U)
#define ETHTSYN_SID_GET_STATE          (0x04U)

/** Development error identifiers. */
#define ETHTSYN_E_UNINIT               (0x01U) /**< Service called before EthTSyn_Init. */
#define ETHTSYN_E_PARAM_CTRL           (0x02U) /**< Unknown controller index. */
#define ETHTSYN_E_PARAM_POINTER        (0x03U) /**< Null pointer parameter. */
#define ETHTSYN_E_INIT_FAILED          (0x04U) /**< Inconsistent configuration. */
#define ETHTSYN_E_INVALID_PDU          (0x05U) /**< Frame shorter than the PTP header or message. */
#define ETHTSYN_E_TX_FAILED            (0x06U) /**< The Ethernet interface could not send a Pdelay request. */
#define ETHTSYN_E_TIMESTAMP            (0x07U) /**< A timestamp port did not deliver a time. */

/**
 * @brief Initialize the module with the given configuration.
 * @description The Ethernet interface and the StbM must be initialized first.
 * @param[in] ConfigPtr Configuration; must not be NULL_PTR.
 * @return E_OK when the configuration was accepted, E_NOT_OK otherwise.
 */
Std_ReturnType EthTSyn_Init(const EthTSyn_ConfigType * ConfigPtr);

/**
 * @brief De-initialize the module.
 */
void EthTSyn_DeInit(void);

/**
 * @brief Hand a received PTP frame of a controller to its time domain.
 * @param[in] CtrlIdx Identifier of the controller that received the frame.
 * @param[in] FrameType EtherType of the frame; must be ETHTSYN_FRAME_TYPE.
 * @param[in] DataPtr Frame bytes, destination address first.
 * @param[in] LenByte Length of the frame in bytes, without FCS.
 */
void EthTSyn_RxIndication(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr, uint16 LenByte);

/**
 * @brief Read the state of the time domain of a controller.
 * @param[in] CtrlIdx Identifier of the controller.
 * @param[out] StatePtr State of the domain; must not be NULL_PTR.
 * @return E_OK when the state was read, E_NOT_OK otherwise.
 */
Std_ReturnType EthTSyn_GetState(uint8 CtrlIdx, EthTSyn_StateType * StatePtr);

/**
 * @brief Run the Pdelay measurement of every time domain.
 */
void EthTSyn_MainFunction(void);

/**
 * @brief Port: ingress timestamp of the last frame a controller received.
 * @description Implemented by the project from the receive descriptor of the driver.
 * @param[in] CtrlIdx Identifier of the controller.
 * @param[out] TimestampPtr Receive time of the frame.
 * @return E_OK when the time is known, E_NOT_OK when the driver has no timestamp.
 */
Std_ReturnType EthTSyn_TimestampGetRx(uint8 CtrlIdx, StbM_TimeType * TimestampPtr);

/**
 * @brief Port: egress timestamp of the last frame a controller transmitted.
 * @description Implemented by the project from the transmit confirmation of the driver.
 * @param[in] CtrlIdx Identifier of the controller.
 * @param[out] TimestampPtr Transmit time of the frame.
 * @return E_OK when the time is known, E_NOT_OK when the driver has no timestamp.
 */
Std_ReturnType EthTSyn_TimestampGetTx(uint8 CtrlIdx, StbM_TimeType * TimestampPtr);

#endif /* ETHTSYN_H */
