/**
 * @file test_dcm.c
 * @module Dcm
 * @brief Host unit tests of the diagnostic manager on the real CAN chain.
 * @description
 *   Requests are injected as CAN frames into the host driver and travel
 *   through CanIf, PduR and CanTp to the manager; the answers are read
 *   back as CAN frames from the host driver. The application callbacks
 *   are those of Dcm_Cbk_Stub.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include <string.h>
#include "harness.h"
#include "CanTp.h"
#include "CanTp_Cfg.h"
#include "Can_Cfg.h"
#include "CanIf.h"
#include "CanIf_Cfg.h"
#include "PduR.h"
#include "PduR_Cfg.h"
#include "Can_Host.h"
#include "Dcm.h"
#include "Dcm_Cfg.h"
#include "Dcm_Cbk.h"
#include "Dcm_Cbk_Stub.h"
#include "Dem.h"
#include "Dem_Cfg.h"
#include "Det.h"
#include "Fls.h"
#include "Crypto.h"
#include "Crypto_Sw.h"
#include "Fbl.h"
#include "SecCert.h"
#include "Dcm_Internal.h"

#define RX_PHYS          (0x7E1U)
#define RX_FUNC          (0x7DFU)
#define TX_PHYS          (0x7E8U)

/* Identifier of the diagnostic application on the bus. */
#define APP_CAN_ID       (0x1AU)

/**
 * @brief Bring the whole chain up in its initial state.
 */
static void setup(void)
{
    Can_Host_Reset();
    Can_Host_Start();
    CanIf_Init(&CanIf_Configuration);
    PduR_Init(&PduR_Configuration);
    (void)CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED);
    CanTp_Init(&CanTp_Configuration);
    Dcm_Cbk_Stub_Reset();
    Det_Clear();
    (void)Dem_Init(&Dem_Configuration);
    (void)Dem_SetEventStatus(DEM_EVENT_SENSOR_OPEN, DEM_EVENT_STATUS_FAILED);
    Dcm_Init(&Dcm_Configuration);
}

/**
 * @brief Run the chain for a number of ten-millisecond cycles.
 * @param[in] cycles Number of cycles.
 */
static void run(unsigned int cycles)
{
    unsigned int cycle;

    for (cycle = 0U; cycle < cycles; cycle++)
    {
        Can_Host_Process();
        CanTp_MainFunction();
        Dcm_MainFunction();
    }
}

/**
 * @brief Send a request and let the chain answer.
 * @param[in] canId Identifier the request arrives on.
 * @param[in] bytes Request bytes.
 * @param[in] length Number of bytes.
 */
static void request(unsigned int canId, const unsigned char * bytes, unsigned int length)
{
    unsigned char frame[8];
    unsigned int index;

    /* Single frame of the transport protocol: length first, then the request. */
    frame[0] = (unsigned char)length;
    for (index = 0U; index < length; index++)
    {
        frame[index + 1U] = bytes[index];
    }
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, canId, frame, length + 1U);
    run(3U);
}

/**
 * @brief Number of answer frames on the bus.
 * @return Number of frames with the diagnostic answer identifier.
 */
static unsigned int answerCount(void)
{
    unsigned int count = 0U;
    unsigned int index;

    for (index = 0U; index < Can_Host_FrameCount(); index++)
    {
        if (Can_Host_GetFrame(index)->CanId == TX_PHYS)
        {
            count++;
        }
    }
    return count;
}

/**
 * @brief The latest answer frame, or an invalid frame when there is none.
 * @return Pointer to the frame.
 */
static const Can_Host_Frame * answer(void)
{
    const Can_Host_Frame * latest = NULL;
    unsigned int index;

    for (index = 0U; index < Can_Host_FrameCount(); index++)
    {
        if (Can_Host_GetFrame(index)->CanId == TX_PHYS)
        {
            latest = Can_Host_GetFrame(index);
        }
    }
    return (latest != NULL) ? latest : Can_Host_GetFrame(0U);
}

/**
 * @brief Check that the answer is the given bytes.
 * @param[in] expected Expected bytes.
 * @param[in] length Number of bytes.
 */
static void checkAnswer(const unsigned char * expected, unsigned int length)
{
    const Can_Host_Frame * frame = answer();

    CHECK(frame->Valid != 0U);
    /* The frame carries the single frame header of the transport protocol first. */
    CHECK(frame->Length >= (length + 1U));
    CHECK(frame->Data[0] == (unsigned char)length);
    CHECK(memcmp(&frame->Data[1], expected, length) == 0);
}

TEST_CASE(service_before_init_reports_uninit)
{
    PduInfoType info;
    PduLengthType available = 0U;
    Det_ErrorType error;
    uint8 data[4];

    Can_Host_Reset();
    Can_Host_Start();
    Det_Clear();
    info.SduDataPtr = data;
    info.SduLength = 2U;
    CHECK(Dcm_StartOfReception(DCM_RX_SDU_DIAG_REQUEST_PHYSICAL, &info, TP_DATACONF, &available) == BUFREQ_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == DCM_MODULE_ID);
    CHECK(error.ErrorId == DCM_E_UNINIT);
}

TEST_CASE(buffer_busy_during_reception)
{
    PduInfoType info;
    PduLengthType available = 0U;
    uint8 data[4];

    setup();
    info.SduDataPtr = data;
    info.SduLength = 2U;
    {
        const unsigned char frame[3] = {0x02U, 0x3EU, 0x00U};
        Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, RX_PHYS, frame, 3U);
    }
    Can_Host_Process();
    CanTp_MainFunction();
    /* The request is complete and waits for Dcm_MainFunction: the buffer is taken. */
    CHECK(Dcm_StartOfReception(DCM_RX_SDU_DIAG_REQUEST_PHYSICAL, &info, TP_DATACONF, &available) == BUFREQ_BUSY);
    Dcm_MainFunction();
    /* The answer is being transmitted: still taken. */
    CHECK(Dcm_StartOfReception(DCM_RX_SDU_DIAG_REQUEST_PHYSICAL, &info, TP_DATACONF, &available) == BUFREQ_BUSY);
}

TEST_CASE(request_is_processed_after_reception)
{
    const unsigned char tester[2] = {0x3EU, 0x00U};
    const unsigned char expected[2] = {0x7EU, 0x00U};

    setup();
    request(RX_PHYS, tester, 2U);
    CHECK(answerCount() == 1U);
    checkAnswer(expected, 2U);
}

TEST_CASE(answer_is_sent_within_p2)
{

    setup();
    {
        const unsigned char frame[3] = {0x02U, 0x3EU, 0x00U};
        Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, RX_PHYS, frame, 3U);
    }
    Can_Host_Process();
    CanTp_MainFunction();
    CHECK(answerCount() == 0U);
    /* One cycle of the manager and one of the transport layer: the answer is on the bus. */
    Dcm_MainFunction();
    CanTp_MainFunction();
    Can_Host_Process();
    CHECK(answerCount() == 1U);
}

TEST_CASE(confirmation_releases_tx_buffer)
{
    const unsigned char tester[2] = {0x3EU, 0x00U};
    const unsigned char second[2] = {0x10U, 0x03U};
    const unsigned char expected[6] = {0x50U, 0x03U, 0x00U, 0x32U, 0x01U, 0xF4U};

    setup();
    request(RX_PHYS, tester, 2U);
    CHECK(answerCount() == 1U);
    request(RX_PHYS, second, 2U);
    CHECK(answerCount() == 2U);
    checkAnswer(expected, 6U);
}

TEST_CASE(unknown_service_is_rejected)
{
    const unsigned char tester[2] = {0x3FU, 0x00U};
    const unsigned char expected[3] = {0x7FU, 0x3FU, 0x11U};

    setup();
    request(RX_PHYS, tester, 2U);
    checkAnswer(expected, 3U);
}

TEST_CASE(service_in_wrong_session_is_rejected)
{
    /* 0x34 is only available in the programming session. */
    const unsigned char download[6] = {0x34U, 0x00U, 0x00U, 0x00U, 0x00U, 0x10U};
    const unsigned char expected[3] = {0x7FU, 0x34U, 0x7EU};

    setup();
    request(RX_PHYS, download, 6U);
    checkAnswer(expected, 3U);
}

