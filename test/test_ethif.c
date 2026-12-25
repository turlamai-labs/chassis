/**
 * @file test_ethif.c
 * @module Test
 * @brief Unit tests of the Ethernet interface on the reference driver.
 * @description
 *   Two controllers share the wire of the reference driver. Controller 0
 *   sends untagged frames, controller 1 tags its frames with VLAN 7 and
 *   starts offline. The tests follow the structure of the OPEN Alliance
 *   TC8 Ethernet test specification where a case applies: controller
 *   start-up, buffer handling, VLAN tagging and physical address filtering.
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

#define CTRL_A                  ETHIF_CTRL_0
#define CTRL_B                  ETHIF_CTRL_1
#define VLAN_B                  ETHIF_CTRL_1_VLAN_ID
#define FRAME_HEADER            12U

static const unsigned char AddrA[ETH_PHYS_ADDR_LEN] = {0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x01U};
static const unsigned char AddrB[ETH_PHYS_ADDR_LEN] = {0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x02U};

/* Frames the users received and the confirmations they saw. */
void EthIf_Test_Receive(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr, uint16 LenByte);
void EthIf_Test_Confirm(uint8 CtrlIdx, Eth_BufIdxType BufIdx);
static unsigned int Received[2];
static unsigned int ReceivedType[8];
static unsigned int ReceivedLen[8];
static unsigned char ReceivedData[8][1600];
static unsigned int Confirmed;

void EthIf_Test_Receive(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr, uint16 LenByte)
{
    if (Received[CtrlIdx] < 8U)
    {
        const unsigned int index = Received[CtrlIdx];
        ReceivedType[index] = FrameType;
        ReceivedLen[index] = LenByte;
        memcpy(ReceivedData[index], DataPtr, LenByte);
        Received[CtrlIdx]++;
    }
}

void EthIf_Test_Confirm(uint8 CtrlIdx, Eth_BufIdxType BufIdx)
{
    (void)CtrlIdx;
    (void)BufIdx;
    Confirmed++;
}

/* Starts both controllers on the wire of the reference driver. */
static void setup(void)
{
    Det_Clear();
    Eth_Host_Reset();
    Eth_Init(&Eth_Configuration);
    EthIf_Init(&EthIf_Configuration);
    memset(Received, 0, sizeof(Received));
    memset(ReceivedType, 0, sizeof(ReceivedType));
    memset(ReceivedLen, 0, sizeof(ReceivedLen));
    Confirmed = 0U;
    Eth_Host_SetPeer(CTRL_A, CTRL_B);
    Eth_Host_SetPeer(CTRL_B, CTRL_A);
    CHECK(EthIf_SetControllerMode(CTRL_A, ETHIF_CS_ACTIVE) == E_OK);
    CHECK(EthIf_SetControllerMode(CTRL_B, ETHIF_CS_ACTIVE) == E_OK);
    CHECK(EthIf_SetTxModeState(CTRL_B, ETHIF_TX_ONLINE) == E_OK);
}

/* Builds one frame for a controller: EtherType, then a payload of a byte. */
static uint16 buildFrame(unsigned char * Buffer, const unsigned char * Destination, unsigned int EtherType,
                        unsigned char Fill, unsigned int Payload)
{
    unsigned int index;
    for (index = 0U; index < ETH_PHYS_ADDR_LEN; index++)
    {
        Buffer[index] = Destination[index];
        Buffer[ETH_PHYS_ADDR_LEN + index] = 0U;
    }
    Buffer[FRAME_HEADER] = (unsigned char)(EtherType >> 8);
    Buffer[FRAME_HEADER + 1U] = (unsigned char)EtherType;
    for (index = 0U; index < Payload; index++)
    {
        Buffer[FRAME_HEADER + 2U + index] = Fill;
    }
    return (uint16)(FRAME_HEADER + 2U + Payload);
}

/* Sends one frame through the interface of a controller. */
static Std_ReturnType sendFrame(uint8 CtrlIdx, const unsigned char * Destination, unsigned int EtherType,
                                unsigned char Fill, unsigned int Payload)
{
    Eth_BufIdxType buf;
    uint16 len = 0U;
    Eth_DataType * data = NULL;
    BufReq_ReturnType provided = EthIf_ProvideTxBuffer(CtrlIdx, &buf, &len, &data);
    Std_ReturnType result = E_NOT_OK;

    if (provided == BUFREQ_OK)
    {
        len = buildFrame(data, Destination, EtherType, Fill, Payload);
        result = EthIf_Transmit(CtrlIdx, buf, (Eth_FrameType)EtherType, STD_FALSE, len, ETH_CRC_END);
    }
    return result;
}

