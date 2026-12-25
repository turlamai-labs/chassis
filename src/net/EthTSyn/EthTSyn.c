/**
 * @file EthTSyn.c
 * @module EthTSyn
 * @brief Ethernet time synchronization: IEEE 802.1AS messages over the Ethernet interface.
 * @description
 *   The receive indication parses the PTP header of every frame of the
 *   time domain's controller: Sync and Follow_Up deliver the origin
 *   time of the master, corrected by the correction fields and by the
 *   link delay and passed to the StbM; Pdelay_Resp and
 *   Pdelay_Resp_Follow_Up complete the link delay measurement started
 *   by a Pdelay_Req of the main function. Messages of another domain or
 *   another port identity are ignored. Frames shorter than their message
 *   are reported as invalid PDUs.
 * @srs SRS_EthTSyn_00002 SRS_EthTSyn_00003 SRS_EthTSyn_00004 SRS_EthTSyn_00005 SRS_EthTSyn_00006 SRS_EthTSyn_00007
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define ETHTSYN_START_SEC_CODE
#include "MemMap.h"

#include "EthTSyn.h"
#include "EthTSyn_Cfg.h"
#include "EthIf.h"
#include "StbM.h"
#include "Det.h"

/** Nanoseconds of one second. */
#define ETHTSYN_NS_PER_SECOND        (1000000000LL)

/** Offsets inside a PTP message. */
#define ETHTSYN_OFF_MINOR            (1U)
#define ETHTSYN_OFF_LENGTH           (2U)
#define ETHTSYN_OFF_DOMAIN           (4U)
#define ETHTSYN_OFF_FLAGS            (6U)
#define ETHTSYN_OFF_CORRECTION       (8U)
#define ETHTSYN_OFF_SOURCE_ID        (20U)
#define ETHTSYN_OFF_SEQUENCE          (30U)
#define ETHTSYN_OFF_BODY             (34U)

/** Flag bit of the two step flag field. */
#define ETHTSYN_FLAG_TWO_STEP        (0x02U)

/** Lengths of the messages with the Ethernet header. */
#define ETHTSYN_LEN_PDELAY_REQ       (54U)
#define ETHTSYN_LEN_SYNC              (44U)
#define ETHTSYN_LEN_PDELAY_RESP       (54U)

/** Destination of the Pdelay messages: PTP peer multicast. */
static const uint8 EthTSyn_PeerAddress[ETH_PHYS_ADDR_LEN] =
{
    0x01U, 0x80U, 0xC2U, 0x00U, 0x00U, 0x02U
};

/** Runtime state of one time domain. */
typedef struct
{
    EthTSyn_StateType State;            /* State of the time domain. */
    uint16 PdelayTimer;                  /* Ticks until the next Pdelay request. */
    uint16 WaitTimer;                    /* Ticks left for the response; 0 when not waiting. */
    boolean Waiting;                     /* A Pdelay request waits for its response. */
    uint16 SequenceId;                   /* Sequence identifier of the next Pdelay request. */
    sint64 LinkDelayNs;                  /* Last measured link delay in nanoseconds. */
    boolean LinkDelayValid;              /* Whether a link delay was measured. */
    StbM_TimeType T1;                    /* Egress time of the last Pdelay request. */
    StbM_TimeType T2;                    /* Receive time of the request at the peer. */
    StbM_TimeType T4;                    /* Receive time of the response here. */
    boolean SyncSeen;                    /* A two step Sync waits for its Follow_Up. */
    StbM_TimeType SyncOrigin;            /* Origin time of that Sync. */
    uint64 SyncCorrection;               /* Correction field of that Sync. */
    uint8 SyncSource[10];                /* Source port identity of that Sync. */
    uint16 SyncSequence;                 /* Sequence identifier of that Sync. */
} EthTSyn_DomainStateType;

