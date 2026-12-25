/**
 * @file Dcm_Dsp.c
 * @module Dcm
 * @brief Diagnostic service layer: the service table and its handlers.
 * @description
 *   One table decides which service runs in which session at which security
 *   level (Dcm_Types.h, Dcm_ServiceRowType). Dcm_DspProcessRequest looks
 *   the request up and applies the checks that are the same for every
 *   service; each handler then only parses its parameters, calls the
 *   application and writes its response. Negative response codes follow
 *   ISO 14229-1.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define DCM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Dcm.h"
#include "Dcm_Cbk.h"
#include "Dcm_Internal.h"
#include "Dcm_Services.h"
#include "IdsM.h"
#include "Crypto.h"
#include "SecCert.h"

/* Service identifiers of ISO 14229. */
#define DCM_SID_DIAGNOSTIC_SESSION_CONTROL   (0x10U)
#define DCM_SID_ECU_RESET                    (0x11U)
#define DCM_SID_READ_DTC_INFORMATION        (0x19U)
#define DCM_SID_COMMUNICATION_CONTROL        (0x28U)
#define DCM_SID_CLEAR_DIAGNOSTIC_INFORMATION (0x14U)
#define DCM_SID_READ_DATA_BY_IDENTIFIER      (0x22U)
#define DCM_SID_WRITE_DATA_BY_IDENTIFIER     (0x2EU)
#define DCM_SID_SECURITY_ACCESS              (0x27U)
#define DCM_SID_AUTHENTICATION             (0x29U)
#define DCM_SID_INPUT_OUTPUT_CONTROL_BY_IDENTIFIER (0x2FU)
#define DCM_SID_ROUTINE_CONTROL              (0x31U)
#define DCM_SID_REQUEST_DOWNLOAD             (0x34U)
#define DCM_SID_TRANSFER_DATA                (0x36U)
#define DCM_SID_REQUEST_TRANSFER_EXIT        (0x37U)
#define DCM_SID_TESTER_PRESENT               (0x3EU)

/* Sub-functions of service 0x19. */
#define DCM_DTC_REPORT_NUMBER_BY_STATUS_MASK (0x01U)
#define DCM_DTC_REPORT_BY_STATUS_MASK        (0x02U)

/* Positive response identifiers: service identifier plus 0x40. */
#define DCM_POSITIVE_OFFSET                  (0x40U)

/**
 * @brief Tell whether a service answers a functionally addressed request.
 * @param[in] serviceId Service identifier of the request.
 * @return STD_TRUE for DiagnosticSessionControl and TesterPresent, else STD_FALSE.
 */
static boolean Dcm_answersFunctional(uint8 serviceId)
{
    return (boolean)((serviceId == DCM_SID_DIAGNOSTIC_SESSION_CONTROL)
                     || (serviceId == DCM_SID_TESTER_PRESENT));
}

/**
 * @brief Service 0x10: switch the diagnostic session.
 * @return 0, or 0x12 for a session the ECU does not have.
 */
uint8 Dcm_DspSessionControl(const uint8 * Request, uint32 RequestLength,
                                      uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    const Dcm_SessionRowType * row = Dcm_DslFindSession(subFunction);

    (void)RequestLength;
    if (row == NULL_PTR)
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 6U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        /* P2 is reported in milliseconds, P2* in units of ten milliseconds. */
        const uint16 p2Star = (uint16)(row->DcmP2StarServerMaxMs / 10U);

        Dcm_DslEnterSession(row->DcmSessionId);

        Response[0] = (uint8)(DCM_SID_DIAGNOSTIC_SESSION_CONTROL + DCM_POSITIVE_OFFSET);
        Response[1] = subFunction;
        Response[2] = (uint8)(row->DcmP2ServerMaxMs >> 8);
        Response[3] = (uint8)(row->DcmP2ServerMaxMs & 0xFFU);
        Response[4] = (uint8)(p2Star >> 8);
        Response[5] = (uint8)(p2Star & 0xFFU);
        *ResponseLength = 6U;
    }
    return nrc;
}

/**
 * @brief Service 0x11: reset the ECU once the answer has been sent.
 * @return 0, or 0x12 for a reset type the ECU does not have.
 */
uint8 Dcm_DspEcuReset(const uint8 * Request, uint32 RequestLength,
                                uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);

    (void)RequestLength;
    if ((subFunction < DCM_RESET_HARD_RESET) || (subFunction > DCM_RESET_SOFT_RESET))
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 2U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        Dcm_DslRequestReset(subFunction);
        Response[0] = (uint8)(DCM_SID_ECU_RESET + DCM_POSITIVE_OFFSET);
        Response[1] = subFunction;
        *ResponseLength = 2U;
    }
    return nrc;
}

/**
 * @brief Service 0x14: clear the DTC status of a group.
 * @return 0, or 0x31 for a group the ECU does not have.
 */
