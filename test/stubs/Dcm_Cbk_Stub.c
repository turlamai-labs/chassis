/**
 * @file Dcm_Cbk_Stub.c
 * @module Dcm
 * @brief Application callbacks and the rows of the configuration that point to them.
 * @description
 *   Stands in for the application: records the sessions it was told about
 *   and the reset it has to execute, serves two data identifiers and one
 *   security level with fixed seed and key.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include "Std_Types.h"
#include "Dcm_Cbk.h"
#include "Dcm_Cbk_Stub.h"
#include "Dem.h"
#include "Dem_Cfg.h"
#include "Fls.h"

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
    return (RefuseClear != 0) ? E_NOT_OK : Dem_ClearDTC(GroupOfDtc);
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
    return Dem_GetDTCStatusAvailability(MaskOfSupportedStatusBits);
}

Std_ReturnType Dcm_Cbk_CountDtcsByStatusMask(uint8 StatusMask, uint16 * Count)
{
    return Dem_GetNumberOfDTCByStatusMask(StatusMask, Count);
}

Std_ReturnType Dcm_Cbk_GetDtcByStatusMask(uint8 StatusMask, uint16 Index, uint32 * Dtc,
                                           uint8 * Status)
{
    return Dem_GetDTCByStatusMask(StatusMask, Index, Dtc, Status);
}

/*
 * Download (0x34, 0x36, 0x37): the programmable range is the host flash
 * (64 KiB, 1 KiB sectors). RequestDownload erases the sectors the image
 * covers, TransferData writes the block, RequestTransferExit wants every
 * announced byte. Each step may be told to fail.
 */
#define DCM_CBK_STUB_FLASH_SIZE       (65536U)
#define DCM_CBK_STUB_FLASH_SECTOR     (1024U)

static int RefuseDownload = 0;
static int RefuseTransfer = 0;
static int RefuseExit = 0;
static uint32 DownloadAddress = 0U;
static uint32 DownloadSize = 0U;
static uint32 DownloadWritten = 0U;

void Dcm_Cbk_Stub_RefuseDownload(int refuse)
{
    RefuseDownload = refuse;
}

void Dcm_Cbk_Stub_RefuseTransfer(int refuse)
{
    RefuseTransfer = refuse;
}

void Dcm_Cbk_Stub_RefuseExit(int refuse)
{
    RefuseExit = refuse;
}

uint32 Dcm_Cbk_Stub_DownloadWritten(void)
{
    return DownloadWritten;
}

uint8 Dcm_Cbk_RequestDownload(uint32 Address, uint32 Size)
{
    uint8 nrc = 0U;
    /* Erase whole sectors: the last one up to its end. */
    const uint32 eraseLength = (((Address + Size) + (DCM_CBK_STUB_FLASH_SECTOR - 1U))
                               / DCM_CBK_STUB_FLASH_SECTOR) * DCM_CBK_STUB_FLASH_SECTOR - Address;

    if ((Size == 0U) || ((Address + Size) > DCM_CBK_STUB_FLASH_SIZE))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if ((RefuseDownload != 0) || (Fls_Erase(Address, eraseLength) != E_OK)
             || (Fls_GetJobResult() != MEMIF_JOB_OK))
    {
        nrc = DCM_NRC_GENERAL_PROGRAMMING_FAILURE;
    }
    else
    {
        DownloadAddress = Address;
        DownloadSize = Size;
        DownloadWritten = 0U;
    }
    return nrc;
}

uint8 Dcm_Cbk_TransferData(uint32 Address, const uint8 * Data, uint32 Length)
{
    uint8 nrc = DCM_NRC_GENERAL_PROGRAMMING_FAILURE;

    if ((RefuseTransfer == 0) && (Address >= DownloadAddress)
        && ((Address - DownloadAddress) == DownloadWritten) && (Fls_Write(Address, Data, Length) == E_OK)
        && (Fls_GetJobResult() == MEMIF_JOB_OK))
    {
        DownloadWritten += Length;
        nrc = 0U;
    }
    return nrc;
}

uint8 Dcm_Cbk_RequestTransferExit(uint32 Address, uint32 Transferred, uint32 Size)
{
    uint8 nrc = 0U;

    if ((RefuseExit != 0) || (Address != DownloadAddress) || (Size != DownloadSize))
    {
        nrc = DCM_NRC_GENERAL_PROGRAMMING_FAILURE;
    }
    else if (Transferred != Size)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    return nrc;
}

/* ---- Time for the validity window of certificates (0x29) ---- */

static uint32 StubTime = 1500U;
static int RefuseTime = 0;

Std_ReturnType Dcm_Cbk_GetTime(uint32 * UnixTimePtr)
{
    Std_ReturnType result = E_NOT_OK;

    if ((RefuseTime == 0) && (UnixTimePtr != NULL_PTR))
    {
        *UnixTimePtr = StubTime;
        result = E_OK;
    }
    return result;
}

void Dcm_Cbk_Stub_SetTime(uint32 UnixTime)
{
    StubTime = UnixTime;
}

void Dcm_Cbk_Stub_RefuseTime(int refuse)
{
    RefuseTime = refuse;
}
