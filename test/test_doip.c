/**
 * @file test_doip.c
 * @module DoIP
 * @brief Host tests of the DoIP server.
 * @description Vehicle identification over UDP, routing activation on TCP,
 *   diagnostic messages to Dcm and back, the refusals of the standard, the
 *   initial inactivity timer and the alive check, in the structure of the
 *   OPEN Alliance TC8 test specification for DoIP.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include <string.h>
#include "harness.h"
#include "Det.h"
#include "Dcm.h"
#include "PduR.h"
#include "PduR_Cfg.h"
#include "TcpIp.h"
#include "TcpIp_Loopback.h"
#include "SoAd.h"
#include "DoIP.h"
#include "TcpIp_Cfg.h"
#include "SoAd_Cfg.h"
#include "DoIP_Cfg.h"
#include "Dcm_Cfg.h"

#define CTRL                    TCPIP_CTRL_0
#define PORT                    SOAD_PORT_DOIP
#define ENTITY                  DOIP_ENTITY_ADDR
#define TESTER_ADDR             DOIP_TESTER_ADDR

extern void (* SoAd_Test_RxHook)(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr);
extern void (* SoAd_Test_ClosedHook)(SoAd_SwConnIdType SwConnId);

/* Last development error of the module, read through Det. */
static int det_last(uint16 ModuleId, uint8 ErrorId)
{
    Det_ErrorType Error;

    return ((Det_GetLastError(&Error) == E_OK) && (Error.Valid == STD_TRUE) &&
            (Error.ModuleId == ModuleId) && (Error.ErrorId == ErrorId)) ? 1 : 0;
}

static void setup(void)
{
    Det_Clear();
    CHECK(TcpIp_Init(&TcpIp_Configuration) == E_OK);
    CHECK(TcpIp_IpConfig(CTRL) == E_OK);
    CHECK(SoAd_Init(&SoAd_Configuration) == E_OK);
    SoAd_Test_RxHook = &DoIP_RxIndication;
    SoAd_Test_ClosedHook = &DoIP_ConnClosed;
    PduR_Init(&PduR_Configuration);
    Dcm_Init(&Dcm_Configuration);
    CHECK(DoIP_Init(&DoIP_Configuration) == E_OK);
}

/* Build a DoIP message. */
static uint16 build_msg(unsigned char * Msg, unsigned int Type, const unsigned char * Payload, unsigned int Length)
{
    Msg[0] = 0x02U;
    Msg[1] = 0xFDU;
    Msg[2] = (unsigned char)(Type >> 8);
    Msg[3] = (unsigned char)Type;
    Msg[4] = 0U;
    Msg[5] = 0U;
    Msg[6] = (unsigned char)(Length >> 8);
    Msg[7] = (unsigned char)Length;
    memcpy(&Msg[8], Payload, Length);
    return (uint16)(Length + 8U);
}

/* Send a DoIP message over the TCP connection of the tester. */
static Std_ReturnType send_msg(TcpIp_LoopTesterType Tester, unsigned int Type, const unsigned char * Payload, unsigned int Length)
{
    unsigned char Msg[300];

    return TcpIp_Loop_TesterSend(Tester, Msg, build_msg(Msg, Type, Payload, Length));
}

/* Send a DoIP message over UDP to the port of the ECU. */
static Std_ReturnType send_udp(unsigned int Type, const unsigned char * Payload, unsigned int Length)
{
    unsigned char Msg[300];

    return TcpIp_Loop_TesterSendTo(PORT, Msg, build_msg(Msg, Type, Payload, Length));
}

/* Receive one message of the ECU and return its payload type; 0 when nothing arrived. */
static unsigned int recv_msg(TcpIp_LoopTesterType Tester, unsigned char * Payload, unsigned int * LengthPtr)
{
    unsigned char Msg[600];
    unsigned int Total = TcpIp_Loop_TesterReceive(Tester, Msg, sizeof(Msg));
    unsigned int Type = 0U;

    if (Total >= 8U)
    {
        CHECK((Msg[0] == 0x02U) && (Msg[1] == 0xFDU));
        Type = ((unsigned int)Msg[2] << 8) | (unsigned int)Msg[3];
        *LengthPtr = ((unsigned int)Msg[6] << 8) | (unsigned int)Msg[7];
        CHECK(Total == (8U + *LengthPtr));
        if (Total == (8U + *LengthPtr))
        {
            memcpy(Payload, &Msg[8], *LengthPtr);
        }
    }
    return Type;
}

