/**
 * @file test_ethtsyn.c
 * @module Test
 * @brief Host tests of the Ethernet time synchronization.
 * @description
 *   One time domain on controller 0 of the Ethernet test configuration
 *   receives the PTP messages of a simulated master over the reference
 *   Ethernet driver and the real Ethernet interface, and synchronizes
 *   the global time base of the real StbM. The checks cover the one and
 *   two step Sync, the corrections, foreign domains and masters, the
 *   link delay measurement with its timeout and timestamp failures, the
 *   development errors of the services and of the configuration and the
 *   de-initialization.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "Det.h"
#include "Eth.h"
#include "EthIf.h"
#include "EthIf_Cfg.h"
#include "Eth_Cfg.h"
#include "Eth_Host.h"
#include "StbM.h"
#include "StbM_Cfg.h"
#include "EthTSyn.h"
#include "EthTSyn_Cfg.h"
#include "EthTSyn_Host.h"

#define CTRL                    ETHIF_CTRL_0
#define HEADER                  14U
#define PTP_HEADER              34U
#define NS_PER_S                1000000000ULL

extern const EthTSyn_ConfigType EthTSyn_Configuration;
extern const StbM_ConfigType StbM_Configuration;
void EthIf_Test_Receive(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr, uint16 LenByte);
void EthIf_Test_Confirm(uint8 CtrlIdx, Eth_BufIdxType BufIdx);

static const unsigned char PtpMulticast[ETH_PHYS_ADDR_LEN] = {0x01U, 0x80U, 0xC2U, 0x00U, 0x00U, 0x0EU};
static const unsigned char MasterAddress[ETH_PHYS_ADDR_LEN] = {0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x03U};
static const unsigned char OwnIdentity[10] =
{
    0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x01U, 0x00U, 0x01U, 0x00U, 0x01U
};
static const unsigned char MasterIdentity[10] =
{
    0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x03U, 0x00U, 0x01U, 0x00U, 0x01U
};

/**
 * @brief Bring the driver, the interface, the time base manager and the module up.
 */
static void setup(void)
{
    Det_Clear();
    Eth_Host_Reset();
    EthTSyn_Host_Reset();
    Eth_Init(&Eth_Configuration);
    EthIf_Init(&EthIf_Configuration);
    Eth_Host_SetPeer(CTRL, ETHIF_CTRL_1);
    CHECK(EthIf_SetControllerMode(CTRL, ETHIF_CS_ACTIVE) == E_OK);
    CHECK(EthIf_UpdatePhysAddrFilter(CTRL, PtpMulticast, ETH_ADD_TO_FILTER) == E_OK);
    StbM_Init(&StbM_Configuration);
    CHECK(EthTSyn_Init(&EthTSyn_Configuration) == E_OK);
}

/**
 * @brief Write a 48 bit time stamp into a message.
 * @param[out] bytes Message bytes.
 * @param[in] offset Offset inside the message.
 * @param[in] seconds Seconds.
 * @param[in] nanoseconds Nanoseconds.
 */
static void put_time(unsigned char * bytes, unsigned int offset, uint32 seconds, uint32 nanoseconds)
{
    bytes[offset] = (unsigned char)(seconds >> 24);
    bytes[offset + 1U] = (unsigned char)(seconds >> 16);
    bytes[offset + 2U] = (unsigned char)(seconds >> 8);
    bytes[offset + 3U] = (unsigned char)seconds;
    bytes[offset + 4U] = (unsigned char)(nanoseconds >> 8);
    bytes[offset + 5U] = (unsigned char)nanoseconds;
}

/**
 * @brief Build a PTP message on the wire: Ethernet header, PTP header, body.
 * @param[out] frame Frame buffer, at least 80 bytes.
 * @param[in] type Message type.
 * @param[in] sequence Sequence identifier.
 * @param[in] flags Flag field byte 0.
 * @param[in] correctionNs Correction field in nanoseconds.
 * @param[in] source Source port identity, ten bytes.
 * @param[in] body Body bytes after the PTP header, may be NULL.
 * @param[in] bodyLen Length of the body.
 * @return Length of the frame.
 */