TEST_CASE(service_without_security_is_rejected)
{
    const unsigned char tester[3] = {0x22U, 0x02U, 0x03U};
    const unsigned char expected[3] = {0x7FU, 0x22U, 0x33U};

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 3U);
}

TEST_CASE(wrong_length_is_rejected)
{
    const unsigned char tester[2] = {0x14U, 0xFFU};
    const unsigned char expected[3] = {0x7FU, 0x14U, 0x13U};

    setup();
    request(RX_PHYS, tester, 2U);
    checkAnswer(expected, 3U);
}

TEST_CASE(diagnostic_session_control_switches_sessions)
{
    const unsigned char tester[2] = {0x10U, 0x03U};
    const unsigned char expected[6] = {0x50U, 0x03U, 0x00U, 0x32U, 0x01U, 0xF4U};

    setup();
    request(RX_PHYS, tester, 2U);
    checkAnswer(expected, 6U);
    CHECK(Dcm_GetActiveSession() == DCM_SESSION_EXTENDED);
    /* Init enters the default session, the request the extended one. */
    CHECK(Dcm_Cbk_Stub_SessionRecordCount() == 2U);
    CHECK(Dcm_Cbk_Stub_SessionRecord(0) == DCM_SESSION_DEFAULT);
    CHECK(Dcm_Cbk_Stub_SessionRecord(1) == DCM_SESSION_EXTENDED);
}

TEST_CASE(ecu_reset_calls_callback_after_answer)
{
    const unsigned char expected[2] = {0x51U, 0x01U};

    setup();
    {
        const unsigned char frame[3] = {0x02U, 0x11U, 0x01U};
        Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, RX_PHYS, frame, 3U);
    }
    Can_Host_Process();
    CanTp_MainFunction();
    Dcm_MainFunction();
    /* The answer is not on the bus yet: the reset must wait for its confirmation. */
    CHECK(Dcm_Cbk_Stub_ResetCount() == 0U);
    CanTp_MainFunction();
    Can_Host_Process();
    run(2U);
    checkAnswer(expected, 2U);
    CHECK(Dcm_Cbk_Stub_ResetCount() == 1U);
    CHECK(Dcm_Cbk_Stub_LastReset() == DCM_RESET_HARD_RESET);
}

TEST_CASE(security_access_unlocks_level)
{
    const unsigned char seedRequest[2] = {0x27U, 0x01U};
    const unsigned char seedExpected[6] = {0x67U, 0x01U, 0x11U, 0x22U, 0x33U, 0x44U};
    const unsigned char keyRequest[6] = {0x27U, 0x02U, 0xA5U, 0x5AU, 0xA5U, 0x5AU};
    const unsigned char keyExpected[2] = {0x67U, 0x02U};

    setup();
    request(RX_PHYS, seedRequest, 2U);
    checkAnswer(seedExpected, 6U);
    CHECK(Dcm_GetSecurityLevel() == 0U);
    request(RX_PHYS, keyRequest, 6U);
    checkAnswer(keyExpected, 2U);
    CHECK(Dcm_GetSecurityLevel() == 1U);
}

TEST_CASE(wrong_key_is_rejected)
{
    const unsigned char seedRequest[2] = {0x27U, 0x01U};
    const unsigned char wrongKey[6] = {0x27U, 0x02U, 0x00U, 0x00U, 0x00U, 0x00U};
    const unsigned char expectedLocked[3] = {0x7FU, 0x27U, 0x36U};
    unsigned int attempt;

    setup();
    for (attempt = 0U; attempt < 3U; attempt++)
    {
        request(RX_PHYS, seedRequest, 2U);
        request(RX_PHYS, wrongKey, 6U);
    }
    /* The third wrong key locks the level: the last answer is exceededNumberOfAttempts. */
    checkAnswer(expectedLocked, 3U);
    CHECK(Dcm_GetSecurityLevel() == 0U);
    request(RX_PHYS, seedRequest, 2U);
    checkAnswer(expectedLocked, 3U);
}

TEST_CASE(read_data_by_id_calls_callback)
{
    const unsigned char tester[3] = {0x22U, 0xF1U, 0x90U};
    const unsigned char expected[7] = {0x62U, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U, 0x04U};

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 7U);
}

TEST_CASE(unknown_did_is_rejected)
{
    const unsigned char tester[3] = {0x22U, 0xF1U, 0x91U};
    const unsigned char expected[3] = {0x7FU, 0x22U, 0x31U};

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 3U);
}

TEST_CASE(tester_present_with_suppressed_answer)
{
    const unsigned char tester[2] = {0x3EU, 0x80U};

    setup();
    request(RX_PHYS, tester, 2U);
    CHECK(answerCount() == 0U);
    /* The suppressed request still kept the session alive. */
    request(RX_PHYS, tester, 2U);
    CHECK(answerCount() == 0U);
}

TEST_CASE(clear_diagnostic_information_calls_dem)
{
    const unsigned char tester[4] = {0x14U, 0xFFU, 0xFFU, 0xFFU};
    const unsigned char expected[1] = {0x54U};
    const unsigned char refused[3] = {0x7FU, 0x14U, 0x31U};

    setup();
    request(RX_PHYS, tester, 4U);
    checkAnswer(expected, 1U);
    CHECK(Dcm_Cbk_Stub_LastClearGroup() == 0xFFFFFFUL);
    Dcm_Cbk_Stub_RefuseClear(1);
    request(RX_PHYS, tester, 4U);
    checkAnswer(refused, 3U);
}

TEST_CASE(functional_request_answers_only_session_control)
{
    const unsigned char read[3] = {0x22U, 0xF1U, 0x90U};
    const unsigned char extended[2] = {0x10U, 0x03U};
    const unsigned char expected[6] = {0x50U, 0x03U, 0x00U, 0x32U, 0x01U, 0xF4U};

    setup();
    request(RX_FUNC, read, 3U);
    CHECK(answerCount() == 0U);
    request(RX_FUNC, extended, 2U);
    CHECK(answerCount() == 1U);
    checkAnswer(expected, 6U);
}

TEST_CASE(s3_returns_to_default_session)
{
    const unsigned char extended[2] = {0x10U, 0x03U};

    setup();
    request(RX_PHYS, extended, 2U);
    CHECK(Dcm_GetActiveSession() == DCM_SESSION_EXTENDED);
    /* S3 is five seconds; one cycle is ten milliseconds. */
    run(501U);
    CHECK(Dcm_GetActiveSession() == DCM_SESSION_DEFAULT);
    CHECK(Dcm_Cbk_Stub_SessionRecord(Dcm_Cbk_Stub_SessionRecordCount() - 1U) == DCM_SESSION_DEFAULT);
}

TEST_CASE(invalid_id_reports_development_error)
{
    PduInfoType info;
    PduLengthType available = 0U;
    Det_ErrorType error;
    uint8 data[4];

    setup();
    info.SduDataPtr = data;
    info.SduLength = 2U;
    CHECK(Dcm_StartOfReception(99U, &info, TP_DATACONF, &available) == BUFREQ_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == DCM_E_INVALID_ID);
}

/**
 * @brief Enter the extended session and unlock level 1.
 */
static void unlockExtended(void)
{
    const unsigned char session[2] = {0x10U, 0x03U};
    const unsigned char seedRequest[2] = {0x27U, 0x01U};
    const unsigned char keyRequest[6] = {0x27U, 0x02U, 0xA5U, 0x5AU, 0xA5U, 0x5AU};

    request(RX_PHYS, session, 2U);
    request(RX_PHYS, seedRequest, 2U);
    request(RX_PHYS, keyRequest, 6U);
    CHECK(Dcm_GetSecurityLevel() == 1U);
}

TEST_CASE(write_data_by_id_calls_callback)
{
    const unsigned char tester[5] = {0x2EU, 0x02U, 0x03U, 0x0AU, 0x0BU};
    const unsigned char expected[3] = {0x6EU, 0x02U, 0x03U};
    unsigned char written[8];

    setup();
    unlockExtended();
    request(RX_PHYS, tester, 5U);
    checkAnswer(expected, 3U);
    CHECK(Dcm_Cbk_Stub_LastWrite(written, 8U) == 2U);
    CHECK(written[0] == 0x0AU);
    CHECK(written[1] == 0x0BU);
}

