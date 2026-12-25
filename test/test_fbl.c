/**
 * @file test_fbl.c
 * @module Test
 * @brief Host tests of the flash boot loader.
 * @description
 *   The tests sign an image with the private key of the host crypto
 *   engine, write it into the simulated flash in whole pages and let
 *   the boot loader verify it with the public key. Every kind of
 *   damage an attacker or a failed flash could leave behind is one
 *   case: a changed payload, a changed length, an incomplete image,
 *   an old security version and an erased slot.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include <string.h>
#include "harness.h"
#include "Det.h"
#include "Fls.h"
#include "Fls_Host.h"
#include "Crypto.h"
#include "Crypto_Sw.h"
#include "Fbl.h"
#include "Fbl_Cfg.h"

#define SLOT_PUBLIC                (1U)
#define SLOT_PRIVATE               (2U)
#define KEY_USAGE_PUBLIC           (CRYPTO_KEY_USAGE_SIGNATURE_VERIFY)
#define KEY_USAGE_PRIVATE          (CRYPTO_KEY_USAGE_SIGNATURE_GENERATE)
#define PAGE                       (8U)
#define WRITE_CHUNK                (64U)
#define SLOT_A_BASE                (0U)
#define SLOT_B_BASE                (4096U)
#define SLOT_SIZE                  (4096U)
#define ENTRY_A                    (0x08010000U)
#define ENTRY_B                    (0x08020000U)
#define PAYLOAD_LENGTH             (200U)
#define IMAGE_LENGTH               (FBL_HEADER_SIZE + PAYLOAD_LENGTH)
#define IMAGE_WITH_SIGNATURE       (IMAGE_LENGTH + FBL_SIGNATURE_SIZE)

/* RFC 6979 A.2.5 key pair of P-256. */
static const uint8 PrivateKey[32] =
{
    0xC9U, 0xAFU, 0xA9U, 0xD8U, 0x45U, 0xBAU, 0x75U, 0x16U, 0x6BU, 0x5CU, 0x21U, 0x57U, 0x67U, 0xB1U, 0xD6U, 0x93U,
    0x4EU, 0x50U, 0xC3U, 0xDBU, 0x36U, 0xE8U, 0x9BU, 0x12U, 0x7BU, 0x8AU, 0x62U, 0x2BU, 0x12U, 0x0FU, 0x67U, 0x21U
};
static const uint8 PublicKey[64] =
{
    0x60U, 0xFEU, 0xD4U, 0xBAU, 0x25U, 0x5AU, 0x9DU, 0x31U, 0xC9U, 0x61U, 0xEBU, 0x74U, 0xC6U, 0x35U, 0x6DU, 0x68U,
    0xC0U, 0x49U, 0xB8U, 0x92U, 0x3BU, 0x61U, 0xFAU, 0x6CU, 0xE6U, 0x69U, 0x62U, 0x2EU, 0x60U, 0xF2U, 0x9FU, 0xB6U,
    0x79U, 0x03U, 0xFEU, 0x10U, 0x08U, 0xB8U, 0xBCU, 0x99U, 0xA4U, 0x1AU, 0xE9U, 0xE9U, 0x56U, 0x28U, 0xBCU, 0x64U,
    0xF2U, 0xF1U, 0xB2U, 0x0CU, 0x2DU, 0x7EU, 0x9FU, 0x51U, 0x77U, 0xA3U, 0xC2U, 0x94U, 0xD4U, 0x46U, 0x22U, 0x99U
};
static const Fls_ConfigType Flash =
{
    0U,        /* base address */
    65536U,    /* total size */
    1024U,     /* sector size */
    PAGE,      /* page size */
    WRITE_CHUNK
};
static const Fbl_SlotType Slots[FBL_SLOT_COUNT] =
{
    { SLOT_A_BASE, SLOT_SIZE, ENTRY_A },
    { SLOT_B_BASE, SLOT_SIZE, ENTRY_B }
};
/* What the start callback saw. */
static Fls_AddressType Started;
static unsigned int StartCalls;
/* Lowest security version the simulated ECU accepts. */
static uint32 MinimumVersion;
/* Whether the start callback returns instead of jumping. */
static int StartReturns;

