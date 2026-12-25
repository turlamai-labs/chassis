/**
 * @file IdsM.c
 * @module IdsM
 * @brief Intrusion detection system manager.
 * @description
 *   Every rule has a counter and a window timer. A sensor adds one to the
 *   counters of the rules that watch the object it reports. The counter
 *   that reaches the limit raises one event and starts a new window, so
 *   a storm raises one event per limit and never floods the reaction. A
 *   window that elapses in IdsM_MainFunction clears the counter of its
 *   rule: incidents that are spread over time are traffic, incidents
 *   that pile up in one window are an attack. The sensors of a stack
 *   without IdsM_Init are ignored without a development error, because
 *   the stack reports every incident and the configuration decides which
 *   ones are watched.
 * @srs SRS_IdsM_00001 SRS_IdsM_00002 SRS_IdsM_00003 SRS_IdsM_00004 SRS_IdsM_00005 SRS_IdsM_00006 SRS_IdsM_00007
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define IDSM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "IdsM.h"
#include "SecOC_Types.h"
#include "IdsM_Cfg.h"

#ifndef IDSM_DEV_ERROR_DETECT
#define IDSM_DEV_ERROR_DETECT             (STD_ON)
#endif

#define IDSM_SID_INIT                     (0x01U)
#define IDSM_SID_DEINIT                   (0x02U)
#define IDSM_SID_MAIN_FUNCTION            (0x03U)
#define IDSM_SID_GET_LAST_EVENT           (0x04U)

/* Counter and timer of one rule. */
typedef struct
{
    uint16 Count;      /* Incidents since the window started. */
    uint16 Elapsed;    /* Calls of IdsM_MainFunction since the window started. */
} IdsM_RuleStateType;

/* Configuration of the last IdsM_Init; NULL_PTR before it. */
static const IdsM_ConfigType * IdsM_Config = NULL_PTR;
/* Counter and timer of every rule, one block per table; the blocks start
   at the bases below. A configuration without rules keeps one unused slot. */
