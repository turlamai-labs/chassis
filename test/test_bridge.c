/**
 * @file test_bridge.c
 * @module Test
 * @brief Host tests of the ECU-internal link to the SoC.
 * @description
 *   One end of the link plays both sides over a capture buffer and, in
 *   one case, over the host UDP transport. The checks cover the
 *   documented layout of a frame (down to the CRC32 of a fixed message,
 *   the same frame the SoC end produces), the delivery of a frame in one
 *   call and byte by byte, noise before a frame, a corrupted frame that
 *   costs one byte while the frame after it still arrives, a malformed
 *   header, sequence gaps, an unrouted channel, the E2E trailer hooks, a
 *   full receive buffer, a polled transport, the UDP transport and the
 *   development errors.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include <poll.h>
#include <unistd.h>
#include "harness.h"
#include "Bridge.h"
#include "Bridge_Cfg.h"
#include "Bridge_Udp.h"
#include "Det.h"

/* The frame Bridge_Transmit must build: channel 0x8100, nine bytes of
 * payload, sequence zero, time stamp 0x0102030405060708 and the CRC32.
 * The SoC end of the link builds exactly these bytes in its own test. */
static const unsigned char GoldenFrame[] =
{
    0xB5U, 0x5AU, 0xC3U, 0x3CU, 0x01U, 0x00U, 0x81U, 0x00U,
    0x00U, 0x09U, 0x00U, 0x00U, 0x01U, 0x02U, 0x03U, 0x04U,
    0x05U, 0x06U, 0x07U, 0x08U, 0x31U, 0x32U, 0x33U, 0x34U,
    0x35U, 0x36U, 0x37U, 0x38U, 0x39U, 0xC9U, 0xCBU, 0xCEU,
    0x8FU
};

static unsigned char TxCatch[256];
static unsigned int TxLength;
static unsigned int TxReject;
static unsigned char RxCatch[256];
static unsigned int RxLength;
static unsigned int RxChannel;
static unsigned int RxFlags;
static unsigned long long RxTimestamp;
static unsigned int RxCount;
static unsigned char PollBytes[300];
static unsigned int PollLength;
static unsigned int PollReturns;

/* The configuration of the capture tests. */
static Bridge_ConfigType Config =
{
    BRIDGE_ROUTE_COUNT, Bridge_RoutesConfig, NULL_PTR, NULL_PTR, NULL_PTR, NULL_PTR, NULL_PTR
};

/**
 * @brief Capture one frame the module wrote.
 */
static Std_ReturnType CatchWrite(void * context, const uint8 * data, uint16 length)
{
    (void)context;
    if (TxReject != 0U)
    {
        return E_NOT_OK;
    }
    memcpy(TxCatch, data, (size_t)length);
    TxLength = length;
    return E_OK;
}

/**
 * @brief Hand the test's bytes back to the poll.
 */
static uint16 PollRead(void * context, uint8 * buffer, uint16 capacity)
{
    (void)context;
    if (PollReturns == 0U)
    {
        return 0U;
    }
    PollReturns--;
    memcpy(buffer, PollBytes, (size_t)PollLength);
    return (uint16)((PollLength < capacity) ? PollLength : capacity);
}

/**
 * @brief Return a fixed synchronized time.
 */
static uint64 FixedTime(void * context)
{
    (void)context;
    return 0x0102030405060708ULL;
}

/**
 * @brief Record one delivered frame.
 */
static void CatchRx(void * context, uint16 channel, const uint8 * data, uint16 length, uint8 flags, uint64 timestamp)
{
    (void)context;
    memcpy(RxCatch, data, (size_t)length);
    RxLength = length;
    RxChannel = channel;
    RxFlags = flags;
    RxTimestamp = (unsigned long long)timestamp;
    RxCount++;
}

/**
 * @brief Reset the module and the catches.
 */
static void Reset(void)
{
    Bridge_DeInit();
    TxLength = 0U;
    TxReject = 0U;
    RxLength = 0U;
    RxCount = 0U;
    RxChannel = 0U;
    RxFlags = 0U;
    RxTimestamp = 0ULL;
    Config.Write = CatchWrite;
    Config.Read = NULL_PTR;
    Config.Time = FixedTime;
    Config.RxIndication = CatchRx;
    Config.Context = NULL_PTR;
    CHECK(Bridge_Init(&Config) == E_OK);
}

/**
 * @brief Repair the CRC32 of a frame the test changed.
 */
