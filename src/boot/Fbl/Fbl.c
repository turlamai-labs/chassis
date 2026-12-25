/**
 * @file Fbl.c
 * @module Fbl
 * @brief Flash boot loader: verification of signed application images and handover.
 * @description
 *   The FBL keeps one state and one verify result per slot. A
 *   verification streams the image through the hash of the Crypto
 *   service in chunks of FBL_CHUNK_SIZE bytes, so the image size is not
 *   limited by RAM, and verifies the trailing signature with the public
 *   key of the configured key slot. The header is checked before
 *   anything is hashed: a wrong magic, a length that does not fit the
 *   slot, an incomplete image or an old security version are rejected
 *   without the cost of the signature check. The FBL reads the flash
 *   through Fls and waits for every job, so it runs before the
 *   scheduler starts.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define FBL_START_SEC_CODE
#include "MemMap.h"
#include "Std_Types.h"
#include "Det.h"
#include "Fls.h"
#include "Crypto.h"
#include "Fbl.h"
#include "Fbl_Cfg.h"

#ifndef FBL_DEV_ERROR_DETECT
#define FBL_DEV_ERROR_DETECT              (STD_ON)
#endif
#ifndef FBL_CHUNK_SIZE
#define FBL_CHUNK_SIZE                   (256U)    /* Bytes per Fls_Read and Crypto_HashUpdate; a multiple of 8. */
#endif

#define FBL_SID_INIT                     (0x01U)
#define FBL_SID_VERIFY_IMAGE             (0x02U)
#define FBL_SID_GET_IMAGE_STATE          (0x03U)
#define FBL_SID_GET_VERIFY_RESULT        (0x04U)
#define FBL_SID_START_APPLICATION        (0x05U)

#define FBL_MAGIC_SIZE                   (8U)
#define FBL_OFFSET_FORMAT                (8U)      /* Header offset of the format version. */
#define FBL_OFFSET_HEADER_SIZE           (10U)     /* Header offset of the header size. */
#define FBL_OFFSET_LENGTH                (12U)     /* Header offset of the image length. */
#define FBL_OFFSET_SECURITY_VERSION      (16U)     /* Header offset of the security version. */
#define FBL_OFFSET_FLAGS                 (20U)     /* Header offset of the flags. */

/* Configuration of the last Fbl_Init; NULL_PTR before it. */
static const Fbl_ConfigType * Fbl_Config = NULL_PTR;

