/**
 * @file Crypto.c
 * @module Crypto
 * @brief Cryptographic service: key slots, symmetric operations, hashing, random.
 * @description
 *   The service keeps the key slots and the rules, the engine keeps the
 *   algorithms. Every operation goes through the same steps: the service
 *   is initialized, the slot exists and holds a key, the key length and
 *   the usage bits fit the operation, the engine provides the algorithm.
 *   Tags are compared in constant time. The workspace of the engine is
 *   one static buffer; the service runs one operation at a time and
 *   refuses a second hash while one runs. Nothing is allocated at run
 *   time.
 * @srs SRS_Crypto_00001 SRS_Crypto_00002 SRS_Crypto_00003 SRS_Crypto_00004 SRS_Crypto_00005 SRS_Crypto_00006 SRS_Crypto_00007 SRS_Crypto_00008
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define CRYPTO_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Crypto.h"
#include "Crypto_Cfg.h"

#ifndef CRYPTO_DEV_ERROR_DETECT
#define CRYPTO_DEV_ERROR_DETECT             (STD_ON)
#endif

#define CRYPTO_SID_INIT                     (0x01U)
#define CRYPTO_SID_DEINIT                   (0x02U)
#define CRYPTO_SID_KEY_IMPORT               (0x03U)
#define CRYPTO_SID_KEY_GENERATE             (0x04U)
#define CRYPTO_SID_KEY_COPY                 (0x05U)
#define CRYPTO_SID_KEY_EXPORT               (0x06U)
#define CRYPTO_SID_KEY_ERASE                (0x07U)
#define CRYPTO_SID_KEY_INFO                 (0x08U)
#define CRYPTO_SID_AES_CBC                  (0x09U)
#define CRYPTO_SID_AES_CMAC                 (0x0AU)
#define CRYPTO_SID_AES_GCM                  (0x0BU)
#define CRYPTO_SID_SHA256                   (0x0CU)
#define CRYPTO_SID_HASH_START               (0x0DU)
#define CRYPTO_SID_HASH_UPDATE              (0x0EU)
#define CRYPTO_SID_HASH_FINISH              (0x0FU)
#define CRYPTO_SID_HMAC_SHA256              (0x10U)
#define CRYPTO_SID_KEY_DERIVE               (0x11U)
#define CRYPTO_SID_RANDOM_GENERATE          (0x12U)
#define CRYPTO_SID_ECDSA_SIGN               (0x13U)
#define CRYPTO_SID_ECDSA_VERIFY             (0x14U)

/* The key slots. Generation counters live in the module and survive Crypto_DeInit. */
static Crypto_KeySlotType Crypto_Slots[CRYPTO_KEY_SLOT_MAX];
/* The engine of the last Crypto_Init; NULL_PTR before it. */
static const Crypto_EngineType * Crypto_Engine = NULL_PTR;
/* Workspace of the engine: CBC or one hash at a time. */
static uint8 Crypto_Context[CRYPTO_ENGINE_CONTEXT_SIZE];
/* STD_ON while a multi-part hash runs. */
static uint8 Crypto_HashRunning;

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void Crypto_ReportError(uint8 apiId, uint8 errorId)
{
#if (CRYPTO_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)CRYPTO_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Copy Length bytes; the areas do not overlap.
 * @param[in] target Target buffer.
 * @param[in] source Source buffer.
 * @param[in] length Number of bytes.
 */
static void Crypto_CopyBytes(uint8 * target, const uint8 * source, uint16 length)
{
    uint16 i;

    for (i = 0U; i < length; i++)
    {
        target[i] = source[i];
    }
}

/**
 * @brief Zero the key material of a buffer.
 * @param[in] buffer Buffer to clear.
 * @param[in] length Number of bytes.
 */
static void Crypto_Wipe(uint8 * buffer, uint16 length)
{
    uint16 i;

    for (i = 0U; i < length; i++)
    {
        buffer[i] = 0U;
    }
}

/**
 * @brief Compare Length bytes in constant time.
 * @param[in] left First buffer.
 * @param[in] right Second buffer.
 * @param[in] length Number of bytes.
 * @return 1 when the buffers are equal, 0 otherwise.
 */
static uint8 Crypto_Equal(const uint8 * left, const uint8 * right, uint16 length)
{
    uint8 difference = 0U;
    uint16 i;

    for (i = 0U; i < length; i++)
    {
        difference |= (uint8)((left[i]) ^ (right[i]));
    }
    return (uint8)((difference == 0U) ? 1U : 0U);
}

/**
 * @brief Check the service, the slot number, the key presence and the usage bit.
 * @description Length is the required key length or 0 when any length is accepted.
 *   Reports the first problem found and returns E_NOT_OK for it.
 * @param[in] apiId Service identifier.
 * @param[in] keyId Key slot number.
 * @param[in] usage Usage bit the operation needs.
 * @param[in] length Required key length, 0 for any.
 * @return E_OK when the key fits the operation, E_NOT_OK otherwise.
 */
static Std_ReturnType Crypto_CheckKey(uint8 apiId, uint8 keyId, uint8 usage, uint16 length)
{
    Std_ReturnType result = E_OK;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(apiId, CRYPTO_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (keyId >= CRYPTO_KEY_SLOT_MAX)
    {
        Crypto_ReportError(apiId, CRYPTO_E_PARAM_KEY);
        result = E_NOT_OK;
    }
    else if (Crypto_Slots[keyId].Info.Used == 0U)
    {
        Crypto_ReportError(apiId, CRYPTO_E_KEY_NOT_FOUND);
        result = E_NOT_OK;
    }
    else if ((Crypto_Slots[keyId].Info.Usage & usage) == 0U)
    {
        Crypto_ReportError(apiId, CRYPTO_E_KEY_NOT_ALLOWED);
        result = E_NOT_OK;
    }
    else if ((length != 0U) && (Crypto_Slots[keyId].Info.Length != length))
    {
        Crypto_ReportError(apiId, CRYPTO_E_KEY_NOT_ALLOWED);
        result = E_NOT_OK;
    }
    else
    {
        /* The key fits the operation. */
    }
    return result;
}

/**
 * @brief Check a tag length of 1..MaxLength bytes.
 * @param[in] apiId Service identifier.
 * @param[in] tagLength Tag length in bytes.
 * @param[in] maxLength Longest tag the algorithm produces.
 * @return E_OK when the length is accepted.
 */
static Std_ReturnType Crypto_CheckTagLength(uint8 apiId, const uint8 * tagLength, uint8 maxLength)
{
    Std_ReturnType result = E_OK;

    if (tagLength == NULL_PTR)
    {
        Crypto_ReportError(apiId, CRYPTO_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else if ((*tagLength == 0U) || (*tagLength > maxLength))
    {
        Crypto_ReportError(apiId, CRYPTO_E_INVALID_LENGTH);
        result = E_NOT_OK;
    }
    else
    {
        /* The length is accepted. */
    }
    return result;
}

/**
 * @brief Compare or write a truncated tag.
 * @description The full tag of the engine is the first argument. Returns E_NOT_OK
 *   with CRYPTO_E_VERIFY_FAILED when a verification fails.
 * @param[in] apiId Service identifier.
 * @param[in] full Full tag of the engine.
 * @param[in] tag Tag to compare or to write.
 * @param[in] tagLength Length of the truncated tag.
 * @param[in] generate STD_TRUE to write the tag, STD_FALSE to compare it.
 * @return Result of the step.
 */
static Std_ReturnType Crypto_FinishTag(uint8 apiId, const uint8 * full, uint8 * tag, uint8 tagLength,
                                       boolean generate)
{
    Std_ReturnType result = E_OK;

    if (generate != STD_FALSE)
    {
        Crypto_CopyBytes(tag, full, tagLength);
    }
    else if (Crypto_Equal(full, tag, tagLength) == 0U)
    {
        Crypto_ReportError(apiId, CRYPTO_E_VERIFY_FAILED);
        result = E_NOT_OK;
    }
    else
    {
        /* The tag matches. */
    }
    return result;
}

/**
 * @brief Check that an optional buffer is given when its length is not 0.
 * @param[in] apiId Service identifier.
 * @param[in] buffer Buffer to check.
 * @param[in] length Length that goes with the buffer.
 * @return E_OK when the buffer is accepted.
 */
static Std_ReturnType Crypto_CheckBuffer(uint8 apiId, const void * buffer, uint16 length)
{
    Std_ReturnType result = E_OK;

    if ((buffer == NULL_PTR) && (length != 0U))
    {
        Crypto_ReportError(apiId, CRYPTO_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        /* The buffer is accepted. */
    }
    return result;
}

Std_ReturnType Crypto_Init(const Crypto_EngineType * EnginePtr)
{
    uint8 i;

    if (EnginePtr == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_INIT, CRYPTO_E_PARAM_POINTER);
    }
    else if (EnginePtr->ContextSize > CRYPTO_ENGINE_CONTEXT_SIZE)
    {
        Crypto_ReportError(CRYPTO_SID_INIT, CRYPTO_E_NOT_SUPPORTED);
    }
    else
    {
        Crypto_Engine = EnginePtr;
        Crypto_HashRunning = 0U;
        Crypto_Wipe(Crypto_Context, CRYPTO_ENGINE_CONTEXT_SIZE);
        for (i = 0U; i < CRYPTO_KEY_SLOT_MAX; i++)
        {
            Crypto_Slots[i].Info.Used = 0U;
            Crypto_Slots[i].Info.Origin = CRYPTO_KEY_ORIGIN_NONE;
            Crypto_Slots[i].Info.Usage = 0U;
            Crypto_Slots[i].Info.Length = 0U;
            Crypto_Wipe(Crypto_Slots[i].Key, CRYPTO_KEY_LENGTH_MAX);
        }
        return E_OK;
    }
    return E_NOT_OK;
}

Std_ReturnType Crypto_DeInit(void)
{
    uint8 i;

    for (i = 0U; i < CRYPTO_KEY_SLOT_MAX; i++)
    {
        Crypto_Slots[i].Info.Used = 0U;
        Crypto_Slots[i].Info.Origin = CRYPTO_KEY_ORIGIN_NONE;
        Crypto_Slots[i].Info.Usage = 0U;
        Crypto_Slots[i].Info.Length = 0U;
        Crypto_Wipe(Crypto_Slots[i].Key, CRYPTO_KEY_LENGTH_MAX);
    }
    Crypto_Wipe(Crypto_Context, CRYPTO_ENGINE_CONTEXT_SIZE);
    Crypto_HashRunning = 0U;
    Crypto_Engine = NULL_PTR;
    return E_OK;
}

Std_ReturnType Crypto_KeyImport(uint8 KeyId, const uint8 * Key, uint16 Length, uint8 Usage)
{
    Crypto_KeySlotType * slot;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_IMPORT, CRYPTO_E_UNINIT);
    }
    else if (Key == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_IMPORT, CRYPTO_E_PARAM_POINTER);
    }
    else if (Usage == 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_IMPORT, CRYPTO_E_KEY_NOT_ALLOWED);
    }
    else if ((Length == 0U) || (Length > CRYPTO_KEY_LENGTH_MAX))
    {
        Crypto_ReportError(CRYPTO_SID_KEY_IMPORT, CRYPTO_E_INVALID_LENGTH);
    }
    else if (KeyId >= CRYPTO_KEY_SLOT_MAX)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_IMPORT, CRYPTO_E_PARAM_KEY);
    }
    else if (Crypto_Slots[KeyId].Info.Used != 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_IMPORT, CRYPTO_E_KEY_IN_USE);
    }
    else
    {
        slot = &(Crypto_Slots[KeyId]);
        Crypto_Wipe(slot->Key, CRYPTO_KEY_LENGTH_MAX);
        Crypto_CopyBytes(slot->Key, Key, Length);
        slot->Info.Used = 1U;
        slot->Info.Origin = CRYPTO_KEY_ORIGIN_IMPORTED;
        slot->Info.Usage = Usage;
        slot->Info.Length = Length;
        slot->Info.Generation = (uint16)(slot->Info.Generation + 1U);
        return E_OK;
    }
    return E_NOT_OK;
}