static uint16 build(unsigned char * frame, unsigned int type, unsigned int sequence, unsigned int flags,
                    unsigned long long correctionNs, const unsigned char * source, const unsigned char * body,
                    unsigned int bodyLen)
{
    unsigned int index;
    const unsigned int length = PTP_HEADER + bodyLen;

    memcpy(frame, PtpMulticast, ETH_PHYS_ADDR_LEN);
    memcpy(&frame[ETH_PHYS_ADDR_LEN], MasterAddress, ETH_PHYS_ADDR_LEN);
    frame[12] = 0x88U;
    frame[13] = 0xF7U;
    memset(&frame[HEADER], 0, length);
    frame[HEADER] = (unsigned char)type;
    frame[HEADER + 2U] = (unsigned char)(length >> 8);
    frame[HEADER + 3U] = (unsigned char)length;
    frame[HEADER + 4U] = 0U;  /* domain 0 */
    frame[HEADER + 6U] = (unsigned char)flags;
    for (index = 0U; index < 8U; index++)
    {
        frame[HEADER + 8U + index] = (unsigned char)(correctionNs >> ((7U - index) * 8U));
    }
    memcpy(&frame[HEADER + 20U], source, 10U);
    frame[HEADER + 30U] = (unsigned char)(sequence >> 8);
    frame[HEADER + 31U] = (unsigned char)sequence;
    if ((body != NULL) && (bodyLen > 0U))
    {
        memcpy(&frame[HEADER + PTP_HEADER], body, bodyLen);
    }

    return (uint16)(HEADER + length);
}

/**
 * @brief Deliver a frame to controller 0 as if it arrived.
 * @param[in] frame Frame bytes.
 * @param[in] len Length of the frame.
 */
static void inject(const unsigned char * frame, uint16 len)
{
    Eth_Host_InjectRx(CTRL, 0x88F7U, frame, len);
    Eth_Host_Process();
}

/**
 * @brief Send a Sync and, for two steps, its Follow_Up.
 * @param[in] twoStep Whether the master uses two steps.
 * @param[in] sequence Sequence identifier.
 * @param[in] syncCorrectionNs Correction field of the Sync.
 * @param[in] followUpCorrectionNs Correction field of the Follow_Up.
 * @param[in] seconds Origin seconds.
 * @param[in] nanoseconds Origin nanoseconds.
 */
static void sync_from_master(int twoStep, unsigned int sequence, unsigned long long syncCorrectionNs,
                            unsigned long long followUpCorrectionNs, uint32 seconds, uint32 nanoseconds)
{
    unsigned char frame[80];
    unsigned char body[10];

    memset(body, 0, sizeof(body));
    if (twoStep == 0)
    {
        put_time(body, 0U, seconds, nanoseconds);
    }
    inject(frame, build(frame, ETHTSYN_MSG_SYNC, sequence, twoStep ? 0x02U : 0U, syncCorrectionNs,
                        MasterIdentity, body, 10U));
    if (twoStep)
    {
        put_time(body, 0U, seconds, nanoseconds);
        inject(frame, build(frame, ETHTSYN_MSG_FOLLOW_UP, sequence, 0U, followUpCorrectionNs, MasterIdentity,
                            body, 10U));
    }
}

/**
 * @brief Answer the pending Pdelay request of the module.
 * @param[in] t1ns Egress time of the request, in nanoseconds.
 * @param[in] peerOffsetNs Offset of the peer receive time t2 from t1.
 * @param[in] peerDelayNs Peer processing time t3 - t2.
 * @param[in] localOffsetNs Offset of the local receive time t4 from t1.
 * @param[in] identity Requesting port identity of the response, ten bytes.
 */
