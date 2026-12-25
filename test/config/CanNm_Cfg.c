/**
 * @file CanNm_Cfg.c
 * @module CanNm_Cfg
 * @brief Configuration of the CAN network management of the host tests.
 * @description
 *   One network channel: node 0x42, two bytes of user data, an NM timeout
 *   of ten ticks, a repeat message time of four ticks, a wait bus sleep
 *   time of six ticks, a message cycle time of two ticks and three
 *   immediate NM PDUs one tick apart. The notifications count into
 *   variables the tests read.
 *
 *   The file is written by hand: the casting schema of CanNm does not
 *   exist yet.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "CanNm_Types.h"
#include "CanNm_Cfg.h"

/** Timers of the test channel, in ticks. */
#define NM_TIMEOUT_TICKS            (10U)
#define REPEAT_MESSAGE_TICKS        (4U)
#define WAIT_BUS_SLEEP_TICKS        (6U)
#define MSG_CYCLE_TICKS             (2U)
#define IMMEDIATE_TRANSMISSIONS     (3U)
#define IMMEDIATE_CYCLE_TICKS       (1U)

/** Number of network start notifications. */
uint8 CanNm_StartCount = 0U;
/** Number of network mode notifications. */
uint8 CanNm_NetworkModeCount = 0U;
/** Number of bus sleep notifications. */
uint8 CanNm_SleepCount = 0U;
/** Channel of the last notification. */
uint8 CanNm_LastNotifiedChannel = 0xFFU;

/** Count a network start notification. */
static void NetworkStartIndication(uint8 channelId)
{
    CanNm_StartCount++;
    CanNm_LastNotifiedChannel = channelId;
}

/** Count a network mode notification. */
static void NetworkMode(uint8 channelId)
{
    CanNm_NetworkModeCount++;
    CanNm_LastNotifiedChannel = channelId;
}

/** Count a bus sleep notification. */
static void BusSleepMode(uint8 channelId)
{
    CanNm_SleepCount++;
    CanNm_LastNotifiedChannel = channelId;
}

static const CanNm_ChannelConfigType CanNmChannels[1] =
{
    {
        CANNM_CHANNEL_NETWORK,         /* CanNmChannelId */
        0U,                            /* CanNmTxPduId */
        0U,                            /* CanNmRxPduId */
        0x42U,                         /* CanNmNodeId */
        2U,                            /* CanNmUserDataLength */
        NM_TIMEOUT_TICKS,              /* CanNmTimeoutTime */
        REPEAT_MESSAGE_TICKS,          /* CanNmRepeatMessageTime */
        WAIT_BUS_SLEEP_TICKS,          /* CanNmWaitBusSleepTime */
        MSG_CYCLE_TICKS,               /* CanNmMsgCycleTime */
        IMMEDIATE_TRANSMISSIONS,       /* CanNmImmediateNmTransmissions */
        IMMEDIATE_CYCLE_TICKS,         /* CanNmImmediateNmCycleTime */
        NetworkStartIndication,        /* CanNmNetworkStartIndication */
        NetworkMode,                   /* CanNmNetworkMode */
        BusSleepMode                   /* CanNmBusSleepMode */
    }
};

/** Configuration handed to CanNm_Init. */
const CanNm_ConfigType CanNm_Configuration =
{
    1U,                               /* CanNmChannelCount */
    CanNmChannels                     /* CanNmChannels */
};
