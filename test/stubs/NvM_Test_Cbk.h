/**
 * @file NvM_Test_Cbk.h
 * @module Test
 * @brief RAM blocks and job callbacks of the host tests for the NVRAM manager.
 * @description
 *   The generated NvM_Cfg.c names these symbols; test_mem.c defines them.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef TEST_NVM_CBK_H
#define TEST_NVM_CBK_H

#include "Std_Types.h"

/** RAM blocks of the three configured NvM blocks. */
extern uint8 Calibration[16];
extern uint8 Counters[8];
extern uint8 Settings[100];

/** Initial values of the counters block, copied at the first start. */
extern const uint8 InitialCounters[8];

/** Number of jobs that ended with NVM_REQ_OK. */
extern unsigned int NvM_Test_Ended;

/** Number of jobs that ended with another result. */
extern unsigned int NvM_Test_Failed;

/**
 * @brief Count a job that ended with NVM_REQ_OK.
 */
void JobEnded(void);

/**
 * @brief Count a job that ended with another result.
 */
void JobFailed(void);

#endif /* TEST_NVM_CBK_H */