TEST_CASE(write_read_only_did_is_rejected)
{
    const unsigned char tester[4] = {0x2EU, 0xF1U, 0x90U, 0x01U};
    const unsigned char expected[3] = {0x7FU, 0x2EU, 0x31U};
    unsigned char written[8];

    setup();
    request(RX_PHYS, tester, 4U);
    checkAnswer(expected, 3U);
    CHECK(Dcm_Cbk_Stub_LastWrite(written, 8U) == 0U);
}

TEST_CASE(write_without_security_is_rejected)
{
    const unsigned char tester[4] = {0x2EU, 0x02U, 0x03U, 0x01U};
    const unsigned char expected[3] = {0x7FU, 0x2EU, 0x33U};

    setup();
    request(RX_PHYS, tester, 4U);
    checkAnswer(expected, 3U);
}

TEST_CASE(write_refused_by_callback_is_rejected)
{
    const unsigned char tester[4] = {0x2EU, 0x02U, 0x03U, 0x01U};
    const unsigned char expected[3] = {0x7FU, 0x2EU, 0x22U};

    setup();
    unlockExtended();
    Dcm_Cbk_Stub_RefuseWrite(1);
    request(RX_PHYS, tester, 4U);
    checkAnswer(expected, 3U);
}

TEST_CASE(communication_control_calls_callback)
{
    const unsigned char tester[3] = {0x28U, 0x01U, 0x03U};
    const unsigned char expected[2] = {0x68U, 0x01U};
    uint8 type = 0U;

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 2U);
    CHECK(Dcm_Cbk_Stub_LastCommunicationControl(&type) == DCM_COMMUNICATION_ENABLE_RX_ONLY);
    CHECK(type == DCM_COMMUNICATION_TYPE_NORMAL_AND_NETWORK_MANAGEMENT);
}

TEST_CASE(communication_control_refused_by_callback)
{
    const unsigned char tester[3] = {0x28U, 0x03U, 0x01U};
    const unsigned char expected[3] = {0x7FU, 0x28U, 0x22U};

    setup();
    Dcm_Cbk_Stub_RefuseCommunicationControl(1);
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 3U);
}

TEST_CASE(communication_control_with_unknown_type_is_rejected)
{
    const unsigned char tester[3] = {0x28U, 0x00U, 0x04U};
    const unsigned char expected[3] = {0x7FU, 0x28U, 0x31U};

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 3U);
}

TEST_CASE(communication_control_answer_may_be_suppressed)
{
    const unsigned char tester[3] = {0x28U, 0x80U, 0x01U};

    setup();
    request(RX_PHYS, tester, 3U);
    CHECK(answerCount() == 0U);
}

TEST_CASE(read_dtc_information_counts_by_status_mask)
{
    const unsigned char tester[3] = {0x19U, 0x01U, 0x01U};
    const unsigned char expected[5] = {0x59U, 0x01U, 0x7FU, 0x00U, 0x01U};

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 5U);
}

TEST_CASE(read_dtc_information_lists_by_status_mask)
{
    const unsigned char tester[3] = {0x19U, 0x02U, 0x01U};
    /* Availability 0x7F: the five failure bits and the two untested bits. */
    const unsigned char expected[7] = {0x59U, 0x02U, 0x7FU, 0x12U, 0x34U, 0x57U, 0x2FU};

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 7U);
}

TEST_CASE(read_dtc_information_with_unknown_sub_function_is_rejected)
{
    const unsigned char tester[3] = {0x19U, 0x04U, 0x01U};
    const unsigned char expected[3] = {0x7FU, 0x19U, 0x12U};

    setup();
    request(RX_PHYS, tester, 3U);
    checkAnswer(expected, 3U);
}

TEST_CASE(routine_control_starts_routine)
{
    const unsigned char tester[5] = {0x31U, 0x01U, 0x03U, 0x01U, 0x7FU};
    const unsigned char expected[4] = {0x71U, 0x01U, 0x03U, 0x01U};
    const uint8 * options = NULL;
    uint32 length = 0U;

    setup();
    request(RX_PHYS, tester, 5U);
    checkAnswer(expected, 4U);
    CHECK(Dcm_Cbk_Stub_LastRoutineControl(&options, &length) == DCM_ROUTINE_START);
    CHECK(length == 1U);
    CHECK(options[0] == 0x7FU);
}

TEST_CASE(routine_control_returns_results)
{
    const unsigned char tester[4] = {0x31U, 0x03U, 0x03U, 0x01U};
    const unsigned char expected[6] = {0x71U, 0x03U, 0x03U, 0x01U, 0x11U, 0x22U};

    setup();
    request(RX_PHYS, tester, 4U);
    checkAnswer(expected, 6U);
}

TEST_CASE(routine_control_of_unknown_routine_is_rejected)
{
    const unsigned char tester[4] = {0x31U, 0x01U, 0x09U, 0x99U};
    const unsigned char expected[3] = {0x7FU, 0x31U, 0x31U};

    setup();
    request(RX_PHYS, tester, 4U);
    checkAnswer(expected, 3U);
}

TEST_CASE(io_control_calls_callback)
{
    const unsigned char tester[5] = {0x2FU, 0x02U, 0x03U, 0x02U, 0x55U};
    const unsigned char expected[4] = {0x6FU, 0x02U, 0x03U, 0x02U};
    uint16 did = 0U;
    const uint8 * state = NULL;
    uint32 length = 0U;

    setup();
    unlockExtended();
    request(RX_PHYS, tester, 5U);
    checkAnswer(expected, 4U);
    CHECK(Dcm_Cbk_Stub_LastIoControl(&did, &state, &length) == DCM_IO_CONTROL_FREEZE_CURRENT_STATE);
    CHECK(did == DCM_CBK_STUB_DID_SECRET);
    CHECK(length == 1U);
    CHECK(state[0] == 0x55U);
}

TEST_CASE(io_control_with_unknown_parameter_is_rejected)
{
    const unsigned char tester[4] = {0x2FU, 0x02U, 0x03U, 0x04U};
    const unsigned char expected[3] = {0x7FU, 0x2FU, 0x31U};

    setup();
    unlockExtended();
    request(RX_PHYS, tester, 4U);
    checkAnswer(expected, 3U);
}

/* ---- Secure download (0x34, 0x36, 0x37) ---- */

/* Crypto slots of the test: the CMAC key of the blocks, the ECDSA pair of the image. */
#define DL_KEY_CMAC                  (3U)
#define DL_KEY_PUBLIC               (1U)
#define DL_KEY_PRIVATE              (2U)
/* The application slot of the boot loader: address 0 of the flash. */
#define DL_ADDRESS                  (0U)
/* A complete boot loader image: 64-byte header, 8-byte payload, 64-byte signature. */
#define DL_PAYLOAD                   (8U)
#define DL_LENGTH                   (FBL_HEADER_SIZE + DL_PAYLOAD + FBL_SIGNATURE_SIZE)
/* Data bytes per block: a multiple of the page of the flash. */
#define DL_BLOCK                    (8U)
/* Largest data part of a block: the 128-byte physical receive buffer less counter and 8-byte MAC. */
#define DL_MAX_BLOCK                (118U)

