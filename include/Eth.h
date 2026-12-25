/**
 * @file Eth.h
 * @module Eth
 * @brief Ethernet driver interface.
 * @description
 *   Services the Ethernet interface calls on the driver of the project, and
 *   the callbacks the driver makes to the Ethernet interface. The API follows
 *   the AUTOSAR SWS Eth Driver. The project supplies the driver that drives
 *   its Ethernet controller; `ports/host/Eth_Host.c` is a complete reference
 *   for the host that shows the expected behaviour and serves the unit
 *   tests.
 *
 *   Data is exchanged by buffer handover: the upper layer fills a transmit
 *   buffer it got from Eth_ProvideTxBuffer and hands it to Eth_Transmit; the
 *   driver keeps the buffer until it confirms it with EthIf_TxConfirmation.
 *   Received frames are handed to EthIf_RxIndication in the interrupt
 *   context of the controller (or in the polling main function) and belong
 *   to the driver again once the call returns; EthIf copies what a user
 *   keeps. The stack therefore uses the push model and does not provide
 *   Eth_Receive.
 *
 *   Frames are handed over without the frame check sequence: the driver
 *   appends it on transmit and removes it on reception.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef ETH_H
#define ETH_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "Eth_GeneralTypes.h"
#include "Eth_Types.h"

/* Development errors of the module. */
#define ETH_E_UNINIT                   (0x01U)  /* Service called before Eth_Init. */
#define ETH_E_INVALID_CTRL             (0x02U)  /* Controller identifier out of range. */
#define ETH_E_PARAM_POINTER            (0x03U)  /* Required pointer is NULL_PTR. */
#define ETH_E_INVALID_BUFIDX           (0x04U)  /* Buffer index does not belong to a transmit buffer of the controller. */
#define ETH_E_PARAM_DATA_LENGTH        (0x05U)  /* Frame length exceeds the capacity of the controller. */
#define ETH_E_TRANSITION               (0x06U)  /* Requested mode change is not allowed in the current mode. */

/**
 * @brief Initialize every controller of the ECU with the configuration.
 * @param[in] Config Configuration of the ECU. Must not be NULL_PTR.
 * @return void
 * @details Controllers are configured but stay down; each one is
 *      started with Eth_SetControllerMode(ETH_MODE_ACTIVE).
 * @post Module state is ETH_READY; every controller is ETH_MODE_DOWN.
 * @reentrant Not reentrant: initializes the shared driver state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_Eth_00001
 */
void Eth_Init(const Eth_ConfigType * Config);

/**
 * @brief Change the operating mode of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] CtrlMode Requested mode.
 * @return E_OK when the controller changed into the requested mode,
 *      E_NOT_OK when the controller did not respond.
 * @details A controller that is down drops the frames of its transmit
 *      queue without confirmation and does not receive.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_Eth_00002
 */
Std_ReturnType Eth_SetControllerMode(uint8 CtrlIdx, Eth_ModeType CtrlMode);

/**
 * @brief Read the operating mode of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[out] CtrlModePtr Mode of the controller. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers; the state read is atomic.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_Eth_00002
 */
Std_ReturnType Eth_GetControllerMode(uint8 CtrlIdx, Eth_ModeType * CtrlModePtr);

/**
 * @brief Read the duplex mode of the link of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[out] DuplexModePtr Duplex mode of the link. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_Eth_00003
 */
Std_ReturnType Eth_GetDuplexMode(uint8 CtrlIdx, Eth_DuplexModeType * DuplexModePtr);

/**
 * @brief Read the speed of the link of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[out] BusSpeedPtr Speed of the link. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_Eth_00003
 */
Std_ReturnType Eth_GetBusSpeed(uint8 CtrlIdx, Eth_BusSpeedType * BusSpeedPtr);

/**
 * @brief Set the media-independent interface mode of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] MiiConfig Requested mode.
 * @return E_OK when the mode was set, E_NOT_OK when the controller did
 *      not accept it.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_Eth_00004
 */
Std_ReturnType Eth_SetMiiConfig(uint8 CtrlIdx, Eth_MiiConfigType MiiConfig);

/**
 * @brief Read one register of the transceiver of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] TrcvIdx Index of the transceiver. Range: 0 to 3.
 * @param[in] RegIdx Index of the register. Range: 0 to 31.
 * @param[out] RegValPtr Value of the register. Must not be NULL_PTR.
 * @return E_OK when the register was read, E_NOT_OK when the transceiver
 *      did not answer or after a development error.
 * @reentrant Reentrant for different transceivers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_Eth_00005
 */