static void onStart(Fls_AddressType EntryAddress)
{
    Started = EntryAddress;
    StartCalls++;
    if (StartReturns == 0)
    {
        /* A real handover never comes back; the test can only simulate the failure. */
        StartCalls += 1000U;
    }
}
static uint32 onMinimumVersion(void)
{
    return MinimumVersion;
}
const Fbl_ConfigType Fbl_Configuration =
{
    FBL_SLOT_COUNT, SLOT_PUBLIC, Slots, onStart, onMinimumVersion
};

/* Brings the flash, the crypto service and the boot loader up. */
static void start(void)
{
    Fls_Host_Reset();
    Det_Clear();
    Started = 0U;
    StartCalls = 0U;
    MinimumVersion = 1U;
    StartReturns = 1;
    CHECK(Fls_Init(&Flash) == E_OK);
    CHECK(Crypto_Init(&Crypto_Sw_Engine) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_PUBLIC, PublicKey, 64U, KEY_USAGE_PUBLIC) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_PRIVATE, PrivateKey, 32U, KEY_USAGE_PRIVATE) == E_OK);
    CHECK(Fbl_Init(&Fbl_Configuration) == E_OK);
}

/* Checks that the last development error is the given one. */
static void expect_error(unsigned int errorId)
{
    Det_ErrorType error;

    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == FBL_MODULE_ID);
    CHECK(error.ErrorId == errorId);
}

/* Little-endian field writers of the header. */
static void put16(uint8 * Bytes, unsigned int Value)
{
    Bytes[0] = (uint8)Value;
    Bytes[1] = (uint8)(Value >> 8);
}
static void put32(uint8 * Bytes, uint32 Value)
{
    Bytes[0] = (uint8)Value;
    Bytes[1] = (uint8)(Value >> 8);
    Bytes[2] = (uint8)(Value >> 16);
    Bytes[3] = (uint8)(Value >> 24);
}

/* Fills the payload with a pattern, so a changed byte is visible. */
static void fillPayload(uint8 * Payload, unsigned int Length)
{
    unsigned int i;

    for (i = 0U; i < Length; i++)
    {
        Payload[i] = (uint8)(i * 7U + 3U);
    }
}

/*
 * Builds a signed image: header, payload, signature. The header
 * describes Length bytes (header and payload); LengthWithSignature
 * bytes are written.
 */
static void buildImage(uint8 * Image, uint32 SecurityVersion, uint32 Flags, uint32 Length)
{
    uint8 Digest[CRYPTO_SHA256_DIGEST_SIZE];

    memset(Image, 0, FBL_HEADER_SIZE);
    memcpy(Image, "CHASIMG", 8U);
    put16(&Image[8U], FBL_FORMAT_VERSION);
    put16(&Image[10U], FBL_HEADER_SIZE);
    put32(&Image[12U], Length);
    put32(&Image[16U], SecurityVersion);
    put32(&Image[20U], Flags);
    fillPayload(&Image[FBL_HEADER_SIZE], PAYLOAD_LENGTH);
    CHECK(Crypto_HashStart() == E_OK);
    CHECK(Crypto_HashUpdate(Image, FBL_HEADER_SIZE) == E_OK);
    CHECK(Crypto_HashUpdate(&Image[FBL_HEADER_SIZE], (uint16)(Length - FBL_HEADER_SIZE)) == E_OK);
    CHECK(Crypto_HashFinish(Digest) == E_OK);
    CHECK(Crypto_EcdsaSign(SLOT_PRIVATE, Digest, &Image[Length]) == E_OK);
}

/* Writes an image into the flash in whole pages. */
static void flashImage(Fls_AddressType Base, const uint8 * Image, unsigned int Length)
{
    unsigned int Offset;

    for (Offset = 0U; Offset < Length; Offset += WRITE_CHUNK)
    {
        CHECK(Fls_Write(Base + Offset, &Image[Offset], WRITE_CHUNK) == E_OK);
        CHECK(Fls_GetJobResult() == MEMIF_JOB_OK);
    }
}

