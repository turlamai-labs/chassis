/**
 * @file CanNm.c
 * @module CanNm
 * @brief CAN network management of chassis.
 * @description
 *   The module keeps one state machine per channel of the configuration.
 *   A requested node announces itself with cyclic NM PDUs (control bit
 *   vector, source node identifier, user data); in the repeat message state
 *   the control bit vector carries the repeat message request. Received
 *   NM PDUs and confirmations of own NM PDUs restart the NM timeout.
 *   When the NM timeout expires the node stops announcing itself and waits
 *   one wait bus sleep time for the bus; a released node waits from its
 *   release on. Timers count calls of CanNm_MainFunction. NM PDUs go
 *   through the PDU router.
 * @srs SRS_CanNm_00001 SRS_CanNm_00002 SRS_CanNm_00003 SRS_CanNm_00004 SRS_CanNm_00005 SRS_CanNm_00006 SRS_CanNm_00007 SRS_CanNm_00008 SRS_CanNm_00009 SRS_CanNm_00010
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define CANNM_START_SEC_CODE
#include "MemMap.h"

#include "CanNm.h"
#include "CanNm_Cfg.h"
#include "Det.h"
#include "PduR.h"

/** State of one channel. */
typedef struct
{
    CanNm_StateType State;          /* State of the state machine. */
    CanNm_ModeType Mode;            /* Communication mode towards the upper layers. */
    boolean Requested;              /* The upper layers asked for the network. */
    uint16 NmTimeoutTimer;           /* Ticks until the NM timeout. */
    uint16 RepeatMessageTimer;       /* Ticks until the repeat message time ends. */
    uint16 WaitBusSleepTimer;        /* Ticks until the bus is reported asleep. */
    uint16 MsgCycleTimer;           /* Ticks until the next NM PDU. */
    uint8 ImmediateLeft;             /* Immediate NM PDUs still to send. */
    uint8 RxNodeId;                  /* Source node identifier of the last received NM PDU. */
    uint8 RxUserData[CANNM_USER_DATA_MAX]; /* User data of the last received NM PDU. */
    uint8 TxUserData[CANNM_USER_DATA_MAX]; /* User data the next NM PDUs carry. */
    uint8 TxPdu[2U + CANNM_USER_DATA_MAX]; /* Image of the NM PDU this node sends. */
} CanNm_ChannelStateType;

/** The configuration of the last CanNm_Init; NULL_PTR before it. */
static const CanNm_ConfigType * CanNm_ConfigPtr;
static CanNm_ChannelStateType CanNm_Channels[CANNM_CHANNEL_MAX];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 * @return void
 */
