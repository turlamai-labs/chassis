/**
 * @file NvM_Test_Cbk.c
 * @module Test
 * @brief RAM blocks and job callbacks of the host tests for the NVRAM manager.
 * @description
 *   The generated NvM_Cfg.c names these symbols; both test programs that
 *   bring up the NVRAM manager link this file.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "NvM_Test_Cbk.h"

uint8 Calibration[16];
uint8 Counters[8];
uint8 Settings[100];
const uint8 InitialCounters[8] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
unsigned int NvM_Test_Ended;
unsigned int NvM_Test_Failed;

void JobEnded(void)
{
    NvM_Test_Ended++;
}

void JobFailed(void)
{
    NvM_Test_Failed++;
}