TEST_CASE(ethif_reports_a_missing_configuration)
{
    Det_ErrorType error;
    EthIf_ControllerModeType mode;
    Eth_Host_Reset();
    Eth_Init(&Eth_Configuration);
    EthIf_Init(NULL_PTR);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == ETHIF_MODULE_ID);
    CHECK(error.ErrorId == ETHIF_E_PARAM_POINTER);
    /* Every service refuses to work without a configuration. */
    CHECK(EthIf_GetControllerMode(CTRL_A, &mode) == E_NOT_OK);
    CHECK(EthIf_SetControllerMode(CTRL_A, ETHIF_CS_ACTIVE) == E_NOT_OK);
}

TEST_CASE(ethif_controller_modes_follow_the_driver)
{
    EthIf_ControllerModeType mode = ETHIF_CS_UNINIT;
    Eth_ModeType driverMode = ETH_MODE_DOWN;
    Eth_DuplexModeType duplex = ETH_HALF_DUPLEX;
    Eth_BusSpeedType speed = ETH_SPEED_10MBIT;
    unsigned char address[ETH_PHYS_ADDR_LEN];
    unsigned int index;

    Det_Clear();
    Eth_Host_Reset();
    Eth_Init(&Eth_Configuration);
    EthIf_Init(&EthIf_Configuration);
    CHECK(EthIf_GetControllerMode(CTRL_A, &mode) == E_OK);
    CHECK(mode == ETHIF_CS_DOWN);
    /* A controller that is not configured and an unknown mode are refused. */
    CHECK(EthIf_SetControllerMode(3U, ETHIF_CS_ACTIVE) == E_NOT_OK);
    CHECK(EthIf_SetControllerMode(CTRL_A, ETHIF_CS_UNINIT) == E_NOT_OK);
    CHECK(EthIf_SetControllerMode(CTRL_A, ETHIF_CS_ACTIVE) == E_OK);
    CHECK((EthIf_GetControllerMode(CTRL_A, &mode) == E_OK) && (mode == ETHIF_CS_ACTIVE));
    CHECK((Eth_GetControllerMode(CTRL_A, &driverMode) == E_OK) && (driverMode == ETH_MODE_ACTIVE));
    CHECK(EthIf_SetControllerMode(CTRL_A, ETHIF_CS_DOWN) == E_OK);
    CHECK((Eth_GetControllerMode(CTRL_A, &driverMode) == E_OK) && (driverMode == ETH_MODE_DOWN));
    /* Link properties and the physical address come from the driver. */
    CHECK((EthIf_GetDuplexMode(CTRL_A, &duplex) == E_OK) && (duplex == ETH_FULL_DUPLEX));
    CHECK((EthIf_GetBusSpeed(CTRL_A, &speed) == E_OK) && (speed == ETH_SPEED_100MBIT));
    CHECK((EthIf_GetPhysAddr(CTRL_A, address) == E_OK) && (memcmp(address, AddrA, ETH_PHYS_ADDR_LEN) == 0));
    address[5] = 0x9AU;
    CHECK(EthIf_SetPhysAddr(CTRL_A, address) == E_OK);
    memset(address, 0, sizeof(address));
    CHECK((EthIf_GetPhysAddr(CTRL_A, address) == E_OK) && (address[5] == 0x9AU));
    for (index = 0U; index < ETH_PHYS_ADDR_LEN; index++)
    {
        address[index] = AddrA[index];
    }
    CHECK(EthIf_SetPhysAddr(CTRL_A, address) == E_OK);
}

