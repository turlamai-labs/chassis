/**
 * @file test_cannm.c
 * @module Test
 * @brief Host tests of the CAN network management.
 * @description
 *   One channel runs on the host CAN controller through the real CAN
 *   interface and PDU router. The checks cover the wake-up with and
 *   without immediate NM PDUs, the repeat message and network message
 *   states, the NM PDU format, the release with the NM timeout and the
 *   wait bus sleep time, the handling of received NM PDUs (including the
 *   repeat message request), user data and node identifiers, the
 *   development errors of the services and of the configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "Det.h"
#include "CanIf.h"
#include "Can.h"
#include "Can_Cfg.h"
#include "CanIf_Cfg.h"
#include "CanNm.h"
#include "CanNm_Cfg.h"
#include "CanNm_Types.h"
#include "PduR.h"
#include "PduR_Types.h"
#include "Can_Host.h"

#define HRH_NETWORK             (0U)
#define HTH_NETWORK             (0U)
#define CAN_ID_NETWORK          (0x500U)

#define NM_LENGTH               (4U)

#define CBV_NONE                (0x00U)
#define CBV_REPEAT              (0x01U)

#define OWN_NODE                (0x42U)
#define REMOTE_NODE             (0x77U)

extern const CanNm_ConfigType CanNm_Configuration;
extern uint8 CanNm_StartCount;
extern uint8 CanNm_NetworkModeCount;
extern uint8 CanNm_SleepCount;
extern uint8 CanNm_LastNotifiedChannel;

/* The CAN interface of the test: one transmit PDU and one receive PDU for the NM messages. */
static const CanIf_ControllerConfigType TestControllers[1] =
{
    { CANIF_CONTROLLER_CANC }
};

static const CanIf_TxPduConfigType TestTxPdus[1] =
{
    { 0U, CANIF_CONTROLLER_CANC, HTH_NETWORK, CAN_ID_NETWORK }
};

static const CanIf_RxPduConfigType TestRxPdus[1] =
{
    { 0U, CANIF_CONTROLLER_CANC, HRH_NETWORK, CAN_ID_NETWORK, 0x1FFFFFFFU }
};

static const CanIf_ConfigType TestCanIf =
{
    1U, 1U, 1U, TestControllers, TestTxPdus, TestRxPdus
};

/* The routing table of the test: the NM PDU to the CAN interface, received frames and confirmations back. */
static const PduR_RouteType TestRoutes[3] =
{
    { PDUR_SOURCE_CANNM_TX,  0U, 0U, PDUR_DEST_CANIF },
    { PDUR_SOURCE_CANIF_RX,  0U, 0U, PDUR_DEST_CANNM },
    { PDUR_SOURCE_CANIF_TX,  0U, 0U, PDUR_DEST_CANNM }
};

static const PduR_ConfigType TestPduR =
{
    3U, TestRoutes
};

/**
 * @brief Bring the stack up with the tables of the test.
 */
static void setup(void)
{
    Can_Host_Reset();
    Can_Host_Start();
    CanIf_Init(&TestCanIf);
    PduR_Init(&TestPduR);
    Det_Clear();
    (void)CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED);
    CanNm_StartCount = 0U;
    CanNm_NetworkModeCount = 0U;
    CanNm_SleepCount = 0U;
    CanNm_LastNotifiedChannel = 0xFFU;
    CanNm_Init(&CanNm_Configuration);
}

/**
 * @brief Run the main function the given number of ticks and drain the driver, so every frame is confirmed.
 * @param[in] ticks Number of ticks.
 */
static void run(unsigned int ticks)
{
    unsigned int index;

    for (index = 0U; index < ticks; index++)
    {
        CanNm_MainFunction();
        Can_Host_Process();
    }
}

/**
 * @brief Deliver an NM PDU the way another node sends it.
 * @param[in] cbv Control bit vector.
 * @param[in] nodeId Source node identifier.
 * @param[in] first First user data byte.
 * @param[in] second Second user data byte.
 */
