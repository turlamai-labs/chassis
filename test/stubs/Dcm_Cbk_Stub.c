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
