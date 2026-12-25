/**
 * @file EthIf.h
 * @module EthIf
 * @brief Ethernet interface.
 * @description
 *   Layer between the Ethernet driver and the users of Ethernet frames:
 *   TcpIp for IP frames and, later, EthTSyn for time synchronization. The
 *   API follows the AUTOSAR SWS Eth Interface.
 *
 *   The interface keeps the operating mode of every controller, hands out
 *   transmit buffers with room for the VLAN tag of the controller, inserts
 *   the tag on transmit and removes it on reception, and routes every
 *   received frame by its EtherType to the user the configuration names.
 *   Frames of an EtherType without a user are dropped.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef ETHIF_H
#define ETHIF_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "Eth_GeneralTypes.h"
#include "EthIf_Types.h"

/* Development errors of the module. */
#define ETHIF_E_UNINIT                 (0x01U)  /* Service called before EthIf_Init. */
#define ETHIF_E_INVALID_CTRL           (0x02U)  /* Controller identifier out of range. */
#define ETHIF_E_PARAM_POINTER          (0x03U)  /* Required pointer is NULL_PTR. */
#define ETHIF_E_INVALID_BUFIDX         (0x04U)  /* Buffer index does not belong to the controller. */
#define ETHIF_E_INVALID_VLAN           (0x05U)  /* Received VLAN tag carries an identifier the controller does not use. */

/**
 * @brief Initialize the interface with the configuration.
 * @param[in] ConfigPtr Configuration of the ECU. Must not be NULL_PTR.
 * @return void
 * @details Every controller is put into the transmit state of its
 *      configuration; the controllers themselves are started by the
 *      project with EthIf_SetControllerMode.
 * @post Module state is ETHIF_CS_DOWN for every controller.
 * @reentrant Not reentrant: initializes the shared state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_EthIf_00001
 */
void EthIf_Init(const EthIf_ConfigType * ConfigPtr);

/**
 * @brief Change the operating mode of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] CtrlMode Requested mode.
 * @return E_OK when the controller changed into the requested mode,
 *      E_NOT_OK when the driver did not change the mode or after a
 *      development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_EthIf_00002
 */
Std_ReturnType EthIf_SetControllerMode(uint8 CtrlIdx, EthIf_ControllerModeType CtrlMode);

/**
 * @brief Read the operating mode of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] CtrlModePtr Mode of the controller. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_EthIf_00002
 */
Std_ReturnType EthIf_GetControllerMode(uint8 CtrlIdx, EthIf_ControllerModeType * CtrlModePtr);

/**
 * @brief Set the transmit state of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] TxModeState Requested transmit state.
 * @return E_OK when the state was set, E_NOT_OK after a development error.
 * @details A controller that is offline drops the frames of the users at
 *      EthIf_Transmit.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_EthIf_00003
 */
Std_ReturnType EthIf_SetTxModeState(uint8 CtrlIdx, EthIf_TxModeStateType TxModeState);

/**
 * @brief Read the duplex mode of the link of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] DuplexModePtr Duplex mode of the link. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_EthIf_00004
 */
Std_ReturnType EthIf_GetDuplexMode(uint8 CtrlIdx, Eth_DuplexModeType * DuplexModePtr);

/**
 * @brief Read the speed of the link of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] BusSpeedPtr Speed of the link. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_EthIf_00004
 */
Std_ReturnType EthIf_GetBusSpeed(uint8 CtrlIdx, Eth_BusSpeedType * BusSpeedPtr);

/**
 * @brief Read the physical address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes for the address. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_EthIf_00005
 */
Std_ReturnType EthIf_GetPhysAddr(uint8 CtrlIdx, uint8 * PhysAddrPtr);

/**
 * @brief Set the physical address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes with the address. Must not be NULL_PTR.
 * @return E_OK when the address was set, E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_EthIf_00005
 */
Std_ReturnType EthIf_SetPhysAddr(uint8 CtrlIdx, const uint8 * PhysAddrPtr);

/**
 * @brief Add a physical address to or remove it from the filter of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes with the address. Must not be NULL_PTR.
 * @param[in] FilterAction Whether the address is accepted afterwards.
 * @return E_OK when the filter was changed, E_NOT_OK after a development error.
 * @reentrant Not reentrant: modifies the filter of the controller.
 * @isr Not callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_EthIf_00005
 */
Std_ReturnType EthIf_UpdatePhysAddrFilter(uint8 CtrlIdx, const uint8 * PhysAddrPtr,
                                           Eth_FilterActionType FilterAction);

