/**
 * @file test_tcpip.c
 * @module TcpIp
 * @brief Host tests of the TCP/IP abstraction and the socket adaptor.
 * @description Sockets over the loopback engine: controller address,
 *   datagrams, accepted connections, the limit of connections, sending on
 *   a connection and closing it from the tester.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include "harness.h"
#include "Det.h"
#include "Det.h"
#include "TcpIp.h"
#include "TcpIp_Loopback.h"
#include "SoAd.h"
#include "TcpIp_Cfg.h"
#include "SoAd_Cfg.h"

#define CTRL                    TCPIP_CTRL_0
#define PORT                    SOAD_PORT_DOIP

static unsigned int RxCount[SOAD_MAX_CONNS_CFG];
static unsigned char RxData[SOAD_MAX_CONNS_CFG][64];
static unsigned int RxLen[SOAD_MAX_CONNS_CFG];
static unsigned int TxConfirm;
static unsigned int TxFailed;

/* Hooks of the tests that route the messages to a module instead of counting them. */
void (* SoAd_Test_RxHook)(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr) = NULL_PTR;
void (* SoAd_Test_ClosedHook)(SoAd_SwConnIdType SwConnId) = NULL_PTR;

void SoAd_Test_ConnClosed(SoAd_SwConnIdType SwConnId)
{
    if (SoAd_Test_ClosedHook != NULL_PTR)
    {
        SoAd_Test_ClosedHook(SwConnId);
    }
}

void SoAd_Test_RxIndication(SoAd_SwConnIdType SwConnId, const PduInfoType * PduInfoPtr)
{
    unsigned int Index;

    if (SoAd_Test_RxHook != NULL_PTR)
    {
        SoAd_Test_RxHook(SwConnId, PduInfoPtr);
        return;
    }

    CHECK(SwConnId < SOAD_MAX_CONNS_CFG);
    CHECK(PduInfoPtr != NULL_PTR);
    RxCount[SwConnId]++;
    RxLen[SwConnId] = (unsigned int)PduInfoPtr->SduLength;
    CHECK(PduInfoPtr->SduLength <= sizeof(RxData[0]));
    for (Index = 0U; Index < PduInfoPtr->SduLength; Index++)
    {
        RxData[SwConnId][Index] = PduInfoPtr->SduDataPtr[Index];
    }
}

void SoAd_Test_TxConfirmation(SoAd_SwConnIdType SwConnId, Std_ReturnType Result)
{
    CHECK(SwConnId < SOAD_MAX_CONNS_CFG);
    TxConfirm++;
    if (Result != E_OK)
    {
        TxFailed++;
    }
}

static int det_last(uint16 ModuleId, uint8 ErrorId)
{
    Det_ErrorType Error;

    return ((Det_GetLastError(&Error) == E_OK) && (Error.Valid == STD_TRUE) &&
            (Error.ModuleId == ModuleId) && (Error.ErrorId == ErrorId)) ? 1 : 0;
}

static void setup(void)
{
    unsigned int Index;

    for (Index = 0U; Index < SOAD_MAX_CONNS_CFG; Index++)
    {
        RxCount[Index] = 0U;
        RxLen[Index] = 0U;
    }
    TxConfirm = 0U;
    TxFailed = 0U;
    Det_Clear();
    CHECK(TcpIp_Init(&TcpIp_Configuration) == E_OK);
    CHECK(TcpIp_IpConfig(CTRL) == E_OK);
    CHECK(SoAd_Init(&SoAd_Configuration) == E_OK);
}

static Std_ReturnType send_pdu(SoAd_SwConnIdType SwConnId, unsigned char First, unsigned int Length)
{
    PduInfoType Info;
    static unsigned char Data[64];
    unsigned int Index;

    for (Index = 0U; Index < Length; Index++)
    {
        Data[Index] = (unsigned char)(First + Index);
    }
    Info.SduDataPtr = Data;
    Info.SduLength = Length;
    return SoAd_IfTransmit(SwConnId, &Info);
}

