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
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DCM_CBK_H
#define DCM_CBK_H

#include "Std_Types.h"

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

#endif /* DCM_CBK_H */