static void inject_nm(uint8 cbv, uint8 nodeId, uint8 first, uint8 second)
{
    unsigned char data[NM_LENGTH];

    data[0] = cbv;
    data[1] = nodeId;
    data[2] = first;
    data[3] = second;
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, HRH_NETWORK, CAN_ID_NETWORK, data, NM_LENGTH);
}

/**
 * @brief Check the content of a frame the node sent.
 * @param[in] index Frame in the host driver.
 * @param[in] cbv Expected control bit vector.
 */
static void expect_frame(unsigned int index, uint8 cbv)
{
    const Can_Host_Frame * frame = Can_Host_GetFrame(index);

    CHECK(frame->Valid != 0U);
    CHECK(frame->Length == NM_LENGTH);
    CHECK(frame->Data[0] == cbv);
    CHECK(frame->Data[1] == OWN_NODE);
}

/**
 * @brief Read the state and the mode of the channel.
 * @param[out] state State of the channel.
 * @param[out] mode Mode of the channel.
 */
static void state_of(CanNm_StateType * state, CanNm_ModeType * mode)
{
    CHECK(CanNm_GetState(CANNM_CHANNEL_NETWORK, state, mode) == E_OK);
}

/**
 * @brief Check the state and the mode of the channel.
 * @param[in] state Expected state.
 * @param[in] mode Expected mode.
 */
static void expect_state(CanNm_StateType state, CanNm_ModeType mode)
{
    CanNm_StateType actualState;
    CanNm_ModeType actualMode;

    state_of(&actualState, &actualMode);
    CHECK(actualState == state);
    CHECK(actualMode == mode);
}

/**
 * @brief Check that the last development error is the given one.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void expect_error(unsigned int apiId, unsigned int errorId)
{
    Det_ErrorType error;

    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == CANNM_MODULE_ID);
    CHECK(error.ApiId == (uint8)apiId);
    CHECK(error.ErrorId == (uint8)errorId);
}

/**
 * @brief Check that no development error was reported since the last clear.
 */
static void expect_no_error(void)
{
    Det_ErrorType error;

    (void)Det_GetLastError(&error);
    CHECK(error.Valid == STD_FALSE);
}

/**
 * @brief Wake the channel passively and run it into the network message state.
 */
static void wake_into_network_message(void)
{
    CHECK(CanNm_PassiveStartUp(CANNM_CHANNEL_NETWORK) == E_OK);
    run(4U);
    expect_state(CANNM_STATE_NETWORK_MESSAGE, CANNM_MODE_NETWORK);
    Det_Clear();
}

TEST_CASE(services_before_init_report_uninit)
{
    uint8 data[6] = {0U, 0U, 0U, 0U, 0U, 0U};
    CanNm_StateType state;
    CanNm_ModeType mode;
    PduInfoType info;

    Det_Clear();
    CHECK(CanNm_PassiveStartUp(0U) == E_NOT_OK);
    expect_error(0x01U, CANNM_E_UNINIT);
    CHECK(CanNm_NetworkRequest(0U) == E_NOT_OK);
    expect_error(0x02U, CANNM_E_UNINIT);
    CHECK(CanNm_NetworkRelease(0U) == E_NOT_OK);
    expect_error(0x03U, CANNM_E_UNINIT);
    CHECK(CanNm_SetUserData(0U, data) == E_NOT_OK);
    expect_error(0x04U, CANNM_E_UNINIT);
    CHECK(CanNm_GetUserData(0U, data) == E_NOT_OK);
    expect_error(0x05U, CANNM_E_UNINIT);
    CHECK(CanNm_GetNodeIdentifier(0U, data) == E_NOT_OK);
    expect_error(0x06U, CANNM_E_UNINIT);
    CHECK(CanNm_GetLocalNodeIdentifier(0U, data) == E_NOT_OK);
    expect_error(0x07U, CANNM_E_UNINIT);
    CHECK(CanNm_RepeatMessageRequest(0U) == E_NOT_OK);
    expect_error(0x08U, CANNM_E_UNINIT);
    CHECK(CanNm_GetPduData(0U, data) == E_NOT_OK);
    expect_error(0x0AU, CANNM_E_UNINIT);
    CHECK(CanNm_GetState(0U, &state, &mode) == E_NOT_OK);
    expect_error(0x0BU, CANNM_E_UNINIT);
    CanNm_TxConfirmation(0U);
    expect_error(0x0FU, CANNM_E_UNINIT);
    info.SduDataPtr = data;
    info.SduLength = NM_LENGTH;
    CanNm_RxIndication(0U, &info);
    expect_error(0x10U, CANNM_E_UNINIT);
    CanNm_MainFunction();
    expect_error(0x13U, CANNM_E_UNINIT);
    info.SduDataPtr = data;
    info.SduLength = NM_LENGTH;
    CHECK(CanNm_Transmit(0U, &info) == E_NOT_OK);
    expect_error(0x14U, CANNM_E_UNINIT);
}

