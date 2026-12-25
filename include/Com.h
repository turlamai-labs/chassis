/**
 * @file Com.h
 * @module Com
 * @brief Signal layer of the communication stack: packing, transmission modes and timeout monitoring.
 * @description
 *   The module is the AUTOSAR Com: signals of the application are packed
 *   into I-PDUs bit by bit (little and big endian, DBC start-bit numbering)
 *   and handed to the PduR for transmission; received I-PDUs are unpacked
 *   into the signals and watched for timeouts. Transmit I-PDUs run in one
 *   of four modes (none, periodic, direct, mixed) with repetitions and a
 *   minimum delay, and belong to I-PDU groups that the application starts
 *   and stops. The module decides nothing about the network: the
 *   configuration fixes the layout, the periods and the timeouts.
 * @srs SRS_Com_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef COM_H
#define COM_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "Com_Types.h"

/**
 * @brief Initializes the module with one configuration: every I-PDU group is stopped,
 *        every signal holds its init value and every transmit image is built once.
 * @param[in] ConfigPtr Configuration. NULL_PTR is a development error.
 */
void Com_Init(const Com_ConfigType * ConfigPtr);

/**
 * @brief Frees the configuration; the services answer COM_E_UNINIT afterwards.
 */
void Com_DeInit(void);

/**
 * @brief Starts the I-PDUs of the groups named in the vector.
 * @param[in] IPduGroupVector One bit per group; a set bit starts the group.
 * @param[in] Initialize TRUE restarts the transmission cycles so that every periodic
 *            I-PDU is sent at the next call of Com_MainFunctionTx.
 */
void Com_IpduGroupStart(Com_IPduGroupVectorType IPduGroupVector, boolean Initialize);

/**
 * @brief Stops the I-PDUs of the groups named in the vector; pending transmissions are cancelled.
 * @param[in] IPduGroupVector One bit per group; a set bit stops the group.
 */
void Com_IpduGroupStop(Com_IPduGroupVectorType IPduGroupVector);

/**
 * @brief Writes a value into a signal and starts the transmission its transfer property asks for.
 * @param[in] SignalId Signal identifier.
 * @param[in] SignalDataPtr The value in the type of the signal.
 * @return E_OK, COM_SERVICE_NOT_AVAILABLE when the signal receives or its group is stopped, E_NOT_OK on a development error.
 */
Std_ReturnType Com_SendSignal(Com_SignalIdType SignalId, const void * SignalDataPtr);

/**
 * @brief Reads the value of a received signal.
 * @param[in] SignalId Signal identifier.
 * @param[out] SignalDataPtr Where the value in the type of the signal is written.
 * @return E_OK, COM_SERVICE_NOT_AVAILABLE when the signal transmits, E_NOT_OK on a development error.
 */
Std_ReturnType Com_ReceiveSignal(Com_SignalIdType SignalId, void * SignalDataPtr);

/**
 * @brief Starts a direct transmission of a transmit I-PDU regardless of its signals.
 * @param[in] PduId Identifier of the I-PDU towards PduR.
 * @return E_OK, COM_SERVICE_NOT_AVAILABLE when the group of the I-PDU is stopped, E_NOT_OK on a development error.
 */
Std_ReturnType Com_TriggerIPduTransmit(PduIdType PduId);

/**
 * @brief Copies the current image of a transmit I-PDU into the buffer the lower layer provides.
 * @param[in] TxPduId Identifier of the I-PDU towards PduR.
 * @param[out] PduInfoPtr Buffer description; the length is set to the length of the I-PDU.
 * @return E_OK, E_NOT_OK on a development error or when the buffer is too short.
 */
Std_ReturnType Com_TriggerTransmit(PduIdType TxPduId, PduInfoType * PduInfoPtr);

/**
 * @brief Receives one I-PDU: unpacks the signals whose update bit is set, restarts their timeouts and calls the indication.
 * @param[in] RxPduId Identifier of the I-PDU towards PduR.
 * @param[in] PduInfoPtr The received bytes.
 */
void Com_RxIndication(PduIdType RxPduId, const PduInfoType * PduInfoPtr);

/**
 * @brief Takes note of the transmission result of an I-PDU.
 * @param[in] TxPduId Identifier of the I-PDU towards PduR.
 * @param[in] Result E_OK when the frame was sent.
 */
void Com_TxConfirmation(PduIdType TxPduId, Std_ReturnType Result);

/**
 * @brief Runs one tick of the transmit side: periodic transmissions, repetitions and minimum delays.
 */
void Com_MainFunctionTx(void);

/**
 * @brief Runs one tick of the receive side: the timeout monitoring of the signals.
 */
void Com_MainFunctionRx(void);

/**
 * @brief Reports that a received signal was not updated within its timeout.
 *        The project provides this function.
 * @param[in] SignalId Signal identifier.
 */
void Com_SignalTimeoutNotification(Com_SignalIdType SignalId);

/**
 * @brief Reports that a timed-out signal was set to its invalidation value.
 *        The project provides this function.
 * @param[in] SignalId Signal identifier.
 */
void Com_InvalidationNotification(Com_SignalIdType SignalId);

#endif /* COM_H */