uint8 Dcm_DspClearDiagnosticInformation(const uint8 * Request, uint32 RequestLength,
                                                  uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    uint32 group;

    if (RequestLength != 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        group = ((uint32)Request[1] << 16) | ((uint32)Request[2] << 8) | (uint32)Request[3];
        if (Dcm_Cbk_ClearDiagnosticInformation(group) != E_OK)
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (ResponseCapacity < 1U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else
        {
            Response[0] = (uint8)(DCM_SID_CLEAR_DIAGNOSTIC_INFORMATION + DCM_POSITIVE_OFFSET);
            *ResponseLength = 1U;
        }
    }
    return nrc;
}

/**
 * @brief Service 0x22: read one or more data identifiers.
 * @return 0, 0x13, 0x14, 0x33 or 0x31.
 */
uint8 Dcm_DspReadDataByIdentifier(const uint8 * Request, uint32 RequestLength,
                                             uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    uint32 position = 1U;

    if ((RequestLength < 3U) || ((RequestLength % 2U) == 0U))
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        *ResponseLength = 1U;
        while ((nrc == 0U) && (position < RequestLength))
        {
            const uint16 did = (uint16)(((uint16)Request[position] << 8) | (uint16)Request[position + 1U]);
            const Dcm_DidRowType * row = NULL_PTR;
            uint8 index;

            for (index = 0U; index < Dcm_DslConfig()->DcmDidRowCount; index++)
            {
                if (Dcm_DslConfig()->DcmDidRows[index].DcmDid == did)
                {
                    row = &Dcm_DslConfig()->DcmDidRows[index];
                }
            }
            if (row == NULL_PTR)
            {
                nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
            }
            else if (((row->DcmSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
                     || ((row->DcmSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U))
            {
                nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
            }
            else if ((ResponseCapacity - *ResponseLength) < 2U)
            {
                nrc = DCM_NRC_RESPONSE_TOO_LONG;
            }
            else
            {
                uint16 length = (uint16)(ResponseCapacity - *ResponseLength - 2U);

                Response[*ResponseLength] = Request[position];
                Response[*ResponseLength + 1U] = Request[position + 1U];
                if (row->DcmRead(did, &Response[*ResponseLength + 2U], &length) != E_OK)
                {
                    nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
                }
                else if (length > (uint16)(ResponseCapacity - *ResponseLength - 2U))
                {
                    nrc = DCM_NRC_RESPONSE_TOO_LONG;
                }
                else
                {
                    *ResponseLength += (uint32)length + 2U;
                }
            }
            position += 2U;
        }
        if (nrc == 0U)
        {
            Response[0] = (uint8)(DCM_SID_READ_DATA_BY_IDENTIFIER + DCM_POSITIVE_OFFSET);
        }
    }
    return nrc;
}

/**
 * @brief Verifies the certificate of the tester and imports its key.
 * @description The certificate is checked against the trust anchor, must
 *   carry the tester role and be inside its validity window; its public
 *   key then replaces the key in the tester key slot.
 * @param[in] Certificate SEC_CERT_SIZE bytes of the request.
 * @param[out] Key Receives the certified public key.
 * @return 0, 0x22 or 0x31.
 */
static uint8 Dcm_importTesterCertificate(const uint8 * Certificate, uint8 * Key)
{
    const Dcm_ConfigType * config = Dcm_DslConfig();
    Crypto_KeyInfoType info;
    uint32 now = 0U;
    uint8 nrc;

    if (Dcm_Cbk_GetTime(&now) != E_OK)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else if (SecCert_Verify(Certificate, config->DcmAuthCaKeyId, now, Key) != E_OK)
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if (SecCert_GetRole(Certificate) != SEC_CERT_ROLE_TESTER)
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    /* The slot of the last tester key is emptied before the new key arrives. */
    else if (((Crypto_KeyInfo(config->DcmAuthTesterKeyId, &info) == E_OK) && (info.Used != 0U)
              && (Crypto_KeyErase(config->DcmAuthTesterKeyId) != E_OK))
             || (Crypto_KeyImport(config->DcmAuthTesterKeyId, Key, (uint16)CRYPTO_ECDSA_PUBLIC_KEY_LENGTH,
                                  CRYPTO_KEY_USAGE_SIGNATURE_VERIFY) != E_OK))
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else
    {
        nrc = 0U;
    }
    return nrc;
}

/**
 * @brief Sub-functions 0x07 and 0x08 of 0x27: proof of ownership with
 *        a certificate in one round trip.
 * @description 0x07 answers the algorithm indicator and a fresh challenge.
 *   0x08 carries the certificate and the signature of
 *   SHA-256("CHASPOO" || challenge || certificate); the certificate is
 *   verified against the trust anchor and the signature with its key.
 *   The challenge is single use whatever the outcome. A failure counts
 *   like a wrong key.
 * @param[in] Request Request bytes.
 * @param[in] RequestLength Number of request bytes.
 * @param[out] Response Answer bytes.
 * @param[in,out] ResponseLength Capacity on entry, answer length on exit.
 * @param[in] ResponseCapacity Capacity of the answer buffer.
 * @param[in] SubFunction 0x07 or 0x08, without the suppression bit.
 * @param[in] Suppressed Whether the tester asked for no positive response.
 * @return 0, DCM_NRC_NO_RESPONSE when suppressed, or a negative response code.
 */
static uint8 Dcm_DspProofOfOwnershipZero(const uint8 * Request, uint32 RequestLength, uint8 * Response,
                                         uint32 * ResponseLength, uint32 ResponseCapacity, uint8 SubFunction,
                                         boolean Suppressed)
{
    const Dcm_ConfigType * config = Dcm_DslConfig();
    uint8 key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH];
    uint8 digest[CRYPTO_SHA256_DIGEST_SIZE];
    Std_ReturnType verified;
    uint8 nrc = 0U;

    if (!Suppressed && (ResponseCapacity < (uint32)(4U + CRYPTO_SHA256_DIGEST_SIZE)))
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else if (SubFunction == 0x07U)
    {
        /* Algorithm indicator 0x0000: ECDSA P-256 with SHA-256. */
        if (RequestLength != 4U)
        {
            nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
        }
        else if ((Request[2] != 0U) || (Request[3] != 0U))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (Crypto_RandomGenerate(Dcm_AuthChallenge, (uint16)sizeof(Dcm_AuthChallenge)) != E_OK)
        {
            nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
        }
        else
        {
            uint8 i;
            Dcm_AuthPending = 1U;
            if (Suppressed)
            {
                nrc = DCM_NRC_NO_RESPONSE;
            }
            else
            {
                Response[0] = (uint8)(DCM_SID_SECURITY_ACCESS + DCM_POSITIVE_OFFSET);
                Response[1] = SubFunction;
                Response[2] = 0U;
                Response[3] = 0U;
                for (i = 0U; i < (uint8)CRYPTO_SHA256_DIGEST_SIZE; i++)
                {
                    Response[4U + i] = Dcm_AuthChallenge[i];
                }
                *ResponseLength = (uint32)(4U + CRYPTO_SHA256_DIGEST_SIZE);
            }
        }
    }
    else if (RequestLength != (uint32)(4U + SEC_CERT_SIZE + CRYPTO_ECDSA_SIGNATURE_LENGTH))
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (Dcm_AuthPending == 0U)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    else
    {
        const uint8 * certificate = &Request[4];
        const uint8 * proof = &Request[4U + SEC_CERT_SIZE];

        Dcm_AuthPending = 0U;
        verified = E_NOT_OK;
        /* Algorithm indicator 0x0000: ECDSA P-256 with SHA-256. */
        if ((Request[2] != 0U) || (Request[3] != 0U))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (Dcm_importTesterCertificate(certificate, key) == 0U)
        {
            if ((Crypto_HashStart() == E_OK)
                && (Crypto_HashUpdate((const uint8 *)"CHASPOO", 7U) == E_OK)
                && (Crypto_HashUpdate(Dcm_AuthChallenge, (uint16)sizeof(Dcm_AuthChallenge)) == E_OK)
                && (Crypto_HashUpdate(certificate, (uint16)SEC_CERT_SIZE) == E_OK)
                && (Crypto_HashFinish(digest) == E_OK))
            {
                verified = Crypto_EcdsaVerify(config->DcmAuthTesterKeyId, digest, proof);
            }
        }
        if (nrc != 0U)
        {
            /* A malformed proof does not count as a wrong key. */
        }
        else if (verified == E_OK)
        {
            Dcm_Security = config->DcmAuthLevel;
            Dcm_WrongKeys = 0U;
            Dcm_SeedLevel = 0U;
            IdsM_SecurityAccess(config->DcmAuthLevel, STD_TRUE);
            if (Suppressed)
            {
                nrc = DCM_NRC_NO_RESPONSE;
            }
            else
            {
                Response[0] = (uint8)(DCM_SID_SECURITY_ACCESS + DCM_POSITIVE_OFFSET);
                Response[1] = SubFunction;
                *ResponseLength = 2U;
            }
        }
        else
        {
            Dcm_WrongKeys++;
            IdsM_SecurityAccess(config->DcmAuthLevel, STD_FALSE);
            nrc = (Dcm_WrongKeys >= config->DcmSecurityAttemptsMax) ? DCM_NRC_EXCEEDED_ATTEMPTS
                                                                  : DCM_NRC_INVALID_KEY;
        }
    }
    return nrc;
}

/**
 * @brief Service 0x27: request a seed or send a key.
 * @description Sub-functions 0x01 to 0x06 use the seed and key callbacks
 *   of a level. Sub-functions 0x07 and 0x08 are the asymmetric variant of
 *   ISO 14229-1:2020: a proof of ownership with a certificate in one
 *   round trip, granted at DcmAuthLevel.
 * @return 0, 0x12, 0x13, 0x22, 0x24, 0x31, 0x33, 0x35 or 0x36.
 */
uint8 Dcm_DspSecurityAccess(const uint8 * Request, uint32 RequestLength,
                                      uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    const boolean suppressed = (boolean)((Request[1] & 0x80U) != 0U);
    const Dcm_ConfigType * config = Dcm_DslConfig();

    if ((subFunction == 0x07U) || (subFunction == 0x08U))
    {
        if (config->DcmAuthLevel == 0U)
        {
            nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
        }
        else if (RequestLength < 4U)
        {
            nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
        }
        else if (Dcm_WrongKeys >= config->DcmSecurityAttemptsMax)
        {
            nrc = DCM_NRC_EXCEEDED_ATTEMPTS;
        }
        else
        {
            nrc = Dcm_DspProofOfOwnershipZero(Request, RequestLength, Response, ResponseLength,
                                              ResponseCapacity, subFunction, suppressed);
        }
    }
    else
    {
        const boolean requestSeed = (boolean)((subFunction & 1U) != 0U);
        const uint8 level = (uint8)((requestSeed ? (subFunction + 1U) : subFunction) / 2U);
        const Dcm_SecurityRowType * row = Dcm_DslFindSecurity(level);

        if (Dcm_WrongKeys >= config->DcmSecurityAttemptsMax)
        {
            nrc = DCM_NRC_EXCEEDED_ATTEMPTS;
        }
        else if ((subFunction == 0U) || (row == NULL_PTR))
        {
            nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
        }
        else if (RequestLength < 2U)
        {
            nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
        }
        else if (requestSeed)
        {
            if (Dcm_Security >= level)
            {
                nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
            }
            else if (ResponseCapacity < (uint32)(2U + row->DcmSeedLength))
            {
                nrc = DCM_NRC_RESPONSE_TOO_LONG;
            }
            else if (row->DcmGetSeed(level, &Response[2]) != E_OK)
            {
                nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
            }
            else
            {
                Dcm_SeedLevel = level;
                Response[0] = (uint8)(DCM_SID_SECURITY_ACCESS + DCM_POSITIVE_OFFSET);
                Response[1] = subFunction;
                *ResponseLength = (uint32)(2U + row->DcmSeedLength);
            }
        }
        else if (Dcm_SeedLevel != level)
        {
            nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
        }
        else
        {
            const uint8 keyLength = (uint8)(RequestLength - 2U);

            if (row->DcmCompareKey(level, &Request[2], keyLength) == E_OK)
            {
                Dcm_Security = level;
                Dcm_WrongKeys = 0U;
                Dcm_SeedLevel = 0U;
                IdsM_SecurityAccess(level, STD_TRUE);
                Response[0] = (uint8)(DCM_SID_SECURITY_ACCESS + DCM_POSITIVE_OFFSET);
                Response[1] = subFunction;
                *ResponseLength = 2U;
            }
            else
            {
                Dcm_WrongKeys++;
                Dcm_SeedLevel = 0U;
                IdsM_SecurityAccess(level, STD_FALSE);
                nrc = (Dcm_WrongKeys >= config->DcmSecurityAttemptsMax)
                          ? DCM_NRC_EXCEEDED_ATTEMPTS : DCM_NRC_INVALID_KEY;
            }
        }
    }
    return nrc;
}

/**
 * @brief Sub-function 0x01: verify the certificate and answer the challenge.
 * @param[in] Certificate Certificate bytes of the request.
 * @param[in] Length Number of certificate bytes.
 * @param[out] Response Answer bytes.
 * @param[in,out] ResponseLength Capacity on entry, answer length on exit.
 * @param[in] ResponseCapacity Capacity of the answer buffer.
 * @param[in] SubFunction Sub-function without the suppression bit.
 * @param[in] Suppressed Whether the tester asked for no positive response.
 * @return 0 or a negative response code.
 */
static uint8 Dcm_DspVerifyCertificate(const uint8 * Certificate, uint32 Length, uint8 * Response,
                                      uint32 * ResponseLength, uint32 ResponseCapacity, uint8 SubFunction,
                                      boolean Suppressed)
{
    uint8 key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH];
    uint8 nrc;

    if (Length != (uint32)SEC_CERT_SIZE)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (!Suppressed && (ResponseCapacity < (uint32)(6U + CRYPTO_SHA256_DIGEST_SIZE)))
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        nrc = Dcm_importTesterCertificate(Certificate, key);
    }
    if (nrc == 0U)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
        if (Crypto_RandomGenerate(Dcm_AuthChallenge, (uint16)sizeof(Dcm_AuthChallenge)) == E_OK)
        {
            uint8 i;
            Dcm_AuthPending = 1U;
            nrc = 0U;
            if (!Suppressed)
            {
                Response[0] = (uint8)(DCM_SID_AUTHENTICATION + DCM_POSITIVE_OFFSET);
                Response[1] = SubFunction;
                Response[2] = 0U;
                Response[3] = 0U;
                Response[4] = 0U;
                Response[5] = (uint8)CRYPTO_SHA256_DIGEST_SIZE;
                for (i = 0U; i < (uint8)CRYPTO_SHA256_DIGEST_SIZE; i++)
                {
                    Response[6U + i] = Dcm_AuthChallenge[i];
                }
                *ResponseLength = (uint32)(6U + CRYPTO_SHA256_DIGEST_SIZE);
            }
            else
            {
                nrc = DCM_NRC_NO_RESPONSE;
            }
        }
    }
    return nrc;
}