static const unsigned char CmacKey[16] =
{
    0x00U, 0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U, 0x09U, 0x0AU, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU
};
/* RFC 6979 A.2.5 key pair (the same bytes as test_crypto.c). */
static const unsigned char EcdsaPublic[64] =
{
    0x60U, 0xFEU, 0xD4U, 0xBAU, 0x25U, 0x5AU, 0x9DU, 0x31U, 0xC9U, 0x61U, 0xEBU, 0x74U, 0xC6U, 0x35U, 0x6DU, 0x68U,
    0xC0U, 0x49U, 0xB8U, 0x92U, 0x3BU, 0x61U, 0xFAU, 0x6CU, 0xE6U, 0x69U, 0x62U, 0x2EU, 0x60U, 0xF2U, 0x9FU, 0xB6U,
    0x79U, 0x03U, 0xFEU, 0x10U, 0x08U, 0xB8U, 0xBCU, 0x99U, 0xA4U, 0x1AU, 0xE9U, 0xE9U, 0x56U, 0x28U, 0xBCU, 0x64U,
    0xF2U, 0xF1U, 0xB2U, 0x0CU, 0x2DU, 0x7EU, 0x9FU, 0x51U, 0x77U, 0xA3U, 0xC2U, 0x94U, 0xD4U, 0x46U, 0x22U, 0x99U
};
static const unsigned char EcdsaPrivate[32] =
{
    0xC9U, 0xAFU, 0xA9U, 0xD8U, 0x45U, 0xBAU, 0x75U, 0x16U, 0x6BU, 0x5CU, 0x21U, 0x57U, 0x67U, 0xB1U, 0xD6U, 0x93U,
    0x4EU, 0x50U, 0xC3U, 0xDBU, 0x36U, 0xE8U, 0x9BU, 0x12U, 0x7BU, 0x8AU, 0x62U, 0x2BU, 0x12U, 0x0FU, 0x67U, 0x21U
};
static const unsigned char Block[DL_BLOCK] = {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U};

/* The boot loader configuration and the flash of test_fbl.c. */
extern const Fbl_ConfigType Fbl_Configuration;
extern const Fls_ConfigType Flash;

/**
 * @brief Bring the flash, the crypto service, the keys and the boot loader up.
 */
static void setupDownload(void)
{
    setup();
    Dcm_Cbk_Stub_RefuseDownload(0);
    Dcm_Cbk_Stub_RefuseTransfer(0);
    Dcm_Cbk_Stub_RefuseExit(0);
    CHECK(Fls_Init(&Flash) == E_OK);
    CHECK(Crypto_Init(&Crypto_Sw_Engine) == E_OK);
    CHECK(Crypto_KeyImport(DL_KEY_CMAC, CmacKey, 16U, (uint8)(CRYPTO_KEY_USAGE_MAC_GENERATE | CRYPTO_KEY_USAGE_MAC_VERIFY)) == E_OK);
    CHECK(Crypto_KeyImport(DL_KEY_PUBLIC, EcdsaPublic, 64U, CRYPTO_KEY_USAGE_SIGNATURE_VERIFY) == E_OK);
    CHECK(Crypto_KeyImport(DL_KEY_PRIVATE, EcdsaPrivate, 32U, CRYPTO_KEY_USAGE_SIGNATURE_GENERATE) == E_OK);
    CHECK(Fbl_Init(&Fbl_Configuration) == E_OK);
}

/**
 * @brief Hand one request to the service layer.
 * @return The negative response code, 0 for a positive response.
 */
static uint8 dsp(const unsigned char * request, unsigned int length, unsigned char * response, uint32 * responseLength)
{
    return Dcm_DspProcessRequest(request, (uint32)length, STD_FALSE, response, responseLength, 64U);
}

/**
 * @brief Programming session and security level 1.
 */
static void enterProgramming(void)
{
    static const unsigned char programming[2] = {0x10U, 0x02U};
    static const unsigned char seed[2] = {0x27U, 0x01U};
    static const unsigned char key[6] = {0x27U, 0x02U, 0xA5U, 0x5AU, 0xA5U, 0x5AU};
    unsigned char response[64];
    uint32 responseLength;

    CHECK(dsp(programming, 2U, response, &responseLength) == 0U);
    CHECK(dsp(seed, 2U, response, &responseLength) == 0U);
    CHECK(dsp(key, 6U, response, &responseLength) == 0U);
}

/**
 * @brief Send 0x34 for a range with four-byte address and size.
 * @param[out] maxBlock Largest data part of a block the answer announced.
 * @return The negative response code, 0 for a positive response.
 */