Std_ReturnType Crypto_KeyGenerate(uint8 KeyId, uint16 Length, uint8 Usage)
{
    uint8 buffer[CRYPTO_KEY_LENGTH_MAX];
    Std_ReturnType result;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_GENERATE, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (Crypto_Engine->Random == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_GENERATE, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    if ((Length == 0U) || (Length > CRYPTO_KEY_LENGTH_MAX))
    {
        Crypto_ReportError(CRYPTO_SID_KEY_GENERATE, CRYPTO_E_INVALID_LENGTH);
        return E_NOT_OK;
    }
    if (KeyId >= CRYPTO_KEY_SLOT_MAX)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_GENERATE, CRYPTO_E_PARAM_KEY);
        return E_NOT_OK;
    }
    if (Usage == 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_GENERATE, CRYPTO_E_KEY_NOT_ALLOWED);
        return E_NOT_OK;
    }
    if (Crypto_Slots[KeyId].Info.Used != 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_GENERATE, CRYPTO_E_KEY_IN_USE);
        return E_NOT_OK;
    }
    result = Crypto_Engine->Random(buffer, Length);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_GENERATE, CRYPTO_E_ENGINE_FAILED);
    }
    else
    {
        result = Crypto_KeyImport(KeyId, buffer, Length, Usage);
        if (result == E_OK)
        {
            Crypto_Slots[KeyId].Info.Origin = CRYPTO_KEY_ORIGIN_GENERATED;
        }
    }
    Crypto_Wipe(buffer, CRYPTO_KEY_LENGTH_MAX);
    return result;
}