/**
 * @brief Sub-function 0x03: verify the signature of the challenge.
 * @description The tester signs SHA-256("CHASPOO" ||  challenge); the
 *   challenge is single use whatever the outcome.
 * @param[in] Proof Signature bytes of the request.
 * @param[in] Length Number of signature bytes.
 * @param[out] Response Answer bytes.
 * @param[in,out] ResponseLength Capacity on entry, answer length on exit.
 * @param[in] ResponseCapacity Capacity of the answer buffer.
 * @param[in] SubFunction Sub-function without the suppression bit.
 * @param[in] Suppressed Whether the tester asked for no positive response.
 * @return 0, DCM_NRC_NO_RESPONSE when suppressed, or a negative response code.
 */
static uint8 Dcm_DspVerifyProofOfOwnership(const uint8 * Proof, uint32 Length, uint8 * Response,
                                           uint32 * ResponseLength, uint32 ResponseCapacity, uint8 SubFunction,
                                           boolean Suppressed)
{
    const Dcm_ConfigType * config = Dcm_DslConfig();
    uint8 digest[CRYPTO_SHA256_DIGEST_SIZE];
    Std_ReturnType verified;
    uint8 nrc;

    if (Dcm_AuthPending == 0U)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    else if (Length != (uint32)CRYPTO_ECDSA_SIGNATURE_LENGTH)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (!Suppressed && (ResponseCapacity < 2U))
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        Dcm_AuthPending = 0U;
        verified = E_NOT_OK;
        if ((Crypto_HashStart() == E_OK)
            && (Crypto_HashUpdate((const uint8 *)"CHASPOO", 7U) == E_OK)
            && (Crypto_HashUpdate(Dcm_AuthChallenge, (uint16)sizeof(Dcm_AuthChallenge)) == E_OK)
            && (Crypto_HashFinish(digest) == E_OK))
        {
            verified = Crypto_EcdsaVerify(config->DcmAuthTesterKeyId, digest, Proof);
        }
        if (verified == E_OK)
        {
            Dcm_Security = config->DcmAuthLevel;
            Dcm_WrongKeys = 0U;
            Dcm_SeedLevel = 0U;
            if (Suppressed)
            {
                nrc = DCM_NRC_NO_RESPONSE;
            }
            else
            {
                Response[0] = (uint8)(DCM_SID_AUTHENTICATION + DCM_POSITIVE_OFFSET);
                Response[1] = SubFunction;
                *ResponseLength = 2U;
                nrc = 0U;
            }
        }
        else
        {
            Dcm_WrongKeys++;
            nrc = (Dcm_WrongKeys >= config->DcmSecurityAttemptsMax) ? DCM_NRC_EXCEEDED_ATTEMPTS
                                                                      : DCM_NRC_SECURITY_ACCESS_DENIED;
        }
    }
    return nrc;
}