TEST_CASE(ethif_provides_buffers_only_to_active_online_controllers)
{
    Eth_BufIdxType buf;
    uint16 len;
    Eth_DataType * data;
    unsigned int index;
    setup();
    /* Controller B is online by default; offline it hands out nothing. */
    CHECK(EthIf_SetTxModeState(CTRL_B, ETHIF_TX_OFFLINE) == E_OK);
    len = 0U;
    CHECK(EthIf_ProvideTxBuffer(CTRL_B, &buf, &len, &data) == BUFREQ_NOT_OK);
    /* Controller A hands out its four buffers, then reports busy. */
    for (index = 0U; index < 4U; index++)
    {
        len = 0U;
        CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_OK);
        CHECK(buf == (Eth_BufIdxType)index);
        CHECK(len == 1518U);
        CHECK(data != NULL);
    }
    CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_BUSY);
    /* A dropped buffer is free again. */
    CHECK(EthIf_DropTxBuffer(CTRL_A, 2U) == E_OK);
    CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_OK);
    CHECK(buf == 2U);
    /* A stopped controller hands out nothing. */
    CHECK(EthIf_SetControllerMode(CTRL_A, ETHIF_CS_DOWN) == E_OK);
    CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_NOT_OK);
    /* NULL pointers are development errors. */
    Det_Clear();
    CHECK(EthIf_ProvideTxBuffer(CTRL_A, NULL, &len, &data) == BUFREQ_NOT_OK);
    {
        Det_ErrorType error;
        CHECK((Det_GetLastError(&error) == E_OK) && (error.ErrorId == ETHIF_E_PARAM_POINTER));
    }
}

TEST_CASE(ethif_sends_a_frame_to_the_user_of_its_ethertype)
{
    setup();
    CHECK(sendFrame(CTRL_A, AddrB, ETH_FRAME_TYPE_IPV4, 0x5AU, 20U) == E_OK);
    CHECK(Eth_Host_TxQueueCount(CTRL_A) == 1U);
    /* Nothing arrives before the driver runs. */
    CHECK(Received[CTRL_B] == 0U);
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 1U);
    CHECK(ReceivedType[0] == ETH_FRAME_TYPE_IPV4);
    CHECK(ReceivedLen[0] == 34U);
    CHECK(memcmp(ReceivedData[0], AddrB, ETH_PHYS_ADDR_LEN) == 0);
    /* The source address on the wire is the address of the sender. */
    CHECK(memcmp(&ReceivedData[0][6], AddrA, ETH_PHYS_ADDR_LEN) == 0);
    CHECK(ReceivedData[0][FRAME_HEADER + 2U] == 0x5AU);
    CHECK(Received[CTRL_A] == 0U);
    /* The driver confirmed the frame; the user heard about it. */
    CHECK(Confirmed == 1U);
    CHECK(Eth_Host_TxQueueCount(CTRL_A) == 0U);
}

TEST_CASE(ethif_drops_frames_without_a_user_and_for_other_addresses)
{
    setup();
    /* IPv6 has no user in the configuration. */
    CHECK(sendFrame(CTRL_A, AddrB, ETH_FRAME_TYPE_IPV6, 0x01U, 10U) == E_OK);
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 0U);
    /* A frame for an address nobody has is dropped on the wire. */
    {
        const unsigned char other[ETH_PHYS_ADDR_LEN] = {0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x77U};
        CHECK(sendFrame(CTRL_A, other, ETH_FRAME_TYPE_IPV4, 0x02U, 10U) == E_OK);
    }
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 0U);
    CHECK(Eth_Host_RxDropped(CTRL_B) == 1U);
    /* The broadcast address reaches the user. */
    {
        const unsigned char broadcast[ETH_PHYS_ADDR_LEN] = {0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU};
        CHECK(sendFrame(CTRL_A, broadcast, ETH_FRAME_TYPE_ARP, 0x03U, 10U) == E_OK);
    }
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 1U);
    CHECK(ReceivedType[0] == ETH_FRAME_TYPE_ARP);
}

TEST_CASE(ethif_offline_controller_drops_frames_and_releases_their_buffers)
{
    Eth_BufIdxType buf;
    uint16 len = 0U;
    Eth_DataType * data = NULL;
    setup();
    CHECK(EthIf_SetTxModeState(CTRL_A, ETHIF_TX_OFFLINE) == E_OK);
    CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_NOT_OK);
    /* A buffer taken while online is released when the controller went offline meanwhile. */
    CHECK(EthIf_SetTxModeState(CTRL_A, ETHIF_TX_ONLINE) == E_OK);
    CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_OK);
    len = buildFrame(data, AddrB, ETH_FRAME_TYPE_IPV4, 0x04U, 10U);
    CHECK(EthIf_SetTxModeState(CTRL_A, ETHIF_TX_OFFLINE) == E_OK);
    CHECK(EthIf_Transmit(CTRL_A, buf, ETH_FRAME_TYPE_IPV4, STD_FALSE, len, ETH_CRC_END) == E_OK);
    CHECK(Eth_Host_TxQueueCount(CTRL_A) == 0U);
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 0U);
    /* The controller is online again: all four buffers are free. */
    CHECK(EthIf_SetTxModeState(CTRL_A, ETHIF_TX_ONLINE) == E_OK);
    {
        unsigned int index;
        for (index = 0U; index < 4U; index++)
        {
            len = 0U;
            CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_OK);
        }
        CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_BUSY);
    }
}

