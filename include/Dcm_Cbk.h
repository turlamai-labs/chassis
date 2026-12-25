/**
 * @file Dcm_Cbk.h
 * @module Dcm
 * @brief Callbacks the application implements for the diagnostic manager.
 * @description
 *   The manager itself contains no knowledge of the ECU. Everything that
 *   depends on the project is reached through these functions, which the
 *   project implements once. Reading data identifiers and checking keys
 *   are configured per row (Dcm_Types.h) and therefore not part of this
 *   file.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.2.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DCM_CBK_H
#define DCM_CBK_H

#include "Std_Types.h"

#include "Dcm_Types.h"

/** Reset types of service 0x11 (ECUReset). */
#define DCM_RESET_HARD_RESET             (0x01U)
#define DCM_RESET_KEY_OFF_ON_RESET       (0x02U)
#define DCM_RESET_SOFT_RESET             (0x03U)

/**
 * @brief The diagnostic session changed.
 * @param[in] Session New session identifier of ISO 14229.
 */
void Dcm_Cbk_SessionChanged(uint8 Session);

/**
 * @brief Reset the ECU.
 * @description Called after the positive response of the reset request
 *              has been transmitted, so the tester receives the answer.
 * @param[in] ResetType One of DCM_RESET_*.
 */
void Dcm_Cbk_EcuReset(uint8 ResetType);

/**
 * @brief Clear the status of the diagnostic trouble codes of a group.
 * @description Implemented on Dem once the event manager exists.
 * @param[in] GroupOfDtc Group of DTCs, 0xFFFFFF for all.
 * @return E_OK when the group exists and was cleared, E_NOT_OK for a
 *         group the ECU does not support.
 */
Std_ReturnType Dcm_Cbk_ClearDiagnosticInformation(uint32 GroupOfDtc);

/** Control types of service 0x28. */
#define DCM_COMMUNICATION_ENABLE_RX_TX         (0x00U)
#define DCM_COMMUNICATION_ENABLE_RX_ONLY       (0x01U)
#define DCM_COMMUNICATION_ENABLE_TX_ONLY       (0x02U)
#define DCM_COMMUNICATION_DISABLE_RX_TX        (0x03U)

/** Communication types of service 0x28. */
#define DCM_COMMUNICATION_TYPE_NORMAL           (0x01U)
#define DCM_COMMUNICATION_TYPE_NETWORK_MANAGEMENT (0x02U)
#define DCM_COMMUNICATION_TYPE_NORMAL_AND_NETWORK_MANAGEMENT (0x03U)

/**
 * @brief Switch the communication of the ECU on or off.
 * @description The diagnostic manager only hands the request over: the
 *   communication manager and the application act on it.
 * @param[in] ControlType One of DCM_COMMUNICATION_*.
 * @param[in] CommunicationType One of DCM_COMMUNICATION_TYPE_*.
 * @return 0 when the ECU accepted the control, otherwise the negative
 *         response code to send.
 */
uint8 Dcm_Cbk_CommunicationControl(uint8 ControlType, uint8 CommunicationType);

/** Control parameters of service 0x31. */
#define DCM_ROUTINE_START                      (0x01U)
#define DCM_ROUTINE_STOP                       (0x02U)
#define DCM_ROUTINE_REQUEST_RESULTS            (0x03U)

/**
 * @brief Start, stop or ask the results of a routine.
 * @param[in] Control One of DCM_ROUTINE_*.
 * @param[in] RoutineId Identifier of the routine.
 * @param[in] Data Options the tester sent after the identifier.
 * @param[in] Length Length of the options in bytes.
 * @param[out] Result Buffer for the result record of the routine.
 * @param[in,out] ResultLength Capacity of the buffer on entry, number of
 *                 bytes written on exit; zero for no record.
 * @return 0 when the routine accepted the control, otherwise the negative
 *         response code to send (requestOutOfRange for an unknown routine).
 */
