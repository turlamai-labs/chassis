/**
 * @file Can.h
 * @module Can
 * @brief CAN driver interface.
 * @description
 *   Services the CAN interface calls on the driver of the project, and the
 *   callbacks the driver makes to the CAN interface. The API follows the
 *   AUTOSAR SWS Can. The project supplies the driver that drives its CAN
 *   controller; `ports/host/Can_Host.c` is a complete reference for the
 *   host that shows the expected behaviour and serves the unit tests.
 *
 *   Data is exchanged by copying: the driver copies the frame into its
 *   transmit queue in Can_Write and hands received frames to CanIf in the
 *   interrupt context of the controller (or in the polling main function).
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CAN_H
#define CAN_H

#include "Std_Types.h"
#include "Can_GeneralTypes.h"
#include "Can_Types.h"

/* Development errors of the module. */
#define CAN_E_UNINIT                   (0x01U)  /* Service called before Can_Init. */
#define CAN_E_INVALID_CONTROLLER       (0x02U)  /* Controller identifier out of range. */
#define CAN_E_INVALID_HTH              (0x03U)  /* Transmit handle does not belong to a started controller. */
#define CAN_E_PARAM_POINTER            (0x04U)  /* Required pointer is NULL_PTR. */
#define CAN_E_PARAM_DATA_LENGTH        (0x05U)  /* Frame length exceeds the capacity of the controller. */
#define CAN_E_TRANSITION               (0x06U)  /* Requested mode change is not allowed in the current mode. */

/**
 * @brief Initialize every controller of the ECU with the configuration.
 * @param[in] Config Configuration of the ECU. Must not be NULL_PTR.
 * @return void
 * @details Controllers are configured but stay stopped; each one is
 *      started with Can_SetControllerMode(CAN_CS_STARTED).
 * @post Module state is CAN_READY; every controller is CAN_CS_STOPPED.
 * @reentrant Not reentrant: initializes the shared driver state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_Can_00001
 */
void Can_Init(const Can_ConfigType * Config);

/**
 * @brief Put the driver into the uninitialized state and stop every controller.
 * @return void
 * @post Module state is CAN_UNINIT; frames still queued are dropped without confirmation.
 * @reentrant Not reentrant: modifies the shared driver state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_Can_00001
 */
void Can_DeInit(void);

/**
 * @brief Change the operating mode of one controller.
 * @param[in] Controller Identifier of the controller. Range: 0 to CanControllerCount minus one.
 * @param[in] Transition Requested mode.
 * @return E_OK when the controller changed into the requested mode,
 *      E_NOT_OK when the transition is not allowed or the controller did
 *      not respond.
 * @details Allowed transitions: STOPPED to STARTED, STARTED to STOPPED,
 *      STOPPED to SLEEP, SLEEP to STOPPED. A controller that is in bus off
 *      has to be stopped before it is started again.
 * @reentrant Not reentrant: modifies the state of the controller.
 * @isr Not callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_Can_00002
 */
Std_ReturnType Can_SetControllerMode(CanControllerIdType Controller, Can_ControllerStateType Transition);

/**
 * @brief Read the operating mode of one controller.
 * @param[in] Controller Identifier of the controller. Range: 0 to CanControllerCount minus one.
 * @param[out] ControllerModePtr Mode of the controller. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers; the state read is atomic.
 * @isr Not callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_Can_00002
 */
Std_ReturnType Can_GetControllerMode(CanControllerIdType Controller, Can_ControllerStateType * ControllerModePtr);

/**
 * @brief Read the error state of one controller.
 * @param[in] Controller Identifier of the controller. Range: 0 to CanControllerCount minus one.
 * @param[out] ErrorStatePtr Error state. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_Can_00003
 */
Std_ReturnType Can_GetControllerErrorState(CanControllerIdType Controller, Can_ErrorStateType * ErrorStatePtr);

/**
 * @brief Read the transmit error counter of one controller.
 * @param[in] Controller Identifier of the controller. Range: 0 to CanControllerCount minus one.
 * @param[out] TxErrorCounterPtr Counter value, 0 to 255. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_Can_00003
 */
Std_ReturnType Can_GetControllerTxErrorCounter(CanControllerIdType Controller, uint8 * TxErrorCounterPtr);

/**
 * @brief Read the receive error counter of one controller.
 * @param[in] Controller Identifier of the controller. Range: 0 to CanControllerCount minus one.
 * @param[out] RxErrorCounterPtr Counter value, 0 to 255. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_Can_00003
 */
Std_ReturnType Can_GetControllerRxErrorCounter(CanControllerIdType Controller, uint8 * RxErrorCounterPtr);

/**
 * @brief Set the baud rate of one stopped controller.
 * @param[in] Controller Identifier of the controller. Range: 0 to CanControllerCount minus one.
 * @param[in] Baudrate Baud rate in bits per second that the controller supports.
 * @return E_OK when the baud rate was set, E_NOT_OK when the controller
 *      is not stopped or does not support the baud rate.
 * @reentrant Not reentrant: modifies the configuration of the controller.
 * @isr Not callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_Can_00004
 */
Std_ReturnType Can_SetBaudrate(CanControllerIdType Controller, uint32 Baudrate);

/**
 * @brief Read the current baud rate of one controller.
 * @param[in] Controller Identifier of the controller. Range: 0 to CanControllerCount minus one.
 * @param[out] BaudratePtr Baud rate in bits per second. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_Can_00004
 */
Std_ReturnType Can_GetBaudrate(CanControllerIdType Controller, uint32 * BaudratePtr);

/**
 * @brief Copy a frame into the transmit queue of the controller that owns the handle.
 * @param[in] Hth Hardware transmit handle. Range: 0 to 255.
 * @param[in] PduInfo Frame to send. Must not be NULL_PTR; sdu must not be NULL_PTR; length 0 to 64.
 * @return CAN_OK when the frame is queued, CAN_BUSY when the queue is
 *      full, CAN_NOT_OK when the controller is not started or the handle
 *      is unknown.
 * @details The frame is confirmed later with CanIf_TxConfirmation in the
 *      interrupt context of the controller or in Can_MainFunction_Write.
 * @reentrant Not reentrant for one controller: the transmit queue is shared with the interrupt context.
 * @isr Not callable from interrupt context.
 * @serviceId 0x0A
 * @srs SRS_Can_00005
 */
Can_ReturnType Can_Write(Can_HwHandleType Hth, const Can_PduType * PduInfo);

/**
 * @brief Process the transmit queue: give the frames the hardware sent
 *        and report bus off events when the driver polls the controller.
 * @return void
 * @details Called cyclically. A driver that works with interrupts only
 *      keeps this function empty.
 * @reentrant Not reentrant: walks the transmit queues.
 * @isr Not callable from interrupt context.
 * @serviceId 0x0B
 * @srs SRS_Can_00005
 */
void Can_MainFunction_Write(void);

/* Callbacks of the CAN interface, called by the driver. */
void CanIf_TxConfirmation(PduIdType CanTxPduId);
void CanIf_RxIndication(uint8 Hrh, Can_HwType * Mailbox, const Can_PduType * PduInfoPtr);
void CanIf_ControllerBusOff(uint8 ControllerId);
void CanIf_ControllerErrorStateNotification(uint8 ControllerId, Can_ErrorStateType ErrorState);
void CanIf_ControllerModeIndication(uint8 ControllerId, Can_ControllerStateType ControllerMode);

#endif /* CAN_H */