Std_ReturnType Eth_ReadMii(uint8 CtrlIdx, uint8 TrcvIdx, uint8 RegIdx, uint16 * RegValPtr);

/**
 * @brief Write one register of the transceiver of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] TrcvIdx Index of the transceiver. Range: 0 to 3.
 * @param[in] RegIdx Index of the register. Range: 0 to 31.
 * @param[in] RegVal Value to write.
 * @return E_OK when the register was written, E_NOT_OK when the transceiver
 *      did not answer or after a development error.
 * @reentrant Reentrant for different transceivers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_Eth_00005
 */
Std_ReturnType Eth_WriteMii(uint8 CtrlIdx, uint8 TrcvIdx, uint8 RegIdx, uint16 RegVal);

/**
 * @brief Provide one transmit buffer of a controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[out] BufIdxPtr Index of the buffer. Must not be NULL_PTR.
 * @param[in,out] LenPtr Capacity of the buffer in bytes on exit. Must not be NULL_PTR.
 * @param[out] BufPtrPtr Start of the buffer. Must not be NULL_PTR.
 * @return BUFREQ_OK when a buffer was provided, BUFREQ_BUSY when every
 *      buffer of the controller is in use, BUFREQ_NOT_OK after a
 *      development error or when the controller is down.
 * @details The buffer is reserved until Eth_Transmit is called with its
 *      index or Eth_DropTxBuffer releases it.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_Eth_00006
 */
BufReq_ReturnType Eth_ProvideTxBuffer(uint8 CtrlIdx, Eth_BufIdxType * BufIdxPtr, uint16 * LenPtr,
                                   Eth_DataType ** BufPtrPtr);

/**
 * @brief Release a transmit buffer that will not be sent.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] BufIdx Index of the buffer, as Eth_ProvideTxBuffer returned it.
 * @return E_OK when the buffer was released, E_NOT_OK after a development error.
 * @reentrant Reentrant for different buffers.
 * @isr Callable from interrupt context.
 * @serviceId 0x10
 * @srs SRS_Eth_00006
 */
Std_ReturnType Eth_DropTxBuffer(uint8 CtrlIdx, Eth_BufIdxType BufIdx);

/**
 * @brief Queue a transmit buffer for sending.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] BufIdx Index of the buffer, as Eth_ProvideTxBuffer returned it.
 * @param[in] FrameType EtherType of the frame.
 * @param[in] TxThreshold Whether the frame leaves with the next burst.
 * @param[in] LenByte Length of the frame in the buffer, without FCS.
 * @param[in] CrcMode Where the frame check sequence goes.
 * @return E_OK when the buffer was queued, E_NOT_OK after a development
 *      error or when the controller is down.
 * @details The buffer stays with the driver until EthIf_TxConfirmation
 *      is called with its index.
 * @reentrant Reentrant for different buffers.
 * @isr Callable from interrupt context.
 * @serviceId 0x11
 * @srs SRS_Eth_00006
 */
Std_ReturnType Eth_Transmit(uint8 CtrlIdx, Eth_BufIdxType BufIdx, Eth_FrameType FrameType,
                            boolean TxThreshold, uint16 LenByte, Eth_CrcModeType CrcMode);

/**
 * @brief Read the physical address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[out] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes for the address. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x12
 * @srs SRS_Eth_00007
 */
Std_ReturnType Eth_GetPhysAddr(uint8 CtrlIdx, uint8 * PhysAddrPtr);

/**
 * @brief Set the physical address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes with the address. Must not be NULL_PTR.
 * @return E_OK when the address was set, E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x13
 * @srs SRS_Eth_00007
 */
Std_ReturnType Eth_SetPhysAddr(uint8 CtrlIdx, const uint8 * PhysAddrPtr);

/**
 * @brief Add a physical address to or remove it from the filter of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthCtrlCount minus one.
 * @param[in] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes with the address. Must not be NULL_PTR.
 * @param[in] FilterAction Whether the address is accepted afterwards.
 * @return E_OK when the filter was changed, E_NOT_OK when the filter is
 *      full or after a development error.
 * @reentrant Not reentrant: modifies the filter of the controller.
 * @isr Not callable from interrupt context.
 * @serviceId 0x14
 * @srs SRS_Eth_00007
 */
Std_ReturnType Eth_UpdatePhysAddrFilter(uint8 CtrlIdx, const uint8 * PhysAddrPtr,
                                         Eth_FilterActionType FilterAction);

#endif /* ETH_H */