Std_ReturnType Crypto_KeyCopy(uint8 SourceKeyId, uint8 TargetKeyId, uint8 Usage)
{
    Crypto_KeySlotType * source;
    Crypto_KeySlotType * target;

    if (Crypto_CheckKey(CRYPTO_SID_KEY_COPY, SourceKeyId, CRYPTO_KEY_USAGE_EXPORT, 0U) != E_OK)
    {
        return E_NOT_OK;
    }
    if (TargetKeyId >= CRYPTO_KEY_SLOT_MAX)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_COPY, CRYPTO_E_PARAM_KEY);
    }
    else if (Usage == 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_COPY, CRYPTO_E_KEY_NOT_ALLOWED);
    }
    else if (Crypto_Slots[TargetKeyId].Info.Used != 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_COPY, CRYPTO_E_KEY_IN_USE);
    }
    else
    {
        source = &(Crypto_Slots[SourceKeyId]);
        target = &(Crypto_Slots[TargetKeyId]);
        Crypto_Wipe(target->Key, CRYPTO_KEY_LENGTH_MAX);
        Crypto_CopyBytes(target->Key, source->Key, source->Info.Length);
        target->Info.Used = 1U;
        target->Info.Origin = CRYPTO_KEY_ORIGIN_COPIED;
        target->Info.Usage = Usage;
        target->Info.Length = source->Info.Length;
        target->Info.Generation = (uint16)(target->Info.Generation + 1U);
        return E_OK;
    }
    return E_NOT_OK;
}