static uint8 requestDownload(uint32 address, uint32 size, unsigned char * maxBlock)
{
    unsigned char request[12] = {0x34U, 0x00U, 0x00U, 0x44U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
    unsigned char response[64];
    uint32 responseLength;
    uint8 nrc;

    request[4] = (unsigned char)(address >> 24);
    request[5] = (unsigned char)(address >> 16);
    request[6] = (unsigned char)(address >> 8);
    request[7] = (unsigned char)address;
    request[8] = (unsigned char)(size >> 24);
    request[9] = (unsigned char)(size >> 16);
    request[10] = (unsigned char)(size >> 8);
    request[11] = (unsigned char)size;
    nrc = dsp(request, 12U, response, &responseLength);
    if (nrc == 0U)
    {
        CHECK(response[0] == 0x74U);
        /* One byte carries the length: the high nibble of the format says so. */
        CHECK(response[1] == 0x10U);
        CHECK(responseLength == 3U);
        *maxBlock = response[2];
    }
    return nrc;
}

/**
 * @brief Append the proof of one block after its data: the truncated
 *        AES-CMAC or the ECDSA signature of SHA-256(address, counter, data).
 * @param[in,out] request The 0x36 request; the proof is appended.
 * @param[in] dataLength Number of data bytes in the request.
 * @param[in] corrupt Non-zero to flip the last byte of the proof.
 * @return Number of proof bytes.
 */
static unsigned int protectBlock(unsigned char * request, unsigned int dataLength, int corrupt)
{
    unsigned char digest[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char address[4];
    const uint32 target = Dcm_DownloadAddress + Dcm_DownloadTransferred;
    uint8 tagLength = 8U;
    unsigned int proofLength;

    address[0] = (unsigned char)(target >> 24);
    address[1] = (unsigned char)(target >> 16);
    address[2] = (unsigned char)(target >> 8);
    address[3] = (unsigned char)target;
    CHECK(Crypto_HashStart() == E_OK);
    CHECK(Crypto_HashUpdate(address, 4U) == E_OK);
    CHECK(Crypto_HashUpdate(&request[1], 1U) == E_OK);
    CHECK(Crypto_HashUpdate(&request[2], (uint16)dataLength) == E_OK);
    CHECK(Crypto_HashFinish(digest) == E_OK);
    if (Dcm_DslConfig()->DcmDownloadProtection == DCM_DOWNLOAD_PROTECTION_CMAC)
    {
        CHECK(Crypto_AesCmac(DL_KEY_CMAC, digest, CRYPTO_SHA256_DIGEST_SIZE, &request[2U + dataLength], &tagLength,
                             STD_TRUE) == E_OK);
        proofLength = tagLength;
    }
    else
    {
        CHECK(Crypto_EcdsaSign(DL_KEY_PRIVATE, digest, &request[2U + dataLength]) == E_OK);
        proofLength = FBL_SIGNATURE_SIZE;
    }
    if (corrupt != 0)
    {
        request[2U + dataLength + proofLength - 1U] ^= 0xFFU;
    }
    return proofLength;
}

/**
 * @brief Send one 0x36 request.
 * @param[in] counter Block sequence counter of the request.
 * @param[in] data Block bytes.
 * @param[in] length Number of bytes, 0 for a request without data.
 * @param[in] corrupt Non-zero to flip the last byte of the proof.
 * @return The negative response code, 0 for a positive response.
 */
static uint8 transferBlock(unsigned char counter, const unsigned char * data, unsigned int length, int corrupt)
{
    unsigned char request[DL_MAX_BLOCK + 64U];
    unsigned char response[8];
    uint32 responseLength;
    unsigned int requestLength = 2U + length;

    request[0] = 0x36U;
    request[1] = counter;
    if (length > 0U)
    {
        (void)memcpy(&request[2], data, length);
        requestLength += protectBlock(request, length, corrupt);
    }
    return dsp(request, requestLength, response, &responseLength);
}

/**
 * @brief Send 0x37.
 * @return The negative response code, 0 for a positive response.
 */
static uint8 exitTransfer(void)
{
    static const unsigned char request[2] = {0x37U, 0x00U};
    unsigned char response[8];
    uint32 responseLength;

    return dsp(request, 2U, response, &responseLength);
}

/**
 * @brief Build a signed boot loader image: header, payload, signature.
 * @param[out] image Buffer of DL_LENGTH bytes.
 */
static void buildImage(unsigned char * image)
{
    unsigned char digest[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned int index;

    (void)memset(image, 0, DL_LENGTH);
    (void)memcpy(image, "CHASIMG", 7U);
    image[8] = 0x01U;                 /* Format version 1. */
    image[10] = (unsigned char)FBL_HEADER_SIZE;
    image[12] = (unsigned char)(FBL_HEADER_SIZE + DL_PAYLOAD); /* Length: header and payload. */
    image[16] = 0x01U;                 /* Security version 1. */
    image[20] = 0x01U;                 /* Complete. */
    for (index = 0U; index < DL_PAYLOAD; index++)
    {
        image[FBL_HEADER_SIZE + index] = (unsigned char)(index + 1U);
    }
    CHECK(Crypto_Sha256(image, (uint16)(FBL_HEADER_SIZE + DL_PAYLOAD), digest) == E_OK);
    CHECK(Crypto_EcdsaSign(DL_KEY_PRIVATE, digest, &image[FBL_HEADER_SIZE + DL_PAYLOAD]) == E_OK);
}

TEST_CASE(download_writes_a_signed_image_that_secure_boot_accepts)
{
    unsigned char image[DL_LENGTH];
    unsigned char maxBlock = 0U;
    unsigned int offset;
    unsigned char counter = 1U;

    setupDownload();
    buildImage(image);
    enterProgramming();
    CHECK(requestDownload(DL_ADDRESS, DL_LENGTH, &maxBlock) == 0U);
    CHECK(maxBlock == DL_MAX_BLOCK);
    CHECK(Dcm_DownloadMaxBlockSize == DL_MAX_BLOCK);
    for (offset = 0U; offset < DL_LENGTH; offset += DL_BLOCK)
    {
        CHECK(transferBlock(counter, &image[offset], DL_BLOCK, 0) == 0U);
        counter++;
    }
    CHECK(Dcm_DownloadTransferred == DL_LENGTH);
    CHECK(Dcm_Cbk_Stub_DownloadWritten() == DL_LENGTH);
    CHECK(exitTransfer() == 0U);
    CHECK(Dcm_DownloadActive == 0U);
    /* The image went through the diagnostic stack and the boot loader accepts it. */
    CHECK(Fbl_VerifyImage(0U) == E_OK);
}

TEST_CASE(download_refuses_a_block_with_a_wrong_mac_and_tolerates_a_retry)
{
    unsigned char maxBlock;

    setupDownload();
    enterProgramming();
    CHECK(requestDownload(DL_ADDRESS, 2U * DL_BLOCK, &maxBlock) == 0U);
    CHECK(transferBlock(1U, Block, DL_BLOCK, 1) == DCM_NRC_SECURITY_ACCESS_DENIED);
    CHECK(Dcm_DownloadTransferred == 0U);
    CHECK(Dcm_Cbk_Stub_DownloadWritten() == 0U);
    /* The tester repeats the block with its proof intact. */
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == 0U);
    CHECK(transferBlock(2U, Block, DL_BLOCK, 0) == 0U);
    /* A block that was already written is a replay: the counter moved on. */
    CHECK(transferBlock(2U, Block, DL_BLOCK, 0) == DCM_NRC_WRONG_BLOCK_SEQUENCE_COUNTER);
    CHECK(Dcm_Cbk_Stub_DownloadWritten() == (2U * DL_BLOCK));
}

TEST_CASE(download_blocks_follow_the_sequence)
{
    unsigned char maxBlock;

    setupDownload();
    enterProgramming();
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    CHECK(exitTransfer() == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    CHECK(requestDownload(DL_ADDRESS, DL_BLOCK, &maxBlock) == 0U);
    CHECK(transferBlock(5U, Block, DL_BLOCK, 0) == DCM_NRC_WRONG_BLOCK_SEQUENCE_COUNTER);
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == 0U);
    /* More data than announced, and a block without data. */
    CHECK(transferBlock(2U, Block, DL_BLOCK, 0) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    CHECK(transferBlock(2U, Block, 0U, 0) == DCM_NRC_INCORRECT_MESSAGE_LENGTH);
    /* A larger range takes the blocks in order. */
    CHECK(requestDownload(DL_ADDRESS, 64U, &maxBlock) == 0U);
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == 0U);
    CHECK(transferBlock(2U, Block, DL_BLOCK, 0) == 0U);
    CHECK(transferBlock(3U, Block, DL_BLOCK, 0) == 0U);
    CHECK(Dcm_DownloadTransferred == (3U * DL_BLOCK));
}

TEST_CASE(transfer_exit_requires_every_announced_byte)
{
    unsigned char maxBlock;

    setupDownload();
    enterProgramming();
    CHECK(requestDownload(DL_ADDRESS, 2U * DL_BLOCK, &maxBlock) == 0U);
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == 0U);
    CHECK(exitTransfer() == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    /* The download stays open: the next block continues it. */
    CHECK(transferBlock(2U, Block, DL_BLOCK, 0) == 0U);
    Dcm_Cbk_Stub_RefuseExit(1);
    CHECK(exitTransfer() == DCM_NRC_GENERAL_PROGRAMMING_FAILURE);
    Dcm_Cbk_Stub_RefuseExit(0);
    CHECK(exitTransfer() == 0U);
    /* Once the download ended, nothing continues it. */
    CHECK(transferBlock(3U, Block, DL_BLOCK, 0) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    CHECK(exitTransfer() == DCM_NRC_REQUEST_SEQUENCE_ERROR);
}

TEST_CASE(request_download_rejects_what_it_can_not_do)
{
    static const unsigned char programming[2] = {0x10U, 0x02U};
    unsigned char request[12] = {0x34U, 0x00U, 0x00U, 0x44U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 16U};
    unsigned char response[64];
    unsigned char maxBlock;
    uint32 responseLength;

    setupDownload();
    /* Only the programming session has the service. */
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_SERVICE_NOT_SUPPORTED_IN_SESSION);
    CHECK(dsp(programming, 2U, response, &responseLength) == 0U);
    /* Programming session without the key. */
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_SECURITY_ACCESS_DENIED);
    enterProgramming();
    /* Compressed data is not supported. */
    request[2] = 0x01U;
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    request[2] = 0x00U;
    /* Three-byte fields are not supported. */
    request[3] = 0x33U;
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    request[3] = 0x44U;
    /* The length does not match the formats. */
    CHECK(dsp(request, 11U, response, &responseLength) == DCM_NRC_INCORRECT_MESSAGE_LENGTH);
    /* Zero size. */
    request[11] = 0U;
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    /* Beyond the flash: the stub checks the range. */
    request[5] = 0xF0U;
    request[11] = 16U;
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    request[5] = 0U;
    /* The project can refuse the range. */
    Dcm_Cbk_Stub_RefuseDownload(1);
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_GENERAL_PROGRAMMING_FAILURE);
    Dcm_Cbk_Stub_RefuseDownload(0);
    /* Sub-function 1 is not defined. */
    request[1] = 0x01U;
    CHECK(dsp(request, 12U, response, &responseLength) == DCM_NRC_SUBFUNCTION_NOT_SUPPORTED);
    request[1] = 0x00U;
    /* A short request. */
    CHECK(dsp(request, 3U, response, &responseLength) == DCM_NRC_INCORRECT_MESSAGE_LENGTH);
    /* The same range is accepted once everything is right. */
    CHECK(requestDownload(DL_ADDRESS, 16U, &maxBlock) == 0U);
    /* A write the project refuses. */
    Dcm_Cbk_Stub_RefuseTransfer(1);
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == DCM_NRC_GENERAL_PROGRAMMING_FAILURE);
    Dcm_Cbk_Stub_RefuseTransfer(0);
    CHECK(Dcm_DownloadTransferred == 0U);
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == 0U);
}

TEST_CASE(session_change_aborts_the_download)
{
    static const unsigned char defaultSession[2] = {0x10U, 0x01U};
    unsigned char response[64];
    unsigned char maxBlock;
    uint32 responseLength;

    setupDownload();
    enterProgramming();
    CHECK(requestDownload(DL_ADDRESS, DL_BLOCK, &maxBlock) == 0U);
    CHECK(dsp(defaultSession, 2U, response, &responseLength) == 0U);
    CHECK(Dcm_DownloadActive == 0U);
    enterProgramming();
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
}

