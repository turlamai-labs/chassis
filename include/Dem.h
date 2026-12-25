/**
 * @file Dem.h
 * @module Dem
 * @brief Diagnostic Event Manager.
 * @description
 *   Keeps the status byte of every configured event of ISO 14229-1.
 *   Components report an event as failed or passed; the manager turns
 *   the report into the bits of the status byte, confirms a failed event,
 *   and answers the questions of the diagnostic manager: the supported
 *   status bits, the number of codes matching a mask and the codes one by
 *   one. An event is cleared by the clear request of the tester; the
 *   operation cycle starts a new test cycle; Dem_DeInit returns the
 *   manager to its start-up state.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DEM_H
#define DEM_H

#include "Std_Types.h"
#include "Dem_Types.h"

#define DEM_E_UNINIT                     (0x01U)  /* Service called before Dem_Init. */
#define DEM_E_INVALID_EVENT_ID           (0x02U)  /* Event identifier is not in the event table. */
#define DEM_E_PARAM_POINTER              (0x03U)  /* Required pointer is NULL_PTR. */
#define DEM_E_INVALID_CYCLE              (0x04U)  /* Operation cycle is not known. */

/**
 * @brief Initialise the event manager with the event table.
 * @description Every event starts with the bits testNotCompletedSinceLastClear
 *   and testNotCompletedThisOperationCycle set.
 * @param[in] ConfigPtr Configuration of the module.
 * @return E_OK, E_NOT_OK when the configuration is missing.
 */
Std_ReturnType Dem_Init(const Dem_ConfigType * ConfigPtr);

/**
 * @brief Return the manager to its start-up state.
 * @description Every service except Dem_Init reports DEM_E_UNINIT afterwards.
 * @return E_OK.
 */
Std_ReturnType Dem_DeInit(void);

/**
 * @brief Report the result of an event's test.
 * @param[in] EventId Event to report.
 * @param[in] EventStatus DEM_EVENT_STATUS_FAILED or DEM_EVENT_STATUS_PASSED.
 * @return E_OK, E_NOT_OK before Dem_Init or for an unknown event.
 */
Std_ReturnType Dem_SetEventStatus(Dem_EventIdType EventId, uint8 EventStatus);

/**
 * @brief Read the status byte of an event.
 * @param[in] EventId Event to read.
 * @param[out] StatusByte Status byte of the event.
 * @return E_OK, E_NOT_OK before Dem_Init or for an unknown event.
 */
Std_ReturnType Dem_GetEventStatus(Dem_EventIdType EventId, uint8 * StatusByte);

/**
 * @brief Read the diagnostic trouble code of an event.
 * @param[in] EventId Event to read.
 * @param[out] Dtc Code of the event.
 * @return E_OK, E_NOT_OK before Dem_Init or for an unknown event.
 */
Std_ReturnType Dem_GetEventDtc(Dem_EventIdType EventId, uint32 * Dtc);

/**
 * @brief Start an operation cycle.
 * @description The bit testFailedThisOperationCycle of every event is cleared and
 *   testNotCompletedThisOperationCycle is set: the new cycle has not tested yet.
 * @param[in] Cycle DEM_OPERATION_CYCLE_POWER.
 * @return E_OK, E_NOT_OK before Dem_Init or for an unknown cycle.
 */
Std_ReturnType Dem_OperationCycleStart(uint8 Cycle);

/**
 * @brief Clear the status of the events of a group of codes.
 * @description The group 0xFFFFFF covers every event. Otherwise the upper
 *   two bytes of the group must equal those of the code, and the low byte
 *   of the group is a mask: every set bit of the mask must also be set in
 *   the low byte of the code. A cleared event keeps no status except the
 *   two testNotCompleted bits.
 * @param[in] GroupOfDtc Group of diagnostic trouble codes.
 * @return E_OK when at least one event matched, otherwise E_NOT_OK.
 */
Std_ReturnType Dem_ClearDTC(uint32 GroupOfDtc);

/**
 * @brief Report the status bits the manager keeps.
 * @param[out] MaskOfSupportedStatusBits Bits of the status byte that are set.
 * @return E_OK, E_NOT_OK before Dem_Init.
 */
Std_ReturnType Dem_GetDTCStatusAvailability(uint8 * MaskOfSupportedStatusBits);

/**
 * @brief Count the codes whose status matches a mask.
 * @param[in] StatusMask Bits the status byte must have set at least one of; 0 matches every event.
 * @param[out] Count Number of matching codes.
 * @return E_OK, E_NOT_OK before Dem_Init.
 */
Std_ReturnType Dem_GetNumberOfDTCByStatusMask(uint8 StatusMask, uint16 * Count);

/**
 * @brief Read one code whose status matches a mask.
 * @param[in] StatusMask Bits the status byte must have set at least one of; 0 matches every event.
 * @param[in] Index Position among the matching codes, starting at zero.
 * @param[out] Dtc Code of the event.
 * @param[out] DtcStatus Status byte of the event.
 * @return E_OK when the code was written, E_NOT_OK before Dem_Init or when the
 *         index is beyond the last matching code.
 */
Std_ReturnType Dem_GetDTCByStatusMask(uint8 StatusMask, uint16 Index, uint32 * Dtc, uint8 * DtcStatus);

#endif /* DEM_H */
