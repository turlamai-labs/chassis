/**
 * @file IdsM_Cfg.h
 * @module IdsM
 * @brief IdsM configuration of the first test program: one rule per kind.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */

#ifndef IDSM_CFG_H
#define IDSM_CFG_H

#include "Std_Types.h"
#include "IdsM_Types.h"

#define IDSM_DEV_ERROR_DETECT                (STD_ON)

#define IDSM_BUS_OFF_RULE_COUNT             (1U)
#define IDSM_UNEXPECTED_FRAME_RULE_COUNT    (1U)
#define IDSM_RATE_RULE_COUNT                 (1U)
#define IDSM_SECURITY_ACCESS_RULE_COUNT      (1U)
#define IDSM_SECOC_RULE_COUNT                (1U)
#define IDSM_RULE_COUNT                      (IDSM_BUS_OFF_RULE_COUNT + IDSM_UNEXPECTED_FRAME_RULE_COUNT \
                                             + IDSM_RATE_RULE_COUNT + IDSM_SECURITY_ACCESS_RULE_COUNT \
                                             + IDSM_SECOC_RULE_COUNT)

/* Rule numbers of the tables; the events carry them. */
#define IDSM_RULE_BUSOFF_CANC                (0U)
#define IDSM_RULE_UNEXPECTED_CANC            (0U)
#define IDSM_RULE_RATE_DIAG_REQUEST          (0U)
#define IDSM_RULE_SECURITY_LEVEL_1           (0U)
#define IDSM_RULE_SECOC_SENSOR               (0U)

/* Reaction of the test; defined in test_idsm.c. */
void IdsM_Test_Reaction(const IdsM_EventType * Event);

extern const IdsM_ConfigType IdsM_Configuration;

#endif /* IDSM_CFG_H */
