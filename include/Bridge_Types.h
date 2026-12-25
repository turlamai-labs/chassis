/**
 * @file Bridge_Types.h
 * @module Bridge
 * @brief Types of the ECU-internal link to the SoC of the same ECU.
 * @description
 *   The link carries whole SOME/IP messages (and raw data blocks) between
 *   the MCU and the SoC of one ECU inside a framed envelope. Both ends
 *   share this header: the module names, the configuration structure and
 *   the envelope layout are the same in chassis and powertrain.
 * @srs SRS_Bridge_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef BRIDGE_TYPES_H
#define BRIDGE_TYPES_H

#include "Std_Types.h"

#define BRIDGE_TYPES_H_MAJOR_VERSION        (0U)
#define BRIDGE_TYPES_H_MINOR_VERSION        (1U)
#define BRIDGE_TYPES_H_PATCH_VERSION        (0U)

#define BRIDGE_MODULE_ID                   (0x0031U)

/** Start of frame: 0xB5 0x5A 0xC3 0x3C, same bytes in every frame. */
#define BRIDGE_SOF_0                        (0xB5U)
#define BRIDGE_SOF_1                        (0x5AU)
#define BRIDGE_SOF_2                        (0xC3U)
#define BRIDGE_SOF_3                        (0x3CU)

/** Envelope version written by this module. */
#define BRIDGE_VERSION                     (0x01U)

/** Flag bits of the envelope: the payload ends with an E2E trailer, the
 *  payload is a raw data block and not a SOME/IP message. */
#define BRIDGE_FLAG_E2E                    (0x01U)
#define BRIDGE_FLAG_RAW                    (0x02U)
#define BRIDGE_FLAG_KNOWN                  (BRIDGE_FLAG_E2E | BRIDGE_FLAG_RAW)

/** Size of the envelope header: start of frame, version, flags, channel,
 *  length, sequence and time stamp. */
#define BRIDGE_HEADER_SIZE                 (20U)
/** Size of the CRC32 at the end of a frame. */
#define BRIDGE_CRC_SIZE                    (4U)
/** Longest payload of one frame when the configuration names nothing. */
#define BRIDGE_PAYLOAD_MAX_DEFAULT         (1400U)

/** Development errors of the module, reported through Det. */
#define BRIDGE_E_UNINIT                    (0x01U)
#define BRIDGE_E_PARAM_POINTER             (0x02U)
#define BRIDGE_E_PARAM_LENGTH              (0x03U)
#define BRIDGE_E_PARAM_SERVICE             (0x04U)
#define BRIDGE_E_REINIT                    (0x05U)
#define BRIDGE_E_CONFIG                    (0x06U)

/** Service identifiers of the module for the development errors. */
#define BRIDGE_SID_INIT                    (0x01U)
#define BRIDGE_SID_DEINIT                  (0x02U)
#define BRIDGE_SID_TRANSMIT                (0x03U)
#define BRIDGE_SID_RECEIVE                 (0x04U)
#define BRIDGE_SID_MAIN_FUNCTION           (0x05U)
#define BRIDGE_SID_SET_PROTECTION          (0x06U)

/**
 * @brief One route of the static routing table.
 */
typedef struct
{
    /** Channel of the route: the service id of a SOME/IP message or the
     *  channel number of a raw data block. */
    uint16 Channel;
    /** TRUE when the peer offers the service (this end acts as a proxy),
     *  FALSE when this end offers it (the peer may call it). */
    boolean Remote;
} Bridge_RouteType;

/**
 * @brief Writes one frame to the byte transport.
 * @param[in] context Context of the configuration, may be NULL_PTR.
 * @param[in] data Bytes of the frame. Never NULL_PTR.
 * @param[in] length Number of bytes, at least BRIDGE_HEADER_SIZE.
 * @return E_OK when the transport accepted the frame, E_NOT_OK otherwise.
 */
typedef Std_ReturnType (* Bridge_WriteType)(void * context, const uint8 * data, uint16 length);