static void RepairCrc(unsigned char * frame, unsigned int total)
{
    uint32 crc = 0xFFFFFFFFUL;
    unsigned int index;
    unsigned int bit;

    for (index = 4U; index < (total - 4U); index++)
    {
        crc = crc ^ (uint32)frame[index];
        for (bit = 0U; bit < 8U; bit++)
        {
            crc = ((crc & 1UL) != 0UL) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
        }
    }
    crc = crc ^ 0xFFFFFFFFUL;

    frame[total - 4U] = (unsigned char)(crc >> 24);
    frame[total - 3U] = (unsigned char)(crc >> 16);
    frame[total - 2U] = (unsigned char)(crc >> 8);
    frame[total - 1U] = (unsigned char)crc;
}

/**
 * @brief A trailer of one byte: the sum of the payload.
 */
static uint32 SumProtect(void * context, const uint8 * data, uint16 length, uint8 * trailer, uint32 capacity)
{
    uint16 index;
    uint8 sum = 0U;

    (void)context;
    if (capacity < 1U)
    {
        return 0U;
    }
    for (index = 0U; index < length; index++)
    {
        sum = (uint8)(sum + data[index]);
    }
    trailer[0] = sum;
    return 1U;
}

/**
 * @brief Verify the sum trailer.
 */
static boolean SumCheck(void * context, const uint8 * data, uint16 length, uint16 * dataLength)
{
    uint16 index;
    uint8 sum = 0U;

    (void)context;
    if (length < 2U)
    {
        return STD_FALSE;
    }
    for (index = 0U; index < (uint16)(length - 1U); index++)
    {
        sum = (uint8)(sum + data[index]);
    }
    *dataLength = (uint16)(length - 1U);
    return (sum == data[length - 1U]) ? STD_TRUE : STD_FALSE;
}

TEST_CASE(transmit_builds_the_documented_frame)
{
    Reset();
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, (const uint8 *)"123456789", 9U, STD_FALSE) == E_OK);
    CHECK(TxLength == sizeof(GoldenFrame));
    CHECK(memcmp(TxCatch, GoldenFrame, sizeof(GoldenFrame)) == 0);
}

TEST_CASE(sequence_grows_with_every_frame)
{
    unsigned int index;

    Reset();
    for (index = 0U; index < 3U; index++)
    {
        CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, (const uint8 *)"a", 1U, STD_FALSE) == E_OK);
        CHECK(TxCatch[10] == 0U);
        CHECK(TxCatch[11] == (uint8)index);
    }
}

TEST_CASE(receive_delivers_one_frame_whole_and_byte_by_byte)
{
    unsigned int index;

    Reset();
    CHECK(Bridge_Receive(GoldenFrame, (uint16)sizeof(GoldenFrame)) == E_OK);
    CHECK(RxCount == 1U);
    CHECK(RxChannel == BRIDGE_SERVICE_FBL);
    CHECK(RxLength == 9U);
    CHECK(memcmp(RxCatch, "123456789", 9U) == 0);
    CHECK(RxFlags == 0U);
    CHECK(RxTimestamp == 0x0102030405060708ULL);
    for (index = 0U; index < sizeof(GoldenFrame); index++)
    {
        CHECK(Bridge_Receive(&GoldenFrame[index], 1U) == E_OK);
    }
    CHECK(RxCount == 2U);
}

TEST_CASE(noise_before_a_frame_is_skipped)
{
    unsigned char stream[40];

    Reset();
    (void)memset(stream, 0xEE, sizeof(stream));
    memcpy(&stream[7], GoldenFrame, sizeof(GoldenFrame));
    CHECK(Bridge_Receive(stream, (uint16)(7U + sizeof(GoldenFrame))) == E_OK);
    CHECK(RxCount == 1U);
    CHECK(RxLength == 9U);
}

TEST_CASE(corrupted_crc_costs_one_byte_and_the_next_frame_is_found)
{
    unsigned char stream[70];
    Bridge_StatisticsType statistics;

    Reset();
    memcpy(stream, GoldenFrame, sizeof(GoldenFrame));
    stream[22] = (unsigned char)(stream[22] ^ 0xFFU);
    memcpy(&stream[sizeof(GoldenFrame)], GoldenFrame, sizeof(GoldenFrame));
    CHECK(Bridge_Receive(stream, (uint16)(2U * sizeof(GoldenFrame))) == E_OK);
    CHECK(RxCount == 1U);
    CHECK(RxLength == 9U);
    CHECK(Bridge_GetStatistics(&statistics) == E_OK);
    CHECK(statistics.FramesCorrupted == 1U);
}

TEST_CASE(malformed_header_is_counted)
{
    unsigned char frame[sizeof(GoldenFrame)];
    Bridge_StatisticsType statistics;

    Reset();
    memcpy(frame, GoldenFrame, sizeof(frame));
    frame[4] = 0x02U;
    CHECK(Bridge_Receive(frame, (uint16)sizeof(frame)) == E_OK);
    CHECK(RxCount == 0U);
    CHECK(Bridge_GetStatistics(&statistics) == E_OK);
    CHECK(statistics.FramesCorrupted == 1U);
}