#if (IDSM_RULE_COUNT == 0)
#define IDSM_STATE_COUNT                 (1U)
#else
#define IDSM_STATE_COUNT                 (IDSM_RULE_COUNT)
#endif
static IdsM_RuleStateType IdsM_States[IDSM_STATE_COUNT];
static uint8 IdsM_BusOffBase;
static uint8 IdsM_UnexpectedFrameBase;
static uint8 IdsM_RateBase;
static uint8 IdsM_SecurityAccessBase;
static uint8 IdsM_SecOCBase;
/* The event raised last; Valid is zero until the first event. */
static IdsM_EventType IdsM_LastEvent;
static uint8 IdsM_EventValid;

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void IdsM_ReportError(uint8 apiId, uint8 errorId)
{
#if (IDSM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)IDSM_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Clear every counter and timer.
 */
static void IdsM_ClearStates(void)
{
    uint8 index;

    for (index = 0U; index < (uint8)IDSM_STATE_COUNT; index++)
    {
        IdsM_States[index].Count = 0U;
        IdsM_States[index].Elapsed = 0U;
    }
    IdsM_BusOffBase = 0U;
    IdsM_UnexpectedFrameBase = IdsM_Config->IdsMBusOffRuleCount;
    IdsM_RateBase = (uint8)(IdsM_UnexpectedFrameBase + IdsM_Config->IdsMUnexpectedFrameRuleCount);
    IdsM_SecurityAccessBase = (uint8)(IdsM_RateBase + IdsM_Config->IdsMRateRuleCount);
    IdsM_SecOCBase = (uint8)(IdsM_SecurityAccessBase + IdsM_Config->IdsMSecurityAccessRuleCount);
    IdsM_EventValid = 0U;
}

/**
 * @brief Check that a controller rule is complete and not a duplicate of an earlier one.
 * @param[in] rules The table.
 * @param[in] count Number of entries.
 * @return Zero when the table is valid, non-zero otherwise.
 */
static int IdsM_ControllerRulesValid(const IdsM_ControllerRuleType * rules, uint8 count)
{
    int valid = 1;
    uint8 index;
    uint8 other;

    for (index = 0U; (index < count) && (valid != 0); index++)
    {
        if ((rules[index].IdsMMaxCount == 0U) || (rules[index].IdsMWindow == 0U))
        {
            valid = 0;
        }
        for (other = (uint8)(index + 1U); other < count; other++)
        {
            if (rules[other].IdsMControllerId == rules[index].IdsMControllerId)
            {
                valid = 0;
            }
        }
    }
    return valid;
}

/**
 * @brief Check that a PDU rule is complete and not a duplicate of an earlier one.
 * @param[in] rules The table.
 * @param[in] count Number of entries.
 * @return Zero when the table is valid, non-zero otherwise.
 */
static int IdsM_PduRulesValid(const IdsM_PduRuleType * rules, uint8 count)
{
    int valid = 1;
    uint8 index;
    uint8 other;

    for (index = 0U; (index < count) && (valid != 0); index++)
    {
        if ((rules[index].IdsMMaxCount == 0U) || (rules[index].IdsMWindow == 0U))
        {
            valid = 0;
        }
        for (other = (uint8)(index + 1U); other < count; other++)
        {
            if (rules[other].IdsMPduId == rules[index].IdsMPduId)
            {
                valid = 0;
            }
        }
    }
    return valid;
}

/**
 * @brief Check that a security rule is complete and not a duplicate of an earlier one.
 * @param[in] rules The table.
 * @param[in] count Number of entries.
 * @return Zero when the table is valid, non-zero otherwise.
 */
static int IdsM_SecurityRulesValid(const IdsM_SecurityRuleType * rules, uint8 count)
{
    int valid = 1;
    uint8 index;
    uint8 other;

    for (index = 0U; (index < count) && (valid != 0); index++)
    {
        if ((rules[index].IdsMSecurityLevel == 0U) || (rules[index].IdsMMaxCount == 0U) || (rules[index].IdsMWindow == 0U))
        {
            valid = 0;
        }
        for (other = (uint8)(index + 1U); other < count; other++)
        {
            if (rules[other].IdsMSecurityLevel == rules[index].IdsMSecurityLevel)
            {
                valid = 0;
            }
        }
    }
    return valid;
}

/**
 * @brief Raise an event: keep it and call the project reaction.
 * @param[in] kind Kind of the rule.
 * @param[in] rule Index of the rule.
 * @param[in] qualifier Controller id, CAN identifier, PDU id or security level.
 * @param[in] count Incidents counted when the rule was exceeded.
 */
static void IdsM_RaiseEvent(IdsM_EventKindType kind, uint8 rule, uint32 qualifier, uint16 count)
{
    IdsM_LastEvent.Kind = (uint8)kind;
    IdsM_LastEvent.Rule = rule;
    IdsM_LastEvent.Count = count;
    IdsM_LastEvent.Qualifier = qualifier;
    IdsM_EventValid = 1U;
    if (IdsM_Config->IdsMReaction != NULL_PTR)
    {
        IdsM_Config->IdsMReaction(&IdsM_LastEvent);
    }
}

/**
 * @brief Add one incident to a state and raise the event when the limit is reached.
 * @param[in,out] state Counter and timer of the rule.
 * @param[in] maxCount Limit of the rule.
 * @param[in] kind Kind of the rule.
 * @param[in] rule Index of the rule.
 * @param[in] qualifier Controller id, CAN identifier, PDU id or security level.
 */
static void IdsM_Count(IdsM_RuleStateType * state, uint16 maxCount, IdsM_EventKindType kind, uint8 rule, uint32 qualifier)
{
    if (state->Count < maxCount)
    {
        state->Count++;
    }
    if (state->Count >= maxCount)
    {
        IdsM_RaiseEvent(kind, rule, qualifier, state->Count);
        /* The window restarts: the next event needs another maxCount incidents. */
        state->Count = 0U;
        state->Elapsed = 0U;
    }
}

/**
 * @brief Advance the timer of one rule and close the window that elapsed.
 * @param[in,out] state Counter and timer of the rule.
 * @param[in] window Calls of IdsM_MainFunction per window of the rule.
 */
static void IdsM_ElapseRule(IdsM_RuleStateType * state, uint16 window)
{
    if (state->Elapsed >= (uint16)(window - 1U))
    {
        state->Count = 0U;
        state->Elapsed = 0U;
    }
    else
    {
        state->Elapsed++;
    }
}
void IdsM_Init(const IdsM_ConfigType * ConfigPtr)
{
    int valid;

    if (ConfigPtr == NULL_PTR)
    {
        IdsM_ReportError(IDSM_SID_INIT, IDSM_E_PARAM_POINTER);
    }
    else
    {
        valid = ((ConfigPtr->IdsMBusOffRuleCount == (uint8)IDSM_BUS_OFF_RULE_COUNT)
                 && (ConfigPtr->IdsMUnexpectedFrameRuleCount == (uint8)IDSM_UNEXPECTED_FRAME_RULE_COUNT)
                 && (ConfigPtr->IdsMRateRuleCount == (uint8)IDSM_RATE_RULE_COUNT)
                 && (ConfigPtr->IdsMSecurityAccessRuleCount == (uint8)IDSM_SECURITY_ACCESS_RULE_COUNT)
                 && (ConfigPtr->IdsMSecOCRuleCount == (uint8)IDSM_SECOC_RULE_COUNT)) ? 1 : 0;
        if (valid != 0)
        {
            valid = IdsM_ControllerRulesValid(ConfigPtr->IdsMBusOffRules, ConfigPtr->IdsMBusOffRuleCount);
        }
        if (valid != 0)
        {
            valid = IdsM_ControllerRulesValid(ConfigPtr->IdsMUnexpectedFrameRules, ConfigPtr->IdsMUnexpectedFrameRuleCount);
        }
        if (valid != 0)
        {
            valid = IdsM_PduRulesValid(ConfigPtr->IdsMRateRules, ConfigPtr->IdsMRateRuleCount);
        }
        if (valid != 0)
        {
            valid = IdsM_SecurityRulesValid(ConfigPtr->IdsMSecurityAccessRules, ConfigPtr->IdsMSecurityAccessRuleCount);
        }
        if (valid != 0)
        {
            valid = IdsM_PduRulesValid(ConfigPtr->IdsMSecOCRules, ConfigPtr->IdsMSecOCRuleCount);
        }
        if (valid == 0)
        {
            IdsM_Config = NULL_PTR;
            IdsM_ReportError(IDSM_SID_INIT, IDSM_E_INIT_FAILED);
        }
        else
        {
            IdsM_Config = ConfigPtr;
            IdsM_ClearStates();
        }
    }
}

void IdsM_DeInit(void)
{
    IdsM_Config = NULL_PTR;
}

void IdsM_BusOffNotification(CanControllerIdType ControllerId)
{
    uint8 index;

    if (IdsM_Config != NULL_PTR)
    {
        for (index = 0U; index < IdsM_Config->IdsMBusOffRuleCount; index++)
        {
            if (IdsM_Config->IdsMBusOffRules[index].IdsMControllerId == (uint8)ControllerId)
            {
                IdsM_Count(&IdsM_States[IdsM_BusOffBase + index], IdsM_Config->IdsMBusOffRules[index].IdsMMaxCount,
                           IDSM_EVENT_BUS_OFF, index, (uint32)ControllerId);
            }
        }
    }
}

void IdsM_UnexpectedFrame(CanControllerIdType ControllerId, Can_IdType CanId)
{
    uint8 index;

    if (IdsM_Config != NULL_PTR)
    {
        for (index = 0U; index < IdsM_Config->IdsMUnexpectedFrameRuleCount; index++)
        {
            if (IdsM_Config->IdsMUnexpectedFrameRules[index].IdsMControllerId == (uint8)ControllerId)
            {
                IdsM_Count(&IdsM_States[IdsM_UnexpectedFrameBase + index], IdsM_Config->IdsMUnexpectedFrameRules[index].IdsMMaxCount,
                           IDSM_EVENT_UNEXPECTED_FRAME, index, (uint32)CanId);
            }
        }
    }
}

void IdsM_RxIndication(PduIdType CanIfRxPduId)
{
    uint8 index;

    if (IdsM_Config != NULL_PTR)
    {
        for (index = 0U; index < IdsM_Config->IdsMRateRuleCount; index++)
        {
            if (IdsM_Config->IdsMRateRules[index].IdsMPduId == CanIfRxPduId)
            {
                IdsM_Count(&IdsM_States[IdsM_RateBase + index], IdsM_Config->IdsMRateRules[index].IdsMMaxCount,
                           IDSM_EVENT_RATE_EXCEEDED, index, (uint32)CanIfRxPduId);
            }
        }
    }
}

void IdsM_SecurityAccess(uint8 SecurityLevel, boolean Accepted)
{
    uint8 index;

    if ((IdsM_Config != NULL_PTR) && (Accepted == STD_FALSE))
    {
        for (index = 0U; index < IdsM_Config->IdsMSecurityAccessRuleCount; index++)
        {
            if (IdsM_Config->IdsMSecurityAccessRules[index].IdsMSecurityLevel == SecurityLevel)
            {
                IdsM_Count(&IdsM_States[IdsM_SecurityAccessBase + index], IdsM_Config->IdsMSecurityAccessRules[index].IdsMMaxCount,
                           IDSM_EVENT_SECURITY_ACCESS, index, (uint32)SecurityLevel);
            }
        }
    }
}

void IdsM_SecOCResult(PduIdType SecOCRxPduId, uint8 Result)
{
    uint8 index;

    if ((IdsM_Config != NULL_PTR) && (Result == (uint8)SECOC_VERIFICATION_FAILED))
    {
        for (index = 0U; index < IdsM_Config->IdsMSecOCRuleCount; index++)
        {
            if (IdsM_Config->IdsMSecOCRules[index].IdsMPduId == SecOCRxPduId)
            {
                IdsM_Count(&IdsM_States[IdsM_SecOCBase + index], IdsM_Config->IdsMSecOCRules[index].IdsMMaxCount,
                           IDSM_EVENT_SECOC_FAILURE, index, (uint32)SecOCRxPduId);
            }
        }
    }
}

void IdsM_MainFunction(void)
{
    uint8 index;

    if (IdsM_Config == NULL_PTR)
    {
        IdsM_ReportError(IDSM_SID_MAIN_FUNCTION, IDSM_E_UNINIT);
    }
    else
    {
        for (index = 0U; index < IdsM_Config->IdsMBusOffRuleCount; index++)
        {
            IdsM_ElapseRule(&IdsM_States[IdsM_BusOffBase + index], IdsM_Config->IdsMBusOffRules[index].IdsMWindow);
        }
        for (index = 0U; index < IdsM_Config->IdsMUnexpectedFrameRuleCount; index++)
        {
            IdsM_ElapseRule(&IdsM_States[IdsM_UnexpectedFrameBase + index], IdsM_Config->IdsMUnexpectedFrameRules[index].IdsMWindow);
        }
        for (index = 0U; index < IdsM_Config->IdsMRateRuleCount; index++)
        {
            IdsM_ElapseRule(&IdsM_States[IdsM_RateBase + index], IdsM_Config->IdsMRateRules[index].IdsMWindow);
        }
        for (index = 0U; index < IdsM_Config->IdsMSecurityAccessRuleCount; index++)
        {
            IdsM_ElapseRule(&IdsM_States[IdsM_SecurityAccessBase + index], IdsM_Config->IdsMSecurityAccessRules[index].IdsMWindow);
        }
        for (index = 0U; index < IdsM_Config->IdsMSecOCRuleCount; index++)
        {
            IdsM_ElapseRule(&IdsM_States[IdsM_SecOCBase + index], IdsM_Config->IdsMSecOCRules[index].IdsMWindow);
        }
    }
}
Std_ReturnType IdsM_GetLastEvent(IdsM_EventType * Event)
{
    Std_ReturnType result;

    if (Event == NULL_PTR)
    {
        IdsM_ReportError(IDSM_SID_GET_LAST_EVENT, IDSM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else if (IdsM_Config == NULL_PTR)
    {
        IdsM_ReportError(IDSM_SID_GET_LAST_EVENT, IDSM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (IdsM_EventValid == 0U)
    {
        result = E_NOT_OK;
    }
    else
    {
        *Event = IdsM_LastEvent;
        result = E_OK;
    }
    return result;
}

#define IDSM_STOP_SEC_CODE
#include "MemMap.h"