static void answer_pdelay(unsigned long long t1ns, unsigned long long peerOffsetNs, unsigned long long peerDelayNs,
                          unsigned long long localOffsetNs, const unsigned char * identity)
{
    unsigned char frame[80];
    unsigned char body[20];
    const unsigned long long t2 = t1ns + peerOffsetNs;
    const unsigned long long t3 = t1ns + peerOffsetNs + peerDelayNs;
    const unsigned long long t4 = t1ns + localOffsetNs;

    /* Pdelay_Resp: the requesting port identity and the receive time t2. */
    memcpy(body, identity, 10U);
    put_time(body, 10U, (uint32)(t2 / NS_PER_S), (uint32)(t2 % NS_PER_S));
    EthTSyn_Host_SetRx(CTRL, (uint32)(t4 / NS_PER_S), (uint32)(t4 % NS_PER_S));
    inject(frame, build(frame, ETHTSYN_MSG_PDELAY_RESP, 0U, 0U, 0ULL, MasterIdentity, body, 20U));

    /* Pdelay_Resp_Follow_Up: the requesting port identity and the egress time t3. */
    memcpy(body, identity, 10U);
    put_time(body, 10U, (uint32)(t3 / NS_PER_S), (uint32)(t3 % NS_PER_S));
    inject(frame, build(frame, ETHTSYN_MSG_PDELAY_RESP_FOLLOW_UP, 0U, 0U, 0ULL, MasterIdentity, body, 20U));
}

/**
 * @brief Let the module send a Pdelay request and take its egress time.
 * @param[in] t1ns Egress time of the request, in nanoseconds.
 */
static void request_pdelay(unsigned long long t1ns)
{
    EthTSyn_Host_SetTx(CTRL, (uint32)(t1ns / NS_PER_S), (uint32)(t1ns % NS_PER_S));
    EthTSyn_MainFunction();
}

/**
 * @brief Read the global time in nanoseconds.
 * @return The global time.
 */
static unsigned long long global_time_ns(void)
{
    StbM_TimeType time;
    StbM_UserDataTypeType userData = 0U;

    time.seconds = 0U;
    time.nanoseconds = 0U;
    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, &userData) == E_OK);
    return ((unsigned long long)time.seconds * NS_PER_S) + time.nanoseconds;
}

/**
 * @brief Read the user data of the global time base.
 * @return The user data.
 */
static uint32 global_user_data(void)
{
    StbM_TimeType time;
    StbM_UserDataTypeType userData = 0U;

    CHECK(StbM_GetCurrentTime(STBM_TIME_BASE_GLOBAL, &time, &userData) == E_OK);
    return (uint32)userData;
}

/**
 * @brief Read the state of the time domain.
 * @return The state.
 */
static EthTSyn_StateType state_of(void)
{
    EthTSyn_StateType state = ETHTSYN_STATE_WAIT_FOR_SYNC;

    CHECK(EthTSyn_GetState(CTRL, &state) == E_OK);
    return state;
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
    CHECK(error.ModuleId == ETHTSYN_MODULE_ID);
    CHECK(error.ApiId == (uint8)apiId);
    CHECK(error.ErrorId == (uint8)errorId);
}

TEST_CASE(services_before_init_report_uninit)
{
    EthTSyn_StateType state;

    Det_Clear();
    EthTSyn_MainFunction();
    expect_error(0x00U, ETHTSYN_E_UNINIT);
    CHECK(EthTSyn_GetState(CTRL, &state) == E_NOT_OK);
    expect_error(0x04U, ETHTSYN_E_UNINIT);
    EthTSyn_DeInit();
    expect_error(0x02U, ETHTSYN_E_UNINIT);
    CHECK(EthTSyn_Init(NULL_PTR) == E_NOT_OK);
    expect_error(0x01U, ETHTSYN_E_PARAM_POINTER);
}

