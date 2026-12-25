/**
 * @file IdsM_Types.h
 * @module IdsM
 * @brief Types of the intrusion detection system manager.
 * @description
 *   IdsM counts the incidents the stack reports and raises an event
 *   when a rule is exceeded. A rule names what it watches (a controller,
 *   a receive PDU or a security level), how many incidents are allowed
 *   in a window and how long the window is, measured in calls of
 *   IdsM_MainFunction. Every event carries the kind of the rule, the
 *   index of the rule in its table, a qualifier that tells which
 *   controller, CAN identifier, PDU or level is concerned and the count
 *   that exceeded the rule. The layout of the event is shared with the
 *   SoC stack (turlamai-labs/powertrain), so one logger on either side reads
 *   the events of both.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef IDSM_TYPES_H
#define IDSM_TYPES_H

#define IDSM_MODULE_ID                  (0x0028U)

#include "Std_Types.h"
#include "ComStack_Types.h"

/**
 * @brief Kinds of rules; the value is written into every event.
 */
typedef enum
{
    IDSM_EVENT_BUS_OFF = 0,        /* Bus-off of a controller; qualifier: controller id. */
    IDSM_EVENT_UNEXPECTED_FRAME,   /* Frame without a receive PDU; qualifier: CAN identifier. */
    IDSM_EVENT_RATE_EXCEEDED,      /* Frames of one receive PDU; qualifier: PDU id. */
    IDSM_EVENT_SECURITY_ACCESS,    /* Rejected key of a security level; qualifier: level. */
    IDSM_EVENT_SECOC_FAILURE      /* Rejected secured I-PDU; qualifier: SecOC receive PDU id. */
} IdsM_EventKindType;

/**
 * @brief One event handed to the project reaction.
 */
typedef struct
{
    uint8 Kind;                     /* IdsM_EventKindType. */
    uint8 Rule;                     /* Index of the rule in its table. */
    uint16 Count;                   /* Incidents counted when the rule was exceeded. */
    uint32 Qualifier;               /* Controller id, CAN identifier, PDU id or security level. */
} IdsM_EventType;

/**
 * @brief Rule on the incidents of one CAN controller.
 */
typedef struct
{
    uint8 IdsMControllerId;         /* Controller the rule watches. */
    uint16 IdsMMaxCount;            /* Incidents allowed in one window (1..65535). */
    uint16 IdsMWindow;              /* Calls of IdsM_MainFunction per window (1..65535). */
} IdsM_ControllerRuleType;

/**
 * @brief Rule on the frames of one receive PDU.
 */
typedef struct
{
    PduIdType IdsMPduId;            /* Receive PDU the rule watches. */
    uint16 IdsMMaxCount;            /* Frames allowed in one window (1..65535). */
    uint16 IdsMWindow;              /* Calls of IdsM_MainFunction per window (1..65535). */
} IdsM_PduRuleType;

/**
 * @brief Rule on the rejected keys of one security level.
 */
typedef struct
{
    uint8 IdsMSecurityLevel;        /* Security level the rule watches (1..255). */
    uint16 IdsMMaxCount;            /* Rejections allowed in one window (1..65535). */
    uint16 IdsMWindow;              /* Calls of IdsM_MainFunction per window (1..65535). */
} IdsM_SecurityRuleType;

/**
 * @brief Project reaction on one event.
 * @param[in] Event The event. Valid until the reaction returns.
 */
typedef void (*IdsM_ReactionType)(const IdsM_EventType * Event);

/**
 * @brief Complete configuration of the manager.
 */
typedef struct
{
    uint8 IdsMBusOffRuleCount;                  /* Number of entries in IdsMBusOffRules. */
    uint8 IdsMUnexpectedFrameRuleCount;         /* Number of entries in IdsMUnexpectedFrameRules. */
    uint8 IdsMRateRuleCount;                    /* Number of entries in IdsMRateRules. */
    uint8 IdsMSecurityAccessRuleCount;          /* Number of entries in IdsMSecurityAccessRules. */
    uint8 IdsMSecOCRuleCount;                   /* Number of entries in IdsMSecOCRules. */
    const IdsM_ControllerRuleType * IdsMBusOffRules;
    const IdsM_ControllerRuleType * IdsMUnexpectedFrameRules;
    const IdsM_PduRuleType * IdsMRateRules;
    const IdsM_SecurityRuleType * IdsMSecurityAccessRules;
    const IdsM_PduRuleType * IdsMSecOCRules;
    IdsM_ReactionType IdsMReaction;             /* Project reaction; NULL_PTR when the project only polls. */
} IdsM_ConfigType;

#endif /* IDSM_TYPES_H */