Std_ReturnType Crypto_KeyExport(uint8 KeyId, uint8 * Key, uint16 KeySize, uint16 * Length)
{
    if ((Key == NULL_PTR) || (Length == NULL_PTR))
    {
        Crypto_ReportError(CRYPTO_SID_KEY_EXPORT, CRYPTO_E_PARAM_POINTER);
    }
    else if (Crypto_CheckKey(CRYPTO_SID_KEY_EXPORT, KeyId, CRYPTO_KEY_USAGE_EXPORT, 0U) != E_OK)
    {
        /* Reported by Crypto_CheckKey. */
    }
    else if (KeySize < Crypto_Slots[KeyId].Info.Length)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_EXPORT, CRYPTO_E_INVALID_LENGTH);
    }
    else
    {
        Crypto_CopyBytes(Key, Crypto_Slots[KeyId].Key, Crypto_Slots[KeyId].Info.Length);
        *Length = Crypto_Slots[KeyId].Info.Length;
        return E_OK;
    }
    return E_NOT_OK;
}

Std_ReturnType Crypto_KeyErase(uint8 KeyId)
{
    if (Crypto_CheckKey(CRYPTO_SID_KEY_ERASE, KeyId, 0xFFU, 0U) != E_OK)
    {
        return E_NOT_OK;
    }
    Crypto_Slots[KeyId].Info.Used = 0U;
    Crypto_Slots[KeyId].Info.Origin = CRYPTO_KEY_ORIGIN_NONE;
    Crypto_Slots[KeyId].Info.Usage = 0U;
    Crypto_Slots[KeyId].Info.Length = 0U;
    Crypto_Slots[KeyId].Info.Generation = (uint16)(Crypto_Slots[KeyId].Info.Generation + 1U);
    Crypto_Wipe(Crypto_Slots[KeyId].Key, CRYPTO_KEY_LENGTH_MAX);
    return E_OK;
}

