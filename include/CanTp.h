/**
 * @file CanTp.h
 * @module CanTp
 * @brief CAN transport protocol according to ISO 15765-2.
 * @description
 *   Services of the transport layer for the upper layer (PduR) and the
 *   callbacks of the lower layer (CanIf). The API follows the AUTOSAR SWS
 *   CanTp so that the module can replace a commercial CanTp without
 *   changes above or below it.
 *
 *   Data is exchanged with the upper layer by copying: on reception the
 *   upper layer provides a buffer through PduR_CanTpStartOfReception and
 *   PduR_CanTpCopyRxData; on transmission the upper layer provides the
 *   data through PduR_CanTpCopyTxData. The module never stores a complete
 *   message; only one frame at a time.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CANTP_H
#define CANTP_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "CanTp_Types.h"

/* Development errors of the module. */
#define CANTP_E_UNINIT                (0x01U)  /* Service called before CanTp_Init. */
#define CANTP_E_INVALID_ID            (0x02U)  /* N-SDU identifier out of range. */
#define CANTP_E_INVALID_OPERATION      (0x03U)  /* Service called in a state that does not allow it. */
#define CANTP_E_PARAM_POINTER          (0x04U)  /* Required pointer is NULL_PTR. */
#define CANTP_E_INIT_FAILED            (0x05U)  /* Configuration does not fit the compiled limits. */

/**
 * @brief Initialize the transport layer with the given configuration.
 * @param[in] ConfigPtr Configuration of the ECU. Must not be NULL_PTR.
 * @return void
 * @pre CanTp_Cfg.h and CanTp_Cfg.c of the project must belong to the same
 *      configuration as ConfigPtr.
 * @post All channels are idle; a transmission or reception in progress
 *       is abandoned without reporting to the upper layer.
 * @reentrant Not reentrant: initializes the shared channel states.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_CanTp_00001
 */
void CanTp_Init(const CanTp_ConfigType * ConfigPtr);

/**
 * @brief Put the transport layer into the uninitialized state.
 * @return void
 * @post All channels are idle; services other than CanTp_Init report
 *       CANTP_E_UNINIT.
 * @reentrant Not reentrant: modifies the shared channel states.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_CanTp_00001
 */
void CanTp_Shutdown(void);

/**
 * @brief Process timers and the transmission of consecutive frames.
 * @return void
 * @details Must be called cyclically with the period configured in
 *      CanTpMainFunctionPeriod. Frames whose separation time has elapsed
 *      and timeout checks are handled here; everything else happens in
 *      the call context of the service or callback that triggered it.
 * @reentrant Not reentrant: walks the shared channel states.
 * @isr Not callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_CanTp_00002
 */
void CanTp_MainFunction(void);

/**
 * @brief Start the transmission of a message.
 * @param[in] CanTpTxSduId Identifier of the transmit N-SDU. Index of the
 *            N-SDU in the transmit list of the configuration.
 * @param[in] PduInfoPtr Length of the message to send. SduDataPtr is
 *            not used; the data is pulled through PduR_CanTpCopyTxData.
 *            Must not be NULL_PTR.
 * @return E_OK when the transmission started, E_NOT_OK when the channel
 *         is busy, the identifier is invalid or the module is not
 *         initialized.
 * @reentrant Not reentrant: changes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_CanTp_00003
 */
Std_ReturnType CanTp_Transmit(PduIdType CanTpTxSduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Cancel an ongoing transmission without reporting to the upper
 *        layer.
 * @param[in] CanTpTxSduId Identifier of the transmit N-SDU.
 * @return E_OK when the request was accepted or no transmission was
 *         ongoing, E_NOT_OK when the identifier is invalid or the module
 *         is not initialized.
 * @reentrant Not reentrant: changes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_CanTp_00004
 */
Std_ReturnType CanTp_CancelTransmitRequest(PduIdType CanTpTxSduId);

/**
 * @brief Cancel an ongoing reception without reporting to the upper
 *        layer.
 * @param[in] CanTpRxSduId Identifier of the receive N-SDU.
 * @return E_OK when the request was accepted or no reception was
 *         ongoing, E_NOT_OK when the identifier is invalid or the module
 *         is not initialized.
 * @reentrant Not reentrant: changes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_CanTp_00005
 */
Std_ReturnType CanTp_CancelReceiveRequest(PduIdType CanTpRxSduId);

/**
 * @brief Change a flow control parameter of an ongoing reception.
 * @param[in] CanTpSduId Identifier of the receive N-SDU that receives the
 *            message. Index in the receive list.
 * @param[in] Parameter Parameter to change: TP_STMIN or TP_BS.
 * @param[in] Value New value. STmin in milliseconds from 0 to 127; block
 *            size from 0 (no further flow control) to 255.
 * @return E_OK when the parameter was changed, E_NOT_OK when no
 *         reception is ongoing on the channel, the identifier is invalid
 *         or the module is not initialized.
 * @reentrant Not reentrant: changes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_CanTp_00006
 */
Std_ReturnType CanTp_ChangeParameter(PduIdType CanTpSduId, TPParameterType Parameter, uint16 Value);

/**
 * @brief Report the reception of a frame to the transport layer.
 * @param[in] CanTpRxPduId Identifier of the frame in the CAN interface
 *            (CanIfRxPduId of a receive N-SDU).
 * @param[in] PduInfoPtr Frame data and data length. Must not be NULL_PTR.
 * @return void
 * @details Called by the CAN interface in the context of the receive
 *      indication. The frame is processed completely: the upper layer is
 *      asked for a buffer, data is copied and flow control frames are
 *      sent from here.
 * @reentrant Not reentrant: changes the state of a channel. The CAN
 *      interface must serialize its callbacks.
 * @isr Callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_CanTp_00007
 */
void CanTp_RxIndication(PduIdType CanTpRxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Confirm the transmission of a frame.
 * @param[in] CanTpTxPduId Identifier of the frame in the CAN interface
 *            (CanIfTxPduId of a transmit N-SDU).
 * @param[in] Result E_OK when the frame was sent, E_NOT_OK when the
 *            transmission failed.
 * @return void
 * @details Called by the CAN interface. The next frame of a multi-frame
 *      message is sent after the previous frame was confirmed and the
 *      separation time has elapsed.
 * @reentrant Not reentrant: changes the state of a channel. The CAN
 *      interface must serialize its callbacks.
 * @isr Callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_CanTp_00008
 */
void CanTp_TxConfirmation(PduIdType CanTpTxPduId, Std_ReturnType Result);

#endif /* CANTP_H */