TEST_CASE(ethif_inserts_the_vlan_tag_of_the_controller_and_removes_it)
{
    uint16 len;
    Eth_BufIdxType buf;
    Eth_DataType * data = NULL;
    Det_ErrorType error;
    setup();
    /* B is the only controller of VLAN 7: it receives its own frames. */
    Eth_Host_SetPeer(CTRL_B, CTRL_B);
    /* Controller B tags its frames: the capacity is four bytes shorter. */
    len = 0U;
    CHECK(EthIf_ProvideTxBuffer(CTRL_B, &buf, &len, &data) == BUFREQ_OK);
    CHECK(len == 1514U);
    len = buildFrame(data, AddrB, ETH_FRAME_TYPE_IPV4, 0x11U, 4U);
    CHECK(EthIf_Transmit(CTRL_B, buf, ETH_FRAME_TYPE_IPV4, STD_FALSE, len, ETH_CRC_END) == E_OK);
    Eth_Host_Process();
    /* The user of B sees the frame without the tag. */
    CHECK(Received[CTRL_B] == 1U);
    CHECK(ReceivedType[0] == ETH_FRAME_TYPE_IPV4);
    CHECK(ReceivedLen[0] == len);
    CHECK(ReceivedData[0][FRAME_HEADER + 2U] == 0x11U);
    CHECK(Received[CTRL_A] == 0U);
    /* The frame on the wire carried the tag: the interface of A, which is
     * not in VLAN 7, refuses it. */
    {
        unsigned char tagged[1600];
        unsigned int index;
        len = buildFrame(tagged, AddrA, ETH_FRAME_TYPE_IPV4, 0x44U, 4U);
        for (index = len; index > FRAME_HEADER; index--)
        {
            tagged[index + 3U] = tagged[index - 1U];
        }
        tagged[FRAME_HEADER] = 0x81U;
        tagged[FRAME_HEADER + 1U] = 0x00U;
        tagged[FRAME_HEADER + 2U] = 0x00U;
        tagged[FRAME_HEADER + 3U] = (unsigned char)VLAN_B;
        Det_Clear();
        Eth_Host_InjectRx(CTRL_A, 0x8100U, tagged, len + 4U);
        CHECK(Received[CTRL_A] == 0U);
        Eth_Host_Process();
        CHECK(Received[CTRL_A] == 0U);
        CHECK((Det_GetLastError(&error) == E_OK) && (error.ErrorId == ETHIF_E_INVALID_VLAN));
    }
    /* A tagged frame for B with its identifier is unwrapped; the tag sits behind the source address. */
    {
        unsigned char tagged[1600];
        unsigned int index;
        len = buildFrame(tagged, AddrB, ETH_FRAME_TYPE_IPV4, 0x33U, 4U);
        for (index = len; index > FRAME_HEADER; index--)
        {
            tagged[index + 3U] = tagged[index - 1U];
        }
        tagged[FRAME_HEADER] = 0x81U;
        tagged[FRAME_HEADER + 1U] = 0x00U;
        tagged[FRAME_HEADER + 2U] = 0x00U;
        tagged[FRAME_HEADER + 3U] = (unsigned char)VLAN_B;
        Det_Clear();
        Eth_Host_InjectRx(CTRL_B, 0x8100U, tagged, len + 4U);
        CHECK(Received[CTRL_B] == 1U);
        Eth_Host_Process();
        CHECK(Received[CTRL_B] == 2U);
        CHECK(ReceivedType[1] == ETH_FRAME_TYPE_IPV4);
        CHECK(ReceivedLen[1] == len);
        CHECK(ReceivedData[1][FRAME_HEADER + 2U] == 0x33U);
        CHECK((Det_GetLastError(&error) == E_OK) && (error.Valid == STD_FALSE));
        /* A tag with another identifier is dropped and reported. */
        tagged[FRAME_HEADER + 3U] = 0x63U;
        Eth_Host_InjectRx(CTRL_B, 0x8100U, tagged, len + 4U);
        Eth_Host_Process();
        CHECK(Received[CTRL_B] == 2U);
        CHECK((Det_GetLastError(&error) == E_OK) && (error.ErrorId == ETHIF_E_INVALID_VLAN));
    }
}