/** The configuration of the last EthTSyn_Init; NULL_PTR before it. */
static const EthTSyn_ConfigType * EthTSyn_ConfigPtr;
static EthTSyn_DomainStateType EthTSyn_Domains[ETHTSYN_DOMAIN_MAX];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void EthTSyn_ReportError(uint8 apiId, uint8 errorId)
{
#if (ETHTSYN_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)ETHTSYN_MODULE_ID, (uint8)ETHTSYN_INSTANCE_ID, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Read a 16 bit field of a message in network byte order.
 * @param[in] data Message bytes.
 * @param[in] offset Offset of the field.
 * @return The value.
 */
static uint16 EthTSyn_Read16(const uint8 * data, uint8 offset)
{
    return (uint16)(((uint16)data[offset] << 8) | (uint16)data[offset + 1U]);
}

/**
 * @brief Write a 16 bit field of a message in network byte order.
 * @param[out] data Message bytes.
 * @param[in] offset Offset of the field.
 * @param[in] value The value.
 */
static void EthTSyn_Write16(uint8 * data, uint8 offset, uint16 value)
{
    data[offset] = (uint8)(value >> 8);
    data[offset + 1U] = (uint8)value;
}

/**
 * @brief Read a time stamp of a message (48 bits, network byte order).
 * @param[in] data Message bytes.
 * @param[in] offset Offset of the time stamp.
 * @param[out] time The time stamp.
 */
static void EthTSyn_ReadTime(const uint8 * data, uint8 offset, StbM_TimeType * time)
{
    time->seconds = ((uint32)data[offset] << 24) | ((uint32)data[offset + 1U] << 16)
                    | ((uint32)data[offset + 2U] << 8) | (uint32)data[offset + 3U];
    time->nanoseconds = ((uint32)data[offset + 4U] << 8) | (uint32)data[offset + 5U];
}

/**
 * @brief Convert a time to nanoseconds since the epoch of its time base.
 * @param[in] time The time.
 * @return Nanoseconds.
 */
static sint64 EthTSyn_ToNs(const StbM_TimeType * time)
{
    return ((sint64)time->seconds * ETHTSYN_NS_PER_SECOND) + (sint64)time->nanoseconds;
}

/**
 * @brief Convert nanoseconds since the epoch to a time; negative values become zero.
 * @param[out] time The time.
 * @param[in] ns Nanoseconds.
 */
static void EthTSyn_FromNs(StbM_TimeType * time, sint64 ns)
{
    if (ns < 0)
    {
        ns = 0;
    }
    time->seconds = (uint32)(ns / ETHTSYN_NS_PER_SECOND);
    time->nanoseconds = (uint32)(ns % ETHTSYN_NS_PER_SECOND);
}

/**
 * @brief Find the time domain of a controller.
 * @param[in] ctrlIdx Controller identifier.
 * @return The index, or EthTSynTimeDomainCount when there is none.
 */
static uint8 EthTSyn_DomainOf(uint8 ctrlIdx)
{
    uint8 index;

    for (index = 0U; index < EthTSyn_ConfigPtr->EthTSynTimeDomainCount; index++)
    {
        if (EthTSyn_ConfigPtr->EthTSynTimeDomains[index].EthTSynCtrlIdx == ctrlIdx)
        {
            break;
        }
    }

    return index;
}

/**
 * @brief Check the configuration for consistency.
 * @param[in] config Configuration to check.
 * @return STD_TRUE when the configuration can be used.
 */
static boolean EthTSyn_CheckConfig(const EthTSyn_ConfigType * config)
{
    boolean valid = STD_TRUE;
    uint8 index;

    if ((config->EthTSynTimeDomains == NULL_PTR) || (config->EthTSynTimeDomainCount == 0U)
        || (config->EthTSynTimeDomainCount > (uint8)ETHTSYN_DOMAIN_MAX))
    {
        valid = STD_FALSE;
    }

    for (index = 0U; (index < config->EthTSynTimeDomainCount) && (valid == STD_TRUE); index++)
    {
        const EthTSyn_TimeDomainCfgType * domain = &config->EthTSynTimeDomains[index];
        StbM_SyncStateType syncState;
        uint8 rating;

        /* The controller must equal the index; the StbM must know the time base. */
        if ((domain->EthTSynCtrlIdx != index)
            || (StbM_GetTimeBaseStatus(domain->EthTSynTimeBaseId, &syncState, &rating) != E_OK))
        {
            valid = STD_FALSE;
        }
        /* A Pdelay measurement needs both timers. */
        if ((domain->EthTSynPdelayIntervalInTicks > 0U) && (domain->EthTSynPdelayTimeoutInTicks == 0U))
        {
            valid = STD_FALSE;
        }
    }

    return valid;
}

/**
 * @brief Compare a port identity (clock identity and port number) with the one of the domain.
 * @param[in] identity Ten bytes of a message: clock identity, then port number.
 * @param[in] domain Configuration of the time domain.
 * @return STD_TRUE when the identities are equal.
 */
static boolean EthTSyn_IsOwnIdentity(const uint8 * identity, const EthTSyn_TimeDomainCfgType * domain)
{
    boolean equal = STD_TRUE;
    uint8 index;

    for (index = 0U; (index < 8U) && (equal == STD_TRUE); index++)
    {
        if (identity[index] != domain->EthTSynClockIdentity[index])
        {
            equal = STD_FALSE;
        }
    }
    if (EthTSyn_Read16(identity, 8U) != domain->EthTSynPortNumber)
    {
        equal = STD_FALSE;
    }

    return equal;
}

/**
 * @brief Compare the source port identity of a message with a stored one.
 * @param[in] data Message bytes starting at the PTP header.
 * @param[in] source Ten stored bytes of the source port identity.
 * @return STD_TRUE when the identities are equal.
 */
static boolean EthTSyn_IsSameSource(const uint8 * data, const uint8 * source)
{
    boolean equal = STD_TRUE;
    uint8 index;

    for (index = 0U; (index < 10U) && (equal == STD_TRUE); index++)
    {
        if (data[ETHTSYN_OFF_SOURCE_ID + index] != source[index])
        {
            equal = STD_FALSE;
        }
    }

    return equal;
}

/**
 * @brief Apply a synchronization to the time base of the domain.
 * @param[in] domain Configuration of the time domain.
 * @param[in] origin Origin time of the master.
 * @param[in] correctionNs Sum of the correction fields.
 * @param[in] userData Sequence identifier of the Sync, handed to the StbM as user data.
 */
static void EthTSyn_ApplySync(const EthTSyn_TimeDomainCfgType * domain, const StbM_TimeType * origin,
                              uint64 correctionNs, uint16 userData)
{
    StbM_TimeType sync;
    sint64 corrected = EthTSyn_ToNs(origin) + (sint64)correctionNs;

    if (EthTSyn_Domains[domain->EthTSynCtrlIdx].LinkDelayValid != STD_FALSE)
    {
        corrected += EthTSyn_Domains[domain->EthTSynCtrlIdx].LinkDelayNs;
    }
    EthTSyn_FromNs(&sync, corrected);
    (void)StbM_BusSetGlobalTime(domain->EthTSynTimeBaseId, sync, (uint32)userData,
                                domain->EthTSynSyncTimeoutInTicks);
    EthTSyn_Domains[domain->EthTSynCtrlIdx].State = ETHTSYN_STATE_SYNC;
}

/**
 * @brief Send a Pdelay request of a time domain.
 * @param[in] index Index of the time domain.
 * @return E_OK when the request was sent and its egress time is known.
 */
static Std_ReturnType EthTSyn_SendPdelayReq(uint8 index)
{
    const EthTSyn_TimeDomainCfgType * domain = &EthTSyn_ConfigPtr->EthTSynTimeDomains[index];
    EthTSyn_DomainStateType * state = &EthTSyn_Domains[index];
    Eth_BufIdxType buf = 0U;
    uint16 len = 0U;
    Eth_DataType * data = NULL_PTR;
    Std_ReturnType result = E_NOT_OK;

    if (EthIf_ProvideTxBuffer(domain->EthTSynCtrlIdx, &buf, &len, &data) != BUFREQ_OK)
    {
        EthTSyn_ReportError(ETHTSYN_SID_MAIN_FUNCTION, ETHTSYN_E_TX_FAILED);
    }
    else if ((data == NULL_PTR) || (len < ETHTSYN_LEN_PDELAY_REQ))
    {
        (void)EthIf_DropTxBuffer(domain->EthTSynCtrlIdx, buf);
        EthTSyn_ReportError(ETHTSYN_SID_MAIN_FUNCTION, ETHTSYN_E_TX_FAILED);
    }
    else if (EthIf_GetPhysAddr(domain->EthTSynCtrlIdx, &data[ETH_PHYS_ADDR_LEN]) != E_OK)
    {
        /* Without the source address the frame is not sent. */
        (void)EthIf_DropTxBuffer(domain->EthTSynCtrlIdx, buf);
        EthTSyn_ReportError(ETHTSYN_SID_MAIN_FUNCTION, ETHTSYN_E_TX_FAILED);
    }
    else
    {
        uint8 * msg = &data[14U];
        uint8 offset;

        for (offset = 0U; offset < ETH_PHYS_ADDR_LEN; offset++)
        {
            data[offset] = EthTSyn_PeerAddress[offset];
        }
        for (offset = 14U; offset < ETHTSYN_LEN_PDELAY_REQ; offset++)
        {
            data[offset] = 0U;
        }
        data[12] = (uint8)(ETHTSYN_FRAME_TYPE >> 8);
        data[13] = (uint8)(ETHTSYN_FRAME_TYPE & 0xFFU);
        msg[0] = ETHTSYN_MSG_PDELAY_REQ;
        EthTSyn_Write16(msg, ETHTSYN_OFF_LENGTH, (uint16)(ETHTSYN_LEN_PDELAY_REQ - 14U));
        msg[ETHTSYN_OFF_DOMAIN] = domain->EthTSynDomainId;
        for (offset = 0U; offset < 8U; offset++)
        {
            msg[ETHTSYN_OFF_SOURCE_ID + offset] = domain->EthTSynClockIdentity[offset];
        }
        EthTSyn_Write16(msg, (uint8)(ETHTSYN_OFF_SOURCE_ID + 8U), domain->EthTSynPortNumber);
        EthTSyn_Write16(msg, ETHTSYN_OFF_SEQUENCE, state->SequenceId);
        msg[32] = 0x05U;  /* control: pdelayReq */
        msg[33] = 0x7FU;  /* logMessageInterval: no meaning */

        result = EthIf_Transmit(domain->EthTSynCtrlIdx, buf, (Eth_FrameType)ETHTSYN_FRAME_TYPE, STD_FALSE,
                                ETHTSYN_LEN_PDELAY_REQ, ETH_CRC_END);
        if (result != E_OK)
        {
            EthTSyn_ReportError(ETHTSYN_SID_MAIN_FUNCTION, ETHTSYN_E_TX_FAILED);
        }
        else if (EthTSyn_TimestampGetTx(domain->EthTSynCtrlIdx, &state->T1) != E_OK)
        {
            /* Without the egress time the response cannot be evaluated. */
            EthTSyn_ReportError(ETHTSYN_SID_MAIN_FUNCTION, ETHTSYN_E_TIMESTAMP);
            result = E_NOT_OK;
        }
        else
        {
            state->SequenceId++;
        }
    }

    return result;
}

Std_ReturnType EthTSyn_Init(const EthTSyn_ConfigType * ConfigPtr)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 index;

    if (ConfigPtr == NULL_PTR)
    {
        EthTSyn_ReportError(ETHTSYN_SID_INIT, ETHTSYN_E_PARAM_POINTER);
    }
    else if (EthTSyn_CheckConfig(ConfigPtr) == STD_FALSE)
    {
        /* A rejected configuration leaves the module uninitialized. */
        EthTSyn_ConfigPtr = NULL_PTR;
        EthTSyn_ReportError(ETHTSYN_SID_INIT, ETHTSYN_E_INIT_FAILED);
    }
    else
    {
        EthTSyn_ConfigPtr = ConfigPtr;
        for (index = 0U; index < ConfigPtr->EthTSynTimeDomainCount; index++)
        {
            EthTSyn_DomainStateType * state = &EthTSyn_Domains[index];

            state->State = ETHTSYN_STATE_WAIT_FOR_SYNC;
            /* The first request goes out with the first main function. */
            state->PdelayTimer = 1U;
            state->WaitTimer = 0U;
            state->Waiting = STD_FALSE;
            state->SequenceId = 0U;
            state->LinkDelayNs = 0;
            state->LinkDelayValid = STD_FALSE;
            state->SyncSeen = STD_FALSE;
            state->SyncCorrection = 0U;
        }
        result = E_OK;
    }

    return result;
}

