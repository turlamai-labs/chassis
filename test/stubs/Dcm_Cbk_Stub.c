/**
 * @file Dcm_Cbk_Stub.c
 * @module Dcm
 * @brief Application callbacks and the rows of the configuration that point to them.
 * @description
 *   Stands in for the application: records the sessions it was told about
 *   and the reset it has to execute, serves two data identifiers and one
 *   security level with fixed seed and key.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include "Std_Types.h"
#include "Dcm_Cbk.h"
#include "Dcm_Cbk_Stub.h"

#define DCM_CBK_STUB_MAX_SESSIONS      (8U)

static uint8 Sessions[DCM_CBK_STUB_MAX_SESSIONS];
static unsigned int SessionCount = 0U;
static uint8 LastReset = 0U;
static unsigned int ResetCount = 0U;
static int RefuseClear = 0;
static uint32 LastClearGroup = 0U;
static int RefuseWrite = 0;
static uint8 LastWritten[DCM_CBK_STUB_MAX_WRITE];
static unsigned int LastWrittenLength = 0U;
static uint8 LastControlType = 0xFFU;
static uint8 LastCommunicationType = 0U;
static int RefuseCommunication = 0;
static uint8 LastRoutine = 0xFFU;
static const uint8 * LastRoutineOptions = NULL;
static uint32 LastRoutineOptionsLength = 0U;
static uint8 LastControlParameter = 0xFFU;
static uint16 LastControlDid = 0U;
static const uint8 * LastControlState = NULL;
static uint32 LastControlStateLength = 0U;

void Dcm_Cbk_Stub_Reset(void)
{
    unsigned int index;

    for (index = 0U; index < DCM_CBK_STUB_MAX_SESSIONS; index++)
    {
        Sessions[index] = 0U;
    }
    SessionCount = 0U;
    LastReset = 0U;
    ResetCount = 0U;
    RefuseClear = 0;
    LastClearGroup = 0U;
    RefuseWrite = 0;
    LastWrittenLength = 0U;
    LastControlType = 0xFFU;
    RefuseCommunication = 0;
    LastRoutine = 0xFFU;
    LastControlParameter = 0xFFU;
}

void Dcm_Cbk_Stub_RefuseClear(int refuse)
{
    RefuseClear = refuse;
}

uint8 Dcm_Cbk_Stub_SessionRecord(unsigned int index)
{
    return (index < DCM_CBK_STUB_MAX_SESSIONS) ? Sessions[index] : 0U;
}

unsigned int Dcm_Cbk_Stub_SessionRecordCount(void)
{
    return SessionCount;
}

uint8 Dcm_Cbk_Stub_LastReset(void)
{
    return LastReset;
}

unsigned int Dcm_Cbk_Stub_ResetCount(void)
{
    return ResetCount;
}

uint32 Dcm_Cbk_Stub_LastClearGroup(void)
{
    return LastClearGroup;
}

Std_ReturnType Dcm_Cbk_Stub_ReadDid(uint16 did, uint8 * data, uint16 * length)
{
    static const uint8 version[4] = {0x01U, 0x02U, 0x03U, 0x04U};
    static const uint8 secret[4] = {0xC0U, 0xCAU, 0xC0U, 0xCAU};
    const uint8 * source;
    Std_ReturnType result;

    if (did == DCM_CBK_STUB_DID_VERSION_INFO)
    {
        source = version;
        result = E_OK;
    }
    else if (did == DCM_CBK_STUB_DID_SECRET)
    {
        source = secret;
        result = E_OK;
    }
    else
    {
        source = version;
        result = E_NOT_OK;
    }
    if (result == E_OK)
    {
        unsigned int index;
        const uint16 count = (*length < 4U) ? *length : 4U;

        for (index = 0U; index < count; index++)
        {
            data[index] = source[index];
        }
        *length = count;
    }
    return result;
}

Std_ReturnType Dcm_Cbk_Stub_GetSeed(uint8 level, uint8 * seed)
{
    static const uint8 fixed[4] = DCM_CBK_STUB_SEED;
    Std_ReturnType result;

    if (level == 1U)
    {
        unsigned int index;

        for (index = 0U; index < 4U; index++)
        {
            seed[index] = fixed[index];
        }
        result = E_OK;
    }
    else
    {
        result = E_NOT_OK;
    }
    return result;
}

Std_ReturnType Dcm_Cbk_Stub_CompareKey(uint8 level, const uint8 * key, uint8 length)
{
    static const uint8 expected[4] = DCM_CBK_STUB_KEY;
    Std_ReturnType result = E_OK;

    if ((level != 1U) || (length != 4U))
    {
        result = E_NOT_OK;
    }
    else
    {
        unsigned int index;

        for (index = 0U; index < 4U; index++)
        {
            if (key[index] != expected[index])
            {
                result = E_NOT_OK;
            }
        }
    }
    return result;
}

void Dcm_Cbk_SessionChanged(uint8 Session)
{
    if (SessionCount < DCM_CBK_STUB_MAX_SESSIONS)
    {
        Sessions[SessionCount] = Session;
    }
    SessionCount++;
}

void Dcm_Cbk_EcuReset(uint8 ResetType)
{
    LastReset = ResetType;
    ResetCount++;
}

Std_ReturnType Dcm_Cbk_ClearDiagnosticInformation(uint32 GroupOfDtc)
{
    LastClearGroup = GroupOfDtc;
    return (RefuseClear != 0) ? E_NOT_OK : E_OK;
}

void Dcm_Cbk_Stub_RefuseWrite(int refuse)
{
    RefuseWrite = refuse;
}

unsigned int Dcm_Cbk_Stub_LastWrite(uint8 * data, unsigned int capacity)
{
    unsigned int index;
    const unsigned int count = (capacity < LastWrittenLength) ? capacity : LastWrittenLength;

    for (index = 0U; index < count; index++)
    {
        data[index] = LastWritten[index];
    }
    return count;
}

uint8 Dcm_Cbk_Stub_LastCommunicationControl(uint8 * type)
{
    *type = LastCommunicationType;
    return LastControlType;
}

void Dcm_Cbk_Stub_RefuseCommunicationControl(int refuse)
{
    RefuseCommunication = refuse;
}

uint8 Dcm_Cbk_Stub_LastRoutineControl(const uint8 ** options, uint32 * length)
{
    *options = LastRoutineOptions;
    *length = LastRoutineOptionsLength;
    return LastRoutine;
}

uint8 Dcm_Cbk_Stub_LastIoControl(uint16 * did, const uint8 ** state, uint32 * length)
{
    *did = LastControlDid;
    *state = LastControlState;
    *length = LastControlStateLength;
    return LastControlParameter;
}

Std_ReturnType Dcm_Cbk_Stub_WriteSecret(uint16 did, const uint8 * data, uint32 length)
{
    Std_ReturnType result = E_NOT_OK;
    unsigned int index;

    (void)did;
    if ((RefuseWrite == 0) && (length <= DCM_CBK_STUB_MAX_WRITE))
    {
        for (index = 0U; index < length; index++)
        {
            LastWritten[index] = data[index];
        }
        LastWrittenLength = length;
        result = E_OK;
    }
    return result;
}

uint8 Dcm_Cbk_CommunicationControl(uint8 ControlType, uint8 CommunicationType)
{
    LastControlType = ControlType;
    LastCommunicationType = CommunicationType;
    return (RefuseCommunication != 0) ? DCM_NRC_CONDITIONS_NOT_CORRECT : 0U;
}

uint8 Dcm_Cbk_RoutineControl(uint8 Control, uint16 RoutineId, const uint8 * Data, uint32 Length,
                             uint8 * Result, uint32 * ResultLength, uint32 ResultCapacity)
{
    uint8 nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;

    LastRoutine = Control;
    LastRoutineOptions = Data;
    LastRoutineOptionsLength = Length;
    *ResultLength = 0U;
    if (RoutineId == DCM_CBK_STUB_ROUTINE)
    {
        nrc = 0U;
        if ((Control == DCM_ROUTINE_REQUEST_RESULTS) && (ResultCapacity >= 2U))
        {
            Result[0] = 0x11U;
            Result[1] = 0x22U;
            *ResultLength = 2U;
        }
    }
    return nrc;
}

uint8 Dcm_Cbk_InputOutputControl(uint16 Did, uint8 ControlParameter,
                                 const uint8 * ControlState, uint32 ControlStateLength)
{
    LastControlDid = Did;
    LastControlParameter = ControlParameter;
    LastControlState = ControlState;
    LastControlStateLength = ControlStateLength;
    return (Did == DCM_CBK_STUB_DID_SECRET) ? 0U : DCM_NRC_REQUEST_OUT_OF_RANGE;
}

Std_ReturnType Dcm_Cbk_GetDtcStatusAvailability(uint8 * MaskOfSupportedStatusBits)
{
    *MaskOfSupportedStatusBits = 0x0FU;
    return E_OK;
}

static const uint32 Codes[2] = {DCM_CBK_STUB_DTC_CONFIRMED, DCM_CBK_STUB_DTC_PENDING};
static const uint8 Statuses[2] = {0x09U, 0x08U};

Std_ReturnType Dcm_Cbk_CountDtcsByStatusMask(uint8 StatusMask, uint16 * Count)
{
    uint16 count = 0U;
    unsigned int index;

    for (index = 0U; index < 2U; index++)
    {
        if ((Statuses[index] & StatusMask) != 0U)
        {
            count++;
        }
    }
    *Count = count;
    return E_OK;
}

Std_ReturnType Dcm_Cbk_GetDtcByStatusMask(uint8 StatusMask, uint16 Index, uint32 * Dtc,
                                           uint8 * Status)
{
    Std_ReturnType result = E_NOT_OK;
    uint16 matched = 0U;
    unsigned int index;

    for (index = 0U; (index < 2U) && (result == E_NOT_OK); index++)
    {
        if ((Statuses[index] & StatusMask) != 0U)
        {
            if (matched == Index)
            {
                *Dtc = Codes[index];
                *Status = Statuses[index];
                result = E_OK;
            }
            matched++;
        }
    }
    return result;
}
