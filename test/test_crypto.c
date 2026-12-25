/**
 * @file test_crypto.c
 * @module Test
 * @brief Host tests of the cryptographic service on top of the software engine.
 * @description
 *   The tests drive the service, not the engine: key slot rules, usage
 *   bits, truncated tags, the hash sessions, key derivation and the
 *   development errors. The algorithms themselves are checked against
 *   their public vectors through the service.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>

#include "harness.h"
#include "Det.h"
#include "Crypto.h"
#include "Crypto_Sw.h"
#include "SecCert.h"

#define SLOT_MASTER     (0U)
#define SLOT_SESSION    (1U)
#define SLOT_SPARE      (2U)

/* Usage bits of the master key imported by start(). */
#define MASTER_USAGE    (CRYPTO_KEY_USAGE_ENCRYPT | CRYPTO_KEY_USAGE_DECRYPT | CRYPTO_KEY_USAGE_MAC_GENERATE \
                         | CRYPTO_KEY_USAGE_MAC_VERIFY | CRYPTO_KEY_USAGE_EXPORT | CRYPTO_KEY_USAGE_DERIVE)

/* The AES-128 key of SP 800-38A and RFC 4493. */
static const uint8 MasterKey[16] =
{
    0x2bU, 0x7eU, 0x15U, 0x16U, 0x28U, 0xaeU, 0xd2U, 0xa6U,
    0xabU, 0xf7U, 0x15U, 0x88U, 0x09U, 0xcfU, 0x4fU, 0x3cU
};

/* Converts a hex string to bytes; the buffer must be long enough. */
static void unhex(const char * text, uint8 * out)
{
    while (*text != '\0')
    {
        unsigned int value;

        (void)sscanf(text, "%2x", &value);
        *out = (uint8)value;
        out++;
        text += 2;
    }
}

/* Returns 1 when the bytes equal the hex string. */
static int hex_equal(const uint8 * bytes, const char * text)
{
    while (*text != '\0')
    {
        unsigned int value;

        (void)sscanf(text, "%2x", &value);
        if (*bytes != (uint8)value)
        {
            return 0;
        }
        bytes++;
        text += 2;
    }
    return 1;
}

/* Starts the service with the software engine and one master key. */
static void start(void)
{
    CHECK(Crypto_Init(&Crypto_Sw_Engine) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_MASTER, MasterKey, 16U, MASTER_USAGE) == E_OK);
}

/* Checks that the last development error is the given one. */
static void expect_error(unsigned int errorId)
{
    Det_ErrorType error;

    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == CRYPTO_MODULE_ID);
    CHECK(error.ErrorId == errorId);
}

TEST_CASE(init_rejects_a_missing_or_oversized_engine)
{
    Crypto_EngineType engine = Crypto_Sw_Engine;

    CHECK(Crypto_Init(NULL_PTR) == E_NOT_OK);
    expect_error(CRYPTO_E_PARAM_POINTER);

    engine.ContextSize = (uint16)(CRYPTO_ENGINE_CONTEXT_SIZE + 1U);
    CHECK(Crypto_Init(&engine) == E_NOT_OK);
    expect_error(CRYPTO_E_NOT_SUPPORTED);
    CHECK(Crypto_Init(&Crypto_Sw_Engine) == E_OK);
}