TEST_CASE(signature_protected_download_verifies_every_block)
{
    Dcm_ConfigType config = Dcm_Configuration;
    unsigned char maxBlock;

    config.DcmDownloadProtection = DCM_DOWNLOAD_PROTECTION_SIGNATURE;
    config.DcmDownloadKeyId = DL_KEY_PUBLIC;
    setupDownload();
    Dcm_Init(&config);
    enterProgramming();
    CHECK(requestDownload(DL_ADDRESS, 2U * DL_BLOCK, &maxBlock) == 0U);
    /* The proof grew from 8 to 64 bytes. */
    CHECK(Dcm_DownloadMaxBlockSize == 62U);
    CHECK(transferBlock(1U, Block, DL_BLOCK, 0) == 0U);
    CHECK(transferBlock(2U, Block, DL_BLOCK, 1) == DCM_NRC_SECURITY_ACCESS_DENIED);
    CHECK(Dcm_Cbk_Stub_DownloadWritten() == DL_BLOCK);
    CHECK(transferBlock(2U, Block, DL_BLOCK, 0) == 0U);
    CHECK(exitTransfer() == 0U);
}

TEST_CASE(download_protection_is_checked_at_init)
{
    Dcm_ConfigType config = Dcm_Configuration;
    Det_ErrorType error;

    /* A CMAC needs a length. */
    config.DcmDownloadMacLength = 0U;
    Det_Clear();
    Dcm_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == DCM_E_INIT_FAILED);
    /* A protected download needs a key slot. */
    config = Dcm_Configuration;
    config.DcmDownloadKeyId = 0U;
    Dcm_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == DCM_E_INIT_FAILED);
    /* Without protection the key slot is not needed. */
    config.DcmDownloadProtection = DCM_DOWNLOAD_PROTECTION_NONE;
    config.DcmDownloadMacLength = 0U;
    Det_Clear();
    Dcm_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.Valid == STD_FALSE);
}

/* ---- 0x29 Authentication ---- */
static unsigned char Certificate[SEC_CERT_SIZE];
static void setupAuth(void)
{
    setupDownload();
    Dcm_Cbk_Stub_RefuseTime(0);
    Dcm_Cbk_Stub_SetTime(1500U);
    SecCert_BuildHeader(Certificate, SEC_CERT_ROLE_TESTER, 7U, 1000U, 2000U, EcdsaPublic);
    CHECK(SecCert_Sign(Certificate, DL_KEY_PRIVATE) == E_OK);
}
/* Sends the certificate; returns 0 and the challenge on a positive answer. */
static uint8 sendCertificate(unsigned char * Challenge)
{
    unsigned char request[4U + SEC_CERT_SIZE];
    unsigned char response[64];
    uint32 responseLength = 0U;
    uint8 nrc;
    unsigned int i;

    request[0] = 0x29U;
    request[1] = 0x01U;
    request[2] = 0x00U;
    request[3] = 0x00U;
    memcpy(&request[4], Certificate, SEC_CERT_SIZE);
    nrc = dsp(request, (unsigned int)sizeof(request), response, &responseLength);
    if (nrc == 0U)
    {
            CHECK(response[0] == 0x69U);
        CHECK(response[1] == 0x01U);
        CHECK(response[5] == (unsigned char)CRYPTO_SHA256_DIGEST_SIZE);
        CHECK(responseLength == (uint32)(6U + CRYPTO_SHA256_DIGEST_SIZE));
        for (i = 0U; i < CRYPTO_SHA256_DIGEST_SIZE; i++)
        {
            Challenge[i] = response[6U + i];
        }
    }
    return nrc;
}
/* Signs the challenge the way a tester does. */
static void signChallenge(const unsigned char * Challenge, unsigned char * Proof)
{
    unsigned char digest[CRYPTO_SHA256_DIGEST_SIZE];
    CHECK(Crypto_HashStart() == E_OK);
    CHECK(Crypto_HashUpdate((const unsigned char *)"CHASPOO", 7U) == E_OK);
    CHECK(Crypto_HashUpdate(Challenge, CRYPTO_SHA256_DIGEST_SIZE) == E_OK);
    CHECK(Crypto_HashFinish(digest) == E_OK);
    CHECK(Crypto_EcdsaSign(DL_KEY_PRIVATE, digest, Proof) == E_OK);
}
/* Sends the proof of ownership. */
static uint8 sendProof(const unsigned char * Proof)
{
    unsigned char request[4U + CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned char response[8];
    uint32 responseLength = 0U;
    uint8 nrc;
    request[0] = 0x29U;
    request[1] = 0x03U;
    request[2] = 0x00U;
    request[3] = 0x00U;
    memcpy(&request[4], Proof, CRYPTO_ECDSA_SIGNATURE_LENGTH);
    nrc = dsp(request, (unsigned int)sizeof(request), response, &responseLength);
    if (nrc == 0U)
    {
        CHECK(response[0] == 0x69U);
        CHECK(response[1] == 0x03U);
        CHECK(responseLength == 2U);
    }
    return nrc;
}

TEST_CASE(authentication_grants_the_level_with_a_certificate_and_a_proof)
{
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    static const unsigned char programming[2] = {0x10U, 0x02U};
    unsigned char response[64];
    unsigned char maxBlock = 0U;
    uint32 responseLength = 0U;
    setupAuth();
    CHECK(dsp(programming, 2U, response, &responseLength) == 0U);
    CHECK(Dcm_Security == 0U);
    CHECK(sendCertificate(challenge) == 0U);
    CHECK(Dcm_AuthPending == 1U);
    CHECK(Dcm_Security == 0U);
    signChallenge(challenge, proof);
    CHECK(sendProof(proof) == 0U);
    CHECK(Dcm_Security == 1U);
    CHECK(Dcm_AuthPending == 0U);
    /* The level opens the services that need it. */
    CHECK(requestDownload(DL_ADDRESS, DL_BLOCK, &maxBlock) == 0U);
}

TEST_CASE(authentication_challenge_is_single_use)
{
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    setupAuth();
    CHECK(sendCertificate(challenge) == 0U);
    /* The proof of another challenge is refused. */
    challenge[0] ^= 0xFFU;
    signChallenge(challenge, proof);
    CHECK(sendProof(proof) == DCM_NRC_SECURITY_ACCESS_DENIED);
    CHECK(Dcm_Security == 0U);
    CHECK(Dcm_AuthPending == 0U);
    /* Even the right proof cannot reuse the challenge. */
    CHECK(sendProof(proof) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    CHECK(Dcm_Security == 0U);
}

TEST_CASE(authentication_locks_after_too_many_bad_proofs)
{
    Dcm_ConfigType config = Dcm_Configuration;
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char wrong[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned int i;
    setupAuth();
    config.DcmSecurityAttemptsMax = 2U;
    Dcm_Init(&config);
    for (i = 0U; i < 2U; i++)
    {
        CHECK(sendCertificate(challenge) == 0U);
        memcpy(wrong, challenge, CRYPTO_SHA256_DIGEST_SIZE);
        wrong[0] ^= 0xFFU;
        signChallenge(wrong, proof);
        /* The proof that reaches the limit answers with the lock. */
        CHECK(sendProof(proof) == ((i == 0U) ? DCM_NRC_SECURITY_ACCESS_DENIED : DCM_NRC_EXCEEDED_ATTEMPTS));
    }
    CHECK(sendCertificate(challenge) == DCM_NRC_EXCEEDED_ATTEMPTS);
    signChallenge(challenge, proof);
    CHECK(sendProof(proof) == DCM_NRC_EXCEEDED_ATTEMPTS);
}

TEST_CASE(authentication_rejects_a_certificate_that_does_not_fit)
{
    unsigned char request[4U + SEC_CERT_SIZE];
    unsigned char response[64];
    uint32 responseLength = 0U;
    setupAuth();
    request[0] = 0x29U;
    request[1] = 0x01U;
    request[2] = 0x00U;
    request[3] = 0x00U;
    memcpy(&request[4], Certificate, SEC_CERT_SIZE);
    /* A wrong length and an unknown algorithm. */
    CHECK(dsp(request, 4U + SEC_CERT_SIZE - 1U, response, &responseLength) == DCM_NRC_INCORRECT_MESSAGE_LENGTH);
    request[3] = 0x01U;
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    request[3] = 0x00U;
    /* No time, an expired window, a changed byte and another role. */
    Dcm_Cbk_Stub_RefuseTime(1);
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == DCM_NRC_CONDITIONS_NOT_CORRECT);
    Dcm_Cbk_Stub_RefuseTime(0);
    Dcm_Cbk_Stub_SetTime(3000U);
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    Dcm_Cbk_Stub_SetTime(1500U);
    request[4U + 40U] ^= 0xFFU;
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    request[4U + 40U] ^= 0xFFU;
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == 0U);
    CHECK(Dcm_AuthPending == 1U);
}

TEST_CASE(de_authentication_drops_the_level_and_the_challenge)
{
    static const unsigned char deAuthenticate[2] = {0x29U, 0x00U};
    static const unsigned char suppressed[2] = {0x29U, 0x80U};
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned char response[64];
    uint32 responseLength = 0U;
    setupAuth();
    CHECK(sendCertificate(challenge) == 0U);
    signChallenge(challenge, proof);
    CHECK(sendProof(proof) == 0U);
    CHECK(dsp(deAuthenticate, 2U, response, &responseLength) == 0U);
    CHECK(response[0] == 0x69U);
    CHECK(response[1] == 0x00U);
    CHECK(responseLength == 2U);
    CHECK(Dcm_Security == 0U);
    CHECK(sendCertificate(challenge) == 0U);
    CHECK(dsp(suppressed, 2U, response, &responseLength) == DCM_NRC_NO_RESPONSE);
    CHECK(Dcm_AuthPending == 0U);
    CHECK(sendProof(proof) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    /* A session change ends a pending challenge as well. */
    CHECK(sendCertificate(challenge) == 0U);
    enterProgramming();
    CHECK(Dcm_AuthPending == 0U);
}

TEST_CASE(authentication_rejects_unknown_sub_functions)
{
    static const unsigned char bidirectional[2] = {0x29U, 0x02U};
    static const unsigned char transmit[2] = {0x29U, 0x84U};
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH] = {0U};
    unsigned char response[64];
    uint32 responseLength = 0U;
    setupAuth();
    CHECK(dsp(bidirectional, 2U, response, &responseLength) == DCM_NRC_SUBFUNCTION_NOT_SUPPORTED);
    CHECK(dsp(transmit, 2U, response, &responseLength) == DCM_NRC_SUBFUNCTION_NOT_SUPPORTED);
    /* A proof without a challenge is a sequence error, not an unknown sub-function. */
    CHECK(sendProof(proof) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
}

TEST_CASE(authentication_checks_its_configuration_at_init)
{
    Dcm_ConfigType config = Dcm_Configuration;
    Det_ErrorType error;
    setup();
    /* The tester key must have its own slot. */
    config.DcmAuthTesterKeyId = config.DcmAuthCaKeyId;
    Det_Clear();
    Dcm_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == DCM_E_INIT_FAILED);
    /* Zero slots are fine when the service is off. */
    config.DcmAuthLevel = 0U;
    config.DcmAuthCaKeyId = 0U;
    config.DcmAuthTesterKeyId = 0U;
    Det_Clear();
    Dcm_Init(&config);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.Valid == STD_FALSE);
}


