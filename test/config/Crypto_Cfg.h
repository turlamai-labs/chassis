/**
 * @file Crypto_Cfg.h
 * @module Crypto
 * @brief Cryptographic service configuration of the host tests.
 * @description Handwritten until casting generates the Crypto table.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#ifndef CRYPTO_CFG_H
#define CRYPTO_CFG_H

#include "Std_Types.h"

/* Key slots of the service. */
#define CRYPTO_KEY_SLOT_MAX                 (4U)

/* Longest key a slot can hold: an ECDSA public key is the longest key of the service. */
#define CRYPTO_KEY_LENGTH_MAX              (64U)

/* Workspace reserved for the engine, the size of the SHA-256 context. */
#define CRYPTO_ENGINE_CONTEXT_SIZE        (112U)

/* Development error detection, STD_ON in the tests. */
#define CRYPTO_DEV_ERROR_DETECT            STD_ON

#endif /* CRYPTO_CFG_H */
