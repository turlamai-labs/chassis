/**
 * @file CanNm_Types.h
 * @module CanNm_Types
 * @brief Types of the CAN network management.
 * @description
 *   The configuration lists one entry per network channel: the CAN
 *   interface PDU it transmits on, the PDU identifier received frames
 *   arrive with, the node identifier, the timers counted in main function
 *   ticks, the length of the user data and the notifications of the upper
 *   layers. The states and modes follow the AUTOSAR SWS NM.
 * @srs SRS_CanNm_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef CANNM_TYPES_H
#define CANNM_TYPES_H

#include "Std_Types.h"
#include "ComStack_Types.h"

/** Identifier of the module in development error reports. */
#define CANNM_MODULE_ID              (0x0034U)

/** Longest user data of an NM PDU. */
#define CANNM_USER_DATA_MAX          (6U)

/**
 * @brief State of a channel of the state machine.
 */
typedef enum
{
    CANNM_STATE_BUS_SLEEP = 0,      /* No communication; the bus is asleep. */
    CANNM_STATE_REPEAT_MESSAGE,     /* The node announces itself; every NM PDU carries the repeat message request. */
    CANNM_STATE_NETWORK_MESSAGE,    /* The bus is awake; NM PDUs are exchanged cyclically. */
    CANNM_STATE_WAIT_BUS_SLEEP      /* The node released the bus and waits for the others to fall silent. */
} CanNm_StateType;

/**
 * @brief Communication mode of a channel as the upper layers see it.
 */
typedef enum
{
    CANNM_MODE_BUS_SLEEP = 0,       /* No communication. */
    CANNM_MODE_NETWORK              /* Communication allowed. */
} CanNm_ModeType;

/**
 * @brief Notification: the network started (bus sleep to repeat message).
 * @param[in] channelId Identifier of the channel.
 * @return void
 */
typedef void (* CanNm_NetworkStartIndicationType)(uint8 channelId);

/**
 * @brief Notification: the network reached the network message state.
 * @param[in] channelId Identifier of the channel.
 * @return void
 */
typedef void (* CanNm_NetworkModeType)(uint8 channelId);

/**
 * @brief Notification: the bus went to sleep (wait bus sleep to bus sleep).
 * @param[in] channelId Identifier of the channel.
 * @return void
 */
typedef void (* CanNm_BusSleepModeType)(uint8 channelId);

/**
 * @brief Configuration of one network channel.
 */
typedef struct
{
    uint8 CanNmChannelId;                       /* Identifier of the channel; equals its index. */
    PduIdType CanNmTxPduId;                    /* Identifier of the transmit NM PDU. */
    PduIdType CanNmRxPduId;                    /* Identifier received NM PDUs arrive with. */
    uint8 CanNmNodeId;                         /* Source node identifier this node sends. */
    uint8 CanNmUserDataLength;                 /* Bytes of user data in the NM PDU, 0 to CANNM_USER_DATA_MAX. */
    uint16 CanNmTimeoutTime;                   /* NM timeout in ticks; not zero. */
    uint16 CanNmRepeatMessageTime;             /* Repeat message time in ticks; not zero. */
    uint16 CanNmWaitBusSleepTime;              /* Wait bus sleep time in ticks; not zero. */
    uint16 CanNmMsgCycleTime;                  /* NM message cycle time in ticks; not zero. */
    uint8 CanNmImmediateNmTransmissions;       /* Immediate NM PDUs after a network request; 0 for none. */
    uint16 CanNmImmediateNmCycleTime;          /* Cycle time of the immediate NM PDUs in ticks; not zero when there are any. */
    CanNm_NetworkStartIndicationType CanNmNetworkStartIndication;  /* Called when the network starts; may be NULL_PTR. */
    CanNm_NetworkModeType CanNmNetworkMode;                        /* Called when the network message state is reached; may be NULL_PTR. */
    CanNm_BusSleepModeType CanNmBusSleepMode;                      /* Called when the bus sleeps; may be NULL_PTR. */
} CanNm_ChannelConfigType;

/**
 * @brief Complete configuration of the CAN network management.
 */
typedef struct
{
    uint8 CanNmChannelCount;                       /* Number of entries in CanNmChannels; not zero and at most CANNM_CHANNEL_MAX. */
    const CanNm_ChannelConfigType * CanNmChannels; /* Channels of the ECU. */
} CanNm_ConfigType;

#endif /* CANNM_TYPES_H */
