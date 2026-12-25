/**
 * @file Bridge.c
 * @module Bridge
 * @brief ECU-internal link to the SoC of the same ECU.
 * @description
 *   A frame is an envelope of 20 bytes, the payload and a CRC32: the
 *   start of frame (B5 5A C3 3C), the version, the flags, the channel,
 *   the payload length, the sequence number, the time stamp in
 *   nanoseconds, the payload with its optional E2E trailer and the CRC32
 *   (IEEE 802.3, the reflected polynomial 0xEDB88320 with the register
 *   0xFFFFFFFF at the start and complemented at the end) over everything
 *   between the version and the end of the payload. The Crc module offers
 *   the AUTOSAR variant of the CRC32, so the module carries its own loop
 *   and the SoC end computes the same value with its Crc. The
 *   receiver keeps the bytes in a ring and parses from its head: a frame
 *   that fails the checks costs one byte, so the parser resumes right
 *   after the start of the bad frame and a valid frame that follows is
 *   still found. Nothing is allocated at run time.
 * @srs SRS_Bridge_00004
 * @srs SRS_Bridge_00006
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define BRIDGE_START_SEC_CODE
#include "MemMap.h"

#include "Bridge.h"
#include "Bridge_Cfg.h"
#include "Det.h"

/** Longest complete frame: header, payload and CRC. */
#define BRIDGE_FRAME_MAX           (BRIDGE_HEADER_SIZE + BRIDGE_PAYLOAD_MAX + BRIDGE_CRC_SIZE)
/** Room of the receive ring: one longest frame and a spare frame head. */
#define BRIDGE_RX_BUFFER_SIZE      (BRIDGE_FRAME_MAX + BRIDGE_HEADER_SIZE)
/** Position of the payload in a frame. */
#define BRIDGE_PAYLOAD_OFFSET      (BRIDGE_HEADER_SIZE)