/**
 * @brief Reads bytes the transport received. Called by Bridge_MainFunction
 *  until it returns zero; a polled transport provides it, an interrupt
 *  driven transport hands its bytes to Bridge_Receive instead.
 * @param[in] context Context of the configuration, may be NULL_PTR.
 * @param[out] buffer Where the bytes go. Never NULL_PTR.
 * @param[in] capacity Size of buffer in bytes.
 * @return Number of bytes written, zero when nothing is pending.
 */
typedef uint16 (* Bridge_ReadType)(void * context, uint8 * buffer, uint16 capacity);

/**
 * @brief Reads the synchronized time for the time stamp of a frame.
 * @param[in] context Context of the configuration, may be NULL_PTR.
 * @return Nanoseconds of the synchronized time; zero without a time base.
 */
typedef uint64 (* Bridge_TimeType)(void * context);

/**
 * @brief Hands one received frame to the upper layer.
 * @param[in] context Context of the configuration, may be NULL_PTR.
 * @param[in] channel Channel of the frame.
 * @param[in] data Payload without the envelope. Never NULL_PTR.
 * @param[in] length Number of payload bytes.
 * @param[in] flags Flag bits of the envelope, see BRIDGE_FLAG_*.
 * @param[in] timestamp Time stamp of the sender in nanoseconds.
 */
typedef void (* Bridge_RxIndicationType)(void * context,
                                          uint16 channel,
                                          const uint8 * data,
                                          uint16 length,
                                          uint8 flags,
                                          uint64 timestamp);

/**
 * @brief Appends an E2E trailer to a payload (profile chosen by the project).
 * @param[in] context Context of the protection hooks, may be NULL_PTR.
 * @param[in] data Payload to protect. Never NULL_PTR.
 * @param[in] length Number of payload bytes.
 * @param[out] trailer Where the trailer goes. Never NULL_PTR.
 * @param[in] capacity Size of trailer in bytes.
 * @return Number of trailer bytes written, zero when the protection failed.
 */
typedef uint32 (* Bridge_ProtectType)(void * context,
                                       const uint8 * data,
                                       uint16 length,
                                       uint8 * trailer,
                                       uint32 capacity);

/**
 * @brief Checks the E2E trailer of a received payload.
 * @param[in] context Context of the protection hooks, may be NULL_PTR.
 * @param[in] data Payload followed by the trailer. Never NULL_PTR.
 * @param[in] length Number of bytes including the trailer.
 * @param[out] dataLength Number of payload bytes without the trailer.
 * @return TRUE when the trailer verifies, FALSE otherwise.
 */
typedef boolean (* Bridge_CheckType)(void * context,
                                     const uint8 * data,
                                     uint16 length,
                                     uint16 * dataLength);

/**
 * @brief Configuration of the module, generated by casting.
 */
typedef struct
{
    /** Number of routes in Routes. */
    uint16 RouteCount;
    /** Static routing table. */
    const Bridge_RouteType * Routes;
    /** Writes a frame to the transport. Never NULL_PTR. */
    Bridge_WriteType Write;
    /** Reads bytes of a polled transport, NULL_PTR when interrupt driven. */
    Bridge_ReadType Read;
    /** Reads the synchronized time, NULL_PTR stamps zero. */
    Bridge_TimeType Time;
    /** Hands a received frame to the upper layer. Never NULL_PTR. */
    Bridge_RxIndicationType RxIndication;
    /** Context handed to the callbacks. May be NULL_PTR. */
    void * Context;
} Bridge_ConfigType;

/**
 * @brief Counters of one end of the link.
 */
typedef struct
{
    /** Frames handed to the transport. */
    uint32 FramesSent;
    /** Frames delivered to the upper layer. */
    uint32 FramesReceived;
    /** Frames with a wrong CRC32 or a malformed header. */
    uint32 FramesCorrupted;
    /** Frames whose sequence number did not follow the last one. */
    uint32 FramesOutOfSequence;
    /** Bytes dropped because the receive buffer was full. */
    uint32 BytesOverflown;
    /** Frames of a channel that is not in the routing table. */
    uint32 FramesRejected;
    /** Frames the protection hook refused. */
    uint32 FramesUnprotected;
} Bridge_StatisticsType;

#endif /* BRIDGE_TYPES_H */
