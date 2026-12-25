/**
 * @file CanIf.h
 * @module CanIf
 * @brief CAN interface between the CAN driver and the PDU router.
 * @description
 *   Services the upper layer (PduR) calls and callbacks of the lower
 *   layer (Can). The API follows the AUTOSAR SWS CanIf so that the
 *   module can replace a commercial CanIf without changes above or
 *   below it.
 *
 *   The module holds no frame data. A transmit request is handed to the
 *   driver as it is; a received frame is handed to PduR as it is. It
 *   maps PDU identifiers to hardware handles and CAN identifiers, filters
 *   received frames by controller, handle and identifier, and keeps the
 *   mode of every controller.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CANIF_H
#define CANIF_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "Can_GeneralTypes.h"
#include "CanIf_Types.h"

/* Development errors of the module. */
#define CANIF_E_UNINIT                 (0x01U)  /* Service called before CanIf_Init. */
#define CANIF_E_PARAM_POINTER          (0x02U)  /* Required pointer is NULL_PTR. */
#define CANIF_E_PARAM_CONTROLLERID     (0x03U)  /* Controller identifier out of range. */
#define CANIF_E_INVALID_TXPDUID        (0x04U)  /* Transmit PDU identifier out of range. */
#define CANIF_E_INVALID_RXPDUID        (0x05U)  /* Received frame matches no configured PDU. */
#define CANIF_E_TRANSITION             (0x06U)  /* Requested mode change is not allowed in the current mode. */
#define CANIF_E_INIT_FAILED            (0x07U)  /* Configuration does not fit the compiled limits. */

/**
 * @brief Initialize the CAN interface with the given configuration.
 * @param[in] ConfigPtr Configuration of the ECU. Must not be NULL_PTR.
 * @return void
 * @post Every controller is CANIF_CS_STOPPED; received frames are
 *       filtered and transmitted frames are routed with the new
 *       configuration.
 * @reentrant Not reentrant: initializes the shared module state.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_CanIf_00001
 */
void CanIf_Init(const CanIf_ConfigType * ConfigPtr);

/**
 * @brief Change the mode of one controller.
 * @param[in] ControllerId Identifier of the controller. Range: 0 to CanIfControllerCount minus one.
 * @param[in] ControllerMode Requested mode.
 * @return E_OK when the controller is in the requested mode, E_NOT_OK
 *      when the driver refused the change or the transition is not
 *      allowed (SLEEP can only be left for STOPPED, STARTED only
 *      reached from STOPPED).
 * @details A controller in bus off is CANIF_CS_STOPPED; it is started
 *      again with this service.
 * @reentrant Not reentrant: modifies the mode of the controller.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_CanIf_00002
 */
Std_ReturnType CanIf_SetControllerMode(uint8 ControllerId, CanIf_ControllerModeType ControllerMode);

/**
 * @brief Read the mode of one controller.
 * @param[in] ControllerId Identifier of the controller. Range: 0 to CanIfControllerCount minus one.
 * @param[out] ControllerModePtr Mode of the controller. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_CanIf_00002
 */
Std_ReturnType CanIf_GetControllerMode(uint8 ControllerId, CanIf_ControllerModeType * ControllerModePtr);

/**
 * @brief Read the error state of one controller.
 * @param[in] ControllerId Identifier of the controller. Range: 0 to CanIfControllerCount minus one.
 * @param[out] ErrorStatePtr Error state. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_CanIf_00003
 */
Std_ReturnType CanIf_GetControllerErrorState(uint8 ControllerId, Can_ErrorStateType * ErrorStatePtr);

/**
 * @brief Read the transmit error counter of one controller.
 * @param[in] ControllerId Identifier of the controller. Range: 0 to CanIfControllerCount minus one.
 * @param[out] TxErrorCounterPtr Counter value, 0 to 255. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_CanIf_00003
 */
Std_ReturnType CanIf_GetControllerTxErrorCounter(uint8 ControllerId, uint8 * TxErrorCounterPtr);

/**
 * @brief Read the receive error counter of one controller.
 * @param[in] ControllerId Identifier of the controller. Range: 0 to CanIfControllerCount minus one.
 * @param[out] RxErrorCounterPtr Counter value, 0 to 255. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant for different controllers.
 * @isr Not callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_CanIf_00003
 */
