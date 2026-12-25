/**
 * @file PduR.h
 * @module PduR
 * @brief PDU router: forwards PDUs between the modules of the communication stack.
 * @description
 *   The upper layer (Dcm, later Com and the network management) sends
 *   through PduR, and the lower layers (CanIf, CanTp) report through
 *   PduR. The API follows the AUTOSAR SWS PduR: every source module has
 *   its own entry points, every call is answered by exactly one call on
 *   the destination module named in the routing table.
 *
 *   The module stores no PDU. Data is passed on with the pointers of the
 *   call; the result of the destination module is returned unchanged.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef PDUR_H
#define PDUR_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "PduR_Types.h"

/* Development errors of the module. */
#define PDUR_E_UNINIT                  (0x01U)  /* Service called before PduR_Init. */
#define PDUR_E_PARAM_POINTER           (0x02U)  /* Required pointer is NULL_PTR. */
#define PDUR_E_INVALID_ID              (0x03U)  /* The routing table has no route for the source PDU. */
#define PDUR_E_INIT_FAILED             (0x04U)  /* The routing table has a duplicate key. */

/**
 * @brief Initialize the router with the routing table.
 * @param[in] ConfigPtr Routing table. Must not be NULL_PTR.
 * @return void
 * @post Every route of the table is active; a duplicate key leaves the
 *       router uninitialized and reports PDUR_E_INIT_FAILED.
 * @reentrant Not reentrant: sets the shared configuration.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_PduR_00001
 */
void PduR_Init(const PduR_ConfigType * ConfigPtr);

/**
 * @brief Send a diagnostic answer over the route of its PDU.
 * @param[in] DcmTxPduId Identifier of the PDU in the diagnostic manager.
 * @param[in] PduInfoPtr Length of the message. SduDataPtr is not read here. Must not be NULL_PTR.
 * @return Result of the destination module, or E_NOT_OK after a
 *      development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_PduR_00002
 */