Std_ReturnType Crypto_KeyInfo(uint8 KeyId, Crypto_KeyInfoType * KeyInfo)
{
    if (KeyInfo == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_INFO, CRYPTO_E_PARAM_POINTER);
    }
    else if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_INFO, CRYPTO_E_UNINIT);
    }
    else if (KeyId >= CRYPTO_KEY_SLOT_MAX)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_INFO, CRYPTO_E_PARAM_KEY);
    }
    else
    {
        *KeyInfo = Crypto_Slots[KeyId].Info;
        return E_OK;
    }
    return E_NOT_OK;
}

Std_ReturnType Crypto_AesCbc(uint8 KeyId, const uint8 Iv[CRYPTO_AES_BLOCK_SIZE], const uint8 * Input,
                             uint16 Length, uint8 * Output, boolean Encrypt)
{
    uint8 usage = (Encrypt != STD_FALSE) ? CRYPTO_KEY_USAGE_ENCRYPT : CRYPTO_KEY_USAGE_DECRYPT;
    Std_ReturnType result;

    if (Crypto_CheckKey(CRYPTO_SID_AES_CBC, KeyId, usage, CRYPTO_AES_KEY_LENGTH) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((Iv == NULL_PTR) || (Output == NULL_PTR))
    {
        Crypto_ReportError(CRYPTO_SID_AES_CBC, CRYPTO_E_PARAM_POINTER);
    }
    else if (Crypto_CheckBuffer(CRYPTO_SID_AES_CBC, Input, Length) != E_OK)
    {
        /* Reported by Crypto_CheckBuffer. */
    }
    else if ((Length == 0U) || ((Length % CRYPTO_AES_BLOCK_SIZE) != 0U))
    {
        Crypto_ReportError(CRYPTO_SID_AES_CBC, CRYPTO_E_INVALID_LENGTH);
    }
    else if (Crypto_Engine->AesCbc == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_AES_CBC, CRYPTO_E_NOT_SUPPORTED);
    }
    else
    {
        result = Crypto_Engine->AesCbc(Crypto_Context, Crypto_Slots[KeyId].Key, Iv, Input, Length, Output,
                                       (uint8)((Encrypt != STD_FALSE) ? 1U : 0U));
        if (result != E_OK)
        {
            Crypto_ReportError(CRYPTO_SID_AES_CBC, CRYPTO_E_ENGINE_FAILED);
        }
        else
        {
            return E_OK;
        }
    }
    return E_NOT_OK;
}

