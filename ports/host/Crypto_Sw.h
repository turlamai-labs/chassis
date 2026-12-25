/**
 * @file Crypto_Sw.h
 * @module Crypto_Sw
 * @brief Reference engine for the host: AES-128, SHA-256, ECDSA P-256 and the modes built on AES.
 * @description
 *   A small, readable software engine used by the host tests and by
 *   tools that need the algorithms without a chip. It is not tuned for
 *   speed or hardened against side channels; a product port binds the
 *   chip security module instead. Crypto_Sw_Seed seeds the random
 *   generator so that tests run with a fixed sequence.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CRYPTO_SW_H
#define CRYPTO_SW_H

#include "Std_Types.h"
#include "Crypto_Types.h"

/** The engine table to pass to Crypto_Init. */
extern const Crypto_EngineType Crypto_Sw_Engine;

/**
 * @brief Seed the random generator of the reference engine.
 * @param[in] Seed 32-bit seed; the same seed gives the same sequence.
 */
void Crypto_Sw_Seed(uint32 Seed);

/**
 * @brief Fill a buffer with bytes of the reference random generator.
 * @description Used by the engine's own signing for its nonce; tests seed
 *   the generator to make signatures reproducible.
 */
Std_ReturnType Crypto_Sw_Random(uint8 * Output, uint16 Length);

/** @brief Reference ECDSA P-256 signing, see Crypto_EcdsaSignType. */
Std_ReturnType Crypto_Sw_EcdsaSign(const uint8 Key[CRYPTO_ECDSA_PRIVATE_KEY_LENGTH],
                                    const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                    uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH]);

/** @brief Reference ECDSA P-256 verification, see Crypto_EcdsaVerifyType. */
Std_ReturnType Crypto_Sw_EcdsaVerify(const uint8 Key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH],
                                     const uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE],
                                     const uint8 Signature[CRYPTO_ECDSA_SIGNATURE_LENGTH]);

#endif /* CRYPTO_SW_H */