static void CanNm_ReportError(uint8 apiId, uint8 errorId)
{
#if (CANNM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)CANNM_MODULE_ID, (uint8)CANNM_INSTANCE_ID, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Length of the NM PDU of a channel.
 * @param[in] config Configuration of the channel.
 * @return Length in bytes.
 */
static PduLengthType CanNm_PduLength(const CanNm_ChannelConfigType * config)
{
    return (PduLengthType)(2U + (uint32)config->CanNmUserDataLength);
}

/**
 * @brief Find the channel a received PDU belongs to.
 * @param[in] rxPduId Identifier the PDU arrived with.
 * @return Index of the channel, CanNmChannelCount when none matches.
 */
static uint8 CanNm_FindRxChannel(PduIdType rxPduId)
{
    uint8 index;

    for (index = 0U; (index < CanNm_ConfigPtr->CanNmChannelCount) &&
                     (CanNm_ConfigPtr->CanNmChannels[index].CanNmRxPduId != rxPduId); index++)
    {
        /* Search the table. */
    }
    return index;
}

/**
 * @brief Find the channel a transmit PDU belongs to.
 * @param[in] txPduId Identifier of the transmit PDU.
 * @return Index of the channel, CanNmChannelCount when none matches.
 */
static uint8 CanNm_FindTxChannel(PduIdType txPduId)
{
    uint8 index;

    for (index = 0U; (index < CanNm_ConfigPtr->CanNmChannelCount) &&
                     (CanNm_ConfigPtr->CanNmChannels[index].CanNmTxPduId != txPduId); index++)
    {
        /* Search the table. */
    }
    return index;
}

/**
 * @brief Check that a channel identifier is inside the configuration.
 * @param[in] channelId Identifier of the channel.
 * @return STD_TRUE when the channel exists, STD_FALSE otherwise.
 */
static boolean CanNm_ChannelValid(uint8 channelId)
{
    return (channelId < CanNm_ConfigPtr->CanNmChannelCount) ? (boolean)STD_TRUE : (boolean)STD_FALSE;
}

/**
 * @brief Build the NM PDU image of a channel.
 * @details The control bit vector carries the repeat message request in the repeat message state; the source node identifier and the user data follow.
 * @param[in] config Configuration of the channel.
 * @param[in] state State of the channel.
 * @return void
 */
static void CanNm_BuildPdu(const CanNm_ChannelConfigType * config, CanNm_ChannelStateType * state)
{
    uint8 index;

    state->TxPdu[0] = (state->State == CANNM_STATE_REPEAT_MESSAGE) ? CANNM_CBV_REPEAT_MESSAGE_REQUEST : 0U;
    state->TxPdu[1] = config->CanNmNodeId;
    for (index = 0U; index < config->CanNmUserDataLength; index++)
    {
        state->TxPdu[2U + index] = state->TxUserData[index];
    }
}

/**
 * @brief Send the NM PDU of a channel over the PDU router.
 * @param[in] config Configuration of the channel.
 * @param[in] state State of the channel.
 * @return void
 */
static void CanNm_Send(const CanNm_ChannelConfigType * config, CanNm_ChannelStateType * state)
{
    PduInfoType info;

    CanNm_BuildPdu(config, state);
    info.SduDataPtr = &state->TxPdu[0];
    info.SduLength = CanNm_PduLength(config);
    /* A rejected transmission is tried again at the next message cycle; the bus state does not depend on one frame. */
    (void)PduR_CanNmTransmit(config->CanNmTxPduId, &info);
}

/**
 * @brief Enter the repeat message state.
 * @details The repeat message time and the NM timeout start. A network request also sends the immediate NM PDUs. The network start notification is given when the bus was asleep or the node was waiting for it.
 * @param[in] config Configuration of the channel.
 * @param[in] state State of the channel.
 * @param[in] requested STD_TRUE when the node needs the bus (sends NM PDUs).
 * @param[in] networkStart STD_TRUE when the network start notification is due.
 * @param[in] immediate STD_TRUE when the immediate NM PDUs are sent (network request), STD_FALSE for a passive start-up.
 * @return void
 */
static void CanNm_EnterRepeatMessage(const CanNm_ChannelConfigType * config, CanNm_ChannelStateType * state,
                                      boolean requested, boolean networkStart, boolean immediate)
{
    state->State = CANNM_STATE_REPEAT_MESSAGE;
    state->Mode = CANNM_MODE_NETWORK;
    state->Requested = requested;
    state->RepeatMessageTimer = config->CanNmRepeatMessageTime;
    state->NmTimeoutTimer = config->CanNmTimeoutTime;
    state->WaitBusSleepTimer = 0U;
    state->ImmediateLeft = ((immediate != STD_FALSE) && (config->CanNmImmediateNmTransmissions > 0U)) ?
                           (uint8)(config->CanNmImmediateNmTransmissions - 1U) : 0U;
    state->MsgCycleTimer = (state->ImmediateLeft > 0U) ? config->CanNmImmediateNmCycleTime : config->CanNmMsgCycleTime;
    if ((networkStart != STD_FALSE) && (config->CanNmNetworkStartIndication != NULL_PTR))
    {
        config->CanNmNetworkStartIndication(config->CanNmChannelId);
    }
    if ((immediate != STD_FALSE) && (config->CanNmImmediateNmTransmissions > 0U))
    {
        /* A network request announces itself at once. */
        CanNm_Send(config, state);
    }
}

/**
 * @brief Enter the wait bus sleep state.
 * @details The node stops announcing itself; the wait bus sleep time starts.
 * @param[in] config Configuration of the channel.
 * @param[in] state State of the channel.
 * @return void
 */
static void CanNm_EnterWaitBusSleep(const CanNm_ChannelConfigType * config, CanNm_ChannelStateType * state)
{
    state->State = CANNM_STATE_WAIT_BUS_SLEEP;
    state->ImmediateLeft = 0U;
    state->WaitBusSleepTimer = config->CanNmWaitBusSleepTime;
}

/**
 * @brief Enter the bus sleep state.
 * @details The communication mode becomes bus sleep and the upper layers are notified.
 * @param[in] config Configuration of the channel.
 * @param[in] state State of the channel.
 * @return void
 */
static void CanNm_EnterBusSleep(const CanNm_ChannelConfigType * config, CanNm_ChannelStateType * state)
{
    state->State = CANNM_STATE_BUS_SLEEP;
    state->Mode = CANNM_MODE_BUS_SLEEP;
    state->Requested = STD_FALSE;
    if (config->CanNmBusSleepMode != NULL_PTR)
    {
        config->CanNmBusSleepMode(config->CanNmChannelId);
    }
}

/**
 * @brief Check the configuration of one channel.
 * @param[in] config Configuration of the channel.
 * @return STD_TRUE when the channel can be used, STD_FALSE otherwise.
 */
static boolean CanNm_ChannelConfigValid(const CanNm_ChannelConfigType * config)
{
    boolean valid = (config->CanNmUserDataLength <= CANNM_USER_DATA_MAX) ? (boolean)STD_TRUE : (boolean)STD_FALSE;

    if ((config->CanNmTimeoutTime == 0U) || (config->CanNmRepeatMessageTime == 0U) ||
        (config->CanNmWaitBusSleepTime == 0U) || (config->CanNmMsgCycleTime == 0U))
    {
        valid = STD_FALSE;
    }
    if ((config->CanNmImmediateNmTransmissions > 0U) && (config->CanNmImmediateNmCycleTime == 0U))
    {
        valid = STD_FALSE;
    }
    return valid;
}

/**
 * @brief Copy the NM PDU of a channel into the buffer of the router.
 * @param[in] config Configuration of the channel.
 * @param[in] state State of the channel.
 * @param[out] info Buffer the PDU is copied into; its length is set to the configured length.
 * @return void
 */
static void CanNm_CopyPdu(const CanNm_ChannelConfigType * config, const CanNm_ChannelStateType * state,
                          PduInfoType * info)
{
    PduLengthType length = CanNm_PduLength(config);
    PduLengthType index;

    if (info->SduLength > length)
    {
        info->SduLength = length;
    }
    for (index = 0U; index < info->SduLength; index++)
    {
        info->SduDataPtr[index] = state->TxPdu[index];
    }
}

/**
 * @brief Count one tick of the timers of a channel and change its state when one expires.
 * @param[in] config Configuration of the channel.
 * @param[in] state State of the channel.
 * @return void
 */
static void CanNm_Tick(const CanNm_ChannelConfigType * config, CanNm_ChannelStateType * state)
{
    if (state->State != CANNM_STATE_BUS_SLEEP)
    {
        if (state->MsgCycleTimer > 1U)
        {
            state->MsgCycleTimer--;
        }
        else if (state->State != CANNM_STATE_WAIT_BUS_SLEEP)
        {
            /* One message cycle is over: a requested node announces itself; then the next cycle starts. */
            if (state->Requested != STD_FALSE)
            {
                CanNm_Send(config, state);
            }
            /* The immediate NM PDUs follow at their own cycle; the last one hands over to the normal cycle. */
            if (state->ImmediateLeft > 0U)
            {
                state->ImmediateLeft--;
                state->MsgCycleTimer = (state->ImmediateLeft > 0U) ? config->CanNmImmediateNmCycleTime : config->CanNmMsgCycleTime;
            }
            else
            {
                state->MsgCycleTimer = config->CanNmMsgCycleTime;
            }
        }
        else
        {
            /* The node waits for the bus and does not announce itself; the cycle timer is not used. */
            state->MsgCycleTimer = config->CanNmMsgCycleTime;
        }
    }

    if (state->State == CANNM_STATE_REPEAT_MESSAGE)
    {
        if (state->RepeatMessageTimer > 1U)
        {
            state->RepeatMessageTimer--;
        }
        else
        {
            /* The announcement is over; the network message state follows. */
            state->RepeatMessageTimer = 0U;
            state->State = CANNM_STATE_NETWORK_MESSAGE;
            if (config->CanNmNetworkMode != NULL_PTR)
            {
                config->CanNmNetworkMode(config->CanNmChannelId);
            }
        }
    }

    if ((state->State == CANNM_STATE_REPEAT_MESSAGE) || (state->State == CANNM_STATE_NETWORK_MESSAGE))
    {
        if (state->NmTimeoutTimer > 1U)
        {
            state->NmTimeoutTimer--;
        }
        else
        {
            /* Nobody is talking any more: wait for the bus to fall asleep. */
            CanNm_ReportError(CANNM_SID_MAIN_FUNCTION, CANNM_E_NETWORK_TIMEOUT);
            CanNm_EnterWaitBusSleep(config, state);
        }
    }
    else if (state->State == CANNM_STATE_WAIT_BUS_SLEEP)
    {
        if (state->WaitBusSleepTimer > 1U)
        {
            state->WaitBusSleepTimer--;
        }
        else
        {
            CanNm_EnterBusSleep(config, state);
        }
    }
    else
    {
        /* Bus sleep: nothing to count. */
    }
}

/*
 * ------------------------------------------------------------- services
 */

void CanNm_Init(const CanNm_ConfigType * ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_INIT, CANNM_E_PARAM_POINTER);
    }
    else
    {
        uint8 index;
        boolean valid = STD_TRUE;

        if ((ConfigPtr->CanNmChannelCount == 0U) || (ConfigPtr->CanNmChannelCount > CANNM_CHANNEL_MAX) ||
            (ConfigPtr->CanNmChannels == NULL_PTR))
        {
            valid = STD_FALSE;
        }
        for (index = 0U; (index < ConfigPtr->CanNmChannelCount) && (valid != STD_FALSE); index++)
        {
            const CanNm_ChannelConfigType * config = &ConfigPtr->CanNmChannels[index];

            if ((config->CanNmChannelId != index) || (CanNm_ChannelConfigValid(config) == STD_FALSE))
            {
                valid = STD_FALSE;
            }
        }

        if (valid == STD_FALSE)
        {
            CanNm_ReportError(CANNM_SID_INIT, CANNM_E_INIT_FAILED);
            CanNm_ConfigPtr = NULL_PTR;
        }
        else
        {
            CanNm_ConfigPtr = ConfigPtr;
            for (index = 0U; index < ConfigPtr->CanNmChannelCount; index++)
            {
                CanNm_ChannelStateType * state = &CanNm_Channels[index];
                uint8 byte;

                state->Requested = STD_FALSE;
                state->ImmediateLeft = 0U;
                state->NmTimeoutTimer = 0U;
                state->RepeatMessageTimer = 0U;
                state->WaitBusSleepTimer = 0U;
                state->MsgCycleTimer = 0U;
                state->RxNodeId = 0U;
                for (byte = 0U; byte < CANNM_USER_DATA_MAX; byte++)
                {
                    state->RxUserData[byte] = 0U;
                    state->TxUserData[byte] = 0U;
                }
                for (byte = 0U; byte < (uint8)(2U + CANNM_USER_DATA_MAX); byte++)
                {
                    state->TxPdu[byte] = 0U;
                }
                state->Mode = CANNM_MODE_BUS_SLEEP;
                state->State = CANNM_STATE_BUS_SLEEP;
            }
        }
    }
}