/**
 * @brief Provide one transmit buffer of a controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] BufIdxPtr Index of the buffer. Must not be NULL_PTR.
 * @param[in,out] LenPtr Capacity of the buffer in bytes on exit. Must not be NULL_PTR.
 * @param[out] BufPtrPtr Start of the buffer. Must not be NULL_PTR.
 * @return BUFREQ_OK when a buffer was provided, BUFREQ_BUSY when every
 *      buffer of the controller is in use, BUFREQ_NOT_OK after a
 *      development error or when the controller is down or offline.
 * @details The buffer takes a complete frame: destination and source
 *      address, EtherType or length and payload. With ETHIF_VLAN_SUPPORT
 *      four bytes of room for the tag are kept at the end of the buffer
 *      of a controller with a VLAN identifier, so the capacity is four
 *      bytes shorter than the buffer of the driver.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x10
 * @srs SRS_EthIf_00006
 */
BufReq_ReturnType EthIf_ProvideTxBuffer(uint8 CtrlIdx, Eth_BufIdxType * BufIdxPtr, uint16 * LenPtr,
                                     Eth_DataType ** BufPtrPtr);

/**
 * @brief Queue a transmit buffer of a controller for sending.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] BufIdx Index of the buffer, as EthIf_ProvideTxBuffer returned it.
 * @param[in] FrameType EtherType of the frame without a VLAN tag.
 * @param[in] TxThreshold Whether the frame leaves with the next burst.
 * @param[in] LenByte Length of the frame in the buffer, without FCS.
 * @param[in] CrcMode Where the frame check sequence goes.
 * @return E_OK when the buffer was queued, E_NOT_OK after a development
 *      error or when the controller is down or offline.
 * @details With ETHIF_VLAN_SUPPORT the tag of the controller is inserted
 *      behind the source address of the frame, the EtherType of the frame
 *      on the wire becomes ETH_FRAME_TYPE_VLAN and the frame grows by
 *      four bytes; LenByte counts the frame without the tag.
 * @reentrant Reentrant for different buffers.
 * @isr Callable from interrupt context.
 * @serviceId 0x11
 * @srs SRS_EthIf_00006
 */
Std_ReturnType EthIf_Transmit(uint8 CtrlIdx, Eth_BufIdxType BufIdx, Eth_FrameType FrameType,
                              boolean TxThreshold, uint16 LenByte, Eth_CrcModeType CrcMode);

/**
 * @brief Release a transmit buffer that will not be sent.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] BufIdx Index of the buffer, as EthIf_ProvideTxBuffer returned it.
 * @return E_OK when the buffer was released, E_NOT_OK after a development error.
 * @reentrant Reentrant for different buffers.
 * @isr Callable from interrupt context.
 * @serviceId 0x12
 * @srs SRS_EthIf_00006
 */
Std_ReturnType EthIf_DropTxBuffer(uint8 CtrlIdx, Eth_BufIdxType BufIdx);

/**
 * @brief The driver confirms that it sent a frame.
 * @param[in] CtrlIdx Identifier of the controller that sent the frame.
 * @param[in] BufIdx Index of the transmit buffer of the frame.
 * @return void
 * @details The buffer belongs to the driver again; the user of the
 *      interface hears about the confirmation through the callback of
 *      the configuration.
 * @reentrant Reentrant for different buffers.
 * @isr Callable from interrupt context.
 * @serviceId 0x13
 * @srs SRS_EthIf_00007
 */
void EthIf_TxConfirmation(uint8 CtrlIdx, Eth_BufIdxType BufIdx);

/**
 * @brief The driver hands over a frame it received.
 * @param[in] CtrlIdx Identifier of the controller that received the frame.
 * @param[in] FrameType EtherType of the frame as it arrived.
 * @param[in] IsTcAvailable Whether the frame carries a time synchronization message.
 * @param[in] DataPtr Frame bytes, destination address first; belongs to the driver.
 * @param[in] LenByte Length of the frame in bytes, without FCS.
 * @return void
 * @details A VLAN tag with the identifier of the controller is removed
 *      before the frame reaches its user; a tag with another identifier
 *      is reported as a development error and the frame is dropped.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x14
 * @srs SRS_EthIf_00007
 */
void EthIf_RxIndication(uint8 CtrlIdx, Eth_FrameType FrameType, boolean IsTcAvailable,
                        Eth_DataType * DataPtr, uint16 LenByte);

#endif /* ETHIF_H */