/* Configuration of the last Bridge_Init, NULL_PTR before it. */
static const Bridge_ConfigType * Bridge_Config = NULL_PTR;
/* Protection hooks of the link, NULL_PTR without protection. */
static Bridge_ProtectType Bridge_Protect = NULL_PTR;
static Bridge_CheckType Bridge_Check = NULL_PTR;
static void * Bridge_ProtectionContext = NULL_PTR;
/* Sequence number of the next frame this end sends. */
static uint16 Bridge_TxSequence = 0U;
/* Sequence number the receiver expects next. */
static uint16 Bridge_RxSequence = 0U;
static boolean Bridge_RxSequenceValid = STD_FALSE;
/* Counters of the link. */
static Bridge_StatisticsType Bridge_Statistics;
/* Receive ring: the bytes as they arrived from the transport. */
static uint8 Bridge_RxBuffer[BRIDGE_RX_BUFFER_SIZE];
static uint16 Bridge_RxHead = 0U;
static uint16 Bridge_RxCount = 0U;
/* One complete frame under examination, header aligned at byte zero. */
static uint8 Bridge_Frame[BRIDGE_FRAME_MAX];
/* Transmit buffer: one frame header aligned at byte zero. */
static uint8 Bridge_TxBuffer[BRIDGE_FRAME_MAX];
/* Bytes the read callback of a polled transport returned. */
static uint8 Bridge_PollBuffer[BRIDGE_RX_BUFFER_SIZE];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void Bridge_ReportError(uint8 apiId, uint8 errorId)
{
#if (BRIDGE_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)BRIDGE_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief CRC32 of the envelope (IEEE 802.3, reflected 0xEDB88320).
 * @param[in] data Bytes from the version to the end of the payload.
 * @param[in] length Number of bytes.
 * @return The CRC32, complemented as the Ethernet CRC32.
 */
static uint32 Bridge_Crc32(const uint8 * data, uint16 length)
{
    uint32 crc = 0xFFFFFFFFUL;
    uint16 index;
    uint8 bit;

    for (index = 0U; index < length; index++)
    {
        crc = crc ^ (uint32)data[index];
        for (bit = 0U; bit < 8U; bit++)
        {
            crc = ((crc & 1UL) != 0UL) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
        }
    }
    return crc ^ 0xFFFFFFFFUL;
}

/**
 * @brief Read a 16-bit value in big endian order.
 * @param[in] source Buffer of two bytes.
 * @return The value.
 */
static uint16 Bridge_ReadBe16(const uint8 * source)
{
    return (uint16)(((uint16)source[0] << 8) | (uint16)source[1]);
}

/**
 * @brief Read a 64-bit value in big endian order.
 * @param[in] source Buffer of eight bytes.
 * @return The value.
 */
static uint64 Bridge_ReadBe64(const uint8 * source)
{
    uint8 index;
    uint64 value = 0UL;

    for (index = 0U; index < 8U; index++)
    {
        value = (value << 8) | (uint64)source[index];
    }
    return value;
}

/**
 * @brief Write a 16-bit value in big endian order.
 * @param[out] target Buffer of two bytes.
 * @param[in] value The value.
 */
static void Bridge_WriteBe16(uint8 * target, uint16 value)
{
    target[0] = (uint8)(value >> 8);
    target[1] = (uint8)value;
}

/**
 * @brief Write a 64-bit value in big endian order.
 * @param[out] target Buffer of eight bytes.
 * @param[in] value The value.
 */
static void Bridge_WriteBe64(uint8 * target, uint64 value)
{
    uint8 index;

    for (index = 0U; index < 8U; index++)
    {
        target[7U - index] = (uint8)(value & 0xFFUL);
        value = value >> 8;
    }
}

/**
 * @brief Whether the four bytes at a ring position are the start of frame.
 * @param[in] position Index in the receive ring, may wrap.
 * @return STD_TRUE for the start of frame.
 */
static boolean Bridge_AtStartOfFrame(uint16 position)
{
    const uint16 one = (uint16)((position + 1U) % BRIDGE_RX_BUFFER_SIZE);
    const uint16 two = (uint16)((position + 2U) % BRIDGE_RX_BUFFER_SIZE);
    const uint16 three = (uint16)((position + 3U) % BRIDGE_RX_BUFFER_SIZE);

    return ((Bridge_RxBuffer[position] == BRIDGE_SOF_0) &&
            (Bridge_RxBuffer[one] == BRIDGE_SOF_1) &&
            (Bridge_RxBuffer[two] == BRIDGE_SOF_2) &&
            (Bridge_RxBuffer[three] == BRIDGE_SOF_3)) ? STD_TRUE : STD_FALSE;
}

/**
 * @brief Copy bytes from one buffer to another.
 * @param[out] target Where the bytes go. Never NULL_PTR.
 * @param[in] source Where the bytes come from. Never NULL_PTR.
 * @param[in] count Number of bytes to copy.
 * @return void
 */
static void Bridge_CopyBytes(uint8 * target, const uint8 * source, uint16 count)
{
    uint16 index;

    for (index = 0U; index < count; index++)
    {
        target[index] = source[index];
    }
}

/**
 * @brief Drop bytes from the head of the receive ring.
 * @param[in] count Number of bytes to drop, at most the bytes held.
 * @return void
 */
static void Bridge_Drop(uint16 count)
{
    Bridge_RxHead = (uint16)((Bridge_RxHead + count) % BRIDGE_RX_BUFFER_SIZE);
    Bridge_RxCount = (uint16)(Bridge_RxCount - count);
}

/**
 * @brief Look a channel up in the routing table.
 * @param[in] channel Channel of a frame.
 * @return STD_TRUE when the channel is routed.
 */
/**
 * @brief Look a channel up in a routing table.
 * @param[in] routes The routing table.
 * @param[in] routeCount Number of routes.
 * @param[in] channel Channel of a frame.
 * @return STD_TRUE when the channel is routed.
 */
static boolean Bridge_IsInRoutes(const Bridge_RouteType * routes, uint16 routeCount, uint16 channel)
{
    uint16 index;
    boolean routed = STD_FALSE;

    for (index = 0U; (index < routeCount) && (routed == STD_FALSE); index++)
    {
        if (routes[index].Channel == channel)
        {
            routed = STD_TRUE;
        }
    }
    return routed;
}

/**
 * @brief Look a channel up in the routing table of the configuration.
 * @param[in] channel Channel of a frame.
 * @return TRUE when the channel is routed.
 */
static boolean Bridge_IsRouted(uint16 channel)
{
    return Bridge_IsInRoutes(Bridge_Config->Routes, Bridge_Config->RouteCount, channel);
}

/**
 * @brief Copy bytes from the head of the ring into one linear buffer.
 * @param[out] target Where the bytes go, must hold count bytes.
 * @param[in] count Number of bytes to copy, at most the bytes held.
 * @return void
 */
static void Bridge_CopyHead(uint8 * target, uint16 count)
{
    uint16 index;

    for (index = 0U; index < count; index++)
    {
        const uint16 position = (uint16)((Bridge_RxHead + index) % BRIDGE_RX_BUFFER_SIZE);
        target[index] = Bridge_RxBuffer[position];
    }
}

/**
 * @brief Deliver one verified frame to the upper layer.
 * @param[in] flags Flag bits of the frame.
 * @param[in] channel Channel of the frame.
 * @param[in] payloadLength Payload bytes in the frame.
 * @param[in] timestamp Time stamp of the frame in nanoseconds.
 * @return void
 */
static void Bridge_Deliver(uint8 flags, uint16 channel, uint16 payloadLength, uint64 timestamp)
{
    uint16 length = payloadLength;

    if ((flags & BRIDGE_FLAG_E2E) != 0U)
    {
        if ((Bridge_Check == NULL_PTR) ||
            (Bridge_Check(Bridge_ProtectionContext, &Bridge_Frame[BRIDGE_PAYLOAD_OFFSET], payloadLength, &length) == STD_FALSE))
        {
            Bridge_Statistics.FramesUnprotected++;
            length = 0U;
        }
    }
    if (length > 0U)
    {
        Bridge_Statistics.FramesReceived++;
        Bridge_Config->RxIndication(Bridge_Config->Context,
                                   channel,
                                   &Bridge_Frame[BRIDGE_PAYLOAD_OFFSET],
                                   length,
                                   flags,
                                   timestamp);
    }
}

/**
 * @brief Parse the receive ring from its head until no complete frame is left.
 * @return void
 */
static void Bridge_Parse(void)
{
    boolean again = STD_TRUE;

    while (again == STD_TRUE)
    {
        uint16 total;
        uint16 length;
        uint8 flags;
        uint32 crc;
        uint32 expectedCrc;

        again = STD_FALSE;
        /* Leading bytes that are not a start of frame are noise: drop them. */
        while ((Bridge_RxCount >= 4U) && (Bridge_AtStartOfFrame(Bridge_RxHead) == STD_FALSE))
        {
            Bridge_Drop(1U);
        }
        if (Bridge_RxCount < BRIDGE_HEADER_SIZE)
        {
            break;
        }
        Bridge_CopyHead(Bridge_Frame, BRIDGE_HEADER_SIZE);
        length = Bridge_ReadBe16(&Bridge_Frame[8]);
        flags = Bridge_Frame[5];
        total = (uint16)(BRIDGE_HEADER_SIZE + length + BRIDGE_CRC_SIZE);
        if ((Bridge_Frame[4] != BRIDGE_VERSION) ||
            ((flags & (uint8)((~(uint32)BRIDGE_FLAG_KNOWN) & 0xFFU)) != 0U) ||
            (length == 0U) || (length > BRIDGE_PAYLOAD_MAX))
        {
            Bridge_Statistics.FramesCorrupted++;
            Bridge_Drop(1U);
            again = STD_TRUE;
            continue;
        }
        if (Bridge_RxCount < total)
        {
            break;
        }
        Bridge_CopyHead(Bridge_Frame, total);
        crc = Bridge_Crc32(&Bridge_Frame[4], (uint16)(total - BRIDGE_CRC_SIZE - 4U));
        expectedCrc = ((uint32)Bridge_Frame[total - 4U] << 24) |
                      ((uint32)Bridge_Frame[total - 3U] << 16) |
                      ((uint32)Bridge_Frame[total - 2U] << 8) |
                      (uint32)Bridge_Frame[total - 1U];
        if (crc != expectedCrc)
        {
            Bridge_Statistics.FramesCorrupted++;
            Bridge_Drop(1U);
            again = STD_TRUE;
            continue;
        }
        {
            const uint16 sequence = Bridge_ReadBe16(&Bridge_Frame[10]);
            const uint16 channel = Bridge_ReadBe16(&Bridge_Frame[6]);

            if ((Bridge_RxSequenceValid == STD_TRUE) && (sequence != Bridge_RxSequence))
            {
                Bridge_Statistics.FramesOutOfSequence++;
            }
            Bridge_RxSequence = (uint16)(sequence + 1U);
            Bridge_RxSequenceValid = STD_TRUE;
            if (Bridge_IsRouted(channel) == STD_FALSE)
            {
                Bridge_Statistics.FramesRejected++;
            }
            else
            {
                Bridge_Deliver(flags, channel, length, Bridge_ReadBe64(&Bridge_Frame[12]));
            }
        }
        Bridge_Drop(total);
        again = STD_TRUE;
    }
}

/**
 * @brief Validate the configuration of the link.
 * @param[in] config The configuration.
 * @return STD_TRUE when every callback and table needed is present.
 * @details The global Bridge_Config is still unset here, so the function
 *          reads the routes through its own parameter.
 */
static boolean Bridge_ConfigValid(const Bridge_ConfigType * config)
{
    boolean valid = STD_TRUE;

    if ((config->Write == NULL_PTR) || (config->RxIndication == NULL_PTR) ||
        ((config->RouteCount > 0U) && (config->Routes == NULL_PTR)) ||
        ((config->RouteCount == 0U) && (config->Routes != NULL_PTR)))
    {
        valid = STD_FALSE;
    }
    return valid;
}

/* ----------------------------------------------------------------------- */
/* Public services                                                         */
/* ----------------------------------------------------------------------- */

Std_ReturnType Bridge_Init(const Bridge_ConfigType * ConfigPtr)
{
    Std_ReturnType result = E_OK;

#if (BRIDGE_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_INIT, BRIDGE_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else if (Bridge_Config != NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_INIT, BRIDGE_E_REINIT);
        result = E_NOT_OK;
    }
    else
#endif
    {
        /* Bridge_ConfigValid reads the configuration; it does not need the
         * global to be set. */
        if (Bridge_ConfigValid(ConfigPtr) == STD_FALSE)
        {
            Bridge_ReportError(BRIDGE_SID_INIT, BRIDGE_E_CONFIG);
            result = E_NOT_OK;
        }
        else
        {
            Bridge_Config = ConfigPtr;
            Bridge_Protect = NULL_PTR;
            Bridge_Check = NULL_PTR;
            Bridge_ProtectionContext = NULL_PTR;
            Bridge_TxSequence = 0U;
            Bridge_RxSequence = 0U;
            Bridge_RxSequenceValid = STD_FALSE;
            Bridge_Statistics.FramesSent = 0UL;
            Bridge_Statistics.FramesReceived = 0UL;
            Bridge_Statistics.FramesCorrupted = 0UL;
            Bridge_Statistics.FramesOutOfSequence = 0UL;
            Bridge_Statistics.BytesOverflown = 0UL;
            Bridge_Statistics.FramesRejected = 0UL;
            Bridge_Statistics.FramesUnprotected = 0UL;
            Bridge_RxHead = 0U;
            Bridge_RxCount = 0U;
        }
    }
    return result;
}