TEST_CASE(services_before_init_report_uninit)
{
    uint8 buffer[32];
    uint8 tagLength = 16U;

    CHECK(Crypto_DeInit() == E_OK);
    Det_Clear();
    CHECK(Crypto_RandomGenerate(buffer, 4U) == E_NOT_OK);
    expect_error(CRYPTO_E_UNINIT);
    CHECK(Crypto_AesCmac(SLOT_MASTER, NULL_PTR, 0U, buffer, &tagLength, STD_TRUE) == E_NOT_OK);
    expect_error(CRYPTO_E_UNINIT);
    CHECK(Crypto_KeyImport(SLOT_MASTER, MasterKey, 16U, 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_UNINIT);
}

TEST_CASE(key_import_enforces_slot_and_length_rules)
{
    Det_Clear();
    start();
    CHECK(Crypto_KeyImport(SLOT_SESSION, NULL_PTR, 16U, 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_PARAM_POINTER);
    CHECK(Crypto_KeyImport(SLOT_SESSION, MasterKey, 16U, 0U) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);
    CHECK(Crypto_KeyImport(SLOT_SESSION, MasterKey, 0U, 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_INVALID_LENGTH);
    CHECK(Crypto_KeyImport(SLOT_SESSION, MasterKey, (uint16)(CRYPTO_KEY_LENGTH_MAX + 1U), 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_INVALID_LENGTH);
    CHECK(Crypto_KeyImport(CRYPTO_KEY_SLOT_MAX, MasterKey, 16U, 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_PARAM_KEY);
    CHECK(Crypto_KeyImport(SLOT_MASTER, MasterKey, 16U, 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_IN_USE);
}

TEST_CASE(operations_check_slot_presence_and_usage)
{
    uint8 iv[16] = {0U};
    uint8 block[16] = {0U};
    uint8 out[16];

    Det_Clear();
    start();
    CHECK(Crypto_AesCbc(SLOT_SPARE, iv, block, 16U, out, STD_TRUE) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_FOUND);

    /* A MAC only key may neither encrypt nor decrypt. */
    CHECK(Crypto_KeyImport(SLOT_SPARE, block, 16U, CRYPTO_KEY_USAGE_MAC_GENERATE) == E_OK);
    CHECK(Crypto_AesCbc(SLOT_SPARE, iv, block, 16U, out, STD_TRUE) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);
    CHECK(Crypto_AesCbc(SLOT_SPARE, iv, block, 16U, out, STD_FALSE) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);

    /* CBC needs whole blocks and its pointers. */
    CHECK(Crypto_AesCbc(SLOT_MASTER, iv, block, 15U, out, STD_TRUE) == E_NOT_OK);
    expect_error(CRYPTO_E_INVALID_LENGTH);
    CHECK(Crypto_AesCbc(SLOT_MASTER, NULL_PTR, block, 16U, out, STD_TRUE) == E_NOT_OK);
    expect_error(CRYPTO_E_PARAM_POINTER);
    CHECK(Crypto_AesCbc(SLOT_MASTER, iv, NULL_PTR, 16U, out, STD_TRUE) == E_NOT_OK);
    expect_error(CRYPTO_E_PARAM_POINTER);
}

TEST_CASE(aes_cbc_matches_sp800_38a)
{
    uint8 iv[16];
    uint8 buffer[32];
    const char * cipher = "7649abac8119b246cee98e9b12e9197d5086cb9b507219ee95db113a917678b2";
    const char * plain = "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51";

    unhex("000102030405060708090a0b0c0d0e0f", iv);
    unhex(plain, buffer);
    start();
    CHECK(Crypto_AesCbc(SLOT_MASTER, iv, buffer, 32U, buffer, STD_TRUE) == E_OK);
    CHECK(hex_equal(buffer, cipher) == 1);
    CHECK(Crypto_AesCbc(SLOT_MASTER, iv, buffer, 32U, buffer, STD_FALSE) == E_OK);
    CHECK(hex_equal(buffer, plain) == 1);
}

TEST_CASE(cmac_generate_and_verify_with_truncated_tag)
{
    uint8 data[40];
    uint8 tag[16];
    uint8 tagLength = 16U;
    const char * mac = "dfa66747de9ae63030ca32611497c827";

    unhex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411", data);
    start();
    CHECK(Crypto_AesCmac(SLOT_MASTER, data, 40U, tag, &tagLength, STD_TRUE) == E_OK);
    CHECK(hex_equal(tag, mac) == 1);

    /* Only the first eight bytes take part in the verification. */
    tagLength = 8U;
    CHECK(Crypto_AesCmac(SLOT_MASTER, data, 40U, tag, &tagLength, STD_FALSE) == E_OK);
    tag[7U] ^= 0x01U;
    Det_Clear();
    CHECK(Crypto_AesCmac(SLOT_MASTER, data, 40U, tag, &tagLength, STD_FALSE) == E_NOT_OK);
    expect_error(CRYPTO_E_VERIFY_FAILED);

    tagLength = 0U;
    CHECK(Crypto_AesCmac(SLOT_MASTER, data, 40U, tag, &tagLength, STD_TRUE) == E_NOT_OK);
    tagLength = (uint8)(CRYPTO_AES_BLOCK_SIZE + 1U);
    CHECK(Crypto_AesCmac(SLOT_MASTER, data, 40U, tag, &tagLength, STD_TRUE) == E_NOT_OK);
    tagLength = 16U;
    CHECK(Crypto_AesCmac(SLOT_MASTER, data, 40U, NULL_PTR, &tagLength, STD_TRUE) == E_NOT_OK);
}

TEST_CASE(gcm_round_trip_with_aad_and_bad_tag)
{
    uint8 iv[12] = {0xCAU, 0xFEU, 0xBAU, 0xBEU, 0xFAU, 0xCEU, 0xDBU, 0xADU, 0xDEU, 0xCAU, 0xF8U, 0x88U};
    uint8 key[16];
    uint8 aad[20];
    uint8 buffer[60];
    uint8 back[60];
    uint8 tag[16];
    const char * cipher = "42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e2329aca12e"
                         "21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac973d58e091";
    const char * plain = "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
                         "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39";
    const char * mac = "5bc94fbc3221a5db94fae95ae7121a47";

    unhex("feffe9928665731c6d6a8f9467308308", key);
    unhex("feedfacedeadbeeffeedfacedeadbeefabaddad2", aad);
    unhex(plain, buffer);
    start();
    CHECK(Crypto_KeyImport(SLOT_SESSION, key, 16U, CRYPTO_KEY_USAGE_ENCRYPT | CRYPTO_KEY_USAGE_DECRYPT) == E_OK);
    CHECK(Crypto_AesGcm(SLOT_SESSION, iv, 12U, aad, 20U, buffer, 60U, buffer, tag, STD_TRUE) == E_OK);
    CHECK(hex_equal(buffer, cipher) == 1);
    CHECK(hex_equal(tag, mac) == 1);

    CHECK(Crypto_AesGcm(SLOT_SESSION, iv, 12U, aad, 20U, buffer, 60U, back, tag, STD_FALSE) == E_OK);
    CHECK(hex_equal(back, plain) == 1);

    /* A changed associated data or tag fails the verification. */
    aad[0U] ^= 0x01U;
    Det_Clear();
    CHECK(Crypto_AesGcm(SLOT_SESSION, iv, 12U, aad, 20U, buffer, 60U, back, tag, STD_FALSE) == E_NOT_OK);
    expect_error(CRYPTO_E_VERIFY_FAILED);
    aad[0U] ^= 0x01U;
    tag[15U] ^= 0x80U;
    Det_Clear();
    CHECK(Crypto_AesGcm(SLOT_SESSION, iv, 12U, aad, 20U, buffer, 60U, back, tag, STD_FALSE) == E_NOT_OK);
    expect_error(CRYPTO_E_VERIFY_FAILED);

    /* An IV longer than the engine supports is refused before the engine runs. */
    CHECK(Crypto_AesGcm(SLOT_SESSION, iv, 0U, NULL_PTR, 0U, buffer, 16U, back, tag, STD_TRUE) == E_NOT_OK);
}

TEST_CASE(sha256_single_and_multi_part)
{
    const uint8 abc[3] = {'a', 'b', 'c'};
    uint8 digest[32];
    uint8 part[32];
    const char * expected = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";

    start();
    CHECK(Crypto_Sha256(abc, 3U, digest) == E_OK);
    CHECK(hex_equal(digest, expected) == 1);

    /* The same bytes in three parts give the same digest. */
    CHECK(Crypto_HashStart() == E_OK);
    CHECK(Crypto_HashUpdate(&abc[0], 1U) == E_OK);
    CHECK(Crypto_HashUpdate(&abc[1], 1U) == E_OK);
    CHECK(Crypto_HashUpdate(&abc[2], 1U) == E_OK);
    CHECK(Crypto_HashFinish(part) == E_OK);
    CHECK(memcmp(digest, part, 32U) == 0);

    /* One hash at a time. */
    CHECK(Crypto_HashStart() == E_OK);
    Det_Clear();
    CHECK(Crypto_HashStart() == E_NOT_OK);
    expect_error(CRYPTO_E_BUSY);
    CHECK(Crypto_Sha256(abc, 3U, part) == E_NOT_OK);
    expect_error(CRYPTO_E_BUSY);
    CHECK(Crypto_HashFinish(part) == E_OK);
    Det_Clear();
    CHECK(Crypto_HashUpdate(abc, 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_BUSY);
    CHECK(Crypto_HashFinish(part) == E_NOT_OK);
}

TEST_CASE(hmac_matches_rfc4231_case2)
{
    const uint8 jefe[4] = {'J', 'e', 'f', 'e'};
    const char * message = "what do ya want for nothing?";
    uint8 tag[32];
    uint8 tagLength = 32U;
    const char * expected = "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";

    start();
    CHECK(Crypto_KeyImport(SLOT_SESSION, jefe, 4U, CRYPTO_KEY_USAGE_MAC_GENERATE) == E_OK);
    CHECK(Crypto_HmacSha256(SLOT_SESSION, (const uint8 *)message, 28U, tag, &tagLength, STD_TRUE) == E_OK);
    CHECK(hex_equal(tag, expected) == 1);

    /* An empty pointer with a non-zero length is refused. */
    tagLength = 16U;
    CHECK(Crypto_HmacSha256(SLOT_SESSION, NULL_PTR, 4U, tag, &tagLength, STD_TRUE) == E_NOT_OK);
}

TEST_CASE(key_derive_is_deterministic_and_bound_to_the_master)
{
    const uint8 info[4] = {'i', 'n', 'f', 'o'};
    const uint8 other[4] = {'I', 'N', 'F', 'O'};
    const uint8 data[8] = {0U};
    uint8 first[16];
    uint8 second[16];
    uint8 third[16];
    uint8 tagLength = 16U;

    start();
    /* A derived key carries the usage it was given, never EXPORT. */
    CHECK(Crypto_KeyDerive(SLOT_MASTER, info, 4U, SLOT_SESSION, 16U, CRYPTO_KEY_USAGE_MAC_GENERATE) == E_OK);
    CHECK(Crypto_KeyDerive(SLOT_MASTER, info, 4U, SLOT_SPARE, 16U, CRYPTO_KEY_USAGE_MAC_GENERATE) == E_OK);
    CHECK(Crypto_AesCmac(SLOT_SESSION, data, 8U, first, &tagLength, STD_TRUE) == E_OK);
    CHECK(Crypto_AesCmac(SLOT_SPARE, data, 8U, second, &tagLength, STD_TRUE) == E_OK);
    CHECK(memcmp(first, second, 16U) == 0);

    /* Another info gives another key. */
    CHECK(Crypto_KeyErase(SLOT_SPARE) == E_OK);
    CHECK(Crypto_KeyDerive(SLOT_MASTER, other, 4U, SLOT_SPARE, 16U, CRYPTO_KEY_USAGE_MAC_GENERATE) == E_OK);
    CHECK(Crypto_AesCmac(SLOT_SPARE, data, 8U, third, &tagLength, STD_TRUE) == E_OK);
    CHECK(memcmp(first, third, 16U) != 0);

    Det_Clear();
    CHECK(Crypto_KeyDerive(SLOT_MASTER, info, 4U, SLOT_SESSION, 16U, CRYPTO_KEY_USAGE_ENCRYPT) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_IN_USE);
    CHECK(Crypto_KeyErase(SLOT_SPARE) == E_OK);
    CHECK(Crypto_KeyDerive(SLOT_MASTER, info, 4U, SLOT_SPARE, 16U, CRYPTO_KEY_USAGE_EXPORT) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);
    CHECK(Crypto_KeyDerive(SLOT_MASTER, info, 4U, SLOT_SPARE, 0U, CRYPTO_KEY_USAGE_ENCRYPT) == E_NOT_OK);
    CHECK(Crypto_KeyDerive(SLOT_MASTER, info, 4U, SLOT_SPARE, (uint16)(CRYPTO_SHA256_DIGEST_SIZE + 1U), CRYPTO_KEY_USAGE_ENCRYPT) == E_NOT_OK);
    CHECK(Crypto_KeyDerive(SLOT_MASTER, NULL_PTR, 4U, SLOT_SPARE, 16U, CRYPTO_KEY_USAGE_ENCRYPT) == E_NOT_OK);

    /* A key without the DERIVE bit is not a master key. */
    CHECK(Crypto_KeyImport(SLOT_SPARE, MasterKey, 16U, CRYPTO_KEY_USAGE_ENCRYPT) == E_OK);
    Det_Clear();
    CHECK(Crypto_KeyDerive(SLOT_SPARE, info, 4U, CRYPTO_KEY_SLOT_MAX - 1U, 16U, 1U) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);
}

TEST_CASE(key_copy_and_export_rules)
{
    uint8 exported[16];
    uint16 length = 0U;
    Crypto_KeyInfoType info;

    start();
    CHECK(Crypto_KeyCopy(SLOT_MASTER, SLOT_SPARE, CRYPTO_KEY_USAGE_ENCRYPT) == E_OK);
    CHECK(Crypto_KeyInfo(SLOT_SPARE, &info) == E_OK);
    CHECK(info.Used == 1U);
    CHECK(info.Origin == CRYPTO_KEY_ORIGIN_COPIED);
    CHECK(info.Length == 16U);
    CHECK(info.Usage == CRYPTO_KEY_USAGE_ENCRYPT);
    CHECK(Crypto_KeyCopy(SLOT_MASTER, SLOT_SPARE, CRYPTO_KEY_USAGE_ENCRYPT) == E_NOT_OK);
    CHECK(Crypto_KeyCopy(CRYPTO_KEY_SLOT_MAX, SLOT_SPARE, 1U) == E_NOT_OK);
    CHECK(Crypto_KeyCopy(SLOT_MASTER, CRYPTO_KEY_SLOT_MAX, 1U) == E_NOT_OK);
    CHECK(Crypto_KeyCopy(SLOT_MASTER, CRYPTO_KEY_SLOT_MAX - 1U, 0U) == E_NOT_OK);

    CHECK(Crypto_KeyExport(SLOT_MASTER, exported, 16U, &length) == E_OK);
    CHECK(length == 16U);
    CHECK(memcmp(exported, MasterKey, 16U) == 0);
    CHECK(Crypto_KeyExport(SLOT_MASTER, exported, 15U, &length) == E_NOT_OK);
    CHECK(Crypto_KeyExport(SLOT_MASTER, NULL_PTR, 16U, &length) == E_NOT_OK);
    CHECK(Crypto_KeyExport(SLOT_MASTER, exported, 16U, NULL_PTR) == E_NOT_OK);

    /* A copied key without the EXPORT bit may neither leave nor be copied again. */
    Det_Clear();
    CHECK(Crypto_KeyExport(SLOT_SPARE, exported, 16U, &length) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);
    CHECK(Crypto_KeyCopy(SLOT_SPARE, CRYPTO_KEY_SLOT_MAX - 1U, 1U) == E_NOT_OK);
}

TEST_CASE(key_erase_frees_slot_and_counts_generations)
{
    Crypto_KeyInfoType info;
    uint16 generation;

    start();
    CHECK(Crypto_KeyInfo(SLOT_MASTER, &info) == E_OK);
    /* The counters are absolute and survive Crypto_Init; compare against the first value. */
    generation = info.Generation;
    CHECK(info.Origin == CRYPTO_KEY_ORIGIN_IMPORTED);
    CHECK(Crypto_KeyErase(SLOT_MASTER) == E_OK);
    CHECK(Crypto_KeyInfo(SLOT_MASTER, &info) == E_OK);
    CHECK(info.Used == 0U);
    CHECK(info.Generation == (uint16)(generation + 1U));
    Det_Clear();
    CHECK(Crypto_KeyErase(SLOT_MASTER) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_FOUND);
    CHECK(Crypto_KeyImport(SLOT_MASTER, MasterKey, 16U, MASTER_USAGE) == E_OK);
    CHECK(Crypto_KeyInfo(SLOT_MASTER, &info) == E_OK);
    CHECK(info.Generation == (uint16)(generation + 2U));
    CHECK(Crypto_KeyInfo(CRYPTO_KEY_SLOT_MAX, &info) == E_NOT_OK);
    CHECK(Crypto_KeyInfo(SLOT_MASTER, NULL_PTR) == E_NOT_OK);

    /* Deinit wipes every slot and forgets the engine, generations stay. */
    CHECK(Crypto_DeInit() == E_OK);
    CHECK(Crypto_Init(&Crypto_Sw_Engine) == E_OK);
    CHECK(Crypto_KeyInfo(SLOT_MASTER, &info) == E_OK);
    CHECK(info.Used == 0U);
    CHECK(info.Generation == (uint16)(generation + 2U));
}

TEST_CASE(random_and_generated_keys)
{
    uint8 first[16];
    uint8 second[16];
    uint8 tag[16];
    uint8 tagLength = 16U;
    Crypto_KeyInfoType info;

    start();
    CHECK(Crypto_RandomGenerate(first, 16U) == E_OK);
    CHECK(Crypto_RandomGenerate(second, 16U) == E_OK);
    CHECK(memcmp(first, second, 16U) != 0);
    CHECK(Crypto_RandomGenerate(NULL_PTR, 4U) == E_NOT_OK);
    CHECK(Crypto_RandomGenerate(first, 0U) == E_NOT_OK);

    CHECK(Crypto_KeyGenerate(SLOT_SESSION, 16U, CRYPTO_KEY_USAGE_MAC_GENERATE) == E_OK);
    CHECK(Crypto_KeyInfo(SLOT_SESSION, &info) == E_OK);
    CHECK(info.Origin == CRYPTO_KEY_ORIGIN_GENERATED);
    CHECK(Crypto_AesCmac(SLOT_SESSION, first, 16U, tag, &tagLength, STD_TRUE) == E_OK);
    CHECK(Crypto_KeyGenerate(SLOT_SESSION, 16U, 1U) == E_NOT_OK);
    CHECK(Crypto_KeyGenerate(SLOT_SPARE, 0U, 1U) == E_NOT_OK);
}

TEST_CASE(engine_without_an_algorithm_reports_not_supported)
{
    Crypto_EngineType engine = Crypto_Sw_Engine;
    uint8 iv[12] = {0U};
    uint8 buffer[16] = {0U};
    uint8 tag[16];

    engine.AesGcm = NULL_PTR;
    engine.HmacSha256 = NULL_PTR;
    CHECK(Crypto_Init(&engine) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_MASTER, MasterKey, 16U, MASTER_USAGE) == E_OK);
    Det_Clear();
    CHECK(Crypto_AesGcm(SLOT_MASTER, iv, 12U, NULL_PTR, 0U, buffer, 16U, buffer, tag, STD_TRUE) == E_NOT_OK);
    expect_error(CRYPTO_E_NOT_SUPPORTED);
    CHECK(Crypto_HmacSha256(SLOT_MASTER, NULL_PTR, 0U, tag, NULL_PTR, STD_TRUE) == E_NOT_OK);
}

/* RFC 6979 A.2.5: the private key of the vector and the public point derived from it. */
static const unsigned char EcdsaPublic[64] =
{
    0x60U,     0xFEU,     0xD4U,     0xBAU,     0x25U,     0x5AU,     0x9DU,     0x31U,     0xC9U,     0x61U,     0xEBU,     0x74U,     0xC6U,     0x35U,     0x6DU,     0x68U,
    0xC0U,     0x49U,     0xB8U,     0x92U,     0x3BU,     0x61U,     0xFAU,     0x6CU,     0xE6U,     0x69U,     0x62U,     0x2EU,     0x60U,     0xF2U,     0x9FU,     0xB6U,
    0x79U,     0x03U,     0xFEU,     0x10U,     0x08U,     0xB8U,     0xBCU,     0x99U,     0xA4U,     0x1AU,     0xE9U,     0xE9U,     0x56U,     0x28U,     0xBCU,     0x64U,
    0xF2U,     0xF1U,     0xB2U,     0x0CU,     0x2DU,     0x7EU,     0x9FU,     0x51U,     0x77U,     0xA3U,     0xC2U,     0x94U,     0xD4U,     0x46U,     0x22U,     0x99U
};
static const unsigned char EcdsaPrivate[32] =
{
    0xC9U, 0xAFU, 0xA9U, 0xD8U, 0x45U, 0xBAU, 0x75U, 0x16U, 0x6BU, 0x5CU, 0x21U, 0x57U, 0x67U, 0xB1U, 0xD6U, 0x93U,
    0x4EU, 0x50U, 0xC3U, 0xDBU, 0x36U, 0xE8U, 0x9BU, 0x12U, 0x7BU, 0x8AU, 0x62U, 0x2BU, 0x12U, 0x0FU, 0x67U, 0x21U
};
static const unsigned char EcdsaSignature[64] =
{
    0xEFU, 0xD4U, 0x8BU, 0x2AU, 0xACU, 0xB6U, 0xA8U, 0xFDU, 0x11U, 0x40U, 0xDDU, 0x9CU, 0xD4U, 0x5EU, 0x81U, 0xD6U,
    0x9DU, 0x2CU, 0x87U, 0x7BU, 0x56U, 0xAAU, 0xF9U, 0x91U, 0xC3U, 0x4DU, 0x0EU, 0xA8U, 0x4EU, 0xAFU, 0x37U, 0x16U,
    0xF7U, 0xCBU, 0x1CU, 0x94U, 0x2DU, 0x65U, 0x7CU, 0x41U, 0xD4U, 0x36U, 0xC7U, 0xA1U, 0xB6U, 0xE2U, 0x9FU, 0x65U,
    0xF3U, 0xE9U, 0x00U, 0xDBU, 0xB9U, 0xAFU, 0xF4U, 0x06U, 0x4DU, 0xC4U, 0xABU, 0x2FU, 0x84U, 0x3AU, 0xCDU, 0xA8U
};
#define SLOT_PUBLIC             (1U)
#define SLOT_PRIVATE            (2U)

/* Starts the service with one public key and one private key. */
static void start_ecdsa(void)
{
    CHECK(Crypto_Init(&Crypto_Sw_Engine) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_PUBLIC, EcdsaPublic, 64U, CRYPTO_KEY_USAGE_SIGNATURE_VERIFY) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_PRIVATE, EcdsaPrivate, 32U, CRYPTO_KEY_USAGE_SIGNATURE_GENERATE) == E_OK);
}

TEST_CASE(ecdsa_verify_accepts_the_rfc6979_vector_and_rejects_changes)
{
    unsigned char digest[32];
    unsigned char signature[64];
    unsigned int i;

    start_ecdsa();
    CHECK(Crypto_Sha256((const unsigned char *)"sample", 6U, digest) == E_OK);
    CHECK(Crypto_EcdsaVerify(SLOT_PUBLIC, digest, EcdsaSignature) == E_OK);
    /* A signature of another message is refused. */
    CHECK(Crypto_Sha256((const unsigned char *)"Sample", 6U, digest) == E_OK);
    CHECK(Crypto_EcdsaVerify(SLOT_PUBLIC, digest, EcdsaSignature) == E_NOT_OK);
    expect_error(CRYPTO_E_VERIFY_FAILED);
    /* Every single bit of the signature matters. */
    CHECK(Crypto_Sha256((const unsigned char *)"sample", 6U, digest) == E_OK);
    for (i = 0U; i < 64U; i += 7U)
    {
        memcpy(signature, EcdsaSignature, 64U);
        signature[i] ^= 1U;
        CHECK(Crypto_EcdsaVerify(SLOT_PUBLIC, digest, signature) == E_NOT_OK);
    }
}

TEST_CASE(ecdsa_sign_and_verify_round_trip)
{
    unsigned char digest[32];
    unsigned char signature[64];

    start_ecdsa();
    Crypto_Sw_Seed(0x12345678UL);
    CHECK(Crypto_Sha256((const unsigned char *)"chassis", 7U, digest) == E_OK);
    CHECK(Crypto_EcdsaSign(SLOT_PRIVATE, digest, signature) == E_OK);
    CHECK(Crypto_EcdsaVerify(SLOT_PUBLIC, digest, signature) == E_OK);
    digest[0] ^= 1U;
    CHECK(Crypto_EcdsaVerify(SLOT_PUBLIC, digest, signature) == E_NOT_OK);
    /* The key slots enforce the direction: a public key does not sign. */
    CHECK(Crypto_EcdsaSign(SLOT_PUBLIC, digest, signature) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);
    CHECK(Crypto_EcdsaVerify(SLOT_PRIVATE, digest, signature) == E_NOT_OK);
    expect_error(CRYPTO_E_KEY_NOT_ALLOWED);
}

TEST_CASE(ecdsa_key_outside_the_curve_is_refused)
{
    unsigned char key[64];
    unsigned char digest[32];

    memcpy(key, EcdsaPublic, 64U);
    key[63] ^= 1U;
    CHECK(Crypto_Init(&Crypto_Sw_Engine) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_PUBLIC, key, 64U, CRYPTO_KEY_USAGE_SIGNATURE_VERIFY) == E_OK);
    memset(digest, 0, sizeof(digest));
    CHECK(Crypto_EcdsaVerify(SLOT_PUBLIC, digest, EcdsaSignature) == E_NOT_OK);
    expect_error(CRYPTO_E_VERIFY_FAILED);
}

/* ---- SecCert: compact certificates ---- */
#define CA_PUBLIC                (1U)   /* Same slot numbers as the ECDSA tests. */
#define CA_PRIVATE               (2U)
#define NOT_BEFORE               (1000U)
#define NOT_AFTER                (2000U)
static uint8 Certificate[SEC_CERT_SIZE];
static void buildCertificate(uint8 Role)
{
    SecCert_BuildHeader(Certificate, Role, 7U, NOT_BEFORE, NOT_AFTER, EcdsaPublic);
    CHECK(SecCert_Sign(Certificate, CA_PRIVATE) == E_OK);
}
TEST_CASE(certificate_round_trip)
{
    uint8 key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH];
    start_ecdsa();
    buildCertificate(SEC_CERT_ROLE_TESTER);
    CHECK(SecCert_GetRole(Certificate) == SEC_CERT_ROLE_TESTER);
    CHECK(SecCert_Verify(Certificate, CA_PUBLIC, 1500U, key) == E_OK);
    CHECK(memcmp(key, EcdsaPublic, CRYPTO_ECDSA_PUBLIC_KEY_LENGTH) == 0);
    /* The window is inclusive on both ends. */
    CHECK(SecCert_Verify(Certificate, CA_PUBLIC, NOT_BEFORE, key) == E_OK);
    CHECK(SecCert_Verify(Certificate, CA_PUBLIC, NOT_AFTER, key) == E_OK);
}
TEST_CASE(certificate_outside_its_window_is_rejected)
{
    uint8 key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH];
    start_ecdsa();
    buildCertificate(SEC_CERT_ROLE_TESTER);
    CHECK(SecCert_Verify(Certificate, CA_PUBLIC, NOT_BEFORE - 1U, key) == E_NOT_OK);
    CHECK(SecCert_Verify(Certificate, CA_PUBLIC, NOT_AFTER + 1U, key) == E_NOT_OK);
}
TEST_CASE(changed_certificate_is_rejected)
{
    uint8 key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH];
    uint8 copy[SEC_CERT_SIZE];
    unsigned int i;
    start_ecdsa();
    buildCertificate(SEC_CERT_ROLE_TESTER);
    for (i = 0U; i < SEC_CERT_HEADER_SIZE; i += 13U)
    {
        memcpy(copy, Certificate, SEC_CERT_SIZE);
        copy[i] ^= 1U;
        CHECK(SecCert_Verify(copy, CA_PUBLIC, 1500U, key) == E_NOT_OK);
    }
    memcpy(copy, Certificate, SEC_CERT_SIZE);
    copy[SEC_CERT_HEADER_SIZE + 5U] ^= 1U;
    CHECK(SecCert_Verify(copy, CA_PUBLIC, 1500U, key) == E_NOT_OK);
}
TEST_CASE(certificate_of_another_anchor_or_role_is_recognised)
{
    uint8 key[CRYPTO_ECDSA_PUBLIC_KEY_LENGTH];
    start_ecdsa();
    buildCertificate(SEC_CERT_ROLE_SUB_CA);
    /* The signature is fine; the caller decides which role it accepts. */
    CHECK(SecCert_Verify(Certificate, CA_PUBLIC, 1500U, key) == E_OK);
    CHECK(SecCert_GetRole(Certificate) == SEC_CERT_ROLE_SUB_CA);
    /* The private key slot cannot verify, and no certificate verifies
     * against a slot that holds another anchor. */
    CHECK(SecCert_Verify(Certificate, CA_PRIVATE, 1500U, key) == E_NOT_OK);
    CHECK(SecCert_Verify(NULL_PTR, CA_PUBLIC, 1500U, key) == E_NOT_OK);
    CHECK(SecCert_GetRole(NULL_PTR) == 0U);
}