#define FBL_START_SEC_VAR_ZERO_INIT_8
#include "MemMap.h"
/* Chunk of image bytes between Fls_Read and Crypto_HashUpdate. */
static uint8 Fbl_Chunk[FBL_CHUNK_SIZE];
/* State and reason of every slot, set by Fbl_VerifyImage. */
static uint8 Fbl_States[FBL_SLOT_COUNT];
static uint8 Fbl_Results[FBL_SLOT_COUNT];
#define FBL_STOP_SEC_VAR_ZERO_INIT_8
#include "MemMap.h"

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void Fbl_ReportError(uint8 apiId, uint8 errorId)
{
#if (FBL_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)FBL_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Read a little-endian 16-bit field of the header.
 * @param[in] Bytes The two bytes to read.
 */
static uint16 Fbl_Get16(const uint8 * Bytes)
{
    return (uint16)(((uint16)Bytes[0]) | ((uint16)((uint16)Bytes[1]) << 8));
}

/**
 * @brief Read a little-endian 32-bit field of the header.
 * @param[in] Bytes The four bytes to read.
 */
static uint32 Fbl_Get32(const uint8 * Bytes)
{
    return ((uint32)Bytes[0]) | (((uint32)Bytes[1]) << 8) | (((uint32)Bytes[2]) << 16) | (((uint32)Bytes[3]) << 24);
}

/**
 * @brief Copy Length bytes of one slot out of the flash.
 * @description The range is read in chunks of at most FBL_CHUNK_SIZE
 *   bytes; every job is waited for and must end with MEMIF_JOB_OK.
 * @param[in] Address Offset of the first byte in the Fls area.
 * @param[out] Target Buffer that receives the bytes.
 * @param[in] Length Number of bytes; at most FBL_CHUNK_SIZE.
 * @return E_OK when every byte was read, E_NOT_OK when a job failed.
 */
static Std_ReturnType Fbl_ReadChunk(Fls_AddressType Address, uint8 * Target, Fls_LengthType Length)
{
    if (Fls_Read(Address, Target, Length) != E_OK)
    {
        return E_NOT_OK;
    }
    while (Fls_GetStatus() != MEMIF_IDLE)
    {
        Fls_MainFunction();
    }
    return (Fls_GetJobResult() == MEMIF_JOB_OK) ? E_OK : E_NOT_OK;
}

/**
 * @brief Return 1 when two slots overlap in the flash address space.
 * @param[in] A The first slot.
 * @param[in] B The second slot.
 */
static uint8 Fbl_Overlaps(const Fbl_SlotType * A, const Fbl_SlotType * B)
{
    return (uint8)(((A->FblBaseAddress + A->FblSize) > B->FblBaseAddress)
                   && ((B->FblBaseAddress + B->FblSize) > A->FblBaseAddress));
}

/**
 * @brief Record the outcome of a verification.
 * @param[in] SlotId Index of the slot.
 * @param[in] State The resulting image state.
 * @param[in] Result The reason of the outcome.
 */
static void Fbl_Record(uint8 SlotId, Fbl_ImageStateType State, Fbl_VerifyResultType Result)
{
    Fbl_States[SlotId] = (uint8)State;
    Fbl_Results[SlotId] = (uint8)Result;
}

/**
 * @brief Return 1 when the start of the slot is erased flash (0xFF only).
 * @param[in] Header The first bytes of the slot.
 */
static uint8 Fbl_IsErased(const uint8 * Header)
{
    uint8 i;

    for (i = 0U; i < FBL_MAGIC_SIZE; i++)
    {
        if (Header[i] != 0xFFU)
        {
            return 0U;
        }
    }
    return 1U;
}

/**
 * @brief Check the header of an image before anything is hashed.
 * @param[in] Header The image header.
 * @param[in] Slot The slot holding the image.
 * @return The reason the header was rejected, FBL_VERIFY_OK when it is accepted.
 */
static Fbl_VerifyResultType Fbl_CheckHeader(const uint8 * Header, const Fbl_SlotType * Slot)
{
    uint32 Length;
    uint32 Flags;
    uint32 Minimum;
    uint32 SecurityVersion;
    uint8 i;

    for (i = 0U; i < FBL_MAGIC_SIZE; i++)
    {
        if (Header[i] != (uint8)"CHASIMG\0"[i])
        {
            return FBL_VERIFY_NO_HEADER;
        }
    }
    Length = Fbl_Get32(&Header[FBL_OFFSET_LENGTH]);
    if ((Fbl_Get16(&Header[FBL_OFFSET_FORMAT]) != FBL_FORMAT_VERSION)
        || (Fbl_Get16(&Header[FBL_OFFSET_HEADER_SIZE]) != FBL_HEADER_SIZE)
        || (Length < FBL_HEADER_SIZE)
        || ((Length % 8U) != 0U)
        || (Length > (Slot->FblSize - FBL_SIGNATURE_SIZE)))
    {
        return FBL_VERIFY_BAD_LENGTH;
    }
    Flags = Fbl_Get32(&Header[FBL_OFFSET_FLAGS]);
    if ((Flags & FBL_FLAG_COMPLETE) == 0U)
    {
        return FBL_VERIFY_INCOMPLETE;
    }
    SecurityVersion = Fbl_Get32(&Header[FBL_OFFSET_SECURITY_VERSION]);
    Minimum = Fbl_Config->FblGetMinimumSecurityVersion();
    if (SecurityVersion < Minimum)
    {
        return FBL_VERIFY_ROLLBACK;
    }
    return FBL_VERIFY_OK;
}

/**
 * @brief Read the header, hash header and payload, and verify the signature.
 * @param[in] Slot The slot holding the image.
 * @return The reason the image was rejected, FBL_VERIFY_OK when it is valid.
 */
static Fbl_VerifyResultType Fbl_Verify(const Fbl_SlotType * Slot)
{
    uint8 Header[FBL_HEADER_SIZE];
    uint8 Signature[FBL_SIGNATURE_SIZE];
    uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE];
    Fbl_VerifyResultType Result;
    Fls_AddressType Offset;
    Fls_LengthType Remaining;
    Fls_LengthType Chunk;

    if (Fbl_ReadChunk(Slot->FblBaseAddress, Header, FBL_HEADER_SIZE) != E_OK)
    {
        return FBL_VERIFY_READ_FAILED;
    }
    Result = Fbl_CheckHeader(Header, Slot);
    if (Result == FBL_VERIFY_NO_HEADER)
    {
        return (Fbl_IsErased(Header) != 0U) ? FBL_VERIFY_EMPTY_SLOT : FBL_VERIFY_NO_HEADER;
    }
    if (Result != FBL_VERIFY_OK)
    {
        return Result;
    }
    if (Crypto_HashStart() != E_OK)
    {
        return FBL_VERIFY_HASH_FAILED;
    }
    if (Crypto_HashUpdate(Header, FBL_HEADER_SIZE) != E_OK)
    {
        return FBL_VERIFY_HASH_FAILED;
    }
    Remaining = Fbl_Get32(&Header[FBL_OFFSET_LENGTH]) - FBL_HEADER_SIZE;
    Offset = Slot->FblBaseAddress + FBL_HEADER_SIZE;
    while (Remaining > 0U)
    {
        Chunk = (Remaining > FBL_CHUNK_SIZE) ? FBL_CHUNK_SIZE : Remaining;
        if ((Fbl_ReadChunk(Offset, Fbl_Chunk, Chunk) != E_OK) || (Crypto_HashUpdate(Fbl_Chunk, (uint16)Chunk) != E_OK))
        {
            return FBL_VERIFY_HASH_FAILED;
        }
        Offset += Chunk;
        Remaining -= Chunk;
    }
    if (Crypto_HashFinish(Digest) != E_OK)
    {
        return FBL_VERIFY_HASH_FAILED;
    }
    if (Fbl_ReadChunk(Offset, Signature, FBL_SIGNATURE_SIZE) != E_OK)
    {
        return FBL_VERIFY_READ_FAILED;
    }
    return (Crypto_EcdsaVerify(Fbl_Config->FblVerificationKeyId, Digest, Signature) == E_OK)
           ? FBL_VERIFY_OK : FBL_VERIFY_SIGNATURE_REJECTED;
}

