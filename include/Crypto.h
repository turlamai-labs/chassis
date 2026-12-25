/**
 * @file Crypto.h
 * @module Crypto
 * @brief Cryptographic service: key slots, symmetric operations, hashing, signing, random.
 * @description
 *   Every operation names a key slot; the service checks the key length
 *   and the permitted uses before the engine runs. The engine is bound
 *   once at Crypto_Init and holds the algorithms of the platform (the
 *   chip security module in the project, a reference library on the
 *   host). Tags are compared in constant time. Hashing with several
 *   parts uses the one context of the service at a time. Nothing is
 *   allocated at run time. This is the MCU half of the contract shared
 *   with turlamai-labs/powertrain: the same operations and key flags exist
 *   on both sides; a verification failure is CRYPTO_E_VERIFY_FAILED,
 *   the counterpart of CORE_E_STATE_VIOLATION.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CRYPTO_H
#define CRYPTO_H

/* Identifier of the module in the development error tracer. */
#define CRYPTO_MODULE_ID                 (0x0026U)

#include "Std_Types.h"
#include "Crypto_Types.h"

#define CRYPTO_E_UNINIT                   (0x01U)  /* Service called before Crypto_Init. */
#define CRYPTO_E_PARAM_POINTER            (0x02U)  /* Required pointer is NULL_PTR. */
#define CRYPTO_E_PARAM_KEY                (0x03U)  /* Slot number is not in the slot table. */
#define CRYPTO_E_KEY_NOT_FOUND            (0x04U)  /* The slot holds no key. */
#define CRYPTO_E_KEY_IN_USE               (0x05U)  /* The target slot already holds a key. */
#define CRYPTO_E_KEY_NOT_ALLOWED          (0x06U)  /* Usage bit or key length does not fit the operation. */
#define CRYPTO_E_NOT_SUPPORTED            (0x07U)  /* The engine does not provide the algorithm. */
#define CRYPTO_E_VERIFY_FAILED            (0x08U)  /* A tag does not match. */
#define CRYPTO_E_BUSY                    (0x09U)  /* A multi-part hash is running. */
#define CRYPTO_E_ENGINE_FAILED            (0x0AU)  /* The engine reported a failure. */
#define CRYPTO_E_INVALID_LENGTH           (0x0BU)  /* Length is 0, not whole blocks or too long. */

/**
 * @brief Bind the engine and empty every key slot.
 * @description Generation counters of the slots start at 0 and survive
 *   Crypto_DeInit, so a key imported after a reset still has a newer
 *   generation than the one remembered before.
 * @param[in] EnginePtr Algorithms of the project port.
 * @return E_OK, E_NOT_OK with CRYPTO_E_PARAM_POINTER.
 */
Std_ReturnType Crypto_Init(const Crypto_EngineType * EnginePtr);

/**
 * @brief Release the engine and forget every key.
 * @description The slot table is cleared. Generation counters are kept.
 * @return E_OK.
 */
Std_ReturnType Crypto_DeInit(void);

/**
 * @brief Import key material into an empty slot.
 * @param[in] KeyId Slot number, 0 to CRYPTO_KEY_SLOT_MAX - 1.
 * @param[in] Key Key material.
 * @param[in] Length Bytes, 1 to CRYPTO_KEY_LENGTH_MAX.
 * @param[in] Usage CRYPTO_KEY_USAGE_... bits, not 0.
 * @return E_OK, E_NOT_OK with CRYPTO_E_KEY_IN_USE when the slot is not empty.
 */
Std_ReturnType Crypto_KeyImport(uint8 KeyId, const uint8 * Key, uint16 Length, uint8 Usage);

/**
 * @brief Fill an empty slot with random bytes from the engine.
 * @param[in] KeyId Slot number.
 * @param[in] Length Bytes, 1 to CRYPTO_KEY_LENGTH_MAX.
 * @param[in] Usage Permitted uses, not 0.
 * @return E_OK, E_NOT_OK with CRYPTO_E_NOT_SUPPORTED when the engine has no
 *   random generator, CRYPTO_E_ENGINE_FAILED when it fails.
 */
Std_ReturnType Crypto_KeyGenerate(uint8 KeyId, uint16 Length, uint8 Usage);

/**
 * @brief Copy a key into another empty slot.
 * @param[in] SourceKeyId Slot holding a key with CRYPTO_KEY_USAGE_EXPORT.
 * @param[in] TargetKeyId Slot that must be empty.
 * @param[in] Usage Permitted uses of the copy, not 0.
 * @return E_OK, E_NOT_OK with CRYPTO_E_KEY_NOT_ALLOWED when the source has no
 *   CRYPTO_KEY_USAGE_EXPORT.
 */
Std_ReturnType Crypto_KeyCopy(uint8 SourceKeyId, uint8 TargetKeyId, uint8 Usage);

/**
 * @brief Hand key material out to the application.
 * @param[in] KeyId Slot holding a key with CRYPTO_KEY_USAGE_EXPORT.
 * @param[out] Key Buffer of KeySize bytes.
 * @param[in] KeySize Size of the buffer; must not be shorter than the key.
 * @param[out] Length Key length in bytes.
 * @return E_OK, E_NOT_OK with CRYPTO_E_KEY_NOT_ALLOWED without
 *   CRYPTO_KEY_USAGE_EXPORT, CRYPTO_E_INVALID_LENGTH when the buffer is too short.
 */
