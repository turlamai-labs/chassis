/**
 * @file test_dcm.c
 * @module Dcm
 * @brief Host unit tests of the diagnostic manager on the real CAN chain.
 * @description
 *   Requests are injected as CAN frames into the host driver and travel
 *   through CanIf, PduR and CanTp to the manager; the answers are read
 *   back as CAN frames from the host driver. The application callbacks
 *   are those of Dcm_Cbk_Stub.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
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
    const unsigned char programming[2] = {0x10U, 0x02U};
    const unsigned char seed[2] = {0x27U, 0x01U};
    const unsigned char expected[3] = {0x7FU, 0x27U, 0x7EU};

    setup();
    request(RX_PHYS, programming, 2U);
    request(RX_PHYS, seed, 2U);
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
    TEST_ENTRY(io_control_with_unknown_parameter_is_rejected)
);
