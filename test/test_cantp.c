/**
 * @file test_cantp.c
 * @module Test
 * @brief Unit tests of the CAN transport protocol.
 * @description
 *   Simulates the CAN interface and the upper layer and drives the
 *   transport layer through single frame, multi-frame, flow control,
 *   timeout and error scenarios. Time is advanced with PduR_Stub_Run,
 *   which confirms sent frames and calls CanTp_MainFunction every
 *   ten milliseconds.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "CanTp.h"
#include "CanTp_Cfg.h"
#include "CanIf_Stub.h"
#include "PduR_Stub.h"
#include "Det.h"

/* Frames of the CAN interface, see test/config/CanTp_Cfg.c. */
#define RX_PHYS          (0U)
#define RX_FUNC         (1U)
#define TX_PHYS         (2U)

/* N-SDUs, see test/config/CanTp_Cfg.c. */
#define SDU_RX_PHYS     (0U)
#define SDU_TX_PHYS     (0U)

static unsigned char RxCatch[64];

/**
 * @brief Bring the transport layer into a known state.
 */
static void setup(void)
{
    CanIf_Stub_Reset();
    PduR_Stub_Reset();
    Det_Clear();
    (void)memset(RxCatch, 0, sizeof(RxCatch));
    CanTp_Init(&CanTp_Configuration);
}

/**
 * @brief Deliver a frame from the simulated bus.
 * @param[in] frame Frame of the CAN interface.
 * @param[in] bytes Frame data.
 * @param[in] length Data length.
 */
static void busReceive(unsigned int frame, const unsigned char * bytes, unsigned int length)
{
    CanIf_Stub_Deliver(frame, bytes, length);
}

/**
 * @brief Start a transmission from the upper layer.
 * @param[in] data Message data.
 * @param[in] length Message length.
 * @return Result of CanTp_Transmit.
 */
static Std_ReturnType busTransmit(const unsigned char * data, unsigned int length)
{
    PduInfoType info;

    PduR_Stub_SetTxSource(data, length);
    info.SduDataPtr = 0;
    info.SduLength = length;
    return CanTp_Transmit(SDU_TX_PHYS, &info);
}

/**
 * @brief Offer the upper layer receive buffer.
 * @param[in] capacity Capacity in bytes.
 */
static void offerBuffer(unsigned int capacity)
{
    PduR_Stub_SetRxBuffer(RxCatch, capacity);
}

/**
 * @brief Compare a sent frame with the expected bytes.
 * @param[in] index Index of the frame.
 * @param[in] canIfId Expected frame of the CAN interface.
 * @param[in] bytes Expected bytes including padding.
 * @param[in] length Expected data length.
 * @return Non-zero when the frame matches.
 */
static int frameEquals(unsigned int index, unsigned int canIfId, const unsigned char * bytes, unsigned int length)
{
    const CanIf_Stub_Frame * frame = CanIf_Stub_GetFrame(index);
    unsigned int i;
    int equal = (frame->Valid != 0U) && (frame->CanIfTxPduId == canIfId) && (frame->Length == length);

    for (i = 0U; (equal != 0) && (i < length); i++)
    {
        equal = (frame->Data[i] == bytes[i]) ? 1 : 0;
    }
    return equal;
}

