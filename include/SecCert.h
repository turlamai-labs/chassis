/**
 * @file SecCert.h
 * @module SecCert
 * @brief Compact certificates signed by a trust anchor.
 * @description
 *   A certificate binds a P-256 public key to a role and a validity
 *   window; the trust anchor (the CA key in a Crypto slot) signs the
 *   header. The format is fixed and small (160 bytes) so an ECU can
 *   verify it without an X.509 parser:
 *
 *   offset  size  content
 *        0     8  "CHASCERT"
 *        8     1  format version, 1
 *        9     1  header length, 96
 *       10     1  role, SEC_CERT_ROLE_*
 *       11     1  flags, 0
 *       12     4  serial, big-endian
 *       16     4  not before, seconds since 1970, big-endian
 *       20     4  not after, seconds since 1970, big-endian
 *       24     8  reserved, zero
 *       32    64  subject public key, x then y
 *       96    64  ECDSA signature of the trust anchor over SHA-256(header)
 *
 *   The time comes from the caller, so the module needs no clock.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef SEC_CERT_H
#define SEC_CERT_H
#include "Std_Types.h"
#include "Crypto.h"

#define SEC_CERT_MODULE_ID              (0x002CU)
#define SEC_CERT_HEADER_SIZE            (96U)
#define SEC_CERT_SIZE                   (SEC_CERT_HEADER_SIZE + CRYPTO_ECDSA_SIGNATURE_LENGTH)

#define SEC_CERT_FORMAT_VERSION         (1U)
#define SEC_CERT_ROLE_TESTER            (0x01U)
#define SEC_CERT_ROLE_SUB_CA            (0x02U)

/**
 * @brief Fill an unsigned certificate header.
 * @description The caller zeroes the buffer first; the signature is
 *   appended with SecCert_Sign. Host tooling and tests use this; an
 *   ECU only verifies.
 * @serviceId 0x01
 * @param[out] Header Buffer of SEC_CERT_HEADER_SIZE bytes.
 * @param[in] Role SEC_CERT_ROLE_*.
 * @param[in] Serial Serial number of the certificate.
 * @param[in] NotBefore First second of validity, seconds since 1970.
 * @param[in] NotAfter Last second of validity, seconds since 1970.
 * @param[in] PublicKey Subject public key, x then y, 64 bytes.
 */
void SecCert_BuildHeader(uint8 * Header, uint8 Role, uint32 Serial, uint32 NotBefore, uint32 NotAfter,
                         const uint8 * PublicKey);
/**
 * @brief Sign a certificate header with the private key of the trust anchor.
 * @description The signature is written after the header, so Certificate
 *   must be SEC_CERT_SIZE bytes long.
 * @serviceId 0x02
 * @param[in,out] Certificate Header followed by space for the signature.
 * @param[in] CaKeyId Crypto key slot with the private key of the trust anchor.
 * @return E_OK when signed, otherwise the Crypto error.
 */
Std_ReturnType SecCert_Sign(uint8 * Certificate, uint8 CaKeyId);
/**
 * @brief Verify a certificate against the trust anchor.
 * @description The format, the signature and the validity window are
 *   checked. The subject public key is returned only when every check
 *   passed.
 * @serviceId 0x03
 * @param[in] Certificate SEC_CERT_SIZE bytes.
 * @param[in] CaKeyId Crypto key slot with the public key of the trust anchor.
 * @param[in] Now Current time in seconds since 1970.
 * @param[out] PublicKey Receives the subject public key, 64 bytes.
 * @return E_OK when the certificate is valid for Now, E_NOT_OK otherwise.
 */
Std_ReturnType SecCert_Verify(const uint8 * Certificate, uint8 CaKeyId, uint32 Now, uint8 * PublicKey);
/**
 * @brief Return the role byte of a certificate.
 * @serviceId 0x04
 * @param[in] Certificate SEC_CERT_SIZE bytes.
 * @return The role, 0 for a NULL_PTR certificate.
 */
uint8 SecCert_GetRole(const uint8 * Certificate);

#endif /* SEC_CERT_H */