/* Builds, signs and writes a complete image with the given version. */
static uint8 Installed[IMAGE_WITH_SIGNATURE];

static void installImage(Fls_AddressType Base, uint32 SecurityVersion)
{
    buildImage(Installed, SecurityVersion, FBL_FLAG_COMPLETE, IMAGE_LENGTH);
    flashImage(Base, Installed, IMAGE_WITH_SIGNATURE);
}

TEST_CASE(init_rejects_impossible_configurations)
{
    Fbl_ConfigType config = Fbl_Configuration;
    Fbl_SlotType slots[FBL_SLOT_COUNT] =
    {
        { SLOT_A_BASE, SLOT_SIZE, ENTRY_A },
        { SLOT_A_BASE + 100U, SLOT_SIZE, ENTRY_B }
    };

    CHECK(Fbl_Init(NULL_PTR) == E_NOT_OK);
    expect_error(FBL_E_PARAM_POINTER);
    config.FblSlots = slots;
    CHECK(Fbl_Init(&config) == E_NOT_OK);
    expect_error(FBL_E_INIT_FAILED);
    config = Fbl_Configuration;
    config.FblSlotCount = 0U;
    CHECK(Fbl_Init(&config) == E_NOT_OK);
    expect_error(FBL_E_INIT_FAILED);
    config = Fbl_Configuration;
    config.FblStartApplication = NULL_PTR;
    CHECK(Fbl_Init(&config) == E_NOT_OK);
    expect_error(FBL_E_INIT_FAILED);
}

TEST_CASE(services_before_init_report_uninit)
{
    CHECK(Fbl_VerifyImage(0U) == E_NOT_OK);
    expect_error(FBL_E_UNINIT);
    CHECK(Fbl_StartApplication(0U) == E_NOT_OK);
    expect_error(FBL_E_UNINIT);
    CHECK(Fbl_GetImageState(0U) == FBL_IMAGE_UNKNOWN);
    CHECK(Fbl_GetVerifyResult(0U) == FBL_VERIFY_OK);
}

TEST_CASE(valid_image_is_verified_and_started)
{
    start();
    installImage(SLOT_A_BASE, 1U);
    CHECK(Fbl_VerifyImage(0U) == E_OK);
    CHECK(Fbl_GetImageState(0U) == FBL_IMAGE_VALID);
    CHECK(Fbl_GetVerifyResult(0U) == FBL_VERIFY_OK);
    StartReturns = 0;
    CHECK(Fbl_StartApplication(0U) == E_NOT_OK);
    CHECK(StartCalls == 1001U);
    CHECK(Started == ENTRY_A);
    expect_error(FBL_E_START_FAILED);
}

TEST_CASE(changed_payload_byte_is_rejected)
{
    uint8 Image[IMAGE_WITH_SIGNATURE];

    start();
    buildImage(Image, 1U, FBL_FLAG_COMPLETE, IMAGE_LENGTH);
    Image[FBL_HEADER_SIZE + 10U] ^= 0x01U;
    flashImage(SLOT_A_BASE, Image, IMAGE_WITH_SIGNATURE);
    CHECK(Fbl_VerifyImage(0U) == E_NOT_OK);
    CHECK(Fbl_GetImageState(0U) == FBL_IMAGE_INVALID);
    CHECK(Fbl_GetVerifyResult(0U) == FBL_VERIFY_SIGNATURE_REJECTED);
    CHECK(Fbl_StartApplication(0U) == E_NOT_OK);
    expect_error(FBL_E_NOT_VERIFIED);
    CHECK(StartCalls == 0U);
}

TEST_CASE(changed_header_field_is_rejected)
{
    uint8 Image[IMAGE_WITH_SIGNATURE];
    uint32 Saved;

    start();
    buildImage(Image, 1U, FBL_FLAG_COMPLETE, IMAGE_LENGTH);
    /* The security version is part of the signed header, so a change breaks the signature. */
    Saved = MinimumVersion;
    MinimumVersion = 2U;
    flashImage(SLOT_A_BASE, Image, IMAGE_WITH_SIGNATURE);
    CHECK(Fbl_VerifyImage(0U) == E_NOT_OK);
    CHECK(Fbl_GetVerifyResult(0U) == FBL_VERIFY_ROLLBACK);
    MinimumVersion = Saved;
}