void EthTSyn_DeInit(void)
{
    if (EthTSyn_ConfigPtr == NULL_PTR)
    {
        EthTSyn_ReportError(ETHTSYN_SID_DE_INIT, ETHTSYN_E_UNINIT);
    }
    else
    {
        EthTSyn_ConfigPtr = NULL_PTR;
    }
}

void EthTSyn_RxIndication(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr, uint16 LenByte)
{
    if (EthTSyn_ConfigPtr == NULL_PTR)
    {
        EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_UNINIT);
    }
    else if (DataPtr == NULL_PTR)
    {
        EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_PARAM_POINTER);
    }
    else if (FrameType != (Eth_FrameType)ETHTSYN_FRAME_TYPE)
    {
        /* Only the PTP EtherType reaches the module; anything else is a routing error. */
        EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_INVALID_PDU);
    }
    else
    {
        const uint8 index = EthTSyn_DomainOf(CtrlIdx);

        if (index >= EthTSyn_ConfigPtr->EthTSynTimeDomainCount)
        {
            EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_PARAM_CTRL);
        }
        else
        {
            const uint8 * data = DataPtr;
            const EthTSyn_TimeDomainCfgType * domain = &EthTSyn_ConfigPtr->EthTSynTimeDomains[index];
            EthTSyn_DomainStateType * state = &EthTSyn_Domains[index];
            const uint8 type = data[14U];

            if (LenByte < (uint16)(14U + ETHTSYN_HEADER_LEN))
            {
                EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_INVALID_PDU);
            }
            else if ((data[14U + ETHTSYN_OFF_DOMAIN] != domain->EthTSynDomainId)
                     || (data[14U + ETHTSYN_OFF_MINOR] != 0U))
            {
                /* Another domain or another PTP version: not for us. */
            }
            else
            {
                uint64 correction = 0U;
                uint8 offset;

                for (offset = 0U; offset < 8U; offset++)
                {
                    correction = (correction << 8) | (uint64)data[14U + ETHTSYN_OFF_CORRECTION + offset];
                }

                switch (type)
                {
                    case ETHTSYN_MSG_SYNC:
                        if (LenByte < (uint16)(14U + ETHTSYN_HEADER_LEN + 10U))
                        {
                            EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_INVALID_PDU);
                        }
                        else if ((data[14U + ETHTSYN_OFF_FLAGS] & ETHTSYN_FLAG_TWO_STEP) != 0U)
                        {
                            /* Two step: the Follow_Up carries the precise origin time. */
                            state->SyncSeen = STD_TRUE;
                            state->SyncCorrection = correction;
                            state->SyncSequence = EthTSyn_Read16(data, (uint8)(14U + ETHTSYN_OFF_SEQUENCE));
                            for (offset = 0U; offset < 10U; offset++)
                            {
                                state->SyncSource[offset] = data[14U + ETHTSYN_OFF_SOURCE_ID + offset];
                            }
                        }
                        else
                        {
                            StbM_TimeType origin;

                            EthTSyn_ReadTime(data, (uint8)(14U + ETHTSYN_OFF_BODY), &origin);
                            EthTSyn_ApplySync(domain, &origin, correction,
                                                EthTSyn_Read16(data, (uint8)(14U + ETHTSYN_OFF_SEQUENCE)));
                        }
                        break;
                    case ETHTSYN_MSG_FOLLOW_UP:
                        if (state->SyncSeen == STD_FALSE)
                        {
                            /* Nothing to complete. */
                        }
                        else if (LenByte < (uint16)(14U + ETHTSYN_HEADER_LEN + 10U))
                        {
                            EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_INVALID_PDU);
                        }
                        else if ((EthTSyn_Read16(data, (uint8)(14U + ETHTSYN_OFF_SEQUENCE)) != state->SyncSequence)
                                 || (EthTSyn_IsSameSource(&data[14U], state->SyncSource) == STD_FALSE))
                        {
                            /* Another sequence or another master: the Sync is dropped. */
                            state->SyncSeen = STD_FALSE;
                        }
                        else
                        {
                            StbM_TimeType origin;

                            EthTSyn_ReadTime(data, (uint8)(14U + ETHTSYN_OFF_BODY), &origin);
                            EthTSyn_ApplySync(domain, &origin, state->SyncCorrection + correction, state->SyncSequence);
                            state->SyncSeen = STD_FALSE;
                        }
                        break;
                    case ETHTSYN_MSG_PDELAY_RESP:
                        if (LenByte < (uint16)(14U + ETHTSYN_HEADER_LEN + 20U))
                        {
                            EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_INVALID_PDU);
                        }
                        else if (EthTSyn_IsOwnIdentity(&data[14U + ETHTSYN_OFF_BODY], domain) == STD_FALSE)

                        {
                            /* The response belongs to another request. */
                        }
                        else if (EthTSyn_TimestampGetRx(CtrlIdx, &state->T4) != E_OK)
                        {
                            EthTSyn_ReportError(ETHTSYN_SID_RX_INDICATION, ETHTSYN_E_TIMESTAMP);
                        }
                        else
                        {
                            EthTSyn_ReadTime(data, (uint8)(14U + ETHTSYN_OFF_BODY + 10U), &state->T2);
                        }
                        break;
                    case ETHTSYN_MSG_PDELAY_RESP_FOLLOW_UP:
                        if ((state->Waiting != STD_FALSE) && (LenByte >= (uint16)(14U + ETHTSYN_HEADER_LEN + 20U))
                            && (EthTSyn_IsOwnIdentity(&data[14U + ETHTSYN_OFF_BODY], domain) != STD_FALSE))
                        {
                            StbM_TimeType t3;
                            sint64 delay;

                            EthTSyn_ReadTime(data, (uint8)(14U + ETHTSYN_OFF_BODY + 10U), &t3);
                            delay = ((EthTSyn_ToNs(&state->T2) - EthTSyn_ToNs(&state->T1))
                                     + (EthTSyn_ToNs(&t3) - EthTSyn_ToNs(&state->T4))) / 2;
                            state->LinkDelayNs = delay;
                            state->LinkDelayValid = STD_TRUE;
                            state->Waiting = STD_FALSE;
                            state->WaitTimer = 0U;
                        }
                        break;
                    default:
                        /* Pdelay_Req and other messages are not handled here. */
                        break;
                }
            }
        }
    }
}

