/**
 * @file Dcm.h
 * @module Dcm
 * @brief Diagnostic communication manager: the ECU side of UDS (ISO 14229).
 * @description
 *   The manager receives diagnostic requests from the transport layer
 *   (CanTp now, DoIP later) through the PDU router, checks them against the
 *   configured table of services, calls the callbacks of the application
 *   and hands the response back to the router. It runs non-blocking: the
 *   router's reception and copy services only fill the receive buffer,
 *   Dcm_MainFunction processes a completed request within one cycle and
 *   starts the transmission, Dcm_CopyTxData feeds the transport layer.
 *
 *   Development errors are reported to Det with the module identifier
 *   DCM_MODULE_ID when DCM_DEV_ERROR_DETECT is STD_ON.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DCM_H
#define DCM_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "Dcm_Types.h"

#define DCM_E_UNINIT                     (0x01U)  /* Service called before Dcm_Init. */
#define DCM_E_INVALID_ID                 (0x02U)  /* PDU identifier is not in a protocol row. */
#define DCM_E_PARAM_POINTER              (0x03U)  /* Required pointer is NULL_PTR. */
#define DCM_E_INIT_FAILED                (0x04U)  /* Configuration does not fit the compiled limits. */
#define DCM_E_TX_FAILED                  (0x05U)  /* The router refused the response. */

/**
 * @brief Initialise the manager with the configuration of the project.
 * @param[in] ConfigPtr Configuration.
 * @pre Dcm_Cfg.h and Dcm_Cfg.c of the project must belong to the same
 *      generation of casting.
 * @post Default session, security level 0, both buffers free.
 * @srs SRS_Dcm_00001
 */
void Dcm_Init(const Dcm_ConfigType * ConfigPtr);

/**
 * @brief Process a completed request and start its response.
 * @description
 *   Call it with the period DCM_MAIN_FUNCTION_PERIOD_MS of the
 *   configuration. The S3 time and the P2 time of a pending response are
 *   measured in these periods.
 * @srs SRS_Dcm_00003
 */
void Dcm_MainFunction(void);

/**
 * @brief Active diagnostic session.
 * @return Session identifier of ISO 14229.
 */
uint8 Dcm_GetActiveSession(void);

/**
 * @brief Active security level.
 * @return 0 when locked.
 */
uint8 Dcm_GetSecurityLevel(void);

/**
 * @brief Offer the receive buffer for a request.
 * @param[in] DcmRxPduId Receive PDU of the request.
 * @param[in] Info Length of the complete request; the data pointer is not used.
 * @param[in] Result Result of the first frame (not used).
 * @param[out] AvailableBufferSizePtr Free capacity of the receive buffer.
 * @return BUFREQ_OK when the buffer was offered, BUFREQ_OVFL when the
 *         request does not fit, BUFREQ_BUSY while a request is processed.
 * @srs SRS_Dcm_00002
 */
BufReq_ReturnType Dcm_StartOfReception(PduIdType DcmRxPduId, const PduInfoType * Info, RetryType Result,
                                       PduLengthType * AvailableBufferSizePtr);

/**
 * @brief Copy a block of the request into the receive buffer.
 * @param[in] DcmRxPduId Receive PDU of the request.
 * @param[in] Info Block to copy.
 * @param[out] RetryPtr Always TP_NORETRY.
 * @return BUFREQ_OK while the buffer has room, BUFREQ_BUSY when full.
 * @srs SRS_Dcm_00002
 */
BufReq_ReturnType Dcm_CopyRxData(PduIdType DcmRxPduId, const PduInfoType * Info, RetryType * RetryPtr);

/**
 * @brief Reception ended.
 * @param[in] DcmRxPduId Receive PDU of the request.
 * @param[in] Result E_OK when the request is complete.
 * @post On E_OK the request is processed in the next Dcm_MainFunction.
 * @srs SRS_Dcm_00002
 */
void Dcm_TpRxIndication(PduIdType DcmRxPduId, Std_ReturnType Result);

/**
 * @brief Copy a block of the response for the transport layer.
 * @param[in] DcmTxPduId Transmit PDU of the response.
 * @param[in] Info Block to fill.
 * @param[out] RetryPtr Always TP_NORETRY.
 * @param[out] AvailableBufferSizePtr Bytes still to be copied.
 * @return BUFREQ_OK while data remains, BUFREQ_BUSY after the last block,
 *         BUFREQ_NOT_OK when no response is being sent.
 * @srs SRS_Dcm_00003
 */
BufReq_ReturnType Dcm_CopyTxData(PduIdType DcmTxPduId, const PduInfoType * Info, RetryType * RetryPtr,
                                  PduLengthType * AvailableBufferSizePtr);

/**
 * @brief Transmission of the response ended.
 * @param[in] DcmTxPduId Transmit PDU of the response.
 * @param[in] Result E_OK when the tester confirmed the last frame.
 * @post The transmit buffer is free; a pending ECU reset is executed.
 * @srs SRS_Dcm_00003, SRS_Dcm_00006
 */
void Dcm_TxConfirmation(PduIdType DcmTxPduId, Std_ReturnType Result);

#endif /* DCM_H */