static unsigned int activation(unsigned char * Payload, unsigned int Tester)
{
    Payload[0] = (unsigned char)(Tester >> 8);
    Payload[1] = (unsigned char)Tester;
    Payload[2] = 0U;
    Payload[3] = 0U;
    Payload[4] = 0U;
    Payload[5] = 0U;
    Payload[6] = 0U;
    return 7U;
}

static unsigned int diagnostic(unsigned char * Payload, unsigned int Target, const unsigned char * Data, unsigned int Length)
{
    unsigned int Index;

    Payload[0] = (unsigned char)(TESTER_ADDR >> 8);
    Payload[1] = (unsigned char)(TESTER_ADDR & 0xFFU);
    Payload[2] = (unsigned char)(Target >> 8);
    Payload[3] = (unsigned char)Target;
    for (Index = 0U; Index < Length; Index++)
    {
        Payload[4U + Index] = Data[Index];
    }
    return 4U + Length;
}

/* Connect and activate routing; return the tester socket. */
static TcpIp_LoopTesterType activated(void)
{
    TcpIp_LoopTesterType Tester = TcpIp_Loop_TesterConnect(PORT);
    unsigned char Payload[16];
    unsigned int Length;

    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    Length = activation(Payload, TESTER_ADDR);
    CHECK(send_msg(Tester, 0x0005U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0006U);
    CHECK(Payload[4] == 0x10U);
    return Tester;
}

static void doip_vehicle_identification_is_answered_with_the_announcement(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[64];
    unsigned int Length;

    setup();
    Tester = TcpIp_Loop_TesterUdp(PORT);
    CHECK(Tester >= 0);
    /* Request without VIN and request with the EID: both announce the entity. */
    CHECK(send_udp(0x0002U, Payload, 0U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0003U);
    CHECK(Length == 33U);
    CHECK(memcmp(&Payload[0], "WP0ZZZ999ZBA00123", 17U) == 0);
    CHECK(((unsigned int)Payload[17] << 8 | Payload[18]) == ENTITY);
    CHECK(Payload[31] == 0x00U);
    CHECK(Payload[32] == 0x10U);
    Length = 6U;
    memcpy(Payload, "\x01\x02\x03\x04\x05\x06", 6U);
    CHECK(send_udp(0x0004U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0003U);
    /* The announcement carries the EID and the GID of the configuration. */
    CHECK((Payload[19] == 0x01U) && (Payload[25] == 0x11U));
}

static void doip_malformed_headers_are_refused(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Msg[16];
    unsigned char Payload[64];
    unsigned int Length;

    setup();
    Tester = TcpIp_Loop_TesterUdp(PORT);
    /* Wrong protocol version: generic negative acknowledgement with the rejected header. */
    Msg[0] = 0x01U;
    Msg[1] = 0xFDU;
    Msg[2] = 0x00U;
    Msg[3] = 0x02U;
    memset(&Msg[4], 0, 4U);
    CHECK(TcpIp_Loop_TesterSendTo(PORT, Msg, 8U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0001U);
    CHECK((Length == 9U) && (Payload[0] == 0x00U) && (Payload[1] == 0x01U));
    /* An unsupported payload type is refused with code 0x03. */
    CHECK(send_udp(0x1234U, Payload, 0U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0001U);
    CHECK(Payload[0] == 0x03U);
    /* Wrong inverse version over TCP closes the connection. */
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    Msg[0] = 0x02U;
    Msg[1] = 0x00U;
    CHECK(TcpIp_Loop_TesterSend(Tester, Msg, 8U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0001U);
    TcpIp_MainFunction(CTRL);
    {
        DoIP_ConnStateType State = DOIP_CONN_REGISTERED;

        CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
        CHECK(State == DOIP_CONN_IDLE);
    }
}

static void doip_diagnostic_message_needs_routing_activation(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[16];
    unsigned int Length;
    const unsigned char Request[3] = {0x22U, 0xF1U, 0x90U};

    setup();
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    Length = diagnostic(Payload, ENTITY, Request, 3U);
    CHECK(send_msg(Tester, 0x0009U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0001U);
    CHECK(Payload[0] == 0x05U);
    {
        DoIP_ConnStateType State = DOIP_CONN_REGISTERED;

        CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
        CHECK(State == DOIP_CONN_INIT);
    }
}

static void doip_routing_activation_registers_the_tester(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[16];
    unsigned int Length;
    DoIP_ConnStateType State;

    setup();
    /* An unknown tester address is refused with 0x00 and the socket is closed. */
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    Length = activation(Payload, 0x1234U);
    CHECK(send_msg(Tester, 0x0005U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0006U);
    CHECK((Length == 9U) && (Payload[4] == 0x00U));
    DoIP_MainFunction(0U);
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_IDLE);
    /* An unsupported activation type is refused with 0x06 and the socket is closed. */
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    Length = activation(Payload, TESTER_ADDR);
    Payload[2] = 0x01U;
    CHECK(send_msg(Tester, 0x0005U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0006U);
    CHECK(Payload[4] == 0x06U);
    DoIP_MainFunction(0U);
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_IDLE);
    /* A wrong payload length is refused with the generic header negative acknowledgement. */
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    CHECK(send_msg(Tester, 0x0005U, Payload, 8U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0001U);
    CHECK(Payload[0] == 0x04U);
    /* The default activation succeeds and registers the tester. */
    Length = activation(Payload, TESTER_ADDR);
    CHECK(send_msg(Tester, 0x0005U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0006U);
    CHECK((Payload[4] == 0x10U) && (((unsigned int)Payload[0] << 8 | Payload[1]) == TESTER_ADDR));
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_REGISTERED);
    /* The same activation again only confirms the registration; another source is refused with 0x02. */
    Length = activation(Payload, TESTER_ADDR);
    CHECK(send_msg(Tester, 0x0005U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0006U);
    CHECK(Payload[4] == 0x10U);
    Length = activation(Payload, 0x0E81U);
    CHECK(send_msg(Tester, 0x0005U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0006U);
    CHECK(Payload[4] == 0x02U);
    DoIP_MainFunction(0U);
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_IDLE);
}
static void doip_diagnostic_message_reaches_dcm_and_the_answer_returns(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[64];
    unsigned int Length;
    const unsigned char Request[3] = {0x22U, 0xF1U, 0x90U};

    setup();
    Tester = activated();
    Length = diagnostic(Payload, ENTITY, Request, 3U);
    CHECK(send_msg(Tester, 0x0009U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    /* Positive acknowledgement of the diagnostic message, then the answer of Dcm. */
    CHECK(recv_msg(Tester, Payload, &Length) == 0x000AU);
    CHECK((Length == 5U) && (Payload[4] == 0x00U));
    {
        unsigned int Cycle;

        for (Cycle = 0U; Cycle < 3U; Cycle++)
        {
            Dcm_MainFunction();
        }
    }
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0009U);
    CHECK(Length > 5U);
    CHECK((Payload[0] == (unsigned char)(ENTITY >> 8)) && (Payload[2] == (unsigned char)(TESTER_ADDR >> 8)));
    CHECK((Payload[4] == 0x62U) && (Payload[5] == 0xF1U) && (Payload[6] == 0x90U));
    /* The answer came through the DoIP transmit route of PduR: Dcm is free for the next request. */
    Length = diagnostic(Payload, ENTITY, Request, 3U);
    CHECK(send_msg(Tester, 0x0009U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x000AU);
    {
        unsigned int Cycle;

        for (Cycle = 0U; Cycle < 3U; Cycle++)
        {
            Dcm_MainFunction();
        }
    }
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0009U);
}

static void doip_unknown_target_address_is_refused(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[300];
    unsigned int Length;
    const unsigned char Request[2] = {0x10U, 0x03U};

    setup();
    Tester = activated();
    Length = diagnostic(Payload, 0x1234U, Request, 2U);
    CHECK(send_msg(Tester, 0x0009U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x000BU);
    CHECK((Length == 7U) && (Payload[4] == 0x02U));
    /* A message longer than the configured maximum is refused with 0x03. */
    Length = diagnostic(Payload, ENTITY, Request, 2U);
    (void)memset(&Payload[Length], 0x00U, 200U);
    Length += 200U;
    CHECK(send_msg(Tester, 0x0009U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0001U);
    CHECK(Payload[0] == 0x01U);
}

static void doip_connection_without_activation_is_closed_after_the_initial_time(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[16];
    unsigned int Length;
    DoIP_ConnStateType State;

    setup();
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    /* Nothing arrives on the connection: the initial inactivity time releases it. */
    DoIP_MainFunction(2100U);
    TcpIp_MainFunction(CTRL);
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_IDLE);
    /* The socket is free again: the next tester gets the first connection. */
    CHECK(TcpIp_Loop_TesterConnect(PORT) >= 0);
    TcpIp_MainFunction(CTRL);
    Length = activation(Payload, TESTER_ADDR);
    CHECK(send_msg(Tester, 0x0005U, Payload, Length) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0006U);
}

static void doip_silent_connection_gets_an_alive_check(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[16];
    unsigned int Length;
    DoIP_ConnStateType State;

    setup();
    Tester = activated();
    /* The general inactivity time sends the alive check request. */
    DoIP_MainFunction(5100U);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0007U);
    CHECK((Length == 4U) && (Payload[0] == (unsigned char)(TESTER_ADDR >> 8)));
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_ALIVE_CHECK);
    /* The tester answers: the connection stays registered. */
    Payload[0] = (unsigned char)(TESTER_ADDR >> 8);
    Payload[1] = (unsigned char)(TESTER_ADDR & 0xFFU);
    Payload[2] = (unsigned char)(ENTITY >> 8);
    Payload[3] = (unsigned char)(ENTITY & 0xFFU);
    CHECK(send_msg(Tester, 0x0008U, Payload, 4U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_REGISTERED);
    /* Without an answer the connection is closed after the alive check time. */
    DoIP_MainFunction(5100U);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x0007U);
    DoIP_MainFunction(600U);
    TcpIp_MainFunction(CTRL);
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, &State) == E_OK);
    CHECK(State == DOIP_CONN_IDLE);
}

static void doip_entity_status_reports_the_connections(void)
{
    TcpIp_LoopTesterType Tester;
    unsigned char Payload[16];
    unsigned int Length;
    DoIP_ConnStateType State;

    setup();
    Tester = activated();
    CHECK(send_msg(Tester, 0x4001U, Payload, 0U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(recv_msg(Tester, Payload, &Length) == 0x4002U);
    CHECK((Length == 3U) && (Payload[1] == 2U) && (Payload[2] == 1U));
    /* Development errors: wrong connection, null pointer and the transmit route without a request. */
    CHECK(DoIP_GetConnState(SOAD_CONN_UDP, &State) == E_NOT_OK);
    CHECK(det_last(DOIP_MODULE_ID, DOIP_E_INVALID_CONN));
    CHECK(DoIP_GetConnState(SOAD_CONN_TCP_1, NULL_PTR) == E_NOT_OK);
    CHECK(det_last(DOIP_MODULE_ID, DOIP_E_PARAM_POINTER));
    {
        PduInfoType Info;

        Info.SduDataPtr = NULL_PTR;
        Info.SduLength = 1U;
        CHECK(DoIP_Transmit(9U, &Info) == E_NOT_OK);
        CHECK(det_last(DOIP_MODULE_ID, DOIP_E_INVALID_ID));
    }
}

TEST_LIST(DoIP,
    TEST_ENTRY(doip_vehicle_identification_is_answered_with_the_announcement),
    TEST_ENTRY(doip_malformed_headers_are_refused),
    TEST_ENTRY(doip_diagnostic_message_needs_routing_activation),
    TEST_ENTRY(doip_routing_activation_registers_the_tester),
    TEST_ENTRY(doip_diagnostic_message_reaches_dcm_and_the_answer_returns),
    TEST_ENTRY(doip_unknown_target_address_is_refused),
    TEST_ENTRY(doip_connection_without_activation_is_closed_after_the_initial_time),
    TEST_ENTRY(doip_silent_connection_gets_an_alive_check),
    TEST_ENTRY(doip_entity_status_reports_the_connections));