TEST_CASE(init_rejects_inconsistent_configurations)
{
    EthTSyn_TimeDomainCfgType domains[1];
    EthTSyn_ConfigType broken;

    setup();
    domains[0] = EthTSyn_Configuration.EthTSynTimeDomains[0];
    broken = EthTSyn_Configuration;
    broken.EthTSynTimeDomains = domains;

    /* The controller must equal the index. */
    domains[0].EthTSynCtrlIdx = 1U;
    CHECK(EthTSyn_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, ETHTSYN_E_INIT_FAILED);
    domains[0].EthTSynCtrlIdx = 0U;
    /* The StbM must know the time base. */
    domains[0].EthTSynTimeBaseId = 9U;
    CHECK(EthTSyn_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, ETHTSYN_E_INIT_FAILED);
    domains[0].EthTSynTimeBaseId = STBM_TIME_BASE_GLOBAL;
    /* A Pdelay measurement needs a timeout. */
    domains[0].EthTSynPdelayTimeoutInTicks = 0U;
    CHECK(EthTSyn_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, ETHTSYN_E_INIT_FAILED);
    domains[0].EthTSynPdelayTimeoutInTicks = 3U;
    /* No domain or too many. */
    broken.EthTSynTimeDomainCount = 0U;
    CHECK(EthTSyn_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, ETHTSYN_E_INIT_FAILED);
    broken.EthTSynTimeDomainCount = (uint8)(ETHTSYN_DOMAIN_MAX + 1U);
    CHECK(EthTSyn_Init(&broken) == E_NOT_OK);
    expect_error(0x01U, ETHTSYN_E_INIT_FAILED);
    /* A rejected configuration leaves the module uninitialized. */
    CHECK(EthTSyn_GetState(CTRL, NULL_PTR) == E_NOT_OK);
    expect_error(0x04U, ETHTSYN_E_UNINIT);
    Det_Clear();
    CHECK(EthTSyn_Init(&EthTSyn_Configuration) == E_OK);
    CHECK(state_of() == ETHTSYN_STATE_WAIT_FOR_SYNC);
}

TEST_CASE(a_two_step_sync_synchronizes_the_time_base)
{
    setup();
    sync_from_master(1, 7U, 100ULL, 50ULL, 1000U, 500U);
    CHECK(state_of() == ETHTSYN_STATE_SYNC);
    CHECK(global_time_ns() == 1000000000500ULL + 150ULL);
    CHECK(global_user_data() == 7U);
    /* A one step Sync carries its own origin time. */
    sync_from_master(0, 8U, 0ULL, 0ULL, 2000U, 1U);
    CHECK(global_time_ns() == 2000000000001ULL);
    CHECK(global_user_data() == 8U);
}

TEST_CASE(foreign_domains_and_other_masters_are_ignored)
{
    unsigned char frame[80];
    unsigned char body[10];

    setup();
    sync_from_master(1, 1U, 0ULL, 0ULL, 3000U, 0U);
    CHECK(global_time_ns() == 3000000000000ULL);
    /* A two step Sync waits for the Follow_Up of its own sequence: another one is dropped. */
    memset(body, 0, sizeof(body));
    inject(frame, build(frame, ETHTSYN_MSG_SYNC, 2U, 0x02U, 0ULL, MasterIdentity, body, 10U));
    put_time(body, 0U, 5000U, 0U);
    inject(frame, build(frame, ETHTSYN_MSG_FOLLOW_UP, 9U, 0U, 0ULL, MasterIdentity, body, 10U));
    CHECK(global_time_ns() == 3000000000000ULL);
    /* A Follow_Up from another master than the Sync is dropped as well. */
    inject(frame, build(frame, ETHTSYN_MSG_SYNC, 3U, 0x02U, 0ULL, MasterIdentity, body, 10U));
    {
        unsigned char other[10];

        memcpy(other, MasterIdentity, 10U);
        other[7] = 0x02U;
        inject(frame, build(frame, ETHTSYN_MSG_FOLLOW_UP, 3U, 0U, 0ULL, other, body, 10U));
    }
    CHECK(global_time_ns() == 3000000000000ULL);
    /* A dropped Sync is not revived: the next pair synchronizes again. */
    inject(frame, build(frame, ETHTSYN_MSG_FOLLOW_UP, 3U, 0U, 0ULL, MasterIdentity, body, 10U));
    CHECK(global_time_ns() == 3000000000000ULL);
    put_time(body, 0U, 4000U, 0U);
    inject(frame, build(frame, ETHTSYN_MSG_SYNC, 4U, 0x02U, 0ULL, MasterIdentity, body, 10U));
    inject(frame, build(frame, ETHTSYN_MSG_FOLLOW_UP, 4U, 0U, 0ULL, MasterIdentity, body, 10U));
    CHECK(global_time_ns() == 4000000000000ULL);
    /* A message of another PTP domain is not for us. */
    put_time(body, 0U, 7000U, 0U);
    (void)build(frame, ETHTSYN_MSG_SYNC, 5U, 0U, 0ULL, MasterIdentity, body, 10U);
    frame[HEADER + 4U] = 1U;
    inject(frame, 54U);
    CHECK(global_time_ns() == 4000000000000ULL);
}