TEST_CASE(out_of_sequence_frames_are_counted_not_dropped)
{
    unsigned char frame[sizeof(GoldenFrame)];
    Bridge_StatisticsType statistics;

    Reset();
    CHECK(Bridge_Receive(GoldenFrame, (uint16)sizeof(GoldenFrame)) == E_OK);
    memcpy(frame, GoldenFrame, sizeof(frame));
    frame[11] = 0x05U;
    RepairCrc(frame, sizeof(frame));
    CHECK(Bridge_Receive(frame, (uint16)sizeof(frame)) == E_OK);
    CHECK(RxCount == 2U);
    CHECK(Bridge_GetStatistics(&statistics) == E_OK);
    CHECK(statistics.FramesOutOfSequence == 1U);
}

TEST_CASE(unrouted_channel_is_refused_on_both_sides)
{
    unsigned char frame[sizeof(GoldenFrame)];
    Bridge_StatisticsType statistics;
    Det_ErrorType error;

    Reset();
    CHECK(Bridge_Transmit(0x7777U, (const uint8 *)"a", 1U, STD_FALSE) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_PARAM_SERVICE);
    memcpy(frame, GoldenFrame, sizeof(frame));
    frame[6] = 0x77U;
    frame[7] = 0x77U;
    RepairCrc(frame, sizeof(frame));
    CHECK(Bridge_Receive(frame, (uint16)sizeof(frame)) == E_OK);
    CHECK(RxCount == 0U);
    CHECK(Bridge_GetStatistics(&statistics) == E_OK);
    CHECK(statistics.FramesRejected == 1U);
}

TEST_CASE(protection_appends_and_checks_a_trailer)
{
    Bridge_StatisticsType statistics;

    Reset();
    CHECK(Bridge_SetProtection(SumProtect, SumCheck, NULL_PTR) == E_OK);
    CHECK(Bridge_Transmit(BRIDGE_CHANNEL_IMAGE, (const uint8 *)"abc", 3U, STD_TRUE) == E_OK);
    CHECK(TxLength == (BRIDGE_HEADER_SIZE + 4U + BRIDGE_CRC_SIZE));
    CHECK(TxCatch[5] == (BRIDGE_FLAG_RAW | BRIDGE_FLAG_E2E));
    CHECK(TxCatch[8] == 0U);
    CHECK(TxCatch[9] == 4U);
    CHECK(TxCatch[23] == (uint8)('a' + 'b' + 'c'));
    CHECK(Bridge_Receive(TxCatch, (uint16)TxLength) == E_OK);
    CHECK(RxCount == 1U);
    CHECK(RxLength == 3U);
    CHECK(RxFlags == (BRIDGE_FLAG_RAW | BRIDGE_FLAG_E2E));
    /* The trailer no longer matches; the CRC is repaired so that the
     * protection and not the CRC decides. */
    TxCatch[21] = (unsigned char)(TxCatch[21] + 1U);
    RepairCrc(TxCatch, TxLength);
    CHECK(Bridge_Receive(TxCatch, (uint16)TxLength) == E_OK);
    CHECK(RxCount == 1U);
    CHECK(Bridge_GetStatistics(&statistics) == E_OK);
    CHECK(statistics.FramesUnprotected == 1U);
    CHECK(Bridge_SetProtection(NULL_PTR, NULL_PTR, NULL_PTR) == E_OK);
}

TEST_CASE(full_receive_buffer_drops_what_it_holds)
{
    unsigned char noise[300];
    Bridge_StatisticsType statistics;

    Reset();
    (void)memset(noise, 0x11, sizeof(noise));
    CHECK(Bridge_Receive(noise, (uint16)sizeof(noise)) == E_NOT_OK);
    CHECK(Bridge_GetStatistics(&statistics) == E_OK);
    CHECK(statistics.BytesOverflown > 0U);
    CHECK(Bridge_Receive(GoldenFrame, (uint16)sizeof(GoldenFrame)) == E_OK);
    CHECK(RxCount == 1U);
}

TEST_CASE(polled_transport_feeds_the_receiver)
{
    Reset();
    Config.Read = PollRead;
    PollLength = (unsigned int)sizeof(GoldenFrame);
    memcpy(PollBytes, GoldenFrame, sizeof(GoldenFrame));
    PollReturns = 1U;
    Bridge_MainFunction();
    CHECK(RxCount == 1U);
    Bridge_MainFunction();
    CHECK(RxCount == 1U);
}