Std_ReturnType PduR_DcmTransmit(PduIdType DcmTxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Report a frame received by the CAN interface.
 * @param[in] CanIfRxPduId Identifier of the PDU in the CAN interface.
 * @param[in] PduInfoPtr Data and length of the frame. Must not be NULL_PTR.
 * @return void
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_PduR_00003
 */
void PduR_CanIfRxIndication(PduIdType CanIfRxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Confirm a frame sent by the CAN interface.
 * @param[in] CanIfTxPduId Identifier of the PDU in the CAN interface.
 * @param[in] Result E_OK when the frame was sent.
 * @return void
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_PduR_00003
 */
void PduR_CanIfTxConfirmation(PduIdType CanIfTxPduId, Std_ReturnType Result);

/**
 * @brief Ask the destination of a received N-SDU for a buffer.
 * @param[in] CanTpRxSduId Identifier of the N-SDU in the transport protocol.
 * @param[in] Info Length of the message. Must not be NULL_PTR.
 * @param[in] Result Retry information of the transport protocol.
 * @param[out] AvailableBufferSizePtr Free space of the buffer. Must not be NULL_PTR.
 * @return Result of the destination module, or BUFREQ_NOT_OK after a
 *      development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_PduR_00004
 */
BufReq_ReturnType PduR_CanTpStartOfReception(PduIdType CanTpRxSduId, const PduInfoType * Info,
                                             RetryType Result, PduLengthType * AvailableBufferSizePtr);

/**
 * @brief Copy a part of a received N-SDU into the buffer of the destination.
 * @param[in] CanTpRxSduId Identifier of the N-SDU in the transport protocol.
 * @param[in] Data Part of the message. Must not be NULL_PTR.
 * @param[out] RetryPtr Retry information for the transport protocol. Must not be NULL_PTR.
 * @return Result of the destination module, or BUFREQ_NOT_OK after a
 *      development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_PduR_00004
 */
BufReq_ReturnType PduR_CanTpCopyRxData(PduIdType CanTpRxSduId, const PduInfoType * Data, RetryType * RetryPtr);

/**
 * @brief Report the end of a reception to the destination of the N-SDU.
 * @param[in] CanTpRxSduId Identifier of the N-SDU in the transport protocol.
 * @param[in] Result E_OK when the message is complete.
 * @return void
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_PduR_00004
 */
void PduR_CanTpRxIndication(PduIdType CanTpRxSduId, Std_ReturnType Result);

/**
 * @brief Pull a part of a message from the destination of a transmission.
 * @param[in] CanTpTxSduId Identifier of the N-SDU in the transport protocol.
 * @param[in] Info Space available. Must not be NULL_PTR.
 * @param[out] RetryPtr Retry information for the transport protocol. Must not be NULL_PTR.
 * @param[out] AvailableBufferSizePtr Data still to send. Must not be NULL_PTR.
 * @return Result of the destination module, or BUFREQ_NOT_OK after a
 *      development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_PduR_00005
 */
BufReq_ReturnType PduR_CanTpCopyTxData(PduIdType CanTpTxSduId, const PduInfoType * Info, RetryType * RetryPtr,
                                       PduLengthType * AvailableBufferSizePtr);

/**
 * @brief Confirm a transmission to the destination of the N-SDU.
 * @param[in] CanTpTxSduId Identifier of the N-SDU in the transport protocol.
 * @param[in] Result E_OK when the message was sent.
 * @return void
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_PduR_00005
 */
void PduR_CanTpTxConfirmation(PduIdType CanTpTxSduId, Std_ReturnType Result);

/**
 * @brief Hand a secured I-PDU of the secure onboard communication to the bus interface.
 * @param[in] SecOCTxPduId Identifier of the secured I-PDU (SecOCSecuredTxPduId of the SecOC table).
 * @param[in] PduInfoPtr The secured I-PDU. Must not be NULL_PTR.
 * @return Result of the bus interface, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x0A
 * @srs SRS_PduR_00006
 */
Std_ReturnType PduR_SecOCTransmit(PduIdType SecOCTxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Hand an authentic I-PDU that the secure onboard communication verified to the next module.
 * @param[in] SecOCRxPduId Identifier of the authentic I-PDU (SecOCAuthenticRxPduId of the SecOC table).
 * @param[in] PduInfoPtr The authentic I-PDU. Must not be NULL_PTR.
 * @return void
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x0B
 * @srs SRS_PduR_00006
 */
void PduR_SecOCIfRxIndication(PduIdType SecOCRxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Hand an I-PDU the signal layer wants to send to the configured destination.
 * @param[in] ComTxPduId Identifier of the I-PDU (ComIPduRefId of the Com table).
 * @param[in] PduInfoPtr The I-PDU. Must not be NULL_PTR.
 * @return Result of the destination module, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x11
 * @srs SRS_PduR_00007
 */
Std_ReturnType PduR_ComTransmit(PduIdType ComTxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Hand an NM PDU the CAN network management wants to send to the configured destination.
 * @param[in] CanNmTxPduId Identifier of the transmit NM PDU (CanNmTxPduId of the channel).
 * @param[in] PduInfoPtr The NM PDU. Must not be NULL_PTR.
 * @return Result of the destination module, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x12
 * @srs SRS_PduR_00007
 */
Std_ReturnType PduR_CanNmTransmit(PduIdType CanNmTxPduId, const PduInfoType * PduInfoPtr);

/* Services of the diagnostic manager the router calls; Dcm.h describes them in full. */
void Dcm_TpRxIndication(PduIdType DcmRxPduId, Std_ReturnType Result);
void Dcm_TxConfirmation(PduIdType DcmTxPduId, Std_ReturnType Result);
BufReq_ReturnType Dcm_StartOfReception(PduIdType DcmRxPduId, const PduInfoType * Info, RetryType Result,
                                       PduLengthType * AvailableBufferSizePtr);
BufReq_ReturnType Dcm_CopyRxData(PduIdType DcmRxPduId, const PduInfoType * Info, RetryType * RetryPtr);
BufReq_ReturnType Dcm_CopyTxData(PduIdType DcmTxPduId, const PduInfoType * Info, RetryType * RetryPtr,
                                  PduLengthType * AvailableBufferSizePtr);

/**
 * @brief Ask the destination of a received diagnostic message for a buffer.
 * @param[in] DoIPRxPduId Identifier of the diagnostic message in DoIP.
 * @param[in] Info Length of the message. Must not be NULL_PTR.
 * @param[in] Result Retry information of DoIP.
 * @param[out] AvailableBufferSizePtr Free space of the buffer. Must not be NULL_PTR.
 * @return Result of the destination module, or BUFREQ_NOT_OK after a
 *      development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x0C
 * @srs SRS_PduR_00004
 */
BufReq_ReturnType PduR_DoIPStartOfReception(PduIdType DoIPRxPduId, const PduInfoType * Info, RetryType Result,
                                            PduLengthType * AvailableBufferSizePtr);

/**
 * @brief Hand received bytes of a diagnostic message to its destination.
 * @param[in] DoIPRxPduId Identifier of the diagnostic message in DoIP.
 * @param[in] Info Bytes to copy. Must not be NULL_PTR.
 * @param[out] RetryPtr Retry information for DoIP. Must not be NULL_PTR.
 * @return Result of the destination module, or BUFREQ_NOT_OK after a
 *      development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x0D
 * @srs SRS_PduR_00004
 */
BufReq_ReturnType PduR_DoIPCopyRxData(PduIdType DoIPRxPduId, const PduInfoType * Info, RetryType * RetryPtr);

/**
 * @brief Report the end of a received diagnostic message to its destination.
 * @param[in] DoIPRxPduId Identifier of the diagnostic message in DoIP.
 * @param[in] Result E_OK when the message is complete, E_NOT_OK when it was dropped.
 * @return void
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x0E
 * @srs SRS_PduR_00004
 */
void PduR_DoIPRxIndication(PduIdType DoIPRxPduId, Std_ReturnType Result);

/**
 * @brief Ask the source of a diagnostic answer for the next bytes.
 * @param[in] DoIPTxPduId Identifier of the diagnostic answer in DoIP.
 * @param[in] Info Buffer to fill. Must not be NULL_PTR.
 * @param[out] RetryPtr Retry information for DoIP. Must not be NULL_PTR.
 * @param[out] AvailableBufferSizePtr Free space of the source. Must not be NULL_PTR.
 * @return Result of the source module, or BUFREQ_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x0F
 * @srs SRS_PduR_00004
 */
BufReq_ReturnType PduR_DoIPCopyTxData(PduIdType DoIPTxPduId, const PduInfoType * Info, RetryType * RetryPtr,
                                      PduLengthType * AvailableBufferSizePtr);

/**
 * @brief Report the result of a transmitted diagnostic answer to its source.
 * @param[in] DoIPTxPduId Identifier of the diagnostic answer in DoIP.
 * @param[in] Result E_OK when the answer was sent, E_NOT_OK when it was dropped.
 * @return void
 * @reentrant Not reentrant: reads the shared routing table.
 * @isr Callable from interrupt context.
 * @serviceId 0x10
 * @srs SRS_PduR_00004
 */
void PduR_DoIPTxConfirmation(PduIdType DoIPTxPduId, Std_ReturnType Result);
#endif /* PDUR_H */
