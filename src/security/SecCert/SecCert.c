/**
 * @file SecCert.c
 * @module SecCert
 * @brief Compact certificates signed by a trust anchor.
 * @description See SecCert.h.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define SEC_CERT_START_SEC_CODE
#include "MemMap.h"
#include "Std_Types.h"
#include "Crypto.h"
#include "SecCert.h"

#define SEC_CERT_OFFSET_FORMAT           (8U)
#define SEC_CERT_OFFSET_HEADER_SIZE      (9U)
#define SEC_CERT_OFFSET_ROLE             (10U)
#define SEC_CERT_OFFSET_FLAGS            (11U)
#define SEC_CERT_OFFSET_SERIAL           (12U)
#define SEC_CERT_OFFSET_NOT_BEFORE       (16U)
#define SEC_CERT_OFFSET_NOT_AFTER        (20U)
#define SEC_CERT_OFFSET_PUBLIC_KEY       (32U)
#define SEC_CERT_MAGIC_SIZE              (8U)

/**
 * @brief Read a big-endian 32-bit value from a buffer.
 * @param[in] Bytes Buffer of at least four bytes.
 * @return The value.
 */
static uint32 SecCert_Get32(const uint8 * Bytes)
{
    return (((uint32)Bytes[0] << 24) | ((uint32)Bytes[1] << 16) | ((uint32)Bytes[2] << 8) | (uint32)Bytes[3]);
}

/**
 * @brief Write a big-endian 32-bit value to a buffer.
 * @param[out] Bytes Buffer of at least four bytes.
 * @param[in] Value The value.
 */
static void SecCert_Put32(uint8 * Bytes, uint32 Value)
{
    Bytes[0] = (uint8)(Value >> 24);
    Bytes[1] = (uint8)(Value >> 16);
    Bytes[2] = (uint8)(Value >> 8);
    Bytes[3] = (uint8)Value;
}

void SecCert_BuildHeader(uint8 * Header, uint8 Role, uint32 Serial, uint32 NotBefore, uint32 NotAfter,
                         const uint8 * PublicKey)
{
    uint8 i;
    for (i = 0U; i < SEC_CERT_HEADER_SIZE; i++)
    {
        Header[i] = 0U;
    }
    for (i = 0U; i < SEC_CERT_MAGIC_SIZE; i++)
    {
        Header[i] = (uint8)"CHASCERT"[i];
    }
    Header[SEC_CERT_OFFSET_FORMAT] = SEC_CERT_FORMAT_VERSION;
    Header[SEC_CERT_OFFSET_HEADER_SIZE] = (uint8)SEC_CERT_HEADER_SIZE;
    Header[SEC_CERT_OFFSET_ROLE] = Role;
    SecCert_Put32(&Header[SEC_CERT_OFFSET_SERIAL], Serial);
    SecCert_Put32(&Header[SEC_CERT_OFFSET_NOT_BEFORE], NotBefore);
    SecCert_Put32(&Header[SEC_CERT_OFFSET_NOT_AFTER], NotAfter);
    for (i = 0U; i < CRYPTO_ECDSA_PUBLIC_KEY_LENGTH; i++)
    {
        Header[SEC_CERT_OFFSET_PUBLIC_KEY + i] = PublicKey[i];
    }
}

Std_ReturnType SecCert_Sign(uint8 * Certificate, uint8 CaKeyId)
{
    uint8 digest[CRYPTO_SHA256_DIGEST_SIZE];
    Std_ReturnType result;

    result = Crypto_Sha256(Certificate, (uint16)SEC_CERT_HEADER_SIZE, digest);
    if (result == E_OK)
    {
        result = Crypto_EcdsaSign(CaKeyId, digest, &Certificate[SEC_CERT_HEADER_SIZE]);
    }
    return result;
}

Std_ReturnType SecCert_Verify(const uint8 * Certificate, uint8 CaKeyId, uint32 Now, uint8 * PublicKey)
{
    Std_ReturnType result;
    uint8 digest[CRYPTO_SHA256_DIGEST_SIZE];
    uint8 i;

    if ((Certificate == NULL_PTR) || (PublicKey == NULL_PTR))
    {
        result = E_NOT_OK;
    }
    else
    {
        result = E_OK;
        for (i = 0U; i < SEC_CERT_MAGIC_SIZE; i++)
        {
            if (Certificate[i] != (uint8)"CHASCERT"[i])
            {
                result = E_NOT_OK;
            }
        }
        if ((Certificate[SEC_CERT_OFFSET_FORMAT] != SEC_CERT_FORMAT_VERSION)
            || (Certificate[SEC_CERT_OFFSET_HEADER_SIZE] != (uint8)SEC_CERT_HEADER_SIZE)
            || (Certificate[SEC_CERT_OFFSET_FLAGS] != 0U)
            || (Now < SecCert_Get32(&Certificate[SEC_CERT_OFFSET_NOT_BEFORE]))
            || (Now > SecCert_Get32(&Certificate[SEC_CERT_OFFSET_NOT_AFTER])))
        {
            result = E_NOT_OK;
        }
    }
    if (result == E_OK)
    {
        result = Crypto_Sha256(Certificate, (uint16)SEC_CERT_HEADER_SIZE, digest);
        if (result == E_OK)
        {
            result = Crypto_EcdsaVerify(CaKeyId, digest, &Certificate[SEC_CERT_HEADER_SIZE]);
        }
    }
    if (result == E_OK)
    {
        for (i = 0U; i < CRYPTO_ECDSA_PUBLIC_KEY_LENGTH; i++)
        {
            PublicKey[i] = Certificate[SEC_CERT_OFFSET_PUBLIC_KEY + i];
        }
    }
    return result;
}

uint8 SecCert_GetRole(const uint8 * Certificate)
{
    uint8 role = 0U;
    if (Certificate != NULL_PTR)
    {
        role = Certificate[SEC_CERT_OFFSET_ROLE];
    }
    return role;
}

#define SEC_CERT_STOP_SEC_CODE
#include "MemMap.h"