TEST_CASE(udp_transport_carries_a_frame)
{
    Bridge_UdpType mcu;
    Bridge_UdpType soc;
    uint16 datagram;
    unsigned int attempt;

    Reset();
    CHECK(Bridge_UdpOpen(&mcu, 0U, 0x7F000001U, 0U) == E_OK);
    CHECK(Bridge_UdpOpen(&soc, 0U, 0x7F000001U, 0U) == E_OK);
    mcu.PeerPort = Bridge_UdpLocalPort(&soc);
    /* The module writes through the MCU socket; the SoC socket receives the
     * datagram and hands it back as if the SoC had answered. */
    Config.Write = Bridge_UdpWrite;
    Config.Context = &mcu;
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, (const uint8 *)"123456789", 9U, STD_FALSE) == E_OK);
    (void)memset(PollBytes, 0, sizeof(PollBytes));
    /* The loopback datagram may need a moment to arrive. */
    for (attempt = 0U; attempt < 100U; attempt++)
    {
        datagram = Bridge_UdpRead(&soc, PollBytes, (uint16)sizeof(PollBytes));
        if (datagram > 0U)
        {
            break;
        }
        (void)poll(NULL, 0, 1); /* one millisecond */
    }
    CHECK(datagram == (uint16)sizeof(GoldenFrame));
    CHECK(memcmp(PollBytes, GoldenFrame, sizeof(GoldenFrame)) == 0);
    CHECK(Bridge_Receive(PollBytes, datagram) == E_OK);
    CHECK(RxCount == 1U);
    Bridge_UdpClose(&mcu);
    Bridge_UdpClose(&soc);
}

TEST_CASE(development_errors_are_reported)
{
    Det_ErrorType error;
    Bridge_ConfigType bad;
    /* As long as the longest payload: the transport copies what the length says. */
    static uint8 longest[BRIDGE_PAYLOAD_MAX];

    (void)memset(longest, 0x5AU, sizeof(longest));
    Bridge_DeInit();
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, (const uint8 *)"a", 1U, STD_FALSE) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_UNINIT);
    CHECK(Bridge_Init(NULL_PTR) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_PARAM_POINTER);
    CHECK(Bridge_Init(&Config) == E_OK);
    CHECK(Bridge_Init(&Config) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_REINIT);
    Bridge_DeInit();
    bad = Config;
    bad.Write = NULL_PTR;
    CHECK(Bridge_Init(&bad) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_CONFIG);
    bad = Config;
    bad.RouteCount = 2U;
    bad.Routes = NULL_PTR;
    CHECK(Bridge_Init(&bad) == E_NOT_OK);
    Reset();
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, (const uint8 *)"a", 0U, STD_FALSE) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_PARAM_LENGTH);
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, longest, (uint16)BRIDGE_PAYLOAD_MAX, STD_FALSE) == E_OK);
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, (const uint8 *)"a", (uint16)(BRIDGE_PAYLOAD_MAX + 1U), STD_FALSE) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_PARAM_LENGTH);
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, NULL_PTR, 1U, STD_FALSE) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_PARAM_POINTER);
    CHECK(Bridge_SetProtection(SumProtect, NULL_PTR, NULL_PTR) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == BRIDGE_E_PARAM_POINTER);
    TxReject = 1U;
    CHECK(Bridge_Transmit(BRIDGE_SERVICE_FBL, (const uint8 *)"a", 1U, STD_FALSE) == E_NOT_OK);
    CHECK(Bridge_GetStatistics(NULL_PTR) == E_NOT_OK);
    CHECK(Bridge_Receive(NULL_PTR, 1U) == E_NOT_OK);
}

TEST_LIST(Bridge,
    TEST_ENTRY(transmit_builds_the_documented_frame),
    TEST_ENTRY(sequence_grows_with_every_frame),
    TEST_ENTRY(receive_delivers_one_frame_whole_and_byte_by_byte),
    TEST_ENTRY(noise_before_a_frame_is_skipped),
    TEST_ENTRY(corrupted_crc_costs_one_byte_and_the_next_frame_is_found),
    TEST_ENTRY(malformed_header_is_counted),
    TEST_ENTRY(out_of_sequence_frames_are_counted_not_dropped),
    TEST_ENTRY(unrouted_channel_is_refused_on_both_sides),
    TEST_ENTRY(protection_appends_and_checks_a_trailer),
    TEST_ENTRY(full_receive_buffer_drops_what_it_holds),
    TEST_ENTRY(polled_transport_feeds_the_receiver),
    TEST_ENTRY(udp_transport_carries_a_frame),
    TEST_ENTRY(development_errors_are_reported)
);