TEST_CASE(incomplete_image_is_rejected)
{
    uint8 Image[IMAGE_WITH_SIGNATURE];

    start();
    buildImage(Image, 1U, 0U, IMAGE_LENGTH);
    flashImage(SLOT_A_BASE, Image, IMAGE_WITH_SIGNATURE);
    CHECK(Fbl_VerifyImage(0U) == E_NOT_OK);
    CHECK(Fbl_GetVerifyResult(0U) == FBL_VERIFY_INCOMPLETE);
}

TEST_CASE(length_outside_the_slot_is_rejected)
{
    uint8 Image[IMAGE_WITH_SIGNATURE];

    start();
    buildImage(Image, 1U, FBL_FLAG_COMPLETE, IMAGE_LENGTH);
    /* A length that reaches beyond the slot must fail before anything is hashed. */
    put32(&Image[12U], SLOT_SIZE + 8U);
    flashImage(SLOT_A_BASE, Image, IMAGE_WITH_SIGNATURE);
    CHECK(Fbl_VerifyImage(0U) == E_NOT_OK);
    CHECK(Fbl_GetVerifyResult(0U) == FBL_VERIFY_BAD_LENGTH);
    put32(&Image[12U], 24U);
    CHECK(Fls_Erase(SLOT_A_BASE, 1024U) == E_OK);
    CHECK(Fls_GetJobResult() == MEMIF_JOB_OK);
    flashImage(SLOT_A_BASE, Image, IMAGE_WITH_SIGNATURE);
    CHECK(Fbl_VerifyImage(0U) == E_NOT_OK);
    CHECK(Fbl_GetVerifyResult(0U) == FBL_VERIFY_BAD_LENGTH);
}

TEST_CASE(erased_slot_is_empty)
{
    start();
    CHECK(Fbl_VerifyImage(1U) == E_NOT_OK);
    CHECK(Fbl_GetImageState(1U) == FBL_IMAGE_EMPTY);
    CHECK(Fbl_GetVerifyResult(1U) == FBL_VERIFY_EMPTY_SLOT);
}

TEST_CASE(wrong_slot_id_is_refused)
{
    start();
    CHECK(Fbl_VerifyImage(FBL_SLOT_COUNT) == E_NOT_OK);
    expect_error(FBL_E_INVALID_SLOT);
    CHECK(Fbl_StartApplication(FBL_SLOT_COUNT) == E_NOT_OK);
    expect_error(FBL_E_INVALID_SLOT);
}

TEST_CASE(second_slot_starts_when_the_first_is_damaged)
{
    uint8 Image[IMAGE_WITH_SIGNATURE];

    start();
    buildImage(Image, 1U, FBL_FLAG_COMPLETE, IMAGE_LENGTH);
    Image[FBL_HEADER_SIZE + 10U] ^= 0x01U;
    flashImage(SLOT_A_BASE, Image, IMAGE_WITH_SIGNATURE);
    installImage(SLOT_B_BASE, 1U);
    CHECK(Fbl_VerifyImage(0U) == E_NOT_OK);
    CHECK(Fbl_VerifyImage(1U) == E_OK);
    StartReturns = 0;
    CHECK(Fbl_StartApplication(1U) == E_NOT_OK);
    CHECK(Started == ENTRY_B);
}

TEST_LIST(Fbl,
    TEST_ENTRY(init_rejects_impossible_configurations),
    TEST_ENTRY(services_before_init_report_uninit),
    TEST_ENTRY(valid_image_is_verified_and_started),
    TEST_ENTRY(changed_payload_byte_is_rejected),
    TEST_ENTRY(changed_header_field_is_rejected),
    TEST_ENTRY(incomplete_image_is_rejected),
    TEST_ENTRY(length_outside_the_slot_is_rejected),
    TEST_ENTRY(erased_slot_is_empty),
    TEST_ENTRY(wrong_slot_id_is_refused),
    TEST_ENTRY(second_slot_starts_when_the_first_is_damaged));
