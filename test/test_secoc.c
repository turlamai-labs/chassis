/**
 * @file test_secoc.c
 * @module Test
 * @brief Host tests of the secure onboard communication.
 * @description
 *   One ECU plays both sides: a secured I-PDU leaves through the CAN
 *   interface, the host CAN loop delivers it back, and the verified
 *   authentic I-PDU leaves as a gateway frame. The checks cover the
 *   layout of the secured I-PDU (payload, low bytes of the freshness
 *   value, truncated MAC over data identifier, full freshness value and
 *   payload), the acceptance of a fresh frame, the rejection of a replay,
 *   a tampered frame and a frame secured with another key, the drop of a
 *   second frame before the verification, and the development errors of
 *   the services and of the configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "CanIf.h"
#include "Can.h"
#include "PduR.h"
#include "Crypto.h"
#include "Crypto_Sw.h"
#include "SecOC.h"
#include "Can_Cfg.h"
#include "CanIf_Cfg.h"
#include "PduR_Cfg.h"
#include "SecOC_Cfg.h"
#include "Can_Host.h"
#include "CanSm_Stub.h"
#include "Det.h"

#define SLOT_KEY        (0U)
#define SLOT_OTHER      (1U)
#define KEY_USAGE       (CRYPTO_KEY_USAGE_MAC_GENERATE | CRYPTO_KEY_USAGE_MAC_VERIFY)

/* The AES-128 key of RFC 4493. */
static const unsigned char Key[16] =
{
    0x2bU, 0x7eU, 0x15U, 0x16U, 0x28U, 0xaeU, 0xd2U, 0xa6U,
    0xabU, 0xf7U, 0x15U, 0x88U, 0x09U, 0xcfU, 0x4fU, 0x3cU
};

/* A second key: the receiver rejects a frame secured with it. */
static const unsigned char OtherKey[16] =
{
    0x00U, 0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U,
    0x08U, 0x09U, 0x0aU, 0x0bU, 0x0cU, 0x0dU, 0x0eU, 0x0fU
};

static const unsigned char Payload[4] = { 0x01U, 0x02U, 0x03U, 0x04U };

/* Number of bytes of a secured I-PDU with the four byte payload. */
#define SECURED_LENGTH   (4U + 2U + 8U)

/**
 * @brief Bring the stack up with the receive key in slot 0.
 */
static void setup(void)
{
    Can_Host_Reset();
    Can_Host_Start();
    CanIf_Init(&CanIf_Configuration);
    PduR_Init(&PduR_Configuration);
    CanSm_Stub_Reset();
    Det_Clear();
    (void)CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED);
    (void)Crypto_Init(&Crypto_Sw_Engine);
    (void)Crypto_KeyImport(SLOT_KEY, Key, 16U, KEY_USAGE);
    (void)Crypto_KeyImport(SLOT_OTHER, OtherKey, 16U, KEY_USAGE);
    SecOC_Init(&SecOC_Configuration);
}

/**
 * @brief Transmit the payload once.
 * @return Result of SecOC_IfTransmit.
 */
static int transmit(void)
{
    PduInfoType info;

    info.SduDataPtr = (unsigned char *)Payload;
    info.SduLength = (PduLengthType)sizeof(Payload);
    return (SecOC_IfTransmit(SECOC_TX_PDU_SENSOR, &info) == E_OK) ? 1 : 0;
}

/**
 * @brief Deliver a frame to the secured receive PDU the way the controller does.
 * @param[in] data Frame data.
 * @param[in] length Number of bytes.
 */
static void inject(const unsigned char * data, unsigned int length)
{
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_SECURED, CAN_ID_SECURED, data, length);
}

/**
 * @brief Check that the last development error is the given one.
 * @param[in] errorId Error identifier.
 */
static void expect_error(unsigned int errorId)
{
    Det_ErrorType error;

    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == SECOC_MODULE_ID);
    CHECK(error.ErrorId == errorId);
}

/**
 * @brief Compute the reference MAC over data identifier, freshness value and payload.
 * @param[in] counter Freshness value.
 * @param[out] mac First eight bytes of the MAC.
 */
static void reference_mac(unsigned long counter, unsigned char * mac)
{
    unsigned char input[10];
    unsigned char tag[16];
    unsigned char tagLength = 16U;

    input[0] = 0x01U;
    input[1] = 0x02U;
    input[2] = (unsigned char)(counter >> 24);
    input[3] = (unsigned char)(counter >> 16);
    input[4] = (unsigned char)(counter >> 8);
    input[5] = (unsigned char)counter;
    (void)memcpy(&input[6], Payload, sizeof(Payload));
    CHECK(Crypto_AesCmac(SLOT_KEY, input, (unsigned short)sizeof(input), tag, &tagLength, STD_TRUE) == E_OK);
    (void)memcpy(mac, tag, 8U);
}