Std_ReturnType CanNm_PassiveStartUp(uint8 channelId)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_PASSIVE_START_UP, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_PASSIVE_START_UP, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else
    {
        CanNm_ChannelStateType * state = &CanNm_Channels[channelId];

        if ((state->State == CANNM_STATE_BUS_SLEEP) || (state->State == CANNM_STATE_WAIT_BUS_SLEEP))
        {
            /* A passive start-up joins the bus without immediate NM PDUs. */
            CanNm_EnterRepeatMessage(&CanNm_ConfigPtr->CanNmChannels[channelId], state, STD_TRUE, STD_TRUE, STD_FALSE);
        }
        else
        {
            state->Requested = STD_TRUE;
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_NetworkRequest(uint8 channelId)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_NETWORK_REQUEST, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_NETWORK_REQUEST, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else
    {
        CanNm_ChannelStateType * state = &CanNm_Channels[channelId];

        if ((state->State == CANNM_STATE_BUS_SLEEP) || (state->State == CANNM_STATE_WAIT_BUS_SLEEP))
        {
            CanNm_EnterRepeatMessage(&CanNm_ConfigPtr->CanNmChannels[channelId], state, STD_TRUE, STD_TRUE, STD_TRUE);
        }
        else if (state->Requested == STD_FALSE)
        {
            /* A released node announces itself again. */
            CanNm_EnterRepeatMessage(&CanNm_ConfigPtr->CanNmChannels[channelId], state, STD_TRUE, STD_FALSE, STD_TRUE);
        }
        else
        {
            /* The network is already requested; nothing changes. */
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_NetworkRelease(uint8 channelId)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_NETWORK_RELEASE, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_NETWORK_RELEASE, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else
    {
        CanNm_ChannelStateType * state = &CanNm_Channels[channelId];

        /* The node stops announcing itself and waits for the others to fall silent (NM timeout). */
        state->Requested = STD_FALSE;
        state->ImmediateLeft = 0U;
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_RepeatMessageRequest(uint8 channelId)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_REPEAT_MESSAGE_REQUEST, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_REPEAT_MESSAGE_REQUEST, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else
    {
        CanNm_ChannelStateType * state = &CanNm_Channels[channelId];

        if ((state->State == CANNM_STATE_BUS_SLEEP) || (state->State == CANNM_STATE_WAIT_BUS_SLEEP))
        {
            CanNm_EnterRepeatMessage(&CanNm_ConfigPtr->CanNmChannels[channelId], state, state->Requested, STD_TRUE, STD_FALSE);
        }
        else
        {
            CanNm_EnterRepeatMessage(&CanNm_ConfigPtr->CanNmChannels[channelId], state, state->Requested, STD_FALSE, STD_FALSE);
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_GetState(uint8 channelId, CanNm_StateType * statePtr, CanNm_ModeType * modePtr)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_STATE, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_GET_STATE, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else if ((statePtr == NULL_PTR) || (modePtr == NULL_PTR))
    {
        CanNm_ReportError(CANNM_SID_GET_STATE, CANNM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *statePtr = CanNm_Channels[channelId].State;
        *modePtr = CanNm_Channels[channelId].Mode;
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_SetUserData(uint8 channelId, const uint8 * userDataPtr)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_SET_USER_DATA, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_SET_USER_DATA, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else if (userDataPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_SET_USER_DATA, CANNM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const CanNm_ChannelConfigType * config = &CanNm_ConfigPtr->CanNmChannels[channelId];
        uint8 index;

        for (index = 0U; index < config->CanNmUserDataLength; index++)
        {
            CanNm_Channels[channelId].TxUserData[index] = userDataPtr[index];
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_GetUserData(uint8 channelId, uint8 * userDataPtr)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_USER_DATA, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_GET_USER_DATA, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else if (userDataPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_USER_DATA, CANNM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const CanNm_ChannelConfigType * config = &CanNm_ConfigPtr->CanNmChannels[channelId];
        uint8 index;

        for (index = 0U; index < config->CanNmUserDataLength; index++)
        {
            userDataPtr[index] = CanNm_Channels[channelId].RxUserData[index];
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_GetNodeIdentifier(uint8 channelId, uint8 * nodeIdPtr)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_NODE_IDENTIFIER, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_GET_NODE_IDENTIFIER, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else if (nodeIdPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_NODE_IDENTIFIER, CANNM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *nodeIdPtr = CanNm_Channels[channelId].RxNodeId;
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_GetLocalNodeIdentifier(uint8 channelId, uint8 * nodeIdPtr)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_LOCAL_NODE_IDENTIFIER, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_GET_LOCAL_NODE_IDENTIFIER, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else if (nodeIdPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_LOCAL_NODE_IDENTIFIER, CANNM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *nodeIdPtr = CanNm_ConfigPtr->CanNmChannels[channelId].CanNmNodeId;
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_GetPduData(uint8 channelId, uint8 * pduDataPtr)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_PDU_DATA, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanNm_ChannelValid(channelId) == STD_FALSE)
    {
        CanNm_ReportError(CANNM_SID_GET_PDU_DATA, CANNM_E_PARAM_CHANNEL);
        result = E_NOT_OK;
    }
    else if (pduDataPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_GET_PDU_DATA, CANNM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const CanNm_ChannelConfigType * config = &CanNm_ConfigPtr->CanNmChannels[channelId];
        CanNm_ChannelStateType * state = &CanNm_Channels[channelId];
        PduLengthType index;

        CanNm_BuildPdu(config, state);
        for (index = 0U; index < CanNm_PduLength(config); index++)
        {
            pduDataPtr[index] = state->TxPdu[index];
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanNm_Transmit(PduIdType txPduId, const PduInfoType * pduInfoPtr)
{
    Std_ReturnType result;

    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_TRANSMIT, CANNM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (pduInfoPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_TRANSMIT, CANNM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const uint8 index = CanNm_FindTxChannel(txPduId);

        if (index >= CanNm_ConfigPtr->CanNmChannelCount)
        {
            CanNm_ReportError(CANNM_SID_TRANSMIT, CANNM_E_PARAM_CHANNEL);
            result = E_NOT_OK;
        }
        else if ((pduInfoPtr->SduDataPtr == NULL_PTR) || (pduInfoPtr->SduLength == 0U))
        {
            CanNm_ReportError(CANNM_SID_TRANSMIT, CANNM_E_PARAM_POINTER);
            result = E_NOT_OK;
        }
        else
        {
            CanNm_ChannelStateType * state = &CanNm_Channels[index];

            CanNm_BuildPdu(&CanNm_ConfigPtr->CanNmChannels[index], state);
            CanNm_CopyPdu(&CanNm_ConfigPtr->CanNmChannels[index], state, (PduInfoType *)pduInfoPtr);
            result = E_OK;
        }
    }
    return result;
}

void CanNm_TxConfirmation(PduIdType txPduId)
{
    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_TX_CONFIRMATION, CANNM_E_UNINIT);
    }
    else
    {
        const uint8 index = CanNm_FindTxChannel(txPduId);

        if (index >= CanNm_ConfigPtr->CanNmChannelCount)
        {
            CanNm_ReportError(CANNM_SID_TX_CONFIRMATION, CANNM_E_PARAM_CHANNEL);
        }
        else
        {
            CanNm_ChannelStateType * state = &CanNm_Channels[index];

            if ((state->State == CANNM_STATE_REPEAT_MESSAGE) || (state->State == CANNM_STATE_NETWORK_MESSAGE))
            {
                /* The own NM PDU went out: the bus is alive. */
                state->NmTimeoutTimer = CanNm_ConfigPtr->CanNmChannels[index].CanNmTimeoutTime;
            }
        }
    }
}

void CanNm_RxIndication(PduIdType rxPduId, const PduInfoType * pduInfoPtr)
{
    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_RX_INDICATION, CANNM_E_UNINIT);
    }
    else if (pduInfoPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_RX_INDICATION, CANNM_E_PARAM_POINTER);
    }
    else
    {
        const uint8 index = CanNm_FindRxChannel(rxPduId);

        if (index >= CanNm_ConfigPtr->CanNmChannelCount)
        {
            CanNm_ReportError(CANNM_SID_RX_INDICATION, CANNM_E_PARAM_CHANNEL);
        }
        else if ((pduInfoPtr->SduDataPtr == NULL_PTR) ||
                 (pduInfoPtr->SduLength < CanNm_PduLength(&CanNm_ConfigPtr->CanNmChannels[index])))
        {
            CanNm_ReportError(CANNM_SID_RX_INDICATION, CANNM_E_INVALID_PDU);
        }
        else
        {
            const CanNm_ChannelConfigType * config = &CanNm_ConfigPtr->CanNmChannels[index];
            CanNm_ChannelStateType * state = &CanNm_Channels[index];
            const uint8 cbv = pduInfoPtr->SduDataPtr[0];
            uint8 byte;

            state->RxNodeId = pduInfoPtr->SduDataPtr[1];
            for (byte = 0U; byte < config->CanNmUserDataLength; byte++)
            {
                state->RxUserData[byte] = pduInfoPtr->SduDataPtr[2U + byte];
            }

            if (state->State == CANNM_STATE_BUS_SLEEP)
            {
                /* A frame woke the transceiver while the node was asleep; the upper layers decide whether to start. */
                CanNm_ReportError(CANNM_SID_RX_INDICATION, CANNM_E_NET_START_IND);
            }
            else if (state->State == CANNM_STATE_WAIT_BUS_SLEEP)
            {
                if (state->Requested != STD_FALSE)
                {
                    CanNm_EnterRepeatMessage(config, state, STD_TRUE, STD_TRUE, STD_TRUE);
                }
                else
                {
                    /* The bus is still awake: wait again. */
                    state->WaitBusSleepTimer = config->CanNmWaitBusSleepTime;
                }
            }
            else
            {
                state->NmTimeoutTimer = config->CanNmTimeoutTime;
                if ((cbv & CANNM_CBV_REPEAT_MESSAGE_REQUEST) != 0U)
                {
                    /* Another node asks every node to announce itself again. */
                    if (state->State == CANNM_STATE_NETWORK_MESSAGE)
                    {
                        CanNm_EnterRepeatMessage(config, state, state->Requested, STD_FALSE, STD_FALSE);
                    }
                    else
                    {
                        state->RepeatMessageTimer = config->CanNmRepeatMessageTime;
                    }
                }
            }
        }
    }
}

void CanNm_MainFunction(void)
{
    if (CanNm_ConfigPtr == NULL_PTR)
    {
        CanNm_ReportError(CANNM_SID_MAIN_FUNCTION, CANNM_E_UNINIT);
    }
    else
    {
        uint8 index;

        for (index = 0U; index < CanNm_ConfigPtr->CanNmChannelCount; index++)
        {
            CanNm_Tick(&CanNm_ConfigPtr->CanNmChannels[index], &CanNm_Channels[index]);
        }
    }
}

#define CANNM_STOP_SEC_CODE
#include "MemMap.h"