/* ---- 0x27 sub-functions 0x07 / 0x08: proof of ownership in one round trip ---- */
/* Requests the challenge; returns 0 and the challenge on a positive answer. */
static uint8 requestZeroRoundTrip(unsigned char * Challenge)
{
    static const unsigned char request[4] = {0x27U, 0x07U, 0x00U, 0x00U};
    unsigned char response[64];
    uint32 responseLength = 0U;
    uint8 nrc;
    unsigned int i;

    nrc = dsp(request, 4U, response, &responseLength);
    if (nrc == 0U)
    {
        CHECK(response[0] == 0x67U);
        CHECK(response[1] == 0x07U);
        CHECK((response[2] == 0U) && (response[3] == 0U));
        CHECK(responseLength == (uint32)(4U + CRYPTO_SHA256_DIGEST_SIZE));
        for (i = 0U; i < CRYPTO_SHA256_DIGEST_SIZE; i++)
        {
            Challenge[i] = response[4U + i];
        }
    }
    return nrc;
}
/* Signs the challenge and the certificate the way a tester does. */
static void signZeroRoundTrip(const unsigned char * Challenge, unsigned char * Proof)
{
    unsigned char digest[CRYPTO_SHA256_DIGEST_SIZE];
    CHECK(Crypto_HashStart() == E_OK);
    CHECK(Crypto_HashUpdate((const unsigned char *)"CHASPOO", 7U) == E_OK);
    CHECK(Crypto_HashUpdate(Challenge, CRYPTO_SHA256_DIGEST_SIZE) == E_OK);
    CHECK(Crypto_HashUpdate(Certificate, SEC_CERT_SIZE) == E_OK);
    CHECK(Crypto_HashFinish(digest) == E_OK);
    CHECK(Crypto_EcdsaSign(DL_KEY_PRIVATE, digest, Proof) == E_OK);
}
/* Sends the certificate and the proof. */
static uint8 sendZeroRoundTrip(const unsigned char * Proof, uint8 SubFunction)
{
    unsigned char request[4U + SEC_CERT_SIZE + CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned char response[8];
    uint32 responseLength = 0U;
    uint8 nrc;

    request[0] = 0x27U;
    request[1] = SubFunction;
    request[2] = 0x00U;
    request[3] = 0x00U;
    memcpy(&request[4], Certificate, SEC_CERT_SIZE);
    memcpy(&request[4U + SEC_CERT_SIZE], Proof, CRYPTO_ECDSA_SIGNATURE_LENGTH);
    nrc = dsp(request, (unsigned int)sizeof(request), response, &responseLength);
    if (nrc == 0U)
    {
        CHECK(response[0] == 0x67U);
        CHECK(response[1] == 0x08U);
        CHECK(responseLength == 2U);
    }
    return nrc;
}

TEST_CASE(security_access_zero_round_trip_proof_grants_the_level)
{
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned char maxBlock = 0U;
    static const unsigned char programming[2] = {0x10U, 0x02U};
    unsigned char response[64];
    uint32 responseLength = 0U;
    setupAuth();
    CHECK(dsp(programming, 2U, response, &responseLength) == 0U);
    CHECK(requestZeroRoundTrip(challenge) == 0U);
    CHECK(Dcm_AuthPending == 1U);
    CHECK(Dcm_Security == 0U);
    signZeroRoundTrip(challenge, proof);
    CHECK(sendZeroRoundTrip(proof, 0x08U) == 0U);
    CHECK(Dcm_Security == 1U);
    CHECK(Dcm_AuthPending == 0U);
    CHECK(Dcm_WrongKeys == 0U);
    /* The level opens the services that need it. */
    CHECK(requestDownload(DL_ADDRESS, DL_BLOCK, &maxBlock) == 0U);
}

TEST_CASE(security_access_zero_round_trip_proof_is_bound_to_the_challenge)
{
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char other[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned char request[4U + SEC_CERT_SIZE + CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned char response[64];
    uint32 responseLength = 0U;
    setupAuth();
    CHECK(requestZeroRoundTrip(challenge) == 0U);
    /* The proof of another challenge counts as a wrong key. */
    memcpy(other, challenge, CRYPTO_SHA256_DIGEST_SIZE);
    other[0] ^= 0xFFU;
    signZeroRoundTrip(other, proof);
    CHECK(sendZeroRoundTrip(proof, 0x08U) == DCM_NRC_INVALID_KEY);
    CHECK(Dcm_Security == 0U);
    CHECK(Dcm_AuthPending == 0U);
    /* The right proof cannot reuse the challenge either. */
    signZeroRoundTrip(challenge, proof);
    CHECK(sendZeroRoundTrip(proof, 0x08U) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    /* A changed certificate is refused with the proof. */
    CHECK(requestZeroRoundTrip(challenge) == 0U);
    signZeroRoundTrip(challenge, proof);
    request[0] = 0x27U;
    request[1] = 0x08U;
    request[2] = 0x00U;
    request[3] = 0x00U;
    memcpy(&request[4], Certificate, SEC_CERT_SIZE);
    request[4U + 40U] ^= 0xFFU;
    memcpy(&request[4U + SEC_CERT_SIZE], proof, CRYPTO_ECDSA_SIGNATURE_LENGTH);
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == DCM_NRC_INVALID_KEY);
    /* A wrong length and a proof without a challenge. */
    CHECK(dsp(request, (unsigned int)sizeof(request) - 1U, response, &responseLength) == DCM_NRC_INCORRECT_MESSAGE_LENGTH);
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == DCM_NRC_REQUEST_SEQUENCE_ERROR);
    /* An unknown algorithm ends the challenge without counting. */
    CHECK(requestZeroRoundTrip(challenge) == 0U);
    signZeroRoundTrip(challenge, proof);
    memcpy(&request[4], Certificate, SEC_CERT_SIZE);
    memcpy(&request[4U + SEC_CERT_SIZE], proof, CRYPTO_ECDSA_SIGNATURE_LENGTH);
    request[3] = 0x01U;
    CHECK(dsp(request, (unsigned int)sizeof(request), response, &responseLength) == DCM_NRC_REQUEST_OUT_OF_RANGE);
    CHECK(Dcm_AuthPending == 0U);
    CHECK(Dcm_WrongKeys == 2U);
}

TEST_CASE(security_access_zero_round_trip_proof_may_be_suppressed)
{
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    unsigned char request[4] = {0x27U, 0x87U, 0x00U, 0x00U};
    unsigned char response[64];
    uint32 responseLength = 0U;
    setupAuth();
    CHECK(dsp(request, 4U, response, &responseLength) == DCM_NRC_NO_RESPONSE);
    CHECK(Dcm_AuthPending == 1U);
    memcpy(challenge, Dcm_AuthChallenge, CRYPTO_SHA256_DIGEST_SIZE);
    signZeroRoundTrip(challenge, proof);
    CHECK(sendZeroRoundTrip(proof, 0x88U) == DCM_NRC_NO_RESPONSE);
    CHECK(Dcm_Security == 1U);
    CHECK(Dcm_AuthPending == 0U);
}

TEST_CASE(security_access_zero_round_trip_counts_failed_proofs)
{
    Dcm_ConfigType config = Dcm_Configuration;
    unsigned char challenge[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char other[CRYPTO_SHA256_DIGEST_SIZE];
    unsigned char proof[CRYPTO_ECDSA_SIGNATURE_LENGTH];
    setupAuth();
    config.DcmSecurityAttemptsMax = 2U;
    Dcm_Init(&config);
    CHECK(requestZeroRoundTrip(challenge) == 0U);
    memcpy(other, challenge, CRYPTO_SHA256_DIGEST_SIZE);
    other[0] ^= 0xFFU;
    signZeroRoundTrip(other, proof);
    CHECK(sendZeroRoundTrip(proof, 0x08U) == DCM_NRC_INVALID_KEY);
    CHECK(requestZeroRoundTrip(challenge) == 0U);
    CHECK(sendZeroRoundTrip(proof, 0x08U) == DCM_NRC_EXCEEDED_ATTEMPTS);
    /* The lock also closes the request of a challenge. */
    CHECK(requestZeroRoundTrip(challenge) == DCM_NRC_EXCEEDED_ATTEMPTS);
}

TEST_CASE(security_access_zero_round_trip_needs_the_auth_level)
{
    Dcm_ConfigType config = Dcm_Configuration;
    unsigned char request[4] = {0x27U, 0x07U, 0x00U, 0x00U};
    unsigned char response[64];
    uint32 responseLength = 0U;
    setupAuth();
    config.DcmAuthLevel = 0U;
    Dcm_Init(&config);
    CHECK(dsp(request, 4U, response, &responseLength) == DCM_NRC_SUBFUNCTION_NOT_SUPPORTED);
    request[1] = 0x08U;
    CHECK(dsp(request, 4U, response, &responseLength) == DCM_NRC_SUBFUNCTION_NOT_SUPPORTED);
    /* The sub-functions of the seed and key are still there. */
    request[1] = 0x01U;
    CHECK(dsp(request, 2U, response, &responseLength) == 0U);
    CHECK(response[0] == 0x67U);
}

TEST_LIST(Dcm,
    TEST_ENTRY(service_before_init_reports_uninit),
    TEST_ENTRY(buffer_busy_during_reception),
    TEST_ENTRY(request_is_processed_after_reception),
    TEST_ENTRY(answer_is_sent_within_p2),
    TEST_ENTRY(confirmation_releases_tx_buffer),
    TEST_ENTRY(unknown_service_is_rejected),
    TEST_ENTRY(service_in_wrong_session_is_rejected),
    TEST_ENTRY(service_without_security_is_rejected),
    TEST_ENTRY(wrong_length_is_rejected),
    TEST_ENTRY(diagnostic_session_control_switches_sessions),
    TEST_ENTRY(ecu_reset_calls_callback_after_answer),
    TEST_ENTRY(security_access_unlocks_level),
    TEST_ENTRY(wrong_key_is_rejected),
    TEST_ENTRY(read_data_by_id_calls_callback),
    TEST_ENTRY(unknown_did_is_rejected),
    TEST_ENTRY(tester_present_with_suppressed_answer),
    TEST_ENTRY(clear_diagnostic_information_calls_dem),
    TEST_ENTRY(functional_request_answers_only_session_control),
    TEST_ENTRY(s3_returns_to_default_session),
    TEST_ENTRY(invalid_id_reports_development_error),
    TEST_ENTRY(write_data_by_id_calls_callback),
    TEST_ENTRY(write_read_only_did_is_rejected),
    TEST_ENTRY(write_without_security_is_rejected),
    TEST_ENTRY(write_refused_by_callback_is_rejected),
    TEST_ENTRY(communication_control_calls_callback),
    TEST_ENTRY(communication_control_refused_by_callback),
    TEST_ENTRY(communication_control_with_unknown_type_is_rejected),
    TEST_ENTRY(communication_control_answer_may_be_suppressed),
    TEST_ENTRY(read_dtc_information_counts_by_status_mask),
    TEST_ENTRY(read_dtc_information_lists_by_status_mask),
    TEST_ENTRY(read_dtc_information_with_unknown_sub_function_is_rejected),
    TEST_ENTRY(routine_control_starts_routine),
    TEST_ENTRY(routine_control_returns_results),
    TEST_ENTRY(routine_control_of_unknown_routine_is_rejected),
    TEST_ENTRY(io_control_calls_callback),
    TEST_ENTRY(io_control_with_unknown_parameter_is_rejected),
    TEST_ENTRY(download_writes_a_signed_image_that_secure_boot_accepts),
    TEST_ENTRY(download_refuses_a_block_with_a_wrong_mac_and_tolerates_a_retry),
    TEST_ENTRY(download_blocks_follow_the_sequence),
    TEST_ENTRY(transfer_exit_requires_every_announced_byte),
    TEST_ENTRY(request_download_rejects_what_it_can_not_do),
    TEST_ENTRY(session_change_aborts_the_download),
    TEST_ENTRY(signature_protected_download_verifies_every_block),
    TEST_ENTRY(download_protection_is_checked_at_init),
    TEST_ENTRY(authentication_grants_the_level_with_a_certificate_and_a_proof),
    TEST_ENTRY(authentication_challenge_is_single_use),
    TEST_ENTRY(authentication_locks_after_too_many_bad_proofs),
    TEST_ENTRY(authentication_rejects_a_certificate_that_does_not_fit),
    TEST_ENTRY(de_authentication_drops_the_level_and_the_challenge),
    TEST_ENTRY(authentication_rejects_unknown_sub_functions),
    TEST_ENTRY(authentication_checks_its_configuration_at_init),
    TEST_ENTRY(security_access_zero_round_trip_proof_grants_the_level),
    TEST_ENTRY(security_access_zero_round_trip_proof_is_bound_to_the_challenge),
    TEST_ENTRY(security_access_zero_round_trip_proof_may_be_suppressed),
    TEST_ENTRY(security_access_zero_round_trip_counts_failed_proofs),
    TEST_ENTRY(security_access_zero_round_trip_needs_the_auth_level)
);
