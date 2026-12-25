/**
 * @file Dem.c
 * @module Dem
 * @brief Diagnostic Event Manager.
 * @description
 *   The status bytes live in a byte per configured event. A failed report
 *   sets testFailed, testFailedThisOperationCycle, testFailedSinceLastClear,
 *   pendingDTC and confirmedDTC and clears the two testNotCompleted bits; a
 *   passed report clears testFailed and the two testNotCompleted bits. The
 *   operation cycle forgets testFailedThisOperationCycle and marks every event
 *   untested in the new cycle. Clearing
 *   an event returns it to the state after Dem_Init.
 * @srs SRS_Dem_00001 SRS_Dem_00002 SRS_Dem_00003 SRS_Dem_00004 SRS_Dem_00005
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define DEM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Dem.h"
#include "Dem_Cfg.h"

/* Development error detection is on unless the configuration switches it off. */
#ifndef DEM_DEV_ERROR_DETECT
#define DEM_DEV_ERROR_DETECT                (STD_ON)
#endif

/* Service identifiers towards Det. */
#define DEM_SID_INIT                       (0x01U)
#define DEM_SID_DEINIT                     (0x0AU)
#define DEM_SID_SET_EVENT_STATUS           (0x02U)
#define DEM_SID_GET_EVENT_STATUS           (0x03U)
#define DEM_SID_GET_EVENT_DTC              (0x04U)
#define DEM_SID_OPERATION_CYCLE_START      (0x05U)
#define DEM_SID_CLEAR_DTC                  (0x06U)
#define DEM_SID_GET_DTC_STATUS_AVAILABILITY (0x07U)
#define DEM_SID_GET_NUMBER_OF_DTC          (0x08U)
#define DEM_SID_GET_DTC                    (0x09U)

/* The bits a healthy event that was never tested has set. */
#define DEM_STATUS_UNTESTED                (DEM_STATUS_TEST_NOT_COMPLETED_SINCE_LAST_CLEAR \
                                            | DEM_STATUS_TEST_NOT_COMPLETED_THIS_OPERATION_CYCLE)

/* The bits a failed report sets. */
#define DEM_STATUS_FAILED_BITS             (DEM_STATUS_TEST_FAILED \
                                            | DEM_STATUS_TEST_FAILED_THIS_OPERATION_CYCLE \
                                            | DEM_STATUS_PENDING_DTC \
                                            | DEM_STATUS_CONFIRMED_DTC \
                                            | DEM_STATUS_TEST_FAILED_SINCE_LAST_CLEAR)

/* The bits the operation cycle starts anew: the failures of the last cycle are forgotten and every event is untested again. */
#define DEM_STATUS_CYCLE_FORGOTTEN          (DEM_STATUS_TEST_FAILED_THIS_OPERATION_CYCLE)
#define DEM_STATUS_CYCLE_UNTESTED           (DEM_STATUS_TEST_NOT_COMPLETED_THIS_OPERATION_CYCLE)

/* The mask that clears `bits` of a status byte; the complement is taken in the width of the byte. */
#define DEM_WITHOUT(bits)                    ((uint8)(0xFFU ^ (uint8)(bits)))

/** The configuration of the last Dem_Init; NULL_PTR before it. */
static const Dem_ConfigType * Dem_Config = NULL_PTR;

/** Status byte of every event, indexed by the event identifier. */
static uint8 Dem_StatusBytes[DEM_EVENT_COUNT];

#define DEM_STOP_SEC_CODE
#include "MemMap.h"

#define DEM_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier towards Det.
 * @param[in] errorId One of DEM_E_*.
 * @return void
 */