TEST_CASE(single_frame_reception_hands_data_to_upper_layer)
{
    const unsigned char request[] = { 0x03U, 0x22U, 0xF1U, 0x90U, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    setup();
    offerBuffer(64U);
    busReceive(RX_PHYS, request, 8U);

    CHECK(PduR_Stub_RxIndicationCount() == 1U);
    CHECK(PduR_Stub_RxIndication(0).SduId == SDU_RX_PHYS);
    CHECK(PduR_Stub_RxIndication(0).Result == (int)E_OK);
    CHECK(PduR_Stub_RxLength() == 3U);
    CHECK(RxCatch[0] == 0x22U);
    CHECK(RxCatch[1] == 0xF1U);
    CHECK(RxCatch[2] == 0x90U);
    CHECK(CanIf_Stub_TransmitCount() == 0U);
}

TEST_CASE(single_frame_transmission_sends_frame_and_confirms)
{
    const unsigned char response[] = { 0x62U, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U };
    const unsigned char expected[] = { 0x06U, 0x62U, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U, 0xAAU };

    setup();
    CHECK(busTransmit(response, 6U) == E_OK);
    CHECK(CanIf_Stub_TransmitCount() == 1U);
    CHECK(frameEquals(0U, TX_PHYS, expected, 8U));
    CHECK(PduR_Stub_TxConfirmationCount() == 0U);

    PduR_Stub_Run(10U);
    CHECK(PduR_Stub_TxConfirmationCount() == 1U);
    CHECK(PduR_Stub_TxConfirmation(0).SduId == SDU_TX_PHYS);
    CHECK(PduR_Stub_TxConfirmation(0).Result == (int)E_OK);
}

TEST_CASE(multi_frame_reception_sends_flow_control_per_block)
{
    /* 27 bytes: the first frame carries 6, each consecutive frame 7. */
    const unsigned char firstFrame[] = { 0x10U, 0x1BU, 0x2EU, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U };
    const unsigned char cf1[] = { 0x21U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U, 0x09U, 0x0AU };
    const unsigned char cf2[] = { 0x22U, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU, 0x10U, 0x11U };
    const unsigned char cf3[] = { 0x23U, 0x12U, 0x13U, 0x14U, 0x15U, 0x16U, 0x17U, 0x18U };
    const unsigned char fc[] = { 0x30U, 0x02U, 0x05U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    setup();
    offerBuffer(64U);
    busReceive(RX_PHYS, firstFrame, 8U);

    CHECK(CanIf_Stub_TransmitCount() == 1U);
    CHECK(frameEquals(0U, TX_PHYS, fc, 8U));
    CHECK(PduR_Stub_RxLength() == 6U);

    busReceive(RX_PHYS, cf1, 8U);
    busReceive(RX_PHYS, cf2, 8U);
    CHECK(CanIf_Stub_TransmitCount() == 2U);
    CHECK(frameEquals(1U, TX_PHYS, fc, 8U));
    CHECK(PduR_Stub_RxIndicationCount() == 0U);

    busReceive(RX_PHYS, cf3, 8U);
    CHECK(CanIf_Stub_TransmitCount() == 2U);
    CHECK(PduR_Stub_RxIndicationCount() == 1U);
    CHECK(PduR_Stub_RxIndication(0).Result == (int)E_OK);
    CHECK(PduR_Stub_RxLength() == 27U);
    CHECK(RxCatch[26] == 0x18U);
}

TEST_CASE(multi_frame_transmission_respects_block_size_and_stmin)
{
    /* 27 bytes: first frame, then three consecutive frames. */
    unsigned char message[27];
    const unsigned char fc[] = { 0x30U, 0x00U, 0x05U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };
    unsigned int i;

    for (i = 0U; i < 27U; i++)
    {
        message[i] = (unsigned char)(0x40U + i);
    }
    setup();
    CHECK(busTransmit(message, 27U) == E_OK);
    CHECK(CanIf_Stub_TransmitCount() == 1U);
    CHECK(CanIf_Stub_GetFrame(0)->Data[0] == 0x10U);
    CHECK(CanIf_Stub_GetFrame(0)->Data[1] == 0x1BU);
    CHECK(CanIf_Stub_GetFrame(0)->Data[2] == 0x40U);

    busReceive(RX_PHYS, fc, 8U);
    PduR_Stub_Run(100U);

    CHECK(CanIf_Stub_TransmitCount() == 4U);
    CHECK(CanIf_Stub_GetFrame(1)->Data[0] == 0x21U);
    CHECK(CanIf_Stub_GetFrame(2)->Data[0] == 0x22U);
    CHECK(CanIf_Stub_GetFrame(3)->Data[0] == 0x23U);
    CHECK(CanIf_Stub_GetFrame(3)->Length == 8U);
    CHECK(CanIf_Stub_GetFrame(3)->Data[6] == 0x59U);
    CHECK(CanIf_Stub_GetFrame(3)->Data[7] == 0x5AU);
    CHECK(PduR_Stub_TxConfirmationCount() == 1U);
    CHECK(PduR_Stub_TxConfirmation(0).Result == (int)E_OK);
}

TEST_CASE(block_size_two_waits_for_second_flow_control)
{
    unsigned char message[20];
    const unsigned char fc[] = { 0x30U, 0x02U, 0x05U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    (void)memset(message, 0x55, sizeof(message));
    setup();
    CHECK(busTransmit(message, 27U) == E_OK);
    busReceive(RX_PHYS, fc, 8U);
    PduR_Stub_Run(100U);

    /* Two consecutive frames per block: the third waits for the next flow control. */
    CHECK(CanIf_Stub_TransmitCount() == 3U);
    CHECK(PduR_Stub_TxConfirmationCount() == 0U);

    busReceive(RX_PHYS, fc, 8U);
    PduR_Stub_Run(100U);
    CHECK(CanIf_Stub_TransmitCount() == 4U);
    CHECK(CanIf_Stub_GetFrame(3)->Data[0] == 0x23U);
    CHECK(PduR_Stub_TxConfirmationCount() == 1U);
    CHECK(PduR_Stub_TxConfirmation(0).Result == (int)E_OK);
}

TEST_CASE(wrong_sequence_number_aborts_reception_with_overflow)
{
    const unsigned char firstFrame[] = { 0x10U, 0x1BU, 0x2EU, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U };
    const unsigned char badCf[] = { 0x22U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U, 0x09U, 0x0AU };
    const unsigned char ovfl[] = { 0x32U, 0x00U, 0x00U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    setup();
    offerBuffer(64U);
    busReceive(RX_PHYS, firstFrame, 8U);
    busReceive(RX_PHYS, badCf, 8U);

    CHECK(CanIf_Stub_TransmitCount() == 2U);
    CHECK(frameEquals(1U, TX_PHYS, ovfl, 8U));
    CHECK(PduR_Stub_RxIndicationCount() == 1U);
    CHECK(PduR_Stub_RxIndication(0).Result == (int)E_NOT_OK);
}

TEST_CASE(flow_control_wait_twice_then_overflow_aborts_transmission)
{
    unsigned char message[20];
    const unsigned char wait[] = { 0x31U, 0x00U, 0x00U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    (void)memset(message, 0x55, sizeof(message));
    setup();
    CHECK(busTransmit(message, 20U) == E_OK);
    busReceive(RX_PHYS, wait, 8U);
    busReceive(RX_PHYS, wait, 8U);
    PduR_Stub_Run(10U);
    CHECK(PduR_Stub_TxConfirmationCount() == 0U);

    busReceive(RX_PHYS, wait, 8U);
    CHECK(PduR_Stub_TxConfirmationCount() == 1U);
    CHECK(PduR_Stub_TxConfirmation(0).Result == (int)E_NOT_OK);
}

TEST_CASE(flow_control_overflow_aborts_transmission)
{
    unsigned char message[20];
    const unsigned char ovfl[] = { 0x32U, 0x00U, 0x00U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    (void)memset(message, 0x55, sizeof(message));
    setup();
    CHECK(busTransmit(message, 20U) == E_OK);
    busReceive(RX_PHYS, ovfl, 8U);

    CHECK(PduR_Stub_TxConfirmationCount() == 1U);
    CHECK(PduR_Stub_TxConfirmation(0).Result == (int)E_NOT_OK);
    CHECK(CanIf_Stub_TransmitCount() == 1U);
}

TEST_CASE(ncr_timeout_aborts_reception)
{
    const unsigned char firstFrame[] = { 0x10U, 0x1BU, 0x2EU, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U };

    setup();
    offerBuffer(64U);
    busReceive(RX_PHYS, firstFrame, 8U);
    PduR_Stub_Run(900U);
    CHECK(PduR_Stub_RxIndicationCount() == 0U);

    PduR_Stub_Run(200U);
    CHECK(PduR_Stub_RxIndicationCount() == 1U);
    CHECK(PduR_Stub_RxIndication(0).Result == (int)E_NOT_OK);
}

TEST_CASE(failed_confirmation_aborts_transmission)
{
    unsigned char message[4];

    (void)memset(message, 0x55, sizeof(message));
    setup();
    CHECK(busTransmit(message, 4U) == E_OK);
    PduR_Stub_FailNextConfirmation(1);
    PduR_Stub_Run(10U);
    CHECK(PduR_Stub_TxConfirmationCount() == 1U);
    CHECK(PduR_Stub_TxConfirmation(0).Result == (int)E_NOT_OK);
}

TEST_CASE(nbs_timeout_aborts_transmission)
{
    unsigned char message[20];

    (void)memset(message, 0x55, sizeof(message));
    setup();
    CHECK(busTransmit(message, 20U) == E_OK);
    PduR_Stub_Run(1200U);
    CHECK(PduR_Stub_TxConfirmationCount() == 1U);
    CHECK(PduR_Stub_TxConfirmation(0).Result == (int)E_NOT_OK);
}

TEST_CASE(upper_layer_overflow_answers_with_flow_control_overflow)
{
    const unsigned char firstFrame[] = { 0x10U, 0x1BU, 0x2EU, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U };
    const unsigned char ovfl[] = { 0x32U, 0x00U, 0x00U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    setup();
    offerBuffer(5U);
    busReceive(RX_PHYS, firstFrame, 8U);

    CHECK(CanIf_Stub_TransmitCount() == 1U);
    CHECK(frameEquals(0U, TX_PHYS, ovfl, 8U));
    CHECK(PduR_Stub_RxIndicationCount() == 0U);
}

TEST_CASE(functional_first_frame_is_ignored)
{
    const unsigned char firstFrame[] = { 0x10U, 0x14U, 0x2EU, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U };

    setup();
    offerBuffer(64U);
    busReceive(RX_FUNC, firstFrame, 8U);

    CHECK(CanIf_Stub_TransmitCount() == 0U);
    CHECK(PduR_Stub_RxIndicationCount() == 0U);
}

TEST_CASE(functional_single_frame_is_delivered)
{
    const unsigned char request[] = { 0x02U, 0x10U, 0x03U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    setup();
    offerBuffer(64U);
    busReceive(RX_FUNC, request, 8U);

    CHECK(PduR_Stub_RxIndicationCount() == 1U);
    CHECK(PduR_Stub_RxIndication(0).SduId == 1U);
    CHECK(PduR_Stub_RxIndication(0).Result == (int)E_OK);
}

TEST_CASE(cancel_transmit_stops_without_confirmation)
{
    unsigned char message[20];

    (void)memset(message, 0x55, sizeof(message));
    setup();
    CHECK(busTransmit(message, 20U) == E_OK);
    CHECK(CanTp_CancelTransmitRequest(SDU_TX_PHYS) == E_OK);
    PduR_Stub_Run(100U);

    CHECK(CanIf_Stub_CancelCount() == 1U);
    CHECK(PduR_Stub_TxConfirmationCount() == 0U);
    CHECK(busTransmit(message, 20U) == E_OK);
}

TEST_CASE(change_parameter_applies_to_next_flow_control_frame)
{
    const unsigned char firstFrame[] = { 0x10U, 0x1BU, 0x2EU, 0xF1U, 0x90U, 0x01U, 0x02U, 0x03U };
    const unsigned char cf1[] = { 0x21U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U, 0x09U, 0x0AU };
    const unsigned char cf2[] = { 0x22U, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU, 0x10U, 0x11U };
    const unsigned char cf3[] = { 0x23U, 0x12U, 0x13U, 0x14U, 0x15U, 0x16U, 0x17U, 0x18U };
    const unsigned char fc[] = { 0x30U, 0x01U, 0x14U, 0xAAU, 0xAAU, 0xAAU, 0xAAU, 0xAAU };

    setup();
    offerBuffer(64U);
    busReceive(RX_PHYS, firstFrame, 8U);
    CHECK(CanTp_ChangeParameter(SDU_RX_PHYS, TP_BS, 1U) == E_OK);
    CHECK(CanTp_ChangeParameter(SDU_RX_PHYS, TP_STMIN, 20U) == E_OK);

    /* The running block of two frames is completed first. */
    busReceive(RX_PHYS, cf1, 8U);
    busReceive(RX_PHYS, cf2, 8U);
    CHECK(CanIf_Stub_TransmitCount() == 2U);
    CHECK(frameEquals(1U, TX_PHYS, fc, 8U));
    CHECK(PduR_Stub_RxIndicationCount() == 0U);

    /* The next block holds one frame only. */
    busReceive(RX_PHYS, cf3, 8U);
    CHECK(CanIf_Stub_TransmitCount() == 2U);
    CHECK(PduR_Stub_RxIndicationCount() == 1U);
    CHECK(PduR_Stub_RxIndication(0).Result == (int)E_OK);
}

TEST_CASE(rejected_transmit_data_fails_without_frame)
{
    unsigned char message[4];

    (void)memset(message, 0x55, sizeof(message));
    setup();
    PduR_Stub_FailCopyTx(1);
    CHECK(busTransmit(message, 4U) == E_NOT_OK);
    CHECK(CanIf_Stub_TransmitCount() == 0U);
}

TEST_CASE(invalid_identifier_reports_development_error)
{
    PduInfoType info;
    Det_ErrorType error;

    setup();
    info.SduDataPtr = 0;
    info.SduLength = 4U;
    CHECK(CanTp_Transmit(7U, &info) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == 0x0019U);
    CHECK(error.ApiId == 0x04U);
    CHECK(error.ErrorId == CANTP_E_INVALID_ID);
}

TEST_CASE(service_before_init_reports_uninit)
{
    PduInfoType info;
    Det_ErrorType error;

    CanTp_Shutdown();
    info.SduDataPtr = 0;
    info.SduLength = 4U;
    CHECK(CanTp_Transmit(0U, &info) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == CANTP_E_UNINIT);
    CanTp_Init(&CanTp_Configuration);
}

TEST_LIST(CanTp,
    TEST_ENTRY(single_frame_reception_hands_data_to_upper_layer),
    TEST_ENTRY(single_frame_transmission_sends_frame_and_confirms),
    TEST_ENTRY(multi_frame_reception_sends_flow_control_per_block),
    TEST_ENTRY(multi_frame_transmission_respects_block_size_and_stmin),
    TEST_ENTRY(block_size_two_waits_for_second_flow_control),
    TEST_ENTRY(wrong_sequence_number_aborts_reception_with_overflow),
    TEST_ENTRY(flow_control_wait_twice_then_overflow_aborts_transmission),
    TEST_ENTRY(flow_control_overflow_aborts_transmission),
    TEST_ENTRY(ncr_timeout_aborts_reception),
    TEST_ENTRY(failed_confirmation_aborts_transmission),
    TEST_ENTRY(nbs_timeout_aborts_transmission),
    TEST_ENTRY(upper_layer_overflow_answers_with_flow_control_overflow),
    TEST_ENTRY(functional_first_frame_is_ignored),
    TEST_ENTRY(functional_single_frame_is_delivered),
    TEST_ENTRY(cancel_transmit_stops_without_confirmation),
    TEST_ENTRY(change_parameter_applies_to_next_flow_control_frame),
    TEST_ENTRY(rejected_transmit_data_fails_without_frame),
    TEST_ENTRY(invalid_identifier_reports_development_error),
    TEST_ENTRY(service_before_init_reports_uninit)
);