Std_ReturnType EthTSyn_GetState(uint8 CtrlIdx, EthTSyn_StateType * StatePtr)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 index;

    if (EthTSyn_ConfigPtr == NULL_PTR)
    {
        EthTSyn_ReportError(ETHTSYN_SID_GET_STATE, ETHTSYN_E_UNINIT);
    }
    else if (StatePtr == NULL_PTR)
    {
        EthTSyn_ReportError(ETHTSYN_SID_GET_STATE, ETHTSYN_E_PARAM_POINTER);
    }
    else
    {
        index = EthTSyn_DomainOf(CtrlIdx);
        if (index >= EthTSyn_ConfigPtr->EthTSynTimeDomainCount)
        {
            EthTSyn_ReportError(ETHTSYN_SID_GET_STATE, ETHTSYN_E_PARAM_CTRL);
        }
        else
        {
            *StatePtr = EthTSyn_Domains[index].State;
            result = E_OK;
        }
    }

    return result;
}

void EthTSyn_MainFunction(void)
{
    uint8 index;

    if (EthTSyn_ConfigPtr == NULL_PTR)
    {
        EthTSyn_ReportError(ETHTSYN_SID_MAIN_FUNCTION, ETHTSYN_E_UNINIT);
    }
    else
    {
        for (index = 0U; index < EthTSyn_ConfigPtr->EthTSynTimeDomainCount; index++)
        {
            const EthTSyn_TimeDomainCfgType * domain = &EthTSyn_ConfigPtr->EthTSynTimeDomains[index];
            EthTSyn_DomainStateType * state = &EthTSyn_Domains[index];

            if (domain->EthTSynPdelayIntervalInTicks == 0U)
            {
                /* No link delay measurement for this domain. */
            }
            else if (state->Waiting != STD_FALSE)
            {
                state->WaitTimer--;
                if (state->WaitTimer == 0U)
                {
                    /* No answer: the last link delay stays in use. */
                    state->Waiting = STD_FALSE;
                }
            }
            else if (state->PdelayTimer > 1U)
            {
                state->PdelayTimer--;
            }
            else
            {
                state->PdelayTimer = domain->EthTSynPdelayIntervalInTicks;
                if (EthTSyn_SendPdelayReq(index) == E_OK)
                {
                    state->Waiting = STD_TRUE;
                    state->WaitTimer = domain->EthTSynPdelayTimeoutInTicks;
                }
            }
        }
    }
}

#define ETHTSYN_STOP_SEC_CODE
#include "MemMap.h"