TEST_CASE(transmit_builds_the_secured_pdu)
{
    const Can_Host_Frame * frame;
    unsigned char mac[8];

    setup();
    CHECK(transmit() == 1);
    CHECK(Can_Host_FrameCount() == 1U);
    frame = Can_Host_GetFrame(0U);
    CHECK(frame->CanId == CAN_ID_SECURED);
    CHECK(frame->Length == SECURED_LENGTH);
    CHECK(memcmp(frame->Data, Payload, sizeof(Payload)) == 0);
    /* The first secured I-PDU carries the low bytes of freshness value 1. */
    CHECK(frame->Data[4] == 0x00U);
    CHECK(frame->Data[5] == 0x01U);
    reference_mac(1U, mac);
    CHECK(memcmp(&frame->Data[6], mac, 8U) == 0);
}

TEST_CASE(receive_verifies_and_forwards_the_authentic_pdu)
{
    const Can_Host_Frame * frame;

    setup();
    CHECK(transmit() == 1);
    inject(Can_Host_GetFrame(0U)->Data, Can_Host_GetFrame(0U)->Length);
    /* The reception only copies; the verification runs in the main function. */
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_NOT_VERIFIED);
    SecOC_MainFunction();
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_SUCCESS);
    CHECK(Can_Host_FrameCount() == 2U);
    frame = Can_Host_GetFrame(1U);
    CHECK(frame->CanId == CAN_ID_GATEWAY);
    CHECK(frame->Length == sizeof(Payload));
    CHECK(memcmp(frame->Data, Payload, sizeof(Payload)) == 0);
}

TEST_CASE(replay_tamper_and_other_key_are_rejected)
{
    unsigned char tampered[SECURED_LENGTH];

    setup();
    CHECK(transmit() == 1);
    inject(Can_Host_GetFrame(0U)->Data, Can_Host_GetFrame(0U)->Length);
    SecOC_MainFunction();
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_SUCCESS);

    /* The same frame again: the rebuilt freshness value is above the last one, the MAC is not. */
    inject(Can_Host_GetFrame(0U)->Data, Can_Host_GetFrame(0U)->Length);
    SecOC_MainFunction();
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_FAILED);
    CHECK(Can_Host_FrameCount() == 2U);

    /* The second frame with one payload byte changed. */
    CHECK(transmit() == 1);
    (void)memcpy(tampered, Can_Host_GetFrame(2U)->Data, SECURED_LENGTH);
    tampered[0] ^= 0xFFU;
    inject(tampered, SECURED_LENGTH);
    SecOC_MainFunction();
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_FAILED);

    /* The genuine second frame passes; the counter is two now. */
    CHECK(Can_Host_GetFrame(2U)->Data[5] == 0x02U);
    inject(Can_Host_GetFrame(2U)->Data, Can_Host_GetFrame(2U)->Length);
    SecOC_MainFunction();
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_SUCCESS);
    CHECK(Can_Host_FrameCount() == 4U);

    /* A frame secured with another key fails. */
    CHECK(Crypto_KeyErase(SLOT_KEY) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_KEY, OtherKey, 16U, KEY_USAGE) == E_OK);
    CHECK(transmit() == 1);
    CHECK(Crypto_KeyErase(SLOT_KEY) == E_OK);
    CHECK(Crypto_KeyImport(SLOT_KEY, Key, 16U, KEY_USAGE) == E_OK);
    inject(Can_Host_GetFrame(4U)->Data, Can_Host_GetFrame(4U)->Length);
    SecOC_MainFunction();
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_FAILED);
}

TEST_CASE(second_frame_before_the_verification_is_dropped)
{
    unsigned char first[SECURED_LENGTH];

    setup();
    CHECK(transmit() == 1);
    (void)memcpy(first, Can_Host_GetFrame(0U)->Data, SECURED_LENGTH);
    CHECK(transmit() == 1);
    inject(first, SECURED_LENGTH);
    inject(Can_Host_GetFrame(1U)->Data, Can_Host_GetFrame(1U)->Length);
    SecOC_MainFunction();
    /* Only the first frame was verified and forwarded. */
    CHECK(Can_Host_FrameCount() == 3U);
    CHECK(Can_Host_GetFrame(2U)->CanId == CAN_ID_GATEWAY);
    CHECK(memcmp(Can_Host_GetFrame(2U)->Data, Payload, sizeof(Payload)) == 0);
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_SUCCESS);
}

TEST_CASE(malformed_frames_fail_without_a_verification)
{
    unsigned char short_frame[3] = { 0x01U, 0x02U, 0x03U };
    unsigned char long_frame[20];

    setup();
    (void)memset(long_frame, 0, sizeof(long_frame));
    inject(short_frame, sizeof(short_frame));
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_FAILED);
    inject(long_frame, sizeof(long_frame));
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_FAILED);
    SecOC_MainFunction();
    CHECK(Can_Host_FrameCount() == 0U);
}

