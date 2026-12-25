/**
 * @file IdsM_Test_Cbk.h
 * @module Test
 * @brief Reaction callback of the host tests for the intrusion detection manager.
 * @description
 *   The generated IdsM_Cfg.c names this callback; test_idsm.c defines it.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef TEST_IDSM_CBK_H
#define TEST_IDSM_CBK_H

#include "IdsM_Types.h"

/**
 * @brief Record an event of the intrusion detection manager.
 * @param[in] Event The event.
 */
void IdsM_Test_Reaction(const IdsM_EventType * Event);

#endif /* TEST_IDSM_CBK_H */