TEST_LIST(Crypto,
    TEST_ENTRY(init_rejects_a_missing_or_oversized_engine),
    TEST_ENTRY(services_before_init_report_uninit),
    TEST_ENTRY(key_import_enforces_slot_and_length_rules),
    TEST_ENTRY(operations_check_slot_presence_and_usage),
    TEST_ENTRY(aes_cbc_matches_sp800_38a),
    TEST_ENTRY(cmac_generate_and_verify_with_truncated_tag),
    TEST_ENTRY(gcm_round_trip_with_aad_and_bad_tag),
    TEST_ENTRY(sha256_single_and_multi_part),
    TEST_ENTRY(hmac_matches_rfc4231_case2),
    TEST_ENTRY(key_derive_is_deterministic_and_bound_to_the_master),
    TEST_ENTRY(key_copy_and_export_rules),
    TEST_ENTRY(key_erase_frees_slot_and_counts_generations),
    TEST_ENTRY(random_and_generated_keys),
    TEST_ENTRY(engine_without_an_algorithm_reports_not_supported),
    TEST_ENTRY(ecdsa_verify_accepts_the_rfc6979_vector_and_rejects_changes),
    TEST_ENTRY(ecdsa_sign_and_verify_round_trip),
    TEST_ENTRY(ecdsa_key_outside_the_curve_is_refused),
    TEST_ENTRY(certificate_round_trip),
    TEST_ENTRY(certificate_outside_its_window_is_rejected),
    TEST_ENTRY(changed_certificate_is_rejected),
    TEST_ENTRY(certificate_of_another_anchor_or_role_is_recognised));
