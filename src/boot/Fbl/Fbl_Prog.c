/**
 * @file Fbl_Prog.c
 * @module Fbl_Prog
 * @brief Programming side of the flash boot loader: download and verification routines.
 * @description
 *   See Fbl_Prog.h. A download is one erased range of the target slot;
 *   every block is written at the address that follows the bytes
 *   written so far, so the tester cannot write outside the erased
 *   range. The memory check routine asks the FBL to verify the slot;
 *   a valid image raises the anti-rollback counter to its security
 *   version, which is covered by the signature.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define FBL_PROG_START_SEC_CODE
#include "MemMap.h"
#include "Std_Types.h"
#include "Det.h"
#include "Fls.h"
#include "Fbl.h"
#include "Fbl_Prog.h"
#include "Dcm_Cbk.h"
#ifndef FBL_PROG_DEV_ERROR_DETECT
#define FBL_PROG_DEV_ERROR_DETECT          (STD_ON)
#endif
#define FBL_PROG_SID_INIT                  (0x01U)
#define FBL_PROG_SID_REQUEST_DOWNLOAD      (0x02U)
#define FBL_PROG_SID_TRANSFER_DATA         (0x03U)
#define FBL_PROG_SID_REQUEST_TRANSFER_EXIT (0x04U)
#define FBL_PROG_SID_ROUTINE_CONTROL       (0x05U)
#define FBL_PROG_NRC_OK                    (0x00U)

/* Configuration of the last Fbl_Prog_Init; NULL_PTR before it. */
static const Fbl_ProgConfigType * Fbl_Prog_Config = NULL_PTR;

#define FBL_PROG_START_SEC_VAR_ZERO_INIT_8
#include "MemMap.h"
/* The download in progress; zero when there is none. */
static uint8 Fbl_Prog_Active;
static uint32 Fbl_Prog_Start;
static uint32 Fbl_Prog_Size;
static uint32 Fbl_Prog_Transferred;
#define FBL_PROG_STOP_SEC_VAR_ZERO_INIT_8
#include "MemMap.h"

#define FBL_PROG_START_SEC_CODE
#include "MemMap.h"

#if (FBL_PROG_DEV_ERROR_DETECT == STD_ON)
/**
 * @brief Report a development error of this module.
 * @param[in] ApiId Service identifier.
 * @param[in] ErrorId FBL_PROG_E_* code.
 */
static void Fbl_Prog_reportDetError(uint8 ApiId, uint8 ErrorId)
{
    (void)Det_ReportError((uint16)FBL_PROG_MODULE_ID, 0U, ApiId, ErrorId);
}
#endif

/**
 * @brief Return the slot range of the download target.
 * @param[out] Base First flash address of the slot.
 * @param[out] Size Size of the slot in bytes.
 * @return E_OK when the slot exists, E_NOT_OK otherwise.
 */
static Std_ReturnType Fbl_Prog_targetRange(uint32 * Base, uint32 * Size)
{
    Fls_AddressType base;
    Fls_LengthType size;
    Std_ReturnType result;

    result = Fbl_GetSlotRange(Fbl_Prog_Config->FblProgTargetSlot, &base, &size);
    if (result == E_OK)
    {
        *Base = (uint32)base;
        *Size = (uint32)size;
    }
    return result;
}

Std_ReturnType Fbl_Prog_Init(const Fbl_ProgConfigType * ConfigPtr)
{
    Std_ReturnType result;
    uint32 base;
    uint32 size;

    if (ConfigPtr == NULL_PTR)
    {
        result = E_NOT_OK;
#if (FBL_PROG_DEV_ERROR_DETECT == STD_ON)
        Fbl_Prog_reportDetError(FBL_PROG_SID_INIT, FBL_PROG_E_PARAM_POINTER);
#endif
    }
    else
    {
        Fbl_Prog_Config = ConfigPtr;
        if ((ConfigPtr->FblProgEraseBlockSize == 0U) || (Fbl_Prog_targetRange(&base, &size) != E_OK))
        {
            Fbl_Prog_Config = NULL_PTR;
            result = E_NOT_OK;
#if (FBL_PROG_DEV_ERROR_DETECT == STD_ON)
            Fbl_Prog_reportDetError(FBL_PROG_SID_INIT, FBL_PROG_E_INIT_FAILED);
#endif
        }
        else
        {
            Fbl_Prog_Active = 0U;
            Fbl_Prog_Transferred = 0U;
            result = E_OK;
        }
    }
    return result;
}