TEST_CASE(the_link_delay_is_measured_and_added_to_the_sync)
{
    setup();
    /* The first Pdelay request goes out with the first main function. */
    request_pdelay(100ULL);
    CHECK(EthTSyn_Host_TxCalls() == 1U);
    /* t2 - t1 = 1000 ns, t3 - t4 = 1500 - 1200 = 300 ns: the delay is 650 ns. */
    answer_pdelay(100ULL, 1000ULL, 500ULL, 1200ULL, OwnIdentity);
    sync_from_master(1, 1U, 0ULL, 0ULL, 5000U, 0U);
    CHECK(global_time_ns() == 5000000000000ULL + 650ULL);
    CHECK(state_of() == ETHTSYN_STATE_SYNC);
}

TEST_CASE(a_pdelay_timeout_keeps_the_last_delay_and_ignores_late_answers)
{
    setup();
    request_pdelay(0ULL);
    answer_pdelay(0ULL, 2000ULL, 0ULL, 0ULL, OwnIdentity);
    /* (2000 + 2000) / 2 = 2000 ns. */
    sync_from_master(1, 1U, 0ULL, 0ULL, 10U, 0U);
    CHECK(global_time_ns() == 10ULL * NS_PER_S + 2000ULL);
    /* Four ticks later the next request is due; it gets no answer within three ticks. */
    EthTSyn_MainFunction();
    EthTSyn_MainFunction();
    EthTSyn_MainFunction();
    EthTSyn_MainFunction();
    request_pdelay(5000ULL);
    CHECK(EthTSyn_Host_TxCalls() == 2U);
    EthTSyn_MainFunction();
    EthTSyn_MainFunction();
    EthTSyn_MainFunction();
    /* A late answer is ignored: the request is no longer pending. */
    answer_pdelay(5000ULL, 9000ULL, 0ULL, 0ULL, OwnIdentity);
    sync_from_master(1, 2U, 0ULL, 0ULL, 20U, 0U);
    CHECK(global_time_ns() == 20ULL * NS_PER_S + 2000ULL);
}

TEST_CASE(a_response_for_another_node_is_ignored)
{
    setup();
    request_pdelay(0ULL);
    answer_pdelay(0ULL, 2000ULL, 0ULL, 0ULL, MasterIdentity);
    sync_from_master(1, 1U, 0ULL, 0ULL, 30U, 0U);
    CHECK(global_time_ns() == 30ULL * NS_PER_S);
}

TEST_CASE(a_missing_timestamp_is_reported)
{
    setup();
    /* No egress time stamp: the request is sent but not awaited. */
    EthTSyn_MainFunction();
    expect_error(0x00U, ETHTSYN_E_TIMESTAMP);
    CHECK(EthTSyn_Host_TxCalls() == 1U);
    answer_pdelay(0ULL, 2000ULL, 0ULL, 0ULL, OwnIdentity);
    sync_from_master(1, 1U, 0ULL, 0ULL, 40U, 0U);
    CHECK(global_time_ns() == 40ULL * NS_PER_S);
}