static void Dem_ReportError(uint8 apiId, uint8 errorId)
{
#if (DEM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)DEM_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Check that the manager is initialised and the event exists.
 * @param[in] apiId Service identifier towards Det.
 * @param[in] EventId Event identifier.
 * @return E_OK, otherwise E_NOT_OK after reporting the development error.
 */
static Std_ReturnType Dem_CheckEvent(uint8 apiId, Dem_EventIdType EventId)
{
    Std_ReturnType result = E_OK;

    if (Dem_Config == NULL_PTR)
    {
        Dem_ReportError(apiId, DEM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (EventId >= DEM_EVENT_COUNT)
    {
        Dem_ReportError(apiId, DEM_E_INVALID_EVENT_ID);
        result = E_NOT_OK;
    }
    else
    {
        /* Nothing to check. */
    }
    return result;
}

/**
 * @brief Check whether a code belongs to a group of codes.
 * @param[in] Dtc Diagnostic trouble code.
 * @param[in] GroupOfDtc Group of codes, see Dem_ClearDTC.
 * @return STD_TRUE when the code belongs to the group.
 */
static boolean Dem_InGroup(uint32 Dtc, uint32 GroupOfDtc)
{
    boolean result;

    if (GroupOfDtc == DEM_GROUP_OF_ALL)
    {
        result = STD_TRUE;
    }
    else
    {
        const uint32 mask = GroupOfDtc & 0xFFU;
        const boolean upperMatch = (boolean)(((Dtc ^ GroupOfDtc) & 0xFFFF00UL) == 0U);
        const boolean lowMatch = (boolean)((Dtc & mask) == mask);

        result = (boolean)(upperMatch && lowMatch);
    }
    return result;
}

/**
 * @brief Check whether a status byte matches a mask; zero matches every byte.
 * @param[in] StatusByte Status byte of an event.
 * @param[in] StatusMask Bits the status byte must have set at least one of.
 * @return STD_TRUE when the status byte matches.
 */
static boolean Dem_Matches(uint8 StatusByte, uint8 StatusMask)
{
    return (boolean)((StatusMask == 0U) || ((StatusByte & StatusMask) != 0U));
}

Std_ReturnType Dem_Init(const Dem_ConfigType * ConfigPtr)
{
    Std_ReturnType result = E_OK;
    Dem_EventIdType eventId;

    if ((ConfigPtr == NULL_PTR) || (ConfigPtr->DemEvents == NULL_PTR))
    {
        Dem_ReportError(DEM_SID_INIT, DEM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        Dem_Config = ConfigPtr;
        for (eventId = 0U; eventId < DEM_EVENT_COUNT; eventId++)
        {
            Dem_StatusBytes[eventId] = DEM_STATUS_UNTESTED;
        }
    }
    return result;
}

Std_ReturnType Dem_DeInit(void)
{
    Dem_Config = NULL_PTR;
    return E_OK;
}

Std_ReturnType Dem_SetEventStatus(Dem_EventIdType EventId, uint8 EventStatus)
{
    Std_ReturnType result = Dem_CheckEvent(DEM_SID_SET_EVENT_STATUS, EventId);

    if (result == E_OK)
    {
        if (EventStatus == DEM_EVENT_STATUS_FAILED)
        {
            Dem_StatusBytes[EventId] |= DEM_STATUS_FAILED_BITS;
            Dem_StatusBytes[EventId] &= DEM_WITHOUT(DEM_STATUS_UNTESTED);
        }
        else if (EventStatus == DEM_EVENT_STATUS_PASSED)
        {
            Dem_StatusBytes[EventId] &= DEM_WITHOUT(DEM_STATUS_TEST_FAILED | DEM_STATUS_UNTESTED);
        }
        else
        {
            Dem_ReportError(DEM_SID_SET_EVENT_STATUS, DEM_E_INVALID_EVENT_ID);
            result = E_NOT_OK;
        }
    }
    return result;
}

Std_ReturnType Dem_GetEventStatus(Dem_EventIdType EventId, uint8 * StatusByte)
{
    Std_ReturnType result = Dem_CheckEvent(DEM_SID_GET_EVENT_STATUS, EventId);

    if (StatusByte == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_GET_EVENT_STATUS, DEM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else if (result == E_OK)
    {
        *StatusByte = Dem_StatusBytes[EventId];
    }
    else
    {
        /* Reported by Dem_CheckEvent. */
    }
    return result;
}

Std_ReturnType Dem_GetEventDtc(Dem_EventIdType EventId, uint32 * Dtc)
{
    Std_ReturnType result = Dem_CheckEvent(DEM_SID_GET_EVENT_DTC, EventId);

    if (Dtc == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_GET_EVENT_DTC, DEM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else if (result == E_OK)
    {
        *Dtc = Dem_Config->DemEvents[EventId].DemDtc;
    }
    else
    {
        /* Reported by Dem_CheckEvent. */
    }
    return result;
}

Std_ReturnType Dem_OperationCycleStart(uint8 Cycle)
{
    Std_ReturnType result = E_OK;
    Dem_EventIdType eventId;

    if (Dem_Config == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_OPERATION_CYCLE_START, DEM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (Cycle != DEM_OPERATION_CYCLE_POWER)
    {
        Dem_ReportError(DEM_SID_OPERATION_CYCLE_START, DEM_E_INVALID_CYCLE);
        result = E_NOT_OK;
    }
    else
    {
        for (eventId = 0U; eventId < DEM_EVENT_COUNT; eventId++)
        {
            Dem_StatusBytes[eventId] &= DEM_WITHOUT(DEM_STATUS_CYCLE_FORGOTTEN);
            Dem_StatusBytes[eventId] |= DEM_STATUS_CYCLE_UNTESTED;
        }
    }
    return result;
}

Std_ReturnType Dem_ClearDTC(uint32 GroupOfDtc)
{
    Std_ReturnType result = E_NOT_OK;
    Dem_EventIdType eventId;

    if (Dem_Config == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_CLEAR_DTC, DEM_E_UNINIT);
    }
    else
    {
        for (eventId = 0U; eventId < DEM_EVENT_COUNT; eventId++)
        {
            if (Dem_InGroup(Dem_Config->DemEvents[eventId].DemDtc, GroupOfDtc) != STD_FALSE)
            {
                Dem_StatusBytes[eventId] = DEM_STATUS_UNTESTED;
                result = E_OK;
            }
        }
    }
    return result;
}

Std_ReturnType Dem_GetDTCStatusAvailability(uint8 * MaskOfSupportedStatusBits)
{
    Std_ReturnType result = E_OK;

    if (Dem_Config == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_GET_DTC_STATUS_AVAILABILITY, DEM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (MaskOfSupportedStatusBits == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_GET_DTC_STATUS_AVAILABILITY, DEM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *MaskOfSupportedStatusBits = (uint8)(DEM_STATUS_FAILED_BITS | DEM_STATUS_UNTESTED);
    }
    return result;
}

Std_ReturnType Dem_GetNumberOfDTCByStatusMask(uint8 StatusMask, uint16 * Count)
{
    Std_ReturnType result = E_OK;
    uint16 count = 0U;
    Dem_EventIdType eventId;

    if (Dem_Config == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_GET_NUMBER_OF_DTC, DEM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (Count == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_GET_NUMBER_OF_DTC, DEM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        for (eventId = 0U; eventId < DEM_EVENT_COUNT; eventId++)
        {
            if (Dem_Matches(Dem_StatusBytes[eventId], StatusMask) != STD_FALSE)
            {
                count++;
            }
        }
        *Count = count;
    }
    return result;
}

Std_ReturnType Dem_GetDTCByStatusMask(uint8 StatusMask, uint16 Index, uint32 * Dtc, uint8 * DtcStatus)
{
    Std_ReturnType result = E_NOT_OK;
    uint16 matched = 0U;
    Dem_EventIdType eventId;

    if (Dem_Config == NULL_PTR)
    {
        Dem_ReportError(DEM_SID_GET_DTC, DEM_E_UNINIT);
    }
    else if ((Dtc == NULL_PTR) || (DtcStatus == NULL_PTR))
    {
        Dem_ReportError(DEM_SID_GET_DTC, DEM_E_PARAM_POINTER);
    }
    else
    {
        for (eventId = 0U; (eventId < DEM_EVENT_COUNT) && (result == E_NOT_OK); eventId++)
        {
            if (Dem_Matches(Dem_StatusBytes[eventId], StatusMask) != STD_FALSE)
            {
                if (matched == Index)
                {
                    *Dtc = Dem_Config->DemEvents[eventId].DemDtc;
                    *DtcStatus = Dem_StatusBytes[eventId];
                    result = E_OK;
                }
                matched++;
            }
        }
    }
    return result;
}

#define DEM_STOP_SEC_CODE
#include "MemMap.h"