Std_ReturnType Crypto_KeyExport(uint8 KeyId, uint8 * Key, uint16 KeySize, uint16 * Length);

/**
 * @brief Erase a key slot and count the change.
 * @description The generation counter of the slot is incremented and kept,
 *   so SecOC and the FBL can notice that a key they used is gone.
 * @param[in] KeyId Slot number.
 * @return E_OK, E_NOT_OK with CRYPTO_E_KEY_NOT_FOUND when the slot is empty.
 */
Std_ReturnType Crypto_KeyErase(uint8 KeyId);

/**
 * @brief Describe a key slot without the key material.
 * @param[in] KeyId Slot number.
 * @param[out] KeyInfo Used flag, origin, usage bits, generation and length.
 * @return E_OK, E_NOT_OK with CRYPTO_E_PARAM_KEY or CRYPTO_E_PARAM_POINTER.
 */
Std_ReturnType Crypto_KeyInfo(uint8 KeyId, Crypto_KeyInfoType * KeyInfo);

/**
 * @brief Encrypt or decrypt whole blocks with AES-128-CBC.
 * @description Padding is left to the caller. The output may alias the input.
 * @param[in] KeyId Slot holding a 16-byte key with CRYPTO_KEY_USAGE_ENCRYPT or
 *   CRYPTO_KEY_USAGE_DECRYPT.
 * @param[in] Iv 16-byte initial vector.
 * @param[in] Input Whole blocks.
 * @param[in] Length Bytes, a non-zero multiple of 16.
 * @param[out] Output Same length as the input; may alias it.
 * @param[in] Encrypt STD_TRUE to encrypt, STD_FALSE to decrypt.
 * @return E_OK, E_NOT_OK with CRYPTO_E_KEY_NOT_ALLOWED for a wrong key length or
 *   a missing usage, CRYPTO_E_INVALID_LENGTH for a length that is not whole blocks.
 */
Std_ReturnType Crypto_AesCbc(uint8 KeyId, const uint8 Iv[CRYPTO_AES_BLOCK_SIZE], const uint8 * Input,
                             uint16 Length, uint8 * Output, boolean Encrypt);

/**
 * @brief Generate or verify a truncated AES-CMAC over the data.
 * @param[in] KeyId Slot holding a 16-byte key with CRYPTO_KEY_USAGE_MAC_GENERATE
 *   or CRYPTO_KEY_USAGE_MAC_VERIFY.
 * @param[in] Data Any length; NULL_PTR is accepted when Length is 0.
 * @param[in] Length Bytes.
 * @param[in,out] Tag Generate: the leading TagLength bytes are written. Verify:
 *   the leading TagLength bytes are compared.
 * @param[in,out] TagLength Bytes of the tag, 1 to 16.
 * @param[in] Generate STD_TRUE to generate, STD_FALSE to verify.
 * @return E_OK, E_NOT_OK with CRYPTO_E_VERIFY_FAILED when a verification fails.
 */
Std_ReturnType Crypto_AesCmac(uint8 KeyId, const uint8 * Data, uint16 Length, uint8 * Tag,
                              uint8 * TagLength, boolean Generate);

/**
 * @brief Encrypt or decrypt with AES-128-GCM and write or check the tag.
 * @param[in] KeyId Slot holding a 16-byte key with CRYPTO_KEY_USAGE_ENCRYPT or
 *   CRYPTO_KEY_USAGE_DECRYPT.
 * @param[in] Iv Initial vector.
 * @param[in] IvLength Bytes, 1 to CRYPTO_GCM_IV_MAX_SIZE.
 * @param[in] Aad Additional authenticated data; NULL_PTR is accepted when AadLength is 0.
 * @param[in] AadLength Bytes.
 * @param[in] Input Any length; NULL_PTR is accepted when Length is 0.
 * @param[in] Length Bytes.
 * @param[out] Output Same length; may alias the input.
 * @param[in,out] Tag 16 bytes: written when Encrypt is STD_TRUE, compared when it is STD_FALSE.
 * @param[in] Encrypt STD_TRUE to encrypt, STD_FALSE to decrypt.
 * @return E_OK, E_NOT_OK with CRYPTO_E_VERIFY_FAILED when the tag does not match.
 */
Std_ReturnType Crypto_AesGcm(uint8 KeyId, const uint8 * Iv, uint16 IvLength, const uint8 * Aad,
                             uint16 AadLength, const uint8 * Input, uint16 Length, uint8 * Output,
                             uint8 Tag[CRYPTO_AES_BLOCK_SIZE], boolean Encrypt);

/**
 * @brief Hash one buffer with SHA-256.
 * @param[in] Data Any length; NULL_PTR is accepted when Length is 0.
 * @param[in] Length Bytes.
 * @param[out] Digest 32 bytes.
 * @return E_OK, E_NOT_OK with CRYPTO_E_BUSY while a multi-part hash runs.
 */