TEST_CASE(services_report_development_errors)
{
    PduInfoType info;
    unsigned char too_long[9];

    (void)memset(too_long, 0, sizeof(too_long));
    setup();
    SecOC_DeInit();
    info.SduDataPtr = (unsigned char *)Payload;
    info.SduLength = (PduLengthType)sizeof(Payload);
    CHECK(SecOC_IfTransmit(SECOC_TX_PDU_SENSOR, &info) == E_NOT_OK);
    expect_error(SECOC_E_UNINIT);
    SecOC_RxIndication(SECOC_RX_PDU_SENSOR, &info);
    expect_error(SECOC_E_UNINIT);
    SecOC_MainFunction();
    expect_error(SECOC_E_UNINIT);
    CHECK(SecOC_VerificationStatus(SECOC_RX_PDU_SENSOR) == SECOC_VERIFICATION_NOT_VERIFIED);
    expect_error(SECOC_E_UNINIT);
    SecOC_TxConfirmation(SECOC_SECURED_PDU_SENSOR, E_OK);
    expect_error(SECOC_E_UNINIT);

    SecOC_Init(&SecOC_Configuration);
    CHECK(SecOC_IfTransmit(SECOC_TX_PDU_SENSOR, NULL_PTR) == E_NOT_OK);
    expect_error(SECOC_E_PARAM_POINTER);
    CHECK(SecOC_IfTransmit(99U, &info) == E_NOT_OK);
    expect_error(SECOC_E_INVALID_ID);
    info.SduDataPtr = too_long;
    info.SduLength = (PduLengthType)sizeof(too_long);
    CHECK(SecOC_IfTransmit(SECOC_TX_PDU_SENSOR, &info) == E_NOT_OK);
    expect_error(SECOC_E_INVALID_LENGTH);
    SecOC_RxIndication(SECOC_RX_PDU_SENSOR, NULL_PTR);
    expect_error(SECOC_E_PARAM_POINTER);
    SecOC_TxConfirmation(SECOC_SECURED_PDU_SENSOR, E_OK);
    SecOC_TxConfirmation(SECOC_TX_PDU_SENSOR, E_OK);
    expect_error(SECOC_E_INVALID_ID);
}

TEST_CASE(configuration_rules_are_checked_at_init)
{
    SecOC_ConfigType config = SecOC_Configuration;
    SecOC_TxPduConfigType tx = SecOC_Configuration.SecOCTxPdus[0];
    SecOC_RxPduConfigType rx = SecOC_Configuration.SecOCRxPdus[0];
    PduInfoType info;

    setup();
    /* A freshness value of five bytes is impossible. */
    tx.SecOCFreshnessValueLength = 5U;
    config.SecOCTxPdus = &tx;
    SecOC_Init(&config);
    expect_error(SECOC_E_INIT_FAILED);
    SecOC_MainFunction();
    expect_error(SECOC_E_UNINIT);

    /* An odd authenticator length is impossible. */
    tx.SecOCFreshnessValueLength = 2U;
    rx.SecOCAuthInfoLength = 7U;
    config.SecOCRxPdus = &rx;
    SecOC_Init(&config);
    expect_error(SECOC_E_INIT_FAILED);

    /* The same identifier for the authentic and the secured I-PDU is a duplicate key. */
    rx.SecOCAuthInfoLength = 8U;
    tx.SecOCSecuredTxPduId = SECOC_TX_PDU_SENSOR;
    SecOC_Init(&config);
    expect_error(SECOC_E_INIT_FAILED);

    /* A payload that does not fit the transmit buffer. */
    tx.SecOCSecuredTxPduId = SECOC_SECURED_PDU_SENSOR;
    tx.SecOCAuthPduMaxLength = 20U;
    SecOC_Init(&config);
    expect_error(SECOC_E_INIT_FAILED);

    /* The valid copy is accepted. */
    tx.SecOCAuthPduMaxLength = 8U;
    SecOC_Init(&config);
    info.SduDataPtr = (unsigned char *)Payload;
    info.SduLength = (PduLengthType)sizeof(Payload);
    CHECK(SecOC_IfTransmit(SECOC_TX_PDU_SENSOR, &info) == E_OK);

    SecOC_Init(NULL_PTR);
    expect_error(SECOC_E_PARAM_POINTER);
}

TEST_LIST(SecOC,
    TEST_ENTRY(transmit_builds_the_secured_pdu),
    TEST_ENTRY(receive_verifies_and_forwards_the_authentic_pdu),
    TEST_ENTRY(replay_tamper_and_other_key_are_rejected),
    TEST_ENTRY(second_frame_before_the_verification_is_dropped),
    TEST_ENTRY(malformed_frames_fail_without_a_verification),
    TEST_ENTRY(services_report_development_errors),
    TEST_ENTRY(configuration_rules_are_checked_at_init));