uint8 Fbl_Prog_RequestDownload(uint32 Address, uint32 Size)
{
    uint8 nrc;
    uint32 base;
    uint32 size;
    uint32 eraseSize;

    if (Fbl_Prog_Config == NULL_PTR)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else if (Size == 0U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        (void)Fbl_Prog_targetRange(&base, &size);
        eraseSize = Fbl_Prog_Config->FblProgEraseBlockSize;
        /* The range must lie inside the slot and start at an erase block; the
         * erased range covers whole blocks, the download stays within Size. */
        if ((Address < base) || (Address >= (base + size)) || (Size > size)
            || ((Address - base) % eraseSize) != 0U)
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if ((Address + Size) > (base + size))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else
        {
            eraseSize = ((Size + eraseSize - 1U) / eraseSize) * eraseSize;
            if (Fls_Erase((Fls_AddressType)Address, (Fls_LengthType)eraseSize) != E_OK)
            {
                nrc = DCM_NRC_GENERAL_PROGRAMMING_FAILURE;
            }
            else
            {
                Fbl_Prog_Start = Address;
                Fbl_Prog_Size = Size;
                Fbl_Prog_Transferred = 0U;
                Fbl_Prog_Active = 1U;
                nrc = FBL_PROG_NRC_OK;
            }
        }
    }
    return nrc;
}

uint8 Fbl_Prog_TransferData(uint32 Address, const uint8 * Data, uint32 Length)
{
    uint8 nrc;

    if (Fbl_Prog_Config == NULL_PTR)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else if (Fbl_Prog_Active == 0U)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    else if ((Length == 0U) || (Data == NULL_PTR))
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if ((Address != (Fbl_Prog_Start + Fbl_Prog_Transferred))
             || ((Fbl_Prog_Transferred + Length) > Fbl_Prog_Size))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if (Fls_Write((Fls_AddressType)Address, Data, (Fls_LengthType)Length) != E_OK)
    {
        nrc = DCM_NRC_GENERAL_PROGRAMMING_FAILURE;
    }
    else
    {
        Fbl_Prog_Transferred += Length;
        nrc = FBL_PROG_NRC_OK;
    }
    return nrc;
}

uint8 Fbl_Prog_RequestTransferExit(uint32 Address, uint32 Transferred, uint32 Size)
{
    uint8 nrc;

    if (Fbl_Prog_Config == NULL_PTR)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else if (Fbl_Prog_Active == 0U)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    else if ((Address != Fbl_Prog_Start) || (Size != Fbl_Prog_Size) || (Transferred != Fbl_Prog_Size))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else
    {
        Fbl_Prog_Active = 0U;
        nrc = FBL_PROG_NRC_OK;
    }
    return nrc;
}

/**
 * @brief Run the memory check routine of the programming session.
 * @description The image of the target slot is verified by the FBL; a
 *   valid image raises the anti-rollback counter to its security version.
 * @param[out] Result Receives one byte, FBL_PROG_MEMORY_OK or the reason of the FBL.
 * @param[in,out] ResultLength Capacity on entry, 1 on exit.
 * @return 0 when the result was written, otherwise the negative response code.
 */
static uint8 Fbl_Prog_checkMemory(uint8 * Result, uint32 * ResultLength)
{
    Fbl_VerifyResultType reason;
    uint8 nrc;

    if (ResultLength == NULL_PTR)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else if (*ResultLength < 1U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        *ResultLength = 0U;
        if (Fbl_VerifyImage(Fbl_Prog_Config->FblProgTargetSlot) != E_OK)
        {
            reason = Fbl_GetVerifyResult(Fbl_Prog_Config->FblProgTargetSlot);
        }
        else
        {
            reason = FBL_VERIFY_OK;
        }
        if (Result == NULL_PTR)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else
        {
            Result[0] = (uint8)reason;
            *ResultLength = 1U;
            nrc = FBL_PROG_NRC_OK;
            if (reason == FBL_VERIFY_OK)
            {
                uint32 version;
                if ((Fbl_GetSecurityVersion(Fbl_Prog_Config->FblProgTargetSlot, &version) != E_OK)
                    || (Fbl_Prog_Config->FblProgCommitCounter(version) != E_OK))
                {
                    /* The image is valid but the counter stayed behind: the next
                     * verification still accepts it, the tester sees a failure. */
                    nrc = DCM_NRC_GENERAL_PROGRAMMING_FAILURE;
                }
            }
        }
    }
    return nrc;
}

uint8 Fbl_Prog_RoutineControl(uint8 Control, uint16 RoutineId, const uint8 * Data, uint32 Length,
                              uint8 * Result, uint32 * ResultLength, uint32 ResultCapacity)
{
    uint8 nrc;

    (void)Data;
    (void)ResultCapacity;
    if (Fbl_Prog_Config == NULL_PTR)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else if (Control != DCM_ROUTINE_START)
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if ((RoutineId != FBL_PROG_RID_CHECK_DEPENDENCIES) && (RoutineId != FBL_PROG_RID_CHECK_MEMORY))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if (Length != 0U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (RoutineId == FBL_PROG_RID_CHECK_DEPENDENCIES)
    {
        if (ResultLength != NULL_PTR)
        {
            *ResultLength = 0U;
        }
        nrc = (Fbl_Prog_Config->FblProgCheckDependencies() == E_OK) ? FBL_PROG_NRC_OK
                                                                     : DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else
    {
        nrc = Fbl_Prog_checkMemory(Result, ResultLength);
    }
    return nrc;
}

#define FBL_PROG_STOP_SEC_CODE
#include "MemMap.h"
