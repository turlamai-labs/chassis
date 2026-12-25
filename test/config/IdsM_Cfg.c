/**
 * @file IdsM_Cfg.c
 * @module IdsM
 * @brief IdsM configuration of the first test program: one rule per kind.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#include "IdsM_Cfg.h"
#include "CanIf_Cfg.h"

/* Three bus-offs of controller CANC within ten cycles raise an event. */
static const IdsM_ControllerRuleType IdsM_BusOffRules[IDSM_BUS_OFF_RULE_COUNT] =
{
    { CANIF_CONTROLLER_CANC, 3U, 10U },
};

/* Two unexpected frames on controller CANC within five cycles raise an event. */
static const IdsM_ControllerRuleType IdsM_UnexpectedFrameRules[IDSM_UNEXPECTED_FRAME_RULE_COUNT] =
{
    { CANIF_CONTROLLER_CANC, 2U, 5U },
};

/* Four frames of the physical diagnostic request within ten cycles raise an event. */
static const IdsM_PduRuleType IdsM_RateRules[IDSM_RATE_RULE_COUNT] =
{
    { CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL, 4U, 10U },
};

/* Two rejected keys of level 1 within twenty cycles raise an event. */
static const IdsM_SecurityRuleType IdsM_SecurityAccessRules[IDSM_SECURITY_ACCESS_RULE_COUNT] =
{
    { 1U, 2U, 20U },
};

/* Three rejected secured I-PDUs of the sensor within ten cycles raise an event. */
static const IdsM_PduRuleType IdsM_SecOCRules[IDSM_SECOC_RULE_COUNT] =
{
    { 0U, 3U, 10U },
};

const IdsM_ConfigType IdsM_Configuration =
{
    IDSM_BUS_OFF_RULE_COUNT,
    IDSM_UNEXPECTED_FRAME_RULE_COUNT,
    IDSM_RATE_RULE_COUNT,
    IDSM_SECURITY_ACCESS_RULE_COUNT,
    IDSM_SECOC_RULE_COUNT,
    IdsM_BusOffRules,
    IdsM_UnexpectedFrameRules,
    IdsM_RateRules,
    IdsM_SecurityAccessRules,
    IdsM_SecOCRules,
    IdsM_Test_Reaction
};