TEST_CASE(init_leaves_the_channel_asleep)
{
    uint8 nodeId = 0U;

    setup();
    expect_state(CANNM_STATE_BUS_SLEEP, CANNM_MODE_BUS_SLEEP);
    CHECK(CanNm_GetLocalNodeIdentifier(CANNM_CHANNEL_NETWORK, &nodeId) == E_OK);
    CHECK(nodeId == OWN_NODE);
    CHECK(Can_Host_FrameCount() == 0U);
    CHECK(CanNm_StartCount == 0U);
    run(20U);
    expect_state(CANNM_STATE_BUS_SLEEP, CANNM_MODE_BUS_SLEEP);
    CHECK(CanNm_SleepCount == 0U);
    expect_no_error();
}

TEST_CASE(network_request_announces_itself_at_once)
{
    setup();
    CHECK(CanNm_NetworkRequest(CANNM_CHANNEL_NETWORK) == E_OK);
    expect_state(CANNM_STATE_REPEAT_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_StartCount == 1U);
    CHECK(CanNm_LastNotifiedChannel == CANNM_CHANNEL_NETWORK);
    /* The first immediate NM PDU carries the repeat message request, the own node identifier and no user data. */
    CHECK(Can_Host_FrameCount() == 1U);
    expect_frame(0U, CBV_REPEAT);
    CHECK(Can_Host_GetFrame(0U)->Data[2] == 0U);
    CHECK(Can_Host_GetFrame(0U)->Data[3] == 0U);
    /* Three immediate NM PDUs one tick apart, then the normal cycle of two ticks. */
    run(1U);
    CHECK(Can_Host_FrameCount() == 2U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 3U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 3U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 4U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 4U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 5U);
    expect_no_error();
}

TEST_CASE(passive_start_up_waits_for_the_first_cycle)
{
    setup();
    CHECK(CanNm_PassiveStartUp(CANNM_CHANNEL_NETWORK) == E_OK);
    expect_state(CANNM_STATE_REPEAT_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_StartCount == 1U);
    CHECK(Can_Host_FrameCount() == 0U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 0U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 1U);
    expect_frame(0U, CBV_REPEAT);
    expect_no_error();
}

TEST_CASE(repeat_message_hands_over_to_network_message)
{
    setup();
    CHECK(CanNm_PassiveStartUp(CANNM_CHANNEL_NETWORK) == E_OK);
    run(3U);
    expect_state(CANNM_STATE_REPEAT_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_NetworkModeCount == 0U);
    /* The fourth tick ends the repeat message time; the frame of this tick still carries the request. */
    run(1U);
    expect_state(CANNM_STATE_NETWORK_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_NetworkModeCount == 1U);
    CHECK(CanNm_LastNotifiedChannel == CANNM_CHANNEL_NETWORK);
    CHECK(Can_Host_FrameCount() == 2U);
    expect_frame(1U, CBV_REPEAT);
    /* From now on the NM PDUs come every two ticks without the request. */
    run(1U);
    CHECK(Can_Host_FrameCount() == 2U);
    run(1U);
    CHECK(Can_Host_FrameCount() == 3U);
    expect_frame(2U, CBV_NONE);
    CHECK(CanNm_StartCount == 1U);
    expect_no_error();
}