Std_ReturnType Crypto_AesCmac(uint8 KeyId, const uint8 * Data, uint16 Length, uint8 * Tag,
                              uint8 * TagLength, boolean Generate)
{
    uint8 full[CRYPTO_AES_BLOCK_SIZE];
    uint8 usage = (Generate != STD_FALSE) ? CRYPTO_KEY_USAGE_MAC_GENERATE : CRYPTO_KEY_USAGE_MAC_VERIFY;
    Std_ReturnType result;

    if (Crypto_CheckKey(CRYPTO_SID_AES_CMAC, KeyId, usage, CRYPTO_AES_KEY_LENGTH) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((Tag == NULL_PTR) || (Crypto_CheckTagLength(CRYPTO_SID_AES_CMAC, TagLength, CRYPTO_AES_BLOCK_SIZE) != E_OK))
    {
        if (Tag == NULL_PTR)
        {
            Crypto_ReportError(CRYPTO_SID_AES_CMAC, CRYPTO_E_PARAM_POINTER);
        }
        return E_NOT_OK;
    }
    if (Crypto_CheckBuffer(CRYPTO_SID_AES_CMAC, Data, Length) != E_OK)
    {
        return E_NOT_OK;
    }
    if (Crypto_Engine->AesCmac == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_AES_CMAC, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->AesCmac(Crypto_Slots[KeyId].Key, Data, Length, full);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_AES_CMAC, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    else
    {
        result = Crypto_FinishTag(CRYPTO_SID_AES_CMAC, full, Tag, *TagLength, Generate);
    }
    Crypto_Wipe(full, CRYPTO_AES_BLOCK_SIZE);
    return result;
}

Std_ReturnType Crypto_AesGcm(uint8 KeyId, const uint8 * Iv, uint16 IvLength, const uint8 * Aad,
                             uint16 AadLength, const uint8 * Input, uint16 Length, uint8 * Output,
                             uint8 Tag[CRYPTO_AES_BLOCK_SIZE], boolean Encrypt)
{
    uint8 full[CRYPTO_AES_BLOCK_SIZE];
    uint8 usage = (Encrypt != STD_FALSE) ? CRYPTO_KEY_USAGE_ENCRYPT : CRYPTO_KEY_USAGE_DECRYPT;
    Std_ReturnType result;

    if (Crypto_CheckKey(CRYPTO_SID_AES_GCM, KeyId, usage, CRYPTO_AES_KEY_LENGTH) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((Iv == NULL_PTR) || (Tag == NULL_PTR) || ((Output == NULL_PTR) && (Length != 0U)))
    {
        Crypto_ReportError(CRYPTO_SID_AES_GCM, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if ((IvLength == 0U) || (IvLength > CRYPTO_GCM_IV_MAX_SIZE))
    {
        Crypto_ReportError(CRYPTO_SID_AES_GCM, CRYPTO_E_INVALID_LENGTH);
        return E_NOT_OK;
    }
    if ((Crypto_CheckBuffer(CRYPTO_SID_AES_GCM, Aad, AadLength) != E_OK)
        || (Crypto_CheckBuffer(CRYPTO_SID_AES_GCM, Input, Length) != E_OK))
    {
        return E_NOT_OK;
    }
    if (Crypto_Engine->AesGcm == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_AES_GCM, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->AesGcm(Crypto_Slots[KeyId].Key, Iv, IvLength, Aad, AadLength, Input, Length, Output,
                                   full, (uint8)((Encrypt != STD_FALSE) ? 1U : 0U));
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_AES_GCM, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    else
    {
        result = Crypto_FinishTag(CRYPTO_SID_AES_GCM, full, Tag, CRYPTO_AES_BLOCK_SIZE, Encrypt);
    }
    Crypto_Wipe(full, CRYPTO_AES_BLOCK_SIZE);
    return result;
}

Std_ReturnType Crypto_Sha256(const uint8 * Data, uint16 Length, uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE])
{
    Std_ReturnType result;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_SHA256, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if ((Digest == NULL_PTR) || (Crypto_CheckBuffer(CRYPTO_SID_SHA256, Data, Length) != E_OK))
    {
        if (Digest == NULL_PTR)
        {
            Crypto_ReportError(CRYPTO_SID_SHA256, CRYPTO_E_PARAM_POINTER);
        }
        return E_NOT_OK;
    }
    if (Crypto_HashRunning != 0U)
    {
        Crypto_ReportError(CRYPTO_SID_SHA256, CRYPTO_E_BUSY);
        return E_NOT_OK;
    }
    if ((Crypto_Engine->Sha256Init == NULL_PTR) || (Crypto_Engine->Sha256Update == NULL_PTR)
        || (Crypto_Engine->Sha256Finish == NULL_PTR))
    {
        Crypto_ReportError(CRYPTO_SID_SHA256, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->Sha256Init(Crypto_Context);
    if (result == E_OK)
    {
        result = Crypto_Engine->Sha256Update(Crypto_Context, Data, Length);
    }
    if (result == E_OK)
    {
        result = Crypto_Engine->Sha256Finish(Crypto_Context, Digest);
    }
    Crypto_Wipe(Crypto_Context, CRYPTO_ENGINE_CONTEXT_SIZE);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_SHA256, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    return result;
}

Std_ReturnType Crypto_HashStart(void)
{
    Std_ReturnType result;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_START, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (Crypto_HashRunning != 0U)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_START, CRYPTO_E_BUSY);
        return E_NOT_OK;
    }
    if ((Crypto_Engine->Sha256Init == NULL_PTR) || (Crypto_Engine->Sha256Update == NULL_PTR)
        || (Crypto_Engine->Sha256Finish == NULL_PTR))
    {
        Crypto_ReportError(CRYPTO_SID_HASH_START, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->Sha256Init(Crypto_Context);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_START, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    else
    {
        Crypto_HashRunning = STD_ON;
    }
    return result;
}

Std_ReturnType Crypto_HashUpdate(const uint8 * Data, uint16 Length)
{
    Std_ReturnType result;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_UPDATE, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (Crypto_CheckBuffer(CRYPTO_SID_HASH_UPDATE, Data, Length) != E_OK)
    {
        return E_NOT_OK;
    }
    if (Crypto_HashRunning == 0U)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_UPDATE, CRYPTO_E_BUSY);
        return E_NOT_OK;
    }
    result = Crypto_Engine->Sha256Update(Crypto_Context, Data, Length);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_UPDATE, CRYPTO_E_ENGINE_FAILED);
        Crypto_HashRunning = 0U;
        Crypto_Wipe(Crypto_Context, CRYPTO_ENGINE_CONTEXT_SIZE);
        result = E_NOT_OK;
    }
    return result;
}

Std_ReturnType Crypto_HashFinish(uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE])
{
    Std_ReturnType result;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_FINISH, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (Digest == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_FINISH, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Crypto_HashRunning == 0U)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_FINISH, CRYPTO_E_BUSY);
        return E_NOT_OK;
    }
    Crypto_HashRunning = 0U;
    result = Crypto_Engine->Sha256Finish(Crypto_Context, Digest);
    Crypto_Wipe(Crypto_Context, CRYPTO_ENGINE_CONTEXT_SIZE);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_HASH_FINISH, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    return result;
}

