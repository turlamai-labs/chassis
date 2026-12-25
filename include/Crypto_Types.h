/**
 * @file Crypto_Types.h
 * @module Crypto
 * @brief Types of the cryptographic service: key slots and the engine table.
 * @description
 *   The service works on key slots, never on raw key material: every
 *   operation names a slot, and the service checks the length and the
 *   permitted uses of the key before the engine runs. The engine is a
 *   table of function pointers bound once at initialization; the
 *   algorithms come from the engine (the chip security module of the
 *   project, a reference library on the host). The service compares
 *   tags itself, in constant time, and never holds a key outside the
 *   slot table. Nothing is allocated at run time. This is the MCU half
 *   of the contract shared with turlamai-labs/powertrain: the same
 *   operations, key flags and slot state exist on both sides.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CRYPTO_TYPES_H
#define CRYPTO_TYPES_H

#include "Std_Types.h"
#include "Crypto_Cfg.h"

/* Bytes of one AES block, also the CMAC and GCM tag size. */
#define CRYPTO_AES_BLOCK_SIZE              (16U)
/* Bytes of a SHA-256 digest, also the HMAC-SHA-256 tag size. */
#define CRYPTO_SHA256_DIGEST_SIZE         (32U)
/* Bytes of an AES-128 key. */
#define CRYPTO_AES_KEY_LENGTH             (16U)
/* Longest IV accepted for GCM. */
#define CRYPTO_GCM_IV_MAX_SIZE             (16U)
/* Bytes of an ECDSA P-256 private key. */
#define CRYPTO_ECDSA_PRIVATE_KEY_LENGTH    (32U)
/* Bytes of an ECDSA P-256 public key: the x and y coordinates. */
#define CRYPTO_ECDSA_PUBLIC_KEY_LENGTH     (64U)
/* Bytes of an ECDSA P-256 signature: the r and s values. */
#define CRYPTO_ECDSA_SIGNATURE_LENGTH      (64U)

/* Bits of the permitted uses of a key; several may be set at once. */
#define CRYPTO_KEY_USAGE_ENCRYPT           (0x01U)  /* Symmetric encryption, GCM included. */
#define CRYPTO_KEY_USAGE_DECRYPT           (0x02U)  /* Symmetric decryption, GCM included. */
#define CRYPTO_KEY_USAGE_MAC_GENERATE      (0x04U)  /* CMAC and HMAC generation. */
#define CRYPTO_KEY_USAGE_MAC_VERIFY        (0x08U)  /* CMAC and HMAC verification. */
#define CRYPTO_KEY_USAGE_EXPORT            (0x10U)  /* The key may leave the service. */
#define CRYPTO_KEY_USAGE_DERIVE            (0x20U)  /* The key may be used as a master key. */
#define CRYPTO_KEY_USAGE_SIGNATURE_GENERATE (0x40U) /* ECDSA signing with a private key. */
#define CRYPTO_KEY_USAGE_SIGNATURE_VERIFY  (0x80U)  /* ECDSA verification with a public key. */

/* Origin of the key material in a slot. */
#define CRYPTO_KEY_ORIGIN_NONE             (0U)     /* The slot is empty. */
#define CRYPTO_KEY_ORIGIN_IMPORTED         (1U)     /* Imported by the application. */
#define CRYPTO_KEY_ORIGIN_GENERATED        (2U)     /* Generated inside the service. */
#define CRYPTO_KEY_ORIGIN_COPIED           (3U)     /* Copied from another slot. */

/**
 * @brief Description of a key slot without the key material.
 */
typedef struct
{
    uint8 Used;                /* 1 when the slot holds a key. */
    uint8 Origin;              /* CRYPTO_KEY_ORIGIN_... */
    uint8 Usage;               /* CRYPTO_KEY_USAGE_... bits. */
    uint16 Generation;         /* Change counter, kept after an erase. */
    uint16 Length;             /* Key length in bytes, 0 when empty. */
} Crypto_KeyInfoType;

/**
 * @brief One key slot. Only the service reads the key material.
 */
typedef struct
{
    Crypto_KeyInfoType Info;   /* Public part. */
    uint8 Key[CRYPTO_KEY_LENGTH_MAX]; /* Key material. */
} Crypto_KeySlotType;

/**
 * @brief Engine callback: AES-128-CBC over whole blocks, in place allowed.
 * @param[in] Context Workspace the engine asked for at Crypto_Init.
 * @param[in] Key 16-byte key.
 * @param[in] Iv 16-byte initial vector.
 * @param[in] Input Whole blocks.
 * @param[in] Length Bytes, a multiple of 16.
 * @param[out] Output Same length as the input; may alias it.
 * @param[in] Encrypt 1 to encrypt, 0 to decrypt.
 * @return E_OK, E_NOT_OK when the engine fails.
 */
typedef Std_ReturnType (*Crypto_AesCbcType)(void * Context, const uint8 Key[CRYPTO_AES_KEY_LENGTH],
                                            const uint8 Iv[CRYPTO_AES_BLOCK_SIZE], const uint8 * Input,
                                            uint16 Length, uint8 * Output, uint8 Encrypt);

/**
 * @brief Engine callback: AES-CMAC over the data, full 16-byte tag.
 * @param[in] Key 16-byte key.
 * @param[in] Input Any length.
 * @param[in] Length Bytes.
 * @param[out] Mac 16-byte tag.
 * @return E_OK, E_NOT_OK when the engine fails.
 */