TEST_CASE(release_waits_for_the_others_then_sleeps)
{
    setup();
    wake_into_network_message();
    CHECK(CanNm_NetworkRelease(CANNM_CHANNEL_NETWORK) == E_OK);
    /* A released node stops announcing itself; frames of others keep it awake. */
    inject_nm(CBV_NONE, REMOTE_NODE, 0U, 0U);
    run(9U);
    expect_state(CANNM_STATE_NETWORK_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(Can_Host_FrameCount() == 2U);
    /* The NM timeout expires: wait bus sleep, without the network mode callback. */
    run(1U);
    expect_state(CANNM_STATE_WAIT_BUS_SLEEP, CANNM_MODE_NETWORK);
    expect_error(0x13U, CANNM_E_NETWORK_TIMEOUT);
    Det_Clear();
    run(5U);
    expect_state(CANNM_STATE_WAIT_BUS_SLEEP, CANNM_MODE_NETWORK);
    CHECK(CanNm_SleepCount == 0U);
    run(1U);
    expect_state(CANNM_STATE_BUS_SLEEP, CANNM_MODE_BUS_SLEEP);
    CHECK(CanNm_SleepCount == 1U);
    CHECK(CanNm_LastNotifiedChannel == CANNM_CHANNEL_NETWORK);
    CHECK(Can_Host_FrameCount() == 2U);
    expect_no_error();
}

TEST_CASE(a_requested_node_keeps_the_bus_awake)
{
    setup();
    wake_into_network_message();
    /* Own confirmations restart the NM timeout, so a lone requested node never times out. */
    run(30U);
    expect_state(CANNM_STATE_NETWORK_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_SleepCount == 0U);
    CHECK(Can_Host_FrameCount() == 17U);
    expect_no_error();
}

TEST_CASE(received_frames_in_wait_bus_sleep_keep_the_bus_awake)
{
    setup();
    wake_into_network_message();
    CHECK(CanNm_NetworkRelease(CANNM_CHANNEL_NETWORK) == E_OK);
    run(10U);
    expect_state(CANNM_STATE_WAIT_BUS_SLEEP, CANNM_MODE_NETWORK);
    Det_Clear();
    /* Every received frame restarts the wait bus sleep time. */
    inject_nm(CBV_NONE, REMOTE_NODE, 0U, 0U);
    run(5U);
    inject_nm(CBV_NONE, REMOTE_NODE, 0U, 0U);
    run(5U);
    expect_state(CANNM_STATE_WAIT_BUS_SLEEP, CANNM_MODE_NETWORK);
    CHECK(CanNm_SleepCount == 0U);
    run(1U);
    expect_state(CANNM_STATE_BUS_SLEEP, CANNM_MODE_BUS_SLEEP);
    CHECK(CanNm_SleepCount == 1U);
    expect_no_error();
}

TEST_CASE(network_request_wakes_a_released_node_again)
{
    setup();
    wake_into_network_message();
    CHECK(CanNm_NetworkRelease(CANNM_CHANNEL_NETWORK) == E_OK);
    run(10U);
    expect_state(CANNM_STATE_WAIT_BUS_SLEEP, CANNM_MODE_NETWORK);
    Det_Clear();
    /* A request while waiting for the bus sleeps restarts the announcement with the network start notification. */
    CHECK(CanNm_NetworkRequest(CANNM_CHANNEL_NETWORK) == E_OK);
    expect_state(CANNM_STATE_REPEAT_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_StartCount == 2U);
    CHECK(Can_Host_FrameCount() == 3U);
    expect_frame(2U, CBV_REPEAT);
    run(4U);
    expect_state(CANNM_STATE_NETWORK_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_NetworkModeCount == 2U);
    expect_no_error();
}

TEST_CASE(repeat_message_request_is_answered)
{
    setup();
    wake_into_network_message();
    /* Another node asks for announcements: the node repeats its message; the network start notification is not repeated. */
    inject_nm(CBV_REPEAT, REMOTE_NODE, 0U, 0U);
    expect_state(CANNM_STATE_REPEAT_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_StartCount == 1U);
    run(2U);
    CHECK(Can_Host_FrameCount() == 3U);
    expect_frame(2U, CBV_REPEAT);
    /* The service of the upper layers does the same. */
    run(3U);
    expect_state(CANNM_STATE_NETWORK_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_RepeatMessageRequest(CANNM_CHANNEL_NETWORK) == E_OK);
    expect_state(CANNM_STATE_REPEAT_MESSAGE, CANNM_MODE_NETWORK);
    CHECK(CanNm_StartCount == 1U);
    run(1U);
    expect_no_error();
}

TEST_CASE(user_data_and_node_identifiers_travel_with_the_pdus)
{
    const uint8 sent[2] = {0xAAU, 0x55U};
    uint8 received[2] = {0U, 0U};
    uint8 nodeId = 0U;
    uint8 pdu[NM_LENGTH];

    setup();
    CHECK(CanNm_SetUserData(CANNM_CHANNEL_NETWORK, sent) == E_OK);
    CHECK(CanNm_NetworkRequest(CANNM_CHANNEL_NETWORK) == E_OK);
    CHECK(Can_Host_FrameCount() == 1U);
    CHECK(Can_Host_GetFrame(0U)->Data[2] == 0xAAU);
    CHECK(Can_Host_GetFrame(0U)->Data[3] == 0x55U);
    /* The copy service hands the same image to the router. */
    CHECK(CanNm_GetPduData(CANNM_CHANNEL_NETWORK, pdu) == E_OK);
    CHECK(pdu[0] == CBV_REPEAT);
    CHECK(pdu[1] == OWN_NODE);
    CHECK(pdu[2] == 0xAAU);
    CHECK(pdu[3] == 0x55U);
    /* A received NM PDU carries the node identifier and the user data of its sender. */
    inject_nm(CBV_NONE, REMOTE_NODE, 0x11U, 0x22U);
    CHECK(CanNm_GetNodeIdentifier(CANNM_CHANNEL_NETWORK, &nodeId) == E_OK);
    CHECK(nodeId == REMOTE_NODE);
    CHECK(CanNm_GetUserData(CANNM_CHANNEL_NETWORK, received) == E_OK);
    CHECK(received[0] == 0x11U);
    CHECK(received[1] == 0x22U);
    /* The received data does not change what this node sends. */
    CHECK(CanNm_GetPduData(CANNM_CHANNEL_NETWORK, pdu) == E_OK);
    CHECK(pdu[2] == 0xAAU);
    CHECK(pdu[3] == 0x55U);
    expect_no_error();
}

TEST_CASE(transmit_copies_the_pdu_into_the_router_buffer)
{
    PduInfoType info;
    unsigned char buffer[NM_LENGTH];

    setup();
    buffer[0] = 0xFFU;
    info.SduDataPtr = buffer;
    info.SduLength = NM_LENGTH;
    CHECK(CanNm_Transmit(0U, &info) == E_OK);
    CHECK(info.SduLength == NM_LENGTH);
    /* Asleep, the node would send without the repeat message request. */
    CHECK(buffer[0] == CBV_NONE);
    CHECK(buffer[1] == OWN_NODE);
    /* A longer buffer gets the configured length; a shorter one only the bytes that fit. */
    info.SduLength = 8U;
    CHECK(CanNm_Transmit(0U, &info) == E_OK);
    CHECK(info.SduLength == NM_LENGTH);
    info.SduLength = 2U;
    buffer[2] = 0xEEU;
    CHECK(CanNm_Transmit(0U, &info) == E_OK);
    CHECK(buffer[2] == 0xEEU);
    expect_no_error();
}

TEST_CASE(frame_while_asleep_is_reported)
{
    setup();
    inject_nm(CBV_NONE, REMOTE_NODE, 0U, 0U);
    expect_state(CANNM_STATE_BUS_SLEEP, CANNM_MODE_BUS_SLEEP);
    CHECK(CanNm_StartCount == 0U);
    expect_error(0x10U, CANNM_E_NET_START_IND);
}

TEST_CASE(invalid_pdus_and_identifiers_are_reported)
{
    PduInfoType info;
    unsigned char short_data[3] = {0U, 0U, 0U};
    unsigned char data[NM_LENGTH] = {0U, 0U, 0U, 0U};

    setup();
    wake_into_network_message();
    /* A frame shorter than the configured NM PDU is refused. */
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, HRH_NETWORK, CAN_ID_NETWORK, short_data, 3U);
    expect_error(0x10U, CANNM_E_INVALID_PDU);
    /* Direct calls with identifiers outside the configuration. */
    info.SduDataPtr = data;
    info.SduLength = NM_LENGTH;
    CanNm_RxIndication(7U, &info);
    expect_error(0x10U, CANNM_E_PARAM_CHANNEL);
    CanNm_TxConfirmation(7U);
    expect_error(0x0FU, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_Transmit(7U, &info) == E_NOT_OK);
    expect_error(0x14U, CANNM_E_PARAM_CHANNEL);
    expect_state(CANNM_STATE_NETWORK_MESSAGE, CANNM_MODE_NETWORK);
}