Std_ReturnType Crypto_Sha256(const uint8 * Data, uint16 Length, uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE]);

/**
 * @brief Start a SHA-256 over several parts.
 * @return E_OK, E_NOT_OK with CRYPTO_E_BUSY while a multi-part hash runs.
 */
Std_ReturnType Crypto_HashStart(void);

/**
 * @brief Feed one part into the running hash.
 * @param[in] Data Any length; NULL_PTR is accepted when Length is 0.
 * @param[in] Length Bytes.
 * @return E_OK, E_NOT_OK with CRYPTO_E_BUSY when no hash is running.
 */
Std_ReturnType Crypto_HashUpdate(const uint8 * Data, uint16 Length);

/**
 * @brief End the running hash and free the context.
 * @param[out] Digest 32 bytes.
 * @return E_OK, E_NOT_OK with CRYPTO_E_BUSY when no hash is running.
 */
Std_ReturnType Crypto_HashFinish(uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE]);

/**
 * @brief Generate or verify a truncated HMAC-SHA-256 with a key of any length.
 * @param[in] KeyId Slot holding a key with CRYPTO_KEY_USAGE_MAC_GENERATE or
 *   CRYPTO_KEY_USAGE_MAC_VERIFY.
 * @param[in] Data Any length; NULL_PTR is accepted when Length is 0.
 * @param[in] Length Bytes.
 * @param[in,out] Tag Generate: the leading TagLength bytes are written. Verify:
 *   the leading TagLength bytes are compared.
 * @param[in,out] TagLength Bytes of the tag, 1 to 32.
 * @param[in] Generate STD_TRUE to generate, STD_FALSE to verify.
 * @return E_OK, E_NOT_OK with CRYPTO_E_VERIFY_FAILED when a verification fails.
 */
Std_ReturnType Crypto_HmacSha256(uint8 KeyId, const uint8 * Data, uint16 Length, uint8 * Tag,
                                 uint8 * TagLength, boolean Generate);

/**
 * @brief Derive a key from a master key slot with HMAC-SHA-256.
 * @description The new key is the leading Length bytes of
 *   HMAC-SHA-256(master key, Info). The master key needs
 *   CRYPTO_KEY_USAGE_DERIVE; the derived key never gets CRYPTO_KEY_USAGE_EXPORT
 *   unless the caller asks for it, which is refused.
 * @param[in] MasterKeyId Slot holding a key with CRYPTO_KEY_USAGE_DERIVE.
 * @param[in] Info Context that separates the derived keys; may be NULL_PTR when InfoLength is 0.
 * @param[in] InfoLength Bytes.
 * @param[in] TargetKeyId Slot that must be empty.
 * @param[in] Length Bytes of the derived key, 1 to 32.
 * @param[in] Usage Permitted uses of the derived key; CRYPTO_KEY_USAGE_EXPORT is refused.
 * @return E_OK, E_NOT_OK with CRYPTO_E_KEY_NOT_ALLOWED when the master key is
 *   not derivable or EXPORT is requested.
 */
Std_ReturnType Crypto_KeyDerive(uint8 MasterKeyId, const uint8 * Info, uint16 InfoLength, uint8 TargetKeyId,
                                uint16 Length, uint8 Usage);

/**
 * @brief Fill a buffer with random bytes from the engine.
 * @param[out] Output Buffer.
 * @param[in] Length Bytes, not 0.
 * @return E_OK, E_NOT_OK with CRYPTO_E_NOT_SUPPORTED or CRYPTO_E_ENGINE_FAILED.
 */
Std_ReturnType Crypto_RandomGenerate(uint8 * Output, uint16 Length);

/**
 * @brief Sign a digest with ECDSA over P-256.
 * @description The private key never leaves its slot; the nonce is drawn
 *   from the engine's random generator. Devices that only verify images
 *   never import a key with CRYPTO_KEY_USAGE_SIGNATURE_GENERATE.
 * @param[in] KeyId Slot holding a 32-byte key with CRYPTO_KEY_USAGE_SIGNATURE_GENERATE.
 * @param[in] Digest 32-byte hash of the message.
 * @param[out] Signature 64 bytes: r then s, both big-endian.
 * @return E_OK, E_NOT_OK with CRYPTO_E_NOT_SUPPORTED when the engine has no
 *   ECDSA, CRYPTO_E_ENGINE_FAILED when it fails.
 */
Std_ReturnType Crypto_EcdsaSign(uint8 KeyId, const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH]);

/**
 * @brief Verify a signature of a digest with ECDSA over P-256.
 * @param[in] KeyId Slot holding a 64-byte key with CRYPTO_KEY_USAGE_SIGNATURE_VERIFY.
 * @param[in] Digest 32-byte hash of the message.
 * @param[in] Signature 64 bytes: r then s, both big-endian.
 * @return E_OK, E_NOT_OK with CRYPTO_E_VERIFY_FAILED when the signature does
 *   not match the digest, also when the key is not a point of the curve.
 */
Std_ReturnType Crypto_EcdsaVerify(uint8 KeyId, const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                  const uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH]);

#endif /* CRYPTO_H */
