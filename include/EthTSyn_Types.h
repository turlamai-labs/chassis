/**
 * @file EthTSyn_Types.h
 * @module EthTSyn
 * @brief Types of the Ethernet time synchronization.
 * @description
 *   One time domain is bound to one Ethernet controller and one global
 *   time base of the synchronized time base manager (StbM). The PTP
 *   messages of IEEE 802.1AS travel over the Ethernet interface.
 * @srs SRS_EthTSyn_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef ETHTSYN_TYPES_H
#define ETHTSYN_TYPES_H

#include "Std_Types.h"
#include "StbM_Types.h"

/** EtherType of the PTP messages (IEEE 802.1AS). */
#define ETHTSYN_FRAME_TYPE               (0x88F7U)

/** PTP message types of IEEE 802.1AS handled by the module. */
#define ETHTSYN_MSG_SYNC                 (0x00U)
#define ETHTSYN_MSG_PDELAY_REQ           (0x02U)
#define ETHTSYN_MSG_PDELAY_RESP          (0x03U)
#define ETHTSYN_MSG_FOLLOW_UP            (0x08U)
#define ETHTSYN_MSG_PDELAY_RESP_FOLLOW_UP (0x0AU)

/** Length of the PTP header. */
#define ETHTSYN_HEADER_LEN               (34U)

/** State of a time domain. */
typedef enum
{
    ETHTSYN_STATE_WAIT_FOR_SYNC = 0, /**< No synchronization received yet. */
    ETHTSYN_STATE_SYNC = 1            /**< Synchronized by the last Sync and Follow_Up. */
} EthTSyn_StateType;

/** Configuration of one time domain. */
typedef struct
{
    uint8 EthTSynCtrlIdx;                   /* Ethernet controller; must equal the index. */
    uint8 EthTSynDomainId;                  /* PTP domain number of the messages. */
    uint8 EthTSynClockIdentity[8];          /* Clock identity of this node in the messages. */
    uint16 EthTSynPortNumber;               /* PTP port number of this node. */
    StbM_TimeBaseTypeType EthTSynTimeBaseId; /* Global time base synchronized by the domain. */
    uint16 EthTSynSyncTimeoutInTicks;       /* Sync timeout handed to the StbM. */
    uint16 EthTSynPdelayIntervalInTicks;    /* Ticks between two Pdelay requests; 0 measures no link delay. */
    uint16 EthTSynPdelayTimeoutInTicks;     /* Ticks a Pdelay request waits for its response. */
} EthTSyn_TimeDomainCfgType;

/** Configuration of the module. */
typedef struct
{
    uint8 EthTSynTimeDomainCount;                 /* Number of the time domains. */
    const EthTSyn_TimeDomainCfgType * EthTSynTimeDomains; /* Time domains. */
} EthTSyn_ConfigType;

#endif /* ETHTSYN_TYPES_H */