static void tcpip_reports_a_missing_configuration(void)
{
    TcpIp_SocketIdType Sock = 0U; /* TcpIp leaves it untouched before initialization. */
    TcpIp_StateType State;

    Det_Clear();
    CHECK(TcpIp_Socket(TCPIP_AF_INET, TCPIP_PROT_TCP, &Sock) == E_NOT_OK);
    CHECK(Sock == 0U);
    CHECK(det_last(TCPIP_MODULE_ID, TCPIP_E_UNINIT));
    CHECK(TcpIp_GetState(CTRL, &State) == E_NOT_OK);
    CHECK(SoAd_IfTransmit(SOAD_CONN_UDP, NULL_PTR) == E_NOT_OK);
    CHECK(det_last(SOAD_MODULE_ID, SOAD_E_UNINIT));
    TcpIp_MainFunction(CTRL);
    CHECK(det_last(TCPIP_MODULE_ID, TCPIP_E_UNINIT));
}

static void tcpip_controller_takes_its_address(void)
{
    TcpIp_SockAddrInetType Addr;
    TcpIp_StateType State;

    setup();
    CHECK(TcpIp_GetState(CTRL, &State) == E_OK);
    CHECK(State == TCPIP_STATE_ONLINE);
    CHECK(TcpIp_GetLocalAddr(CTRL, 0U, &Addr) == E_OK);
    CHECK(Addr.Domain == TCPIP_AF_INET);
    CHECK((Addr.Addr[0] == 192U) && (Addr.Addr[1] == 168U) && (Addr.Addr[3] == 10U));
    CHECK(TcpIp_GetLocalAddr(CTRL, 1U, &Addr) == E_NOT_OK);
    CHECK(det_last(TCPIP_MODULE_ID, TCPIP_E_INVALID_ADDR));
    CHECK(TcpIp_IpConfig(9U) == E_NOT_OK);
    CHECK(det_last(TCPIP_MODULE_ID, TCPIP_E_INVALID_CTRL));
}