uint8 Dcm_Cbk_RoutineControl(uint8 Control, uint16 RoutineId, const uint8 * Data, uint32 Length,
                             uint8 * Result, uint32 * ResultLength, uint32 ResultCapacity);

/**
 * @brief Take or release the control of an input or output.
 * @param[in] Did Identifier of the value.
 * @param[in] ControlParameter One of DCM_IO_CONTROL_*.
 * @param[in] ControlState State the tester sent; NULL_PTR when none.
 * @param[in] ControlStateLength Length of the state in bytes.
 * @return 0 when the ECU accepted the control, otherwise the negative
 *         response code to send (requestOutOfRange when the identifier is
 *         not controllable, conditionsNotCorrect when it can not be
 *         controlled now).
 */
uint8 Dcm_Cbk_InputOutputControl(uint16 Did, uint8 ControlParameter,
                                 const uint8 * ControlState, uint32 ControlStateLength);

/**
 * @brief Report the status bits the event manager supports.
 * @param[out] MaskOfSupportedStatusBits Bits of DTC status bytes the ECU keeps.
 * @return E_OK when the mask was written.
 */
Std_ReturnType Dcm_Cbk_GetDtcStatusAvailability(uint8 * MaskOfSupportedStatusBits);

/**
 * @brief Count the diagnostic trouble codes whose status matches a mask.
 * @param[in] StatusMask Bits the status byte must have set at least one of.
 * @param[out] Count Number of matching codes.
 * @return E_OK when the count was written.
 */
Std_ReturnType Dcm_Cbk_CountDtcsByStatusMask(uint8 StatusMask, uint16 * Count);

/**
 * @brief Read one diagnostic trouble code whose status matches a mask.
 * @param[in] StatusMask Bits the status byte must have set at least one of.
 * @param[in] Index Position among the matching codes, starting at zero.
 * @param[out] Dtc Three-byte code in the low 24 bits.
 * @param[out] Status Status byte of the code.
 * @return E_OK when the code was written, E_NOT_OK when the index is
 *         beyond the last matching code.
 */
Std_ReturnType Dcm_Cbk_GetDtcByStatusMask(uint8 StatusMask, uint16 Index, uint32 * Dtc,
                                           uint8 * Status);

/**
 * @brief Accept a download (0x34): check the range and prepare the memory.
 * @param[in] Address First address of the range.
 * @param[in] Size Number of bytes the tester announced.
 * @return 0 when the range is accepted, otherwise the negative response code
 *         to send (requestOutOfRange when the range is not programmable,
 *         generalProgrammingFailure when preparing it failed).
 */
uint8 Dcm_Cbk_RequestDownload(uint32 Address, uint32 Size);

/**
 * @brief Write one block of a download (0x36) to the memory.
 * @param[in] Address Address the block belongs to.
 * @param[in] Data Block bytes.
 * @param[in] Length Number of bytes.
 * @return 0 when the block was written, otherwise the negative response code
 *         to send (generalProgrammingFailure when the write failed).
 */
uint8 Dcm_Cbk_TransferData(uint32 Address, const uint8 * Data, uint32 Length);

/**
 * @brief Finish a download (0x37): flush the memory and check what arrived.
 * @param[in] Address First address of the range.
 * @param[in] Transferred Number of bytes the tester sent.
 * @param[in] Size Number of bytes the tester announced.
 * @return 0 when the download is complete, otherwise the negative response code
 *         to send (requestSequenceError or generalProgrammingFailure).
 */
uint8 Dcm_Cbk_RequestTransferExit(uint32 Address, uint32 Transferred, uint32 Size);


/**
 * @brief Return the current time for the validity window of a certificate (0x29).
 * @param[out] UnixTimePtr Receives seconds since 1970.
 * @return E_OK when the time is known, E_NOT_OK when the ECU has no time.
 */
Std_ReturnType Dcm_Cbk_GetTime(uint32 * UnixTimePtr);

#endif /* DCM_CBK_H */