Std_ReturnType CanIf_GetControllerRxErrorCounter(uint8 ControllerId, uint8 * RxErrorCounterPtr);

/**
 * @brief Request the transmission of one PDU.
 * @param[in] CanTxPduId Identifier of the PDU. Range: 0 to CanIfTxPduCount minus one.
 * @param[in] PduInfoPtr Length and data of the frame. Must not be NULL_PTR;
 *            SduDataPtr must not be NULL_PTR; SduLength 0 to 64.
 * @return E_OK when the driver queued the frame, E_NOT_OK when the
 *      controller is not started or the driver refused the frame.
 * @details The data is copied by the driver. The confirmation is given
 *      to PduR_CanIfTxConfirmation when the driver reports the frame.
 * @reentrant Not reentrant: the transmit queue of the controller is shared with the interrupt context.
 * @isr Not callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_CanIf_00004
 */
Std_ReturnType CanIf_Transmit(PduIdType CanTxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Report the reception of a frame.
 * @param[in] Hrh Hardware receive handle the frame arrived on.
 * @param[in] Mailbox Controller and identifier of the frame. Must not be NULL_PTR.
 * @param[in] PduInfoPtr Data and length of the frame. Must not be NULL_PTR.
 * @return void
 * @details Called by the driver. The frame is handed to
 *      PduR_CanIfRxIndication with the identifier of the matching PDU;
 *      a frame that matches no PDU is dropped and reported as
 *      CANIF_E_INVALID_RXPDUID.
 * @reentrant Not reentrant: reads the shared configuration.
 * @isr Callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_CanIf_00005
 */
void CanIf_RxIndication(uint8 Hrh, Can_HwType * Mailbox, const Can_PduType * PduInfoPtr);

/**
 * @brief Confirm the transmission of a frame.
 * @param[in] CanTxPduId Identifier of the PDU, as handed to Can_Write.
 * @return void
 * @details Called by the driver; forwarded to PduR_CanIfTxConfirmation.
 * @reentrant Not reentrant: reads the shared configuration.
 * @isr Callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_CanIf_00004
 */
void CanIf_TxConfirmation(PduIdType CanTxPduId);

/**
 * @brief Report bus off of a controller.
 * @param[in] ControllerId Identifier of the controller.
 * @return void
 * @post The controller is CANIF_CS_STOPPED; the CAN state manager is
 *       informed with CanSm_ControllerBusOff.
 * @reentrant Not reentrant: modifies the mode of the controller.
 * @isr Callable from interrupt context.
 * @serviceId 0x0A
 * @srs SRS_CanIf_00006
 */
void CanIf_ControllerBusOff(uint8 ControllerId);

/**
 * @brief Report a change of the error state of a controller.
 * @param[in] ControllerId Identifier of the controller.
 * @param[in] ErrorState New error state.
 * @return void
 * @details Forwarded to the CAN state manager.
 * @reentrant Reentrant for different controllers.
 * @isr Callable from interrupt context.
 * @serviceId 0x0B
 * @srs SRS_CanIf_00006
 */
void CanIf_ControllerErrorStateNotification(uint8 ControllerId, Can_ErrorStateType ErrorState);

/**
 * @brief Report that a controller reached a requested mode.
 * @param[in] ControllerId Identifier of the controller.
 * @param[in] ControllerMode Mode the controller is in.
 * @return void
 * @details Called by drivers that change the mode asynchronously;
 *       forwarded to the CAN state manager.
 * @reentrant Not reentrant: modifies the mode of the controller.
 * @isr Callable from interrupt context.
 * @serviceId 0x0C
 * @srs SRS_CanIf_00002
 */
void CanIf_ControllerModeIndication(uint8 ControllerId, Can_ControllerStateType ControllerMode);

/* Callbacks of the CAN state manager, called by the CAN interface. */
void CanSm_ControllerBusOff(uint8 ControllerId);
void CanSm_ControllerErrorStateNotification(uint8 ControllerId, Can_ErrorStateType ErrorState);
void CanSm_ControllerModeIndication(uint8 ControllerId, CanIf_ControllerModeType ControllerMode);

#endif /* CANIF_H */