/**
 * @brief Service 0x29: authentication with a certificate and a proof of ownership.
 * @description Sub-function 0x01 verifies the certificate of the tester
 *   against the trust anchor, imports the certified key and answers a
 *   random challenge; 0x03 verifies the signature of the challenge with
 *   the imported key and grants DcmAuthLevel; 0x00 drops the security
 *   level. The challenge is single use and ends with the session.
 * @param[in] Request Request bytes.
 * @param[in] RequestLength Number of request bytes.
 * @param[out] Response Answer bytes.
 * @param[in,out] ResponseLength Capacity on entry, answer length on exit.
 * @param[in] ResponseCapacity Capacity of the answer buffer.
 * @return 0, DCM_NRC_NO_RESPONSE when the answer is suppressed, or a negative response code.
 */
uint8 Dcm_DspAuthentication(const uint8 * Request, uint32 RequestLength,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    const boolean suppressed = (boolean)((Request[1] & 0x80U) != 0U);
    const Dcm_ConfigType * config = Dcm_DslConfig();
    uint8 nrc = 0U;

    if ((subFunction > 0x03U) || (subFunction == 0x02U))
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (subFunction == 0x00U)
    {
        /* deAuthenticate: the level drops, a pending challenge ends. */
        Dcm_Security = 0U;
        Dcm_WrongKeys = 0U;
        Dcm_SeedLevel = 0U;
        Dcm_AuthPending = 0U;
        /* The certified key leaves the service with the level. */
        (void)Crypto_KeyErase(config->DcmAuthTesterKeyId);
        if (suppressed)
        {
            nrc = DCM_NRC_NO_RESPONSE;
        }
        else if (ResponseCapacity < 2U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else
        {
            Response[0] = (uint8)(DCM_SID_AUTHENTICATION + DCM_POSITIVE_OFFSET);
            Response[1] = subFunction;
            *ResponseLength = 2U;
        }
    }
    else if (config->DcmAuthLevel == 0U)
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    /* Algorithm indicator 0x0000: ECDSA P-256 with SHA-256. */
    else if ((Request[2] != 0U) || (Request[3] != 0U))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if (Dcm_WrongKeys >= config->DcmSecurityAttemptsMax)
    {
        nrc = DCM_NRC_EXCEEDED_ATTEMPTS;
    }
    else if (subFunction == 0x01U)
    {
        nrc = Dcm_DspVerifyCertificate(&Request[4], RequestLength - 4U, Response, ResponseLength,
                                       ResponseCapacity, subFunction, suppressed);
    }
    else
    {
        nrc = Dcm_DspVerifyProofOfOwnership(&Request[4], RequestLength - 4U, Response, ResponseLength,
                                            ResponseCapacity, subFunction, suppressed);
    }
    return nrc;
}



/**
 * @brief Service 0x3E: keep the session alive.
 * @return 0, DCM_NRC_NO_RESPONSE when the answer is suppressed, or 0x12.
 */
uint8 Dcm_DspTesterPresent(const uint8 * Request, uint32 RequestLength,
                                     uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);

    (void)RequestLength;
    if (subFunction != 0U)
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 2U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        Dcm_DslRestartS3();
        Response[0] = (uint8)(DCM_SID_TESTER_PRESENT + DCM_POSITIVE_OFFSET);
        Response[1] = 0U;
        *ResponseLength = 2U;
    }
    return nrc;
}