Std_ReturnType Crypto_HmacSha256(uint8 KeyId, const uint8 * Data, uint16 Length, uint8 * Tag,
                                 uint8 * TagLength, boolean Generate)
{
    uint8 full[CRYPTO_SHA256_DIGEST_SIZE];
    uint8 usage = (Generate != STD_FALSE) ? CRYPTO_KEY_USAGE_MAC_GENERATE : CRYPTO_KEY_USAGE_MAC_VERIFY;
    Std_ReturnType result;

    if (Crypto_CheckKey(CRYPTO_SID_HMAC_SHA256, KeyId, usage, 0U) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((Tag == NULL_PTR) || (Crypto_CheckTagLength(CRYPTO_SID_HMAC_SHA256, TagLength, CRYPTO_SHA256_DIGEST_SIZE) != E_OK))
    {
        if (Tag == NULL_PTR)
        {
            Crypto_ReportError(CRYPTO_SID_HMAC_SHA256, CRYPTO_E_PARAM_POINTER);
        }
        return E_NOT_OK;
    }
    if (Crypto_CheckBuffer(CRYPTO_SID_HMAC_SHA256, Data, Length) != E_OK)
    {
        return E_NOT_OK;
    }
    if (Crypto_Engine->HmacSha256 == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_HMAC_SHA256, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->HmacSha256(Crypto_Slots[KeyId].Key, Crypto_Slots[KeyId].Info.Length, Data, Length, full);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_HMAC_SHA256, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    else
    {
        result = Crypto_FinishTag(CRYPTO_SID_HMAC_SHA256, full, Tag, *TagLength, Generate);
    }
    Crypto_Wipe(full, CRYPTO_SHA256_DIGEST_SIZE);
    return result;
}

Std_ReturnType Crypto_KeyDerive(uint8 MasterKeyId, const uint8 * Info, uint16 InfoLength, uint8 TargetKeyId,
                                uint16 Length, uint8 Usage)
{
    uint8 mac[CRYPTO_SHA256_DIGEST_SIZE];
    Std_ReturnType result;

    if (Crypto_CheckKey(CRYPTO_SID_KEY_DERIVE, MasterKeyId, CRYPTO_KEY_USAGE_DERIVE, 0U) != E_OK)
    {
        return E_NOT_OK;
    }
    if (Crypto_Engine->HmacSha256 == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_DERIVE, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    if (Crypto_CheckBuffer(CRYPTO_SID_KEY_DERIVE, Info, InfoLength) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((Usage & CRYPTO_KEY_USAGE_EXPORT) != 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_DERIVE, CRYPTO_E_KEY_NOT_ALLOWED);
        return E_NOT_OK;
    }
    if ((Length == 0U) || (Length > CRYPTO_SHA256_DIGEST_SIZE))
    {
        Crypto_ReportError(CRYPTO_SID_KEY_DERIVE, CRYPTO_E_INVALID_LENGTH);
        return E_NOT_OK;
    }
    if (Length > CRYPTO_KEY_LENGTH_MAX)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_DERIVE, CRYPTO_E_INVALID_LENGTH);
        return E_NOT_OK;
    }
    if (TargetKeyId >= CRYPTO_KEY_SLOT_MAX)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_DERIVE, CRYPTO_E_PARAM_KEY);
        return E_NOT_OK;
    }
    if (Crypto_Slots[TargetKeyId].Info.Used != 0U)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_DERIVE, CRYPTO_E_KEY_IN_USE);
        return E_NOT_OK;
    }
    result = Crypto_Engine->HmacSha256(Crypto_Slots[MasterKeyId].Key, Crypto_Slots[MasterKeyId].Info.Length,
                                       Info, InfoLength, mac);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_KEY_DERIVE, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    else
    {
        result = Crypto_KeyImport(TargetKeyId, mac, Length, Usage);
    }
    Crypto_Wipe(mac, CRYPTO_SHA256_DIGEST_SIZE);
    return result;
}