static void soad_delivers_a_datagram_to_the_user_of_the_port(void)
{
    TcpIp_SockAddrInetType Remote;
    const unsigned char Request[3] = {1U, 2U, 3U};

    setup();
    CHECK(TcpIp_Loop_TesterSendTo(PORT, Request, 3U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(RxCount[SOAD_CONN_UDP] == 1U);
    CHECK(RxLen[SOAD_CONN_UDP] == 3U);
    CHECK((RxData[SOAD_CONN_UDP][0] == 1U) && (RxData[SOAD_CONN_UDP][2] == 3U));
    CHECK(RxCount[SOAD_CONN_TCP_LISTEN] == 0U);
    CHECK(SoAd_GetRemoteAddr(SOAD_CONN_UDP, &Remote) == E_OK);
    CHECK((Remote.Addr[0] == 127U) && (Remote.Addr[3] == 1U));
    CHECK(Remote.Port == PORT);
    /* The answer goes back to the sender of the datagram. */
    CHECK(TcpIp_Loop_TesterUdp(PORT) == 0);
    CHECK(send_pdu(SOAD_CONN_UDP, 0x10U, 2U) == E_OK);
}

static void soad_answer_reaches_the_tester_socket(void)
{
    unsigned char Answer[8];
    TcpIp_LoopTesterType Tester;

    setup();
    Tester = TcpIp_Loop_TesterUdp(PORT);
    CHECK(Tester >= 0);
    Answer[0] = 0U;
    CHECK(TcpIp_Loop_TesterSendTo(PORT, Answer, 1U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(RxCount[SOAD_CONN_UDP] == 1U);
    /* Without a datagram received first, the user has no sender to answer. */
    CHECK(send_pdu(SOAD_CONN_UDP, 0x20U, 3U) == E_OK);
    CHECK(TcpIp_Loop_TesterReceive(Tester, Answer, sizeof(Answer)) == 3U);
    CHECK(Answer[0] == 0x20U);
    /* A datagram to a port nobody listens on is dropped. */
    CHECK(TcpIp_Loop_TesterSendTo(13401U, Answer, 1U) == E_NOT_OK);
}
static void soad_hands_an_accepted_connection_to_the_next_free_connection(void)
{
    TcpIp_SockAddrInetType Remote;
    TcpIp_LoopTesterType Tester;
    unsigned char Answer[8];

    setup();
    /* Sending on the listening connection is not a transmission to a peer. */
    CHECK(send_pdu(SOAD_CONN_TCP_LISTEN, 1U, 2U) == E_NOT_OK);
    CHECK(TxFailed == 1U);
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    CHECK(send_pdu(SOAD_CONN_TCP_1, 0x30U, 2U) == E_OK);
    CHECK(TcpIp_Loop_TesterReceive(Tester, Answer, sizeof(Answer)) == 2U);
    CHECK((Answer[0] == 0x30U) && (Answer[1] == 0x31U));
    CHECK(TcpIp_Loop_TesterSend(Tester, Answer, 4U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(RxCount[SOAD_CONN_TCP_1] == 1U);
    CHECK(RxLen[SOAD_CONN_TCP_1] == 4U);
    CHECK(RxCount[SOAD_CONN_TCP_LISTEN] == 0U);
    CHECK(SoAd_GetRemoteAddr(SOAD_CONN_TCP_1, &Remote) == E_OK);
    CHECK((Remote.Addr[0] == 127U) && (Remote.Port != 0U));
    /* A second connection goes to the second free connection. */
    CHECK(TcpIp_Loop_TesterConnect(PORT) >= 0);
    TcpIp_MainFunction(CTRL);
    CHECK(TcpIp_Loop_TesterSend(Tester, Answer, 1U) == E_OK);
    TcpIp_MainFunction(CTRL);
    CHECK(RxCount[SOAD_CONN_TCP_1] == 2U);
    CHECK(RxCount[SOAD_CONN_TCP_2] == 0U);
    /* The third connection is refused: the group holds two. */
    CHECK(TcpIp_Loop_TesterConnect(PORT) < 0);
}

static void soad_frees_a_connection_closed_by_the_tester(void)
{
    TcpIp_LoopTesterType Tester;

    setup();
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    CHECK(send_pdu(SOAD_CONN_TCP_1, 0x40U, 1U) == E_OK);
    TcpIp_Loop_TesterClose(Tester);
    TcpIp_MainFunction(CTRL);
    CHECK(send_pdu(SOAD_CONN_TCP_1, 0x40U, 1U) == E_NOT_OK);
    CHECK(det_last(SOAD_MODULE_ID, SOAD_E_INVALID_CONN));
    /* The freed connection is taken by the next accepted connection. */
    Tester = TcpIp_Loop_TesterConnect(PORT);
    CHECK(Tester >= 0);
    TcpIp_MainFunction(CTRL);
    CHECK(send_pdu(SOAD_CONN_TCP_1, 0x41U, 1U) == E_OK);
    CHECK(SoAd_Close(SOAD_CONN_TCP_1, STD_FALSE) == E_OK);
    CHECK(SoAd_Close(SOAD_CONN_TCP_1, STD_FALSE) == E_NOT_OK);
    CHECK(TcpIp_Loop_TesterConnect(PORT) >= 0);
    TcpIp_MainFunction(CTRL);
    CHECK(send_pdu(SOAD_CONN_TCP_1, 0x42U, 1U) == E_OK);
}

static void soad_rejects_invalid_connections_and_pointers(void)
{
    TcpIp_SocketIdType Sock;

    setup();
    CHECK(SoAd_Close(SOAD_MAX_CONNS_CFG, STD_TRUE) == E_NOT_OK);
    CHECK(det_last(SOAD_MODULE_ID, SOAD_E_INVALID_CONN));
    CHECK(SoAd_IfTransmit(SOAD_CONN_UDP, NULL_PTR) == E_NOT_OK);
    CHECK(det_last(SOAD_MODULE_ID, SOAD_E_PARAM_POINTER));
    CHECK(TcpIp_Send(0U, NULL_PTR, 1U, NULL_PTR) == E_NOT_OK);
    CHECK(det_last(TCPIP_MODULE_ID, TCPIP_E_PARAM_DATA_LENGTH));
    CHECK(TcpIp_Socket(TCPIP_AF_INET, TCPIP_PROT_TCP, &Sock) == E_OK);
    CHECK(TcpIp_Connect(Sock, NULL_PTR) == E_NOT_OK);
    CHECK(det_last(TCPIP_MODULE_ID, TCPIP_E_PARAM_POINTER));
    TcpIp_MainFunction(9U);
    CHECK(det_last(TCPIP_MODULE_ID, TCPIP_E_INVALID_CTRL));
}

TEST_LIST(TcpIp,
    TEST_ENTRY(tcpip_reports_a_missing_configuration),
    TEST_ENTRY(tcpip_controller_takes_its_address),
    TEST_ENTRY(soad_delivers_a_datagram_to_the_user_of_the_port),
    TEST_ENTRY(soad_answer_reaches_the_tester_socket),
    TEST_ENTRY(soad_hands_an_accepted_connection_to_the_next_free_connection),
    TEST_ENTRY(soad_frees_a_connection_closed_by_the_tester),
    TEST_ENTRY(soad_rejects_invalid_connections_and_pointers));