/**
 * @brief Bind the configuration and mark every slot as not verified.
 * @serviceId 0x01
 * @srs SRS_Fbl_00001
 */
Std_ReturnType Fbl_Init(const Fbl_ConfigType * ConfigPtr)
{
    uint8 i;
    uint8 j;

    if (ConfigPtr == NULL_PTR)
    {
        Fbl_ReportError(FBL_SID_INIT, FBL_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if ((ConfigPtr->FblSlotCount == 0U) || (ConfigPtr->FblSlots == NULL_PTR)
        || (ConfigPtr->FblStartApplication == NULL_PTR) || (ConfigPtr->FblGetMinimumSecurityVersion == NULL_PTR))
    {
        Fbl_ReportError(FBL_SID_INIT, FBL_E_INIT_FAILED);
        return E_NOT_OK;
    }
    if (ConfigPtr->FblSlotCount > FBL_SLOT_COUNT)
    {
        Fbl_ReportError(FBL_SID_INIT, FBL_E_INIT_FAILED);
        return E_NOT_OK;
    }
    for (i = 0U; i < ConfigPtr->FblSlotCount; i++)
    {
        if (ConfigPtr->FblSlots[i].FblSize < (FBL_HEADER_SIZE + FBL_SIGNATURE_SIZE))
        {
            Fbl_ReportError(FBL_SID_INIT, FBL_E_INIT_FAILED);
            return E_NOT_OK;
        }
        for (j = (uint8)(i + 1U); j < ConfigPtr->FblSlotCount; j++)
        {
            if (Fbl_Overlaps(&ConfigPtr->FblSlots[i], &ConfigPtr->FblSlots[j]) != 0U)
            {
                Fbl_ReportError(FBL_SID_INIT, FBL_E_INIT_FAILED);
                return E_NOT_OK;
            }
        }
    }
    Fbl_Config = ConfigPtr;
    for (i = 0U; i < FBL_SLOT_COUNT; i++)
    {
        Fbl_Record(i, FBL_IMAGE_UNKNOWN, FBL_VERIFY_OK);
    }
    return E_OK;
}

/**
 * @brief Verify the image of one slot from the flash.
 * @serviceId 0x02
 * @srs SRS_Fbl_00002 SRS_Fbl_00003 SRS_Fbl_00004
 */
Std_ReturnType Fbl_VerifyImage(uint8 SlotId)
{
    Fbl_VerifyResultType Result;

    if (Fbl_Config == NULL_PTR)
    {
        Fbl_ReportError(FBL_SID_VERIFY_IMAGE, FBL_E_UNINIT);
        return E_NOT_OK;
    }
    if (SlotId >= Fbl_Config->FblSlotCount)
    {
        Fbl_ReportError(FBL_SID_VERIFY_IMAGE, FBL_E_INVALID_SLOT);
        return E_NOT_OK;
    }
    Result = Fbl_Verify(&Fbl_Config->FblSlots[SlotId]);
    if (Result == FBL_VERIFY_OK)
    {
        Fbl_Record(SlotId, FBL_IMAGE_VALID, Result);
    }
    else if (Result == FBL_VERIFY_EMPTY_SLOT)
    {
        Fbl_Record(SlotId, FBL_IMAGE_EMPTY, Result);
    }
    else
    {
        Fbl_Record(SlotId, FBL_IMAGE_INVALID, Result);
    }
    return (Result == FBL_VERIFY_OK) ? E_OK : E_NOT_OK;
}

/**
 * @brief Return the state of one slot after its last verification.
 * @serviceId 0x03
 * @srs SRS_Fbl_00002
 */
Fbl_ImageStateType Fbl_GetImageState(uint8 SlotId)
{
    if ((Fbl_Config == NULL_PTR) || (SlotId >= Fbl_Config->FblSlotCount))
    {
        return FBL_IMAGE_UNKNOWN;
    }
    return (Fbl_ImageStateType)Fbl_States[SlotId];
}

/**
 * @brief Return the reason the last verification of one slot failed.
 * @serviceId 0x04
 * @srs SRS_Fbl_00002
 */
Fbl_VerifyResultType Fbl_GetVerifyResult(uint8 SlotId)
{
    if ((Fbl_Config == NULL_PTR) || (SlotId >= Fbl_Config->FblSlotCount))
    {
        return FBL_VERIFY_OK;
    }
    return (Fbl_VerifyResultType)Fbl_Results[SlotId];
}

/**
 * @brief Return the flash range of one slot.
 * @serviceId 0x06
 * @srs SRS_Fbl_00001
 */
Std_ReturnType Fbl_GetSlotRange(uint8 SlotId, Fls_AddressType * BaseAddressPtr, Fls_LengthType * SizePtr)
{
    Std_ReturnType result;

    if ((Fbl_Config == NULL_PTR) || (SlotId >= Fbl_Config->FblSlotCount))
    {
        result = E_NOT_OK;
    }
    else if ((BaseAddressPtr == NULL_PTR) || (SizePtr == NULL_PTR))
    {
        result = E_NOT_OK;
    }
    else
    {
        *BaseAddressPtr = Fbl_Config->FblSlots[SlotId].FblBaseAddress;
        *SizePtr = Fbl_Config->FblSlots[SlotId].FblSize;
        result = E_OK;
    }
    return result;
}

/**
 * @brief Return the security version of the verified image of one slot.
 * @description Only a slot that is FBL_IMAGE_VALID has a version the
 *   signature covers; every other state returns E_NOT_OK.
 * @serviceId 0x07
 * @srs SRS_Fbl_00004
 */
Std_ReturnType Fbl_GetSecurityVersion(uint8 SlotId, uint32 * VersionPtr)
{
    Std_ReturnType result;
    uint8 header[FBL_HEADER_SIZE];
    const Fbl_SlotType * slot;

    if ((Fbl_Config == NULL_PTR) || (SlotId >= Fbl_Config->FblSlotCount) || (VersionPtr == NULL_PTR)
        || (Fbl_States[SlotId] != (uint8)FBL_IMAGE_VALID))
    {
        result = E_NOT_OK;
    }
    else
    {
        slot = &Fbl_Config->FblSlots[SlotId];
        if (Fbl_ReadChunk(slot->FblBaseAddress, header, FBL_HEADER_SIZE) != E_OK)
        {
            result = E_NOT_OK;
        }
        else
        {
            *VersionPtr = Fbl_Get32(&header[FBL_OFFSET_SECURITY_VERSION]);
            result = E_OK;
        }
    }
    return result;
}

/**
 * @brief Start the application of one verified slot.
 * @serviceId 0x05
 * @srs SRS_Fbl_00005
 */
Std_ReturnType Fbl_StartApplication(uint8 SlotId)
{
    if (Fbl_Config == NULL_PTR)
    {
        Fbl_ReportError(FBL_SID_START_APPLICATION, FBL_E_UNINIT);
        return E_NOT_OK;
    }
    if (SlotId >= Fbl_Config->FblSlotCount)
    {
        Fbl_ReportError(FBL_SID_START_APPLICATION, FBL_E_INVALID_SLOT);
        return E_NOT_OK;
    }
    if (Fbl_States[SlotId] != (uint8)FBL_IMAGE_VALID)
    {
        Fbl_ReportError(FBL_SID_START_APPLICATION, FBL_E_NOT_VERIFIED);
        return E_NOT_OK;
    }
    Fbl_Config->FblStartApplication(Fbl_Config->FblSlots[SlotId].FblEntryAddress);
    /* Reaching this line means the application did not take over. */
    Fbl_ReportError(FBL_SID_START_APPLICATION, FBL_E_START_FAILED);
    return E_NOT_OK;
}