TEST_CASE(ethif_filters_physical_addresses_through_the_driver)
{
    const unsigned char multicast[ETH_PHYS_ADDR_LEN] = {0x01U, 0x00U, 0x5EU, 0x00U, 0x00U, 0x01U};
    setup();
    CHECK(sendFrame(CTRL_A, multicast, ETH_FRAME_TYPE_IPV4, 0x21U, 4U) == E_OK);
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 0U);
    CHECK(EthIf_UpdatePhysAddrFilter(CTRL_B, multicast, ETH_ADD_TO_FILTER) == E_OK);
    CHECK(sendFrame(CTRL_A, multicast, ETH_FRAME_TYPE_IPV4, 0x21U, 4U) == E_OK);
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 1U);
    CHECK(EthIf_UpdatePhysAddrFilter(CTRL_B, multicast, ETH_REMOVE_FROM_FILTER) == E_OK);
    CHECK(sendFrame(CTRL_A, multicast, ETH_FRAME_TYPE_IPV4, 0x21U, 4U) == E_OK);
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 1U);
    CHECK(Eth_Host_RxDropped(CTRL_B) == 2U);
}

TEST_CASE(ethif_stopped_controller_keeps_frames_off_the_wire)
{
    Eth_BufIdxType buf;
    uint16 len = 0U;
    Eth_DataType * data = NULL;
    setup();
    CHECK(EthIf_SetControllerMode(CTRL_B, ETHIF_CS_DOWN) == E_OK);
    /* A frame sent while B is stopped is refused and its buffer released. */
    CHECK(EthIf_ProvideTxBuffer(CTRL_B, &buf, &len, &data) == BUFREQ_NOT_OK);
    len = 0U;
    CHECK(EthIf_ProvideTxBuffer(CTRL_A, &buf, &len, &data) == BUFREQ_OK);
    len = buildFrame(data, AddrB, ETH_FRAME_TYPE_IPV4, 0x42U, 4U);
    CHECK(EthIf_Transmit(CTRL_A, buf, ETH_FRAME_TYPE_IPV4, STD_FALSE, len, ETH_CRC_END) == E_OK);
    Eth_Host_Process();
    /* B receives nothing while it is down; A still gets the confirmation. */
    CHECK(Received[CTRL_B] == 0U);
    CHECK(Confirmed == 1U);
    /* Starting B again opens the wire. */
    CHECK(EthIf_SetControllerMode(CTRL_B, ETHIF_CS_ACTIVE) == E_OK);
    CHECK(sendFrame(CTRL_A, AddrB, ETH_FRAME_TYPE_IPV4, 0x43U, 4U) == E_OK);
    Eth_Host_Process();
    CHECK(Received[CTRL_B] == 1U);
    /* A controller that is not active drops the frame and reports it. */
    CHECK(EthIf_SetControllerMode(CTRL_A, ETHIF_CS_DOWN) == E_OK);
    CHECK(sendFrame(CTRL_A, AddrB, ETH_FRAME_TYPE_IPV4, 0x44U, 4U) == E_NOT_OK);
}

TEST_LIST(EthIf,
    TEST_ENTRY(ethif_reports_a_missing_configuration),
    TEST_ENTRY(ethif_controller_modes_follow_the_driver),
    TEST_ENTRY(ethif_provides_buffers_only_to_active_online_controllers),
    TEST_ENTRY(ethif_sends_a_frame_to_the_user_of_its_ethertype),
    TEST_ENTRY(ethif_drops_frames_without_a_user_and_for_other_addresses),
    TEST_ENTRY(ethif_offline_controller_drops_frames_and_releases_their_buffers),
    TEST_ENTRY(ethif_inserts_the_vlan_tag_of_the_controller_and_removes_it),
    TEST_ENTRY(ethif_filters_physical_addresses_through_the_driver),
    TEST_ENTRY(ethif_stopped_controller_keeps_frames_off_the_wire));