TEST_CASE(invalid_frames_and_parameters_are_reported)
{
    unsigned char frame[80];
    EthTSyn_StateType state;

    setup();
    /* A frame shorter than the PTP header: the driver would not deliver it, the interface might. */
    memset(frame, 0, sizeof(frame));
    EthTSyn_RxIndication(CTRL, (Eth_FrameType)ETHTSYN_FRAME_TYPE, frame, 20U);
    expect_error(0x03U, ETHTSYN_E_INVALID_PDU);
    /* A Sync without its origin time. */
    (void)build(frame, ETHTSYN_MSG_SYNC, 1U, 0U, 0ULL, MasterIdentity, NULL, 0U);
    inject(frame, 54U);
    expect_error(0x03U, ETHTSYN_E_INVALID_PDU);
    /* A Pdelay_Resp without its body. */
    (void)build(frame, ETHTSYN_MSG_PDELAY_RESP, 1U, 0U, 0ULL, MasterIdentity, NULL, 0U);
    inject(frame, 54U);
    expect_error(0x03U, ETHTSYN_E_INVALID_PDU);
    /* Another EtherType cannot arrive through the dispatch table. */
    EthTSyn_RxIndication(CTRL, (Eth_FrameType)0x0800U, frame, 54U);
    expect_error(0x03U, ETHTSYN_E_INVALID_PDU);
    /* A controller without a time domain. */
    EthTSyn_RxIndication(ETHIF_CTRL_1, (Eth_FrameType)ETHTSYN_FRAME_TYPE, frame, 54U);
    expect_error(0x03U, ETHTSYN_E_PARAM_CTRL);
    EthTSyn_RxIndication(CTRL, (Eth_FrameType)ETHTSYN_FRAME_TYPE, NULL, 54U);
    expect_error(0x03U, ETHTSYN_E_PARAM_POINTER);
    CHECK(EthTSyn_GetState(ETHIF_CTRL_1, &state) == E_NOT_OK);
    expect_error(0x04U, ETHTSYN_E_PARAM_CTRL);
    CHECK(EthTSyn_GetState(CTRL, NULL) == E_NOT_OK);
    expect_error(0x04U, ETHTSYN_E_PARAM_POINTER);
}

TEST_CASE(deinit_reports_uninit)
{
    setup();
    EthTSyn_DeInit();
    CHECK(EthTSyn_GetState(CTRL, NULL) == E_NOT_OK);
    expect_error(0x04U, ETHTSYN_E_UNINIT);
    EthTSyn_DeInit();
    expect_error(0x02U, ETHTSYN_E_UNINIT);
    Det_Clear();
    CHECK(EthTSyn_Init(&EthTSyn_Configuration) == E_OK);
    CHECK(state_of() == ETHTSYN_STATE_WAIT_FOR_SYNC);
}

TEST_LIST(EthTSyn, TEST_ENTRY(services_before_init_report_uninit),
                 TEST_ENTRY(init_rejects_inconsistent_configurations),
                 TEST_ENTRY(a_two_step_sync_synchronizes_the_time_base),
                 TEST_ENTRY(foreign_domains_and_other_masters_are_ignored),
                 TEST_ENTRY(the_link_delay_is_measured_and_added_to_the_sync),
                 TEST_ENTRY(a_pdelay_timeout_keeps_the_last_delay_and_ignores_late_answers),
                 TEST_ENTRY(a_response_for_another_node_is_ignored),
                 TEST_ENTRY(a_missing_timestamp_is_reported),
                 TEST_ENTRY(invalid_frames_and_parameters_are_reported),
                 TEST_ENTRY(deinit_reports_uninit));