typedef Std_ReturnType (*Crypto_AesCmacType)(const uint8 Key[CRYPTO_AES_KEY_LENGTH], const uint8 * Input,
                                             uint16 Length, uint8 Mac[CRYPTO_AES_BLOCK_SIZE]);

/**
 * @brief Engine callback: AES-128-GCM with the full 16-byte tag.
 * @description The engine computes the tag in both directions; the service
 *   compares it on decryption. The output may alias the input.
 * @param[in] Key 16-byte key.
 * @param[in] Iv Initial vector.
 * @param[in] IvLength Bytes, 1 to CRYPTO_GCM_IV_MAX_SIZE.
 * @param[in] Aad Additional authenticated data, may be NULL_PTR.
 * @param[in] AadLength Bytes.
 * @param[in] Input Any length.
 * @param[in] Length Bytes.
 * @param[out] Output Same length; may alias the input; may be NULL_PTR when Length is 0.
 * @param[out] Tag 16-byte tag.
 * @param[in] Encrypt 1 to encrypt, 0 to decrypt.
 * @return E_OK, E_NOT_OK when the engine fails.
 */
typedef Std_ReturnType (*Crypto_AesGcmType)(const uint8 Key[CRYPTO_AES_KEY_LENGTH], const uint8 * Iv,
                                            uint16 IvLength, const uint8 * Aad, uint16 AadLength,
                                            const uint8 * Input, uint16 Length, uint8 * Output,
                                            uint8 Tag[CRYPTO_AES_BLOCK_SIZE], uint8 Encrypt);

/** @brief Engine callback: starts a SHA-256 in the workspace. */
typedef Std_ReturnType (*Crypto_Sha256InitType)(void * Context);

/** @brief Engine callback: feeds data into the running SHA-256. */
typedef Std_ReturnType (*Crypto_Sha256UpdateType)(void * Context, const uint8 * Input, uint16 Length);

/** @brief Engine callback: ends the running SHA-256. */
typedef Std_ReturnType (*Crypto_Sha256FinishType)(void * Context, uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE]);

/**
 * @brief Engine callback: HMAC-SHA-256 with a key of any length, full tag.
 * @param[in] Key Key material.
 * @param[in] KeyLength Bytes.
 * @param[in] Input Any length.
 * @param[in] Length Bytes.
 * @param[out] Mac 32-byte tag.
 * @return E_OK, E_NOT_OK when the engine fails.
 */
typedef Std_ReturnType (*Crypto_HmacSha256Type)(const uint8 * Key, uint16 KeyLength, const uint8 * Input,
                                                uint16 Length, uint8 Mac[CRYPTO_SHA256_DIGEST_SIZE]);

/** @brief Engine callback: fills the buffer with random bytes. */
typedef Std_ReturnType (*Crypto_RandomType)(uint8 * Output, uint16 Length);

/**
 * @brief Engine callback: ECDSA over P-256, signing.
 * @description The nonce comes from the engine; it must be unpredictable
 *   and never reused with a key. The signature is r followed by s, both
 *   big-endian.
 * @param[in] Key 32-byte private key.
 * @param[in] Digest 32-byte hash of the message.
 * @param[out] Signature 64-byte signature.
 * @return E_OK, E_NOT_OK when the engine fails.
 */
typedef Std_ReturnType (*Crypto_EcdsaSignType)(const uint8 Key[CRYPTO_ECDSA_PRIVATE_KEY_LENGTH],
                                                const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                                uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH]);

/**
 * @brief Engine callback: ECDSA over P-256, verification.
 * @param[in] Key 64-byte public key, x then y.
 * @param[in] Digest 32-byte hash of the message.
 * @param[in] Signature 64-byte signature, r then s.
 * @return E_OK when the signature is valid, E_NOT_OK otherwise (also when
 *   the key is not a point of the curve).
 */
typedef Std_ReturnType (*Crypto_EcdsaVerifyType)(const uint8 Key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH],
                                                 const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                                 const uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH]);

/**
 * @brief Algorithms of the project port. Functions that are NULL_PTR are not
 *   available and the service reports CRYPTO_E_NOT_SUPPORTED for them.
 * @description ContextSize is the workspace the service reserves for the
 *   engine; one workspace is shared by CBC and hashing because the service
 *   runs one operation at a time.
 */
typedef struct
{
    uint16 ContextSize;              /* Bytes of workspace the engine needs. */
    Crypto_AesCbcType AesCbc;        /* AES-128-CBC. */
    Crypto_AesCmacType AesCmac;     /* AES-128-CMAC. */
    Crypto_AesGcmType AesGcm;       /* AES-128-GCM. */
    Crypto_Sha256InitType Sha256Init;   /* SHA-256 start. */
    Crypto_Sha256UpdateType Sha256Update; /* SHA-256 data. */
    Crypto_Sha256FinishType Sha256Finish; /* SHA-256 end. */
    Crypto_HmacSha256Type HmacSha256;   /* HMAC-SHA-256. */
    Crypto_RandomType Random;       /* Random bytes. */
    Crypto_EcdsaSignType EcdsaSign;     /* ECDSA P-256 signing. */
    Crypto_EcdsaVerifyType EcdsaVerify; /* ECDSA P-256 verification. */
} Crypto_EngineType;

#endif /* CRYPTO_TYPES_H */