TEST_CASE(services_report_their_development_errors)
{
    CanNm_StateType state;
    CanNm_ModeType mode;
    uint8 byte = 0U;
    PduInfoType info;

    setup();
    CHECK(CanNm_PassiveStartUp(9U) == E_NOT_OK);
    expect_error(0x01U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_NetworkRequest(9U) == E_NOT_OK);
    expect_error(0x02U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_NetworkRelease(9U) == E_NOT_OK);
    expect_error(0x03U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_SetUserData(9U, &byte) == E_NOT_OK);
    expect_error(0x04U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_SetUserData(CANNM_CHANNEL_NETWORK, NULL_PTR) == E_NOT_OK);
    expect_error(0x04U, CANNM_E_PARAM_POINTER);
    CHECK(CanNm_GetUserData(9U, &byte) == E_NOT_OK);
    expect_error(0x05U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_GetUserData(CANNM_CHANNEL_NETWORK, NULL_PTR) == E_NOT_OK);
    expect_error(0x05U, CANNM_E_PARAM_POINTER);
    CHECK(CanNm_GetNodeIdentifier(9U, &byte) == E_NOT_OK);
    expect_error(0x06U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_GetNodeIdentifier(CANNM_CHANNEL_NETWORK, NULL_PTR) == E_NOT_OK);
    expect_error(0x06U, CANNM_E_PARAM_POINTER);
    CHECK(CanNm_GetLocalNodeIdentifier(9U, &byte) == E_NOT_OK);
    expect_error(0x07U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_GetLocalNodeIdentifier(CANNM_CHANNEL_NETWORK, NULL_PTR) == E_NOT_OK);
    expect_error(0x07U, CANNM_E_PARAM_POINTER);
    CHECK(CanNm_RepeatMessageRequest(9U) == E_NOT_OK);
    expect_error(0x08U, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_GetPduData(9U, &byte) == E_NOT_OK);
    expect_error(0x0AU, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_GetPduData(CANNM_CHANNEL_NETWORK, NULL_PTR) == E_NOT_OK);
    expect_error(0x0AU, CANNM_E_PARAM_POINTER);
    CHECK(CanNm_GetState(9U, &state, &mode) == E_NOT_OK);
    expect_error(0x0BU, CANNM_E_PARAM_CHANNEL);
    CHECK(CanNm_GetState(CANNM_CHANNEL_NETWORK, NULL_PTR, &mode) == E_NOT_OK);
    expect_error(0x0BU, CANNM_E_PARAM_POINTER);
    CHECK(CanNm_GetState(CANNM_CHANNEL_NETWORK, &state, NULL_PTR) == E_NOT_OK);
    expect_error(0x0BU, CANNM_E_PARAM_POINTER);
    CanNm_RxIndication(0U, NULL_PTR);
    expect_error(0x10U, CANNM_E_PARAM_POINTER);
    CHECK(CanNm_Transmit(0U, NULL_PTR) == E_NOT_OK);
    expect_error(0x14U, CANNM_E_PARAM_POINTER);
    info.SduDataPtr = NULL_PTR;
    info.SduLength = NM_LENGTH;
    CHECK(CanNm_Transmit(0U, &info) == E_NOT_OK);
    expect_error(0x14U, CANNM_E_PARAM_POINTER);
    /* None of the rejected calls changed the channel. */
    expect_state(CANNM_STATE_BUS_SLEEP, CANNM_MODE_BUS_SLEEP);
}