Std_ReturnType Crypto_RandomGenerate(uint8 * Output, uint16 Length)
{
    Std_ReturnType result;

    if (Crypto_Engine == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_RANDOM_GENERATE, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (Output == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_RANDOM_GENERATE, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Length == 0U)
    {
        Crypto_ReportError(CRYPTO_SID_RANDOM_GENERATE, CRYPTO_E_INVALID_LENGTH);
        return E_NOT_OK;
    }
    if (Crypto_Engine->Random == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_RANDOM_GENERATE, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->Random(Output, Length);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_RANDOM_GENERATE, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    return result;
}

Std_ReturnType Crypto_EcdsaSign(uint8 KeyId, const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH])
{
    Std_ReturnType result;

    if (Crypto_CheckKey(CRYPTO_SID_ECDSA_SIGN, KeyId, CRYPTO_KEY_USAGE_SIGNATURE_GENERATE,
                       CRYPTO_ECDSA_PRIVATE_KEY_LENGTH) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((Digest == NULL_PTR) || (Signature == NULL_PTR))
    {
        Crypto_ReportError(CRYPTO_SID_ECDSA_SIGN, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Crypto_Engine->EcdsaSign == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_ECDSA_SIGN, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->EcdsaSign(Crypto_Slots[KeyId].Key, Digest, Signature);
    if (result != E_OK)
    {
        Crypto_ReportError(CRYPTO_SID_ECDSA_SIGN, CRYPTO_E_ENGINE_FAILED);
        result = E_NOT_OK;
    }
    return result;
}

Std_ReturnType Crypto_EcdsaVerify(uint8 KeyId, const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                  const uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH])
{
    Std_ReturnType result;

    if (Crypto_CheckKey(CRYPTO_SID_ECDSA_VERIFY, KeyId, CRYPTO_KEY_USAGE_SIGNATURE_VERIFY,
                        CRYPTO_ECDSA_PUBLIC_KEY_LENGTH) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((Digest == NULL_PTR) || (Signature == NULL_PTR))
    {
        Crypto_ReportError(CRYPTO_SID_ECDSA_VERIFY, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Crypto_Engine->EcdsaVerify == NULL_PTR)
    {
        Crypto_ReportError(CRYPTO_SID_ECDSA_VERIFY, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    result = Crypto_Engine->EcdsaVerify(Crypto_Slots[KeyId].Key, Digest, Signature);
    if (result != E_OK)
    {
        /* The engine reports a wrong signature and a key outside the curve the same way. */
        Crypto_ReportError(CRYPTO_SID_ECDSA_VERIFY, CRYPTO_E_VERIFY_FAILED);
        result = E_NOT_OK;
    }
    return result;
}

#define CRYPTO_STOP_SEC_CODE
#include "MemMap.h"
