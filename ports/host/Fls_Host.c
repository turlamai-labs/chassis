/**
 * @file Fls_Host.c
 * @module Fls
 * @brief Reference flash driver for the host.
 * @description
 *   The flash is a byte array in memory. Every job runs to completion
 *   before its service returns, so Fls_MainFunction does nothing and
 *   Fls_GetStatus is never MEMIF_BUSY. Programming clears bits the way
 *   real flash does: a byte that is 0 stays 0. Erase counts, so a test
 *   can prove that the EEPROM emulation spreads the wear.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "Fls.h"
#include "Fls_Host.h"

static uint8 Bytes[FLS_HOST_SIZE];
static const Fls_ConfigType * Config = NULL;
static MemIf_JobResultType JobResult = MEMIF_JOB_PENDING;
static uint32 EraseCount = 0U;
static uint32 WriteCount = 0U;

/* Development errors are not reported: the host port is a test double. */

static int rangeOk(Fls_AddressType Address, Fls_LengthType Length)
{
    return (Config != NULL) && (Address < Config->FlsTotalSize) && (Length <= Config->FlsTotalSize - Address);
}

void Fls_Host_Reset(void)
{
    uint32 i;
    for (i = 0U; i < FLS_HOST_SIZE; i++)
    {
        Bytes[i] = 0xFFU;
    }
    EraseCount = 0U;
    WriteCount = 0U;
}

uint8 * Fls_Host_Bytes(void)
{
    return Bytes;
}

uint32 Fls_Host_EraseCount(void)
{
    return EraseCount;
}

uint32 Fls_Host_WriteCount(void)
{
    return WriteCount;
}

Std_ReturnType Fls_Init(const Fls_ConfigType * ConfigPtr)
{
    if (ConfigPtr == NULL)
    {
        return E_NOT_OK;
    }
    if ((ConfigPtr->FlsTotalSize > FLS_HOST_SIZE) || (ConfigPtr->FlsSectorSize == 0U) || (ConfigPtr->FlsPageSize == 0U))
    {
        return E_NOT_OK;
    }
    if ((ConfigPtr->FlsTotalSize % ConfigPtr->FlsSectorSize) != 0U)
    {
        return E_NOT_OK;
    }
    Config = ConfigPtr;
    JobResult = MEMIF_JOB_PENDING;
    return E_OK;
}

Std_ReturnType Fls_Read(Fls_AddressType SourceAddress, uint8 * TargetAddressPtr, Fls_LengthType Length)
{
    Fls_LengthType i;
    if ((TargetAddressPtr == NULL) || (!rangeOk(SourceAddress, Length)))
    {
        return E_NOT_OK;
    }
    for (i = 0U; i < Length; i++)
    {
        TargetAddressPtr[i] = Bytes[SourceAddress + i];
    }
    JobResult = MEMIF_JOB_OK;
    return E_OK;
}

Std_ReturnType Fls_Write(Fls_AddressType TargetAddress, const uint8 * SourceAddressPtr, Fls_LengthType Length)
{
    Fls_LengthType i;
    if ((SourceAddressPtr == NULL) || (!rangeOk(TargetAddress, Length)) || (Length > Config->FlsMaxWriteLength))
    {
        return E_NOT_OK;
    }
    for (i = 0U; i < Length; i++)
    {
        /* Programming clears bits only. */
        Bytes[TargetAddress + i] &= SourceAddressPtr[i];
    }
    WriteCount++;
    JobResult = MEMIF_JOB_OK;
    for (i = 0U; i < Length; i++)
    {
        if (Bytes[TargetAddress + i] != SourceAddressPtr[i])
        {
            JobResult = MEMIF_JOB_FAILED;
        }
    }
    return E_OK;
}

Std_ReturnType Fls_Compare(Fls_AddressType SourceAddress, const uint8 * TargetAddressPtr, Fls_LengthType Length)
{
    Fls_LengthType i;
    if ((TargetAddressPtr == NULL) || (!rangeOk(SourceAddress, Length)))
    {
        return E_NOT_OK;
    }
    JobResult = MEMIF_JOB_OK;
    for (i = 0U; i < Length; i++)
    {
        if (Bytes[SourceAddress + i] != TargetAddressPtr[i])
        {
            JobResult = MEMIF_JOB_FAILED;
        }
    }
    return E_OK;
}

Std_ReturnType Fls_Erase(Fls_AddressType TargetAddress, Fls_LengthType Length)
{
    Fls_AddressType sector;
    Fls_AddressType first;
    Fls_AddressType last;
    Fls_LengthType i;
    if (!rangeOk(TargetAddress, Length) || (Length == 0U))
    {
        return E_NOT_OK;
    }
    first = (TargetAddress / Config->FlsSectorSize) * Config->FlsSectorSize;
    last = TargetAddress + Length - 1U;
    for (sector = first; sector <= last; sector += Config->FlsSectorSize)
    {
        for (i = 0U; i < Config->FlsSectorSize; i++)
        {
            Bytes[sector + i] = 0xFFU;
        }
        EraseCount++;
    }
    JobResult = MEMIF_JOB_OK;
    return E_OK;
}

void Fls_Cancel(void)
{
    JobResult = MEMIF_JOB_CANCELED;
}

MemIf_StatusType Fls_GetStatus(void)
{
    return MEMIF_IDLE;
}

MemIf_JobResultType Fls_GetJobResult(void)
{
    return JobResult;
}

void Fls_MainFunction(void)
{
    /* Every job finishes inside its service. */
}