/**
 * @brief Find the row of a data identifier.
 * @param[in] did Identifier to find.
 * @return The row, or NULL_PTR when the identifier is not configured.
 */
static const Dcm_DidRowType * Dcm_findDid(uint16 did)
{
    const Dcm_DidRowType * row = NULL_PTR;
    uint8 index;

    for (index = 0U; index < Dcm_DslConfig()->DcmDidRowCount; index++)
    {
        if (Dcm_DslConfig()->DcmDidRows[index].DcmDid == did)
        {
            row = &Dcm_DslConfig()->DcmDidRows[index];
        }
    }
    return row;
}

uint8 Dcm_DspWriteDataByIdentifier(const uint8 * Request, uint32 RequestLength,
                                   uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        const uint16 did = (uint16)(((uint16)Request[1] << 8) | (uint16)Request[2]);
        const Dcm_DidRowType * row = Dcm_findDid(did);
        if ((row == NULL_PTR) || (row->DcmWrite == NULL_PTR))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (((row->DcmWriteSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
                 || ((row->DcmWriteSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U))
        {
            nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
        }
        else if (ResponseCapacity < 3U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else if (row->DcmWrite(did, &Request[3], RequestLength - 3U) != E_OK)
        {
            nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
        }
        else
        {
            Response[0] = (uint8)(DCM_SID_WRITE_DATA_BY_IDENTIFIER + DCM_POSITIVE_OFFSET);
            Response[1] = Request[1];
            Response[2] = Request[2];
            *ResponseLength = 3U;
        }
    }
    return nrc;
}

uint8 Dcm_DspCommunicationControl(const uint8 * Request, uint32 RequestLength,
                                  uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    if (RequestLength != 3U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if ((subFunction > DCM_COMMUNICATION_DISABLE_RX_TX)
             || ((Request[2] & (~((uint8)DCM_COMMUNICATION_TYPE_NORMAL_AND_NETWORK_MANAGEMENT))) != 0U))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if (ResponseCapacity < 2U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        nrc = Dcm_Cbk_CommunicationControl(subFunction, Request[2]);
        if (nrc == 0U)
        {
            Response[0] = (uint8)(DCM_SID_COMMUNICATION_CONTROL + DCM_POSITIVE_OFFSET);
            Response[1] = subFunction;
            *ResponseLength = 2U;
        }
    }
    return nrc;
}

uint8 Dcm_DspReadDtcInformation(const uint8 * Request, uint32 RequestLength,
                                uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    uint8 availability = 0U;
    if (RequestLength != 3U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (Dcm_Cbk_GetDtcStatusAvailability(&availability) != E_OK)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else
    {
        const uint8 statusMask = Request[2];
        uint16 count = 0U;
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
        if (subFunction == DCM_DTC_REPORT_NUMBER_BY_STATUS_MASK)
        {
            if (ResponseCapacity >= 6U)
            {
                nrc = (Dcm_Cbk_CountDtcsByStatusMask(statusMask, &count) == E_OK)
                          ? 0U : DCM_NRC_CONDITIONS_NOT_CORRECT;
                if (nrc == 0U)
                {
                    Response[0] = (uint8)(DCM_SID_READ_DTC_INFORMATION + DCM_POSITIVE_OFFSET);
                    Response[1] = subFunction;
                    Response[2] = availability;
                    Response[3] = (uint8)(count >> 8);
                    Response[4] = (uint8)(count & 0xFFU);
                    *ResponseLength = 5U;
                }
            }
        }
        else if (subFunction == DCM_DTC_REPORT_BY_STATUS_MASK)
        {
            uint16 index = 0U;
            uint32 dtc = 0U;
            uint8 status = 0U;
            nrc = 0U;
            *ResponseLength = 3U;
            while ((nrc == 0U) && (Dcm_Cbk_GetDtcByStatusMask(statusMask, index, &dtc, &status) == E_OK))
            {
                if ((ResponseCapacity - *ResponseLength) < 4U)
                {
                    nrc = DCM_NRC_RESPONSE_TOO_LONG;
                }
                else
                {
                    Response[*ResponseLength] = (uint8)(dtc >> 16);
                    Response[*ResponseLength + 1U] = (uint8)(dtc >> 8);
                    Response[*ResponseLength + 2U] = (uint8)dtc;
                    Response[*ResponseLength + 3U] = status;
                    *ResponseLength += 4U;
                    index++;
                }
            }
            if (nrc == 0U)
            {
                Response[0] = (uint8)(DCM_SID_READ_DTC_INFORMATION + DCM_POSITIVE_OFFSET);
                Response[1] = subFunction;
                Response[2] = availability;
            }
        }
        else
        {
            nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
        }
    }
    return nrc;
}

uint8 Dcm_DspRoutineControl(const uint8 * Request, uint32 RequestLength,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if ((subFunction < DCM_ROUTINE_START) || (subFunction > DCM_ROUTINE_REQUEST_RESULTS))
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 4U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        const uint16 routineId = (uint16)(((uint16)Request[2] << 8) | (uint16)Request[3]);
        uint32 resultLength = ResponseCapacity - 4U;
        nrc = Dcm_Cbk_RoutineControl(subFunction, routineId, &Request[4], RequestLength - 4U,
                                     &Response[4], &resultLength, ResponseCapacity - 4U);
        if ((nrc == 0U) && (resultLength > (ResponseCapacity - 4U)))
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else if (nrc == 0U)
        {
            Response[0] = (uint8)(DCM_SID_ROUTINE_CONTROL + DCM_POSITIVE_OFFSET);
            Response[1] = subFunction;
            Response[2] = Request[2];
            Response[3] = Request[3];
            *ResponseLength = 4U + resultLength;
        }
    }
    return nrc;
}

uint8 Dcm_DspInputOutputControlByIdentifier(const uint8 * Request, uint32 RequestLength,
                                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        const uint16 did = (uint16)(((uint16)Request[1] << 8) | (uint16)Request[2]);
        const uint8 controlParameter = Request[3];
        const Dcm_DidRowType * row = Dcm_findDid(did);
        if (controlParameter > DCM_IO_CONTROL_SHORT_TERM_ADJUSTMENT)
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if ((row == NULL_PTR) || (row->DcmWrite == NULL_PTR))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (((row->DcmWriteSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
                 || ((row->DcmWriteSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U))
        {
            nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
        }
        else if (ResponseCapacity < 4U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else
        {
            nrc = Dcm_Cbk_InputOutputControl(did, controlParameter, &Request[4], RequestLength - 4U);
            if (nrc == 0U)
            {
                Response[0] = (uint8)(DCM_SID_INPUT_OUTPUT_CONTROL_BY_IDENTIFIER + DCM_POSITIVE_OFFSET);
                Response[1] = Request[1];
                Response[2] = Request[2];
                Response[3] = controlParameter;
                *ResponseLength = 4U;
            }
        }
    }
    return nrc;
}

/**
 * @brief Bytes every block of a download carries after its data: the MAC or the signature.
 * @param[in] Config The configuration of the diagnostic manager.
 * @return The length of the proof, 0 when the blocks are not protected.
 */
uint8 Dcm_DspDownloadProofLength(const Dcm_ConfigType * Config)
{
    uint8 length = 0U;

    if (Config->DcmDownloadProtection == DCM_DOWNLOAD_PROTECTION_CMAC)
    {
        length = Config->DcmDownloadMacLength;
    }
    else if (Config->DcmDownloadProtection == DCM_DOWNLOAD_PROTECTION_SIGNATURE)
    {
        length = CRYPTO_ECDSA_SIGNATURE_LENGTH;
    }
    return length;
}

/**
 * @brief Hash what a block protects: the big-endian address, the block
 *        sequence counter and the data.
 * @param[in] Address Address the block is written to.
 * @param[in] Counter Block sequence counter of the request.
 * @param[in] Data Block bytes.
 * @param[in] Length Number of bytes.
 * @param[out] Digest[CRYPTO_SHA256_DIGEST_SIZE] SHA-256 of the three parts.
 * @return E_OK when the digest was written.
 */
static Std_ReturnType Dcm_downloadDigest(uint32 Address, uint8 Counter, const uint8 * Data, uint32 Length,
                                          uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE])
{
    uint8 header[5];
    uint32 offset = 0U;
    Std_ReturnType result;

    header[0] = (uint8)(Address >> 24);
    header[1] = (uint8)(Address >> 16);
    header[2] = (uint8)(Address >> 8);
    header[3] = (uint8)Address;
    header[4] = Counter;
    result = Crypto_HashStart();
    if (result == E_OK)
    {
        result = Crypto_HashUpdate(header, 5U);
    }
    while ((result == E_OK) && (offset < Length))
    {
        const uint16 chunk = (uint16)(((Length - offset) > 1024U) ? 1024U : (Length - offset));

        result = Crypto_HashUpdate(&Data[offset], chunk);
        offset += (uint32)chunk;
    }
    if (result == E_OK)
    {
        result = Crypto_HashFinish(Digest);
    }
    return result;
}

/**
 * @brief Check the MAC or the signature that follows the data of one block.
 * @param[in] Address Address the block is written to.
 * @param[in] Counter Block sequence counter of the request.
 * @param[in] Data Block bytes.
 * @param[in] Length Number of data bytes.
 * @param[in] Proof The MAC or the signature of the block.
 * @return STD_TRUE when the block is authentic, STD_FALSE when the proof
 *         is wrong or the key can not be used.
 */
static boolean Dcm_downloadBlockIsAuthentic(uint32 Address, uint8 Counter, const uint8 * Data, uint32 Length,
                                            const uint8 * Proof)
{
    uint8 digest[CRYPTO_SHA256_DIGEST_SIZE];
    const uint8 keyId = Dcm_DslConfig()->DcmDownloadKeyId;
    boolean authentic = STD_FALSE;

    if (Dcm_downloadDigest(Address, Counter, Data, Length, digest) == E_OK)
    {
        if (Dcm_DslConfig()->DcmDownloadProtection == DCM_DOWNLOAD_PROTECTION_CMAC)
        {
            uint8 tagLength = Dcm_DslConfig()->DcmDownloadMacLength;

            authentic = (boolean)((Crypto_AesCmac(keyId, digest, CRYPTO_SHA256_DIGEST_SIZE, (uint8 *)Proof, &tagLength,
                                                 STD_FALSE) == E_OK) && (tagLength == Dcm_DslConfig()->DcmDownloadMacLength));
        }
        else
        {
            authentic = (boolean)(Crypto_EcdsaVerify(keyId, digest, Proof) == E_OK);
        }
    }
    return authentic;
}

/**
 * @brief Number of bytes of an address or length field of 0x34: the
 *        format identifier carries the count in one nibble.
 * @param[in] Nibble Format nibble.
 * @return 1, 2 or 4 for the formats the stack accepts, else 0.
 */
static uint8 Dcm_formatBytes(uint8 Nibble)
{
    uint8 bytes = 0U;

    if ((Nibble == 1U) || (Nibble == 2U) || (Nibble == 4U))
    {
        bytes = Nibble;
    }
    return bytes;
}

/**
 * @brief Service 0x34: start a download into a range of memory.
 * @return 0, 0x12, 0x13, 0x14, 0x31 or the code the callback returned.
 */
uint8 Dcm_DspRequestDownload(const uint8 * Request, uint32 RequestLength,
                             uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    const uint8 addressLength = Dcm_formatBytes((uint8)(Request[3] & 0x0FU));
    const uint8 sizeLength = Dcm_formatBytes((uint8)(Request[3] >> 4));
    uint8 index;

    if (subFunction != 0U)
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (Request[2] != 0U)
    {
        /* Compression and encryption of the data are not supported. */
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if ((addressLength == 0U) || (sizeLength == 0U))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if (RequestLength != (uint32)(4U + addressLength + sizeLength))
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (ResponseCapacity < (uint32)(2U + 2U))
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        uint32 address = 0U;
        uint32 size = 0U;

        for (index = 0U; index < addressLength; index++)
        {
            address = (address << 8) | (uint32)Request[4U + index];
        }
        for (index = 0U; index < sizeLength; index++)
        {
            size = (size << 8) | (uint32)Request[4U + (uint32)addressLength + index];
        }
        if (size == 0U)
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else
        {
            nrc = Dcm_Cbk_RequestDownload(address, size);
            if (nrc == 0U)
            {
                const uint8 blockLengthBytes = (uint8)((Dcm_DownloadMaxBlockSize > 0xFFU) ? 2U : 1U);

                Dcm_DownloadActive = 1U;
                Dcm_DownloadAddress = address;
                Dcm_DownloadSize = size;
                Dcm_DownloadTransferred = 0U;
                Dcm_DownloadBlockCounter = 1U;
                Response[0] = (uint8)(DCM_SID_REQUEST_DOWNLOAD + DCM_POSITIVE_OFFSET);
                Response[1] = (uint8)(blockLengthBytes << 4);
                for (index = 0U; index < blockLengthBytes; index++)
                {
                    Response[2U + index] = (uint8)(Dcm_DownloadMaxBlockSize >> (8U * (uint32)(blockLengthBytes - 1U - index)));
                }
                *ResponseLength = 2U + (uint32)blockLengthBytes;
            }
        }
    }
    return nrc;
}

/**
 * @brief Service 0x36: write one block of the download.
 * @return 0, 0x13, 0x24, 0x31, 0x33, 0x73 or the code the callback returned.
 */
uint8 Dcm_DspTransferData(const uint8 * Request, uint32 RequestLength,
                          uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 proofLength = Dcm_DspDownloadProofLength(Dcm_DslConfig());
    const uint8 counter = Request[1];

    if (RequestLength < (uint32)(2U + proofLength + 1U))
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (Dcm_DownloadActive == 0U)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    else
    {
        const uint32 dataLength = RequestLength - 2U - (uint32)proofLength;

        if (counter != Dcm_DownloadBlockCounter)
        {
            nrc = DCM_NRC_WRONG_BLOCK_SEQUENCE_COUNTER;
        }
        else if (dataLength > Dcm_DownloadMaxBlockSize)
        {
            nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
        }
        else if (dataLength > (Dcm_DownloadSize - Dcm_DownloadTransferred))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if ((proofLength > 0U)
                 && (Dcm_downloadBlockIsAuthentic(Dcm_DownloadAddress + Dcm_DownloadTransferred, counter, &Request[2],
                                                  dataLength, &Request[2U + dataLength]) == STD_FALSE))
        {
            nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
        }
        else if (ResponseCapacity < 2U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else
        {
            nrc = Dcm_Cbk_TransferData(Dcm_DownloadAddress + Dcm_DownloadTransferred, &Request[2], dataLength);
            if (nrc == 0U)
            {
                Dcm_DownloadTransferred += dataLength;
                /* The counter wraps from 0xFF to 0x00. */
                Dcm_DownloadBlockCounter++;
                Response[0] = (uint8)(DCM_SID_TRANSFER_DATA + DCM_POSITIVE_OFFSET);
                Response[1] = counter;
                *ResponseLength = 2U;
            }
        }
    }
    return nrc;
}

/**
 * @brief Service 0x37: finish the download.
 * @return 0, 0x12, 0x13, 0x14, 0x24 or the code the callback returned.
 */
uint8 Dcm_DspRequestTransferExit(const uint8 * Request, uint32 RequestLength,
                                 uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);

    if (RequestLength < 2U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (subFunction != 0U)
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (RequestLength != 2U)
    {
        /* A transfer request parameter record is not supported. */
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (Dcm_DownloadActive == 0U)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    else if (ResponseCapacity < 2U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        nrc = Dcm_Cbk_RequestTransferExit(Dcm_DownloadAddress, Dcm_DownloadTransferred, Dcm_DownloadSize);
        if (nrc == 0U)
        {
            Dcm_DownloadActive = 0U;
            Response[0] = (uint8)(DCM_SID_REQUEST_TRANSFER_EXIT + DCM_POSITIVE_OFFSET);
            Response[1] = 0U;
            *ResponseLength = 2U;
        }
    }
    return nrc;
}

uint8 Dcm_DspProcessRequest(const uint8 * Request, uint32 RequestLength, boolean Functional,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 serviceId = Request[0];
    const Dcm_ServiceRowType * row = NULL_PTR;
    uint8 index;

    *ResponseLength = 0U;
    for (index = 0U; index < Dcm_DslConfig()->DcmServiceRowCount; index++)
    {
        if (Dcm_DslConfig()->DcmServiceRows[index].DcmServiceId == serviceId)
        {
            row = &Dcm_DslConfig()->DcmServiceRows[index];
        }
    }

    if (Functional && !Dcm_answersFunctional(serviceId))
    {
        nrc = DCM_NRC_NO_RESPONSE;
    }
    else if (row == NULL_PTR)
    {
        nrc = DCM_NRC_SERVICE_NOT_SUPPORTED;
    }
    else if ((row->DcmSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
    {
        nrc = DCM_NRC_SERVICE_NOT_SUPPORTED_IN_SESSION;
    }
    else if ((row->DcmSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U)
    {
        nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
    }
    else if (RequestLength < (uint32)row->DcmMinRequestLength)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        nrc = row->DcmHandler(Request, RequestLength, Response, ResponseLength, ResponseCapacity);
        if ((nrc == 0U) && row->DcmSubFunctionSuppression && (RequestLength > 1U) && ((Request[1] & 0x80U) != 0U))
        {
            nrc = DCM_NRC_NO_RESPONSE;
        }
    }
    return nrc;
}

#define DCM_STOP_SEC_CODE
#include "MemMap.h"