TEST_CASE(init_rejects_inconsistent_configurations)
{
    CanNm_ConfigType broken;
    CanNm_ChannelConfigType channels[1];

    setup();
    channels[0] = CanNm_Configuration.CanNmChannels[0];
    broken = CanNm_Configuration;
    broken.CanNmChannels = channels;

    /* The identifier must equal the index. */
    channels[0].CanNmChannelId = 1U;
    CanNm_Init(&broken);
    expect_error(0x00U, CANNM_E_INIT_FAILED);
    channels[0].CanNmChannelId = 0U;
    /* Every timer must be non-zero. */
    channels[0].CanNmMsgCycleTime = 0U;
    CanNm_Init(&broken);
    expect_error(0x00U, CANNM_E_INIT_FAILED);
    channels[0].CanNmMsgCycleTime = 2U;
    /* The immediate NM cycle time must be set when there are immediate transmissions. */
    channels[0].CanNmImmediateNmCycleTime = 0U;
    CanNm_Init(&broken);
    expect_error(0x00U, CANNM_E_INIT_FAILED);
    channels[0].CanNmImmediateNmCycleTime = 1U;
    /* The user data must fit into the NM PDU. */
    channels[0].CanNmUserDataLength = 7U;
    CanNm_Init(&broken);
    expect_error(0x00U, CANNM_E_INIT_FAILED);
    channels[0].CanNmUserDataLength = 2U;
    /* Too many channels or no channel table. */
    broken.CanNmChannelCount = (uint8)(CANNM_CHANNEL_MAX + 1U);
    CanNm_Init(&broken);
    expect_error(0x00U, CANNM_E_INIT_FAILED);
    broken.CanNmChannelCount = 1U;
    broken.CanNmChannels = NULL_PTR;
    CanNm_Init(&broken);
    expect_error(0x00U, CANNM_E_INIT_FAILED);

    /* After a rejected initialization the services report the uninitialized module. */
    CHECK(CanNm_NetworkRequest(0U) == E_NOT_OK);
    expect_error(0x02U, CANNM_E_UNINIT);
    Det_Clear();
    CanNm_Init(&CanNm_Configuration);
    expect_no_error();
    expect_state(CANNM_STATE_BUS_SLEEP, CANNM_MODE_BUS_SLEEP);
}

TEST_LIST(CanNm, TEST_ENTRY(services_before_init_report_uninit),
              TEST_ENTRY(init_leaves_the_channel_asleep),
              TEST_ENTRY(network_request_announces_itself_at_once),
              TEST_ENTRY(passive_start_up_waits_for_the_first_cycle),
              TEST_ENTRY(repeat_message_hands_over_to_network_message),
              TEST_ENTRY(release_waits_for_the_others_then_sleeps),
              TEST_ENTRY(a_requested_node_keeps_the_bus_awake),
              TEST_ENTRY(received_frames_in_wait_bus_sleep_keep_the_bus_awake),
              TEST_ENTRY(network_request_wakes_a_released_node_again),
              TEST_ENTRY(repeat_message_request_is_answered),
              TEST_ENTRY(user_data_and_node_identifiers_travel_with_the_pdus),
              TEST_ENTRY(transmit_copies_the_pdu_into_the_router_buffer),
              TEST_ENTRY(frame_while_asleep_is_reported),
              TEST_ENTRY(invalid_pdus_and_identifiers_are_reported),
              TEST_ENTRY(services_report_their_development_errors),
              TEST_ENTRY(init_rejects_inconsistent_configurations));