void Bridge_DeInit(void)
{
    Bridge_Config = NULL_PTR;
    Bridge_Protect = NULL_PTR;
    Bridge_Check = NULL_PTR;
    Bridge_ProtectionContext = NULL_PTR;
    Bridge_RxHead = 0U;
    Bridge_RxCount = 0U;
}

Std_ReturnType Bridge_Transmit(uint16 Channel, const uint8 * DataPtr, uint16 Length, boolean Raw)
{
    Std_ReturnType result = E_OK;
    uint16 payloadLength = Length;
    uint16 total;
    uint32 crc;

#if (BRIDGE_DEV_ERROR_DETECT == STD_ON)
    if (Bridge_Config == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_TRANSMIT, BRIDGE_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (DataPtr == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_TRANSMIT, BRIDGE_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else if ((Length == 0U) || (Length > BRIDGE_PAYLOAD_MAX))
    {
        Bridge_ReportError(BRIDGE_SID_TRANSMIT, BRIDGE_E_PARAM_LENGTH);
        result = E_NOT_OK;
    }
    else if (Bridge_IsRouted(Channel) == STD_FALSE)
    {
        Bridge_ReportError(BRIDGE_SID_TRANSMIT, BRIDGE_E_PARAM_SERVICE);
        result = E_NOT_OK;
    }
    else
#endif
    {
        uint8 flags = (Raw == STD_TRUE) ? BRIDGE_FLAG_RAW : 0U;

        if (Bridge_Protect != NULL_PTR)
        {
            const uint32 trailerLength = Bridge_Protect(Bridge_ProtectionContext,
                                                        DataPtr,
                                                        Length,
                                                        &Bridge_TxBuffer[BRIDGE_PAYLOAD_OFFSET + Length],
                                                        (uint32)(BRIDGE_PAYLOAD_MAX - Length));

            if (trailerLength == 0UL)
            {
                Bridge_Statistics.FramesUnprotected++;
                result = E_NOT_OK;
            }
            else
            {
                payloadLength = (uint16)(Length + (uint16)trailerLength);
                flags = (uint8)(flags | BRIDGE_FLAG_E2E);
            }
        }
        if (result == E_OK)
        {
            Bridge_TxBuffer[0] = BRIDGE_SOF_0;
            Bridge_TxBuffer[1] = BRIDGE_SOF_1;
            Bridge_TxBuffer[2] = BRIDGE_SOF_2;
            Bridge_TxBuffer[3] = BRIDGE_SOF_3;
            Bridge_TxBuffer[4] = BRIDGE_VERSION;
            Bridge_TxBuffer[5] = flags;
            Bridge_WriteBe16(&Bridge_TxBuffer[6], Channel);
            Bridge_WriteBe16(&Bridge_TxBuffer[8], payloadLength);
            Bridge_WriteBe16(&Bridge_TxBuffer[10], Bridge_TxSequence);
            Bridge_TxSequence = (uint16)(Bridge_TxSequence + 1U);
            Bridge_WriteBe64(&Bridge_TxBuffer[12], (Bridge_Config->Time == NULL_PTR) ? 0UL : Bridge_Config->Time(Bridge_Config->Context));
            Bridge_CopyBytes(&Bridge_TxBuffer[BRIDGE_PAYLOAD_OFFSET], DataPtr, Length);
            total = (uint16)(BRIDGE_PAYLOAD_OFFSET + payloadLength + BRIDGE_CRC_SIZE);
            crc = Bridge_Crc32(&Bridge_TxBuffer[4], (uint16)(total - BRIDGE_CRC_SIZE - 4U));
            Bridge_TxBuffer[total - 4U] = (uint8)(crc >> 24);
            Bridge_TxBuffer[total - 3U] = (uint8)(crc >> 16);
            Bridge_TxBuffer[total - 2U] = (uint8)(crc >> 8);
            Bridge_TxBuffer[total - 1U] = (uint8)crc;
            if (Bridge_Config->Write(Bridge_Config->Context, Bridge_TxBuffer, total) != E_OK)
            {
                result = E_NOT_OK;
            }
            else
            {
                Bridge_Statistics.FramesSent++;
            }
        }
    }
    return result;
}

Std_ReturnType Bridge_Receive(const uint8 * DataPtr, uint16 Length)
{
    Std_ReturnType result = E_OK;
    uint16 index;

#if (BRIDGE_DEV_ERROR_DETECT == STD_ON)
    if (Bridge_Config == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_RECEIVE, BRIDGE_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (DataPtr == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_RECEIVE, BRIDGE_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
#endif
    {
        if (Length > (uint16)(BRIDGE_RX_BUFFER_SIZE - Bridge_RxCount))
        {
            /* The ring is full: what it holds is incomplete, start over. */
            Bridge_Statistics.BytesOverflown += (uint32)Bridge_RxCount + (uint32)Length;
            Bridge_RxHead = 0U;
            Bridge_RxCount = 0U;
            result = E_NOT_OK;
        }
        else
        {
            for (index = 0U; index < Length; index++)
            {
                const uint16 position = (uint16)(((uint32)Bridge_RxHead + (uint32)Bridge_RxCount + (uint32)index) % BRIDGE_RX_BUFFER_SIZE);
                Bridge_RxBuffer[position] = DataPtr[index];
            }
            Bridge_RxCount = (uint16)(Bridge_RxCount + Length);
        }
        Bridge_Parse();
    }
    return result;
}

void Bridge_MainFunction(void)
{
    if ((Bridge_Config != NULL_PTR) && (Bridge_Config->Read != NULL_PTR))
    {
        uint16 count = Bridge_Config->Read(Bridge_Config->Context, Bridge_PollBuffer, (uint16)sizeof(Bridge_PollBuffer));

        while (count > 0U)
        {
            (void)Bridge_Receive(Bridge_PollBuffer, count);
            count = Bridge_Config->Read(Bridge_Config->Context, Bridge_PollBuffer, (uint16)sizeof(Bridge_PollBuffer));
        }
    }
}

Std_ReturnType Bridge_SetProtection(Bridge_ProtectType Protect, Bridge_CheckType Check, void * Context)
{
    Std_ReturnType result = E_OK;

#if (BRIDGE_DEV_ERROR_DETECT == STD_ON)
    if (Bridge_Config == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_SET_PROTECTION, BRIDGE_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (((Protect == NULL_PTR) && (Check != NULL_PTR)) ||
             ((Protect != NULL_PTR) && (Check == NULL_PTR)))
    {
        Bridge_ReportError(BRIDGE_SID_SET_PROTECTION, BRIDGE_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
#endif
    {
        Bridge_Protect = Protect;
        Bridge_Check = Check;
        Bridge_ProtectionContext = Context;
    }
    return result;
}

Std_ReturnType Bridge_GetStatistics(Bridge_StatisticsType * Statistics)
{
    Std_ReturnType result = E_OK;

#if (BRIDGE_DEV_ERROR_DETECT == STD_ON)
    if (Bridge_Config == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_INIT, BRIDGE_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (Statistics == NULL_PTR)
    {
        Bridge_ReportError(BRIDGE_SID_INIT, BRIDGE_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
#endif
    {
        *Statistics = Bridge_Statistics;
    }
    return result;
}

#define BRIDGE_STOP_SEC_CODE
#include "MemMap.h"
