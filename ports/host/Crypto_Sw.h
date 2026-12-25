/**
 * @file Crypto_Sw.h
 * @module Crypto_Sw
 * @brief Reference engine for the host: AES-128, SHA-256 and the modes built on them.
 * @description
 *   A small, readable software engine used by the host tests and by
 *   tools that need the algorithms without a chip. It is not tuned for
 *   speed or hardened against side channels; a product port binds the
 *   chip security module instead. Crypto_Sw_Seed seeds the random
 *   generator so that tests run with a fixed sequence.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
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

#endif /* CRYPTO_SW_H */
