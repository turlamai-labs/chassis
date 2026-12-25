/**
 * @file NvM_Cfg.c
 * @module NvM
 * @brief NVRAM manager configuration of the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "NvM.h"
#include "NvM_Cfg.h"
#include "Fee_Cfg.h"

#define NVM_START_SEC_CONFIG
#include "MemMap.h"

uint8 Calibration[16];
uint8 Counters[8];
uint8 Settings[100];

void JobEnded(void);
void JobFailed(void);

static const uint8 InitialCounters[8] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

static const NvM_BlockDescriptorType NvMBlocks[NVM_BLOCK_COUNT] =
{
    { 1U, 16U, Calibration, NULL,          STD_ON,  0U },
    { 2U,  8U, Counters,    InitialCounters, STD_ON,  FEE_BLOCK_COUNTERS_COPY },
    { 3U, 100U, Settings,   NULL,          STD_OFF, 0U }
};


const NvM_ConfigType NvM_Configuration =
{
    NVM_BLOCK_COUNT,
    NvMBlocks,
    JobEnded,
    JobFailed
};

void JobEnded(void);
void JobFailed(void);

unsigned int NvM_Test_Ended = 0U;
unsigned int NvM_Test_Failed = 0U;

void JobEnded(void)
{
    NvM_Test_Ended++;
}

void JobFailed(void)
{
    NvM_Test_Failed++;
}

#define NVM_STOP_SEC_CONFIG
#include "MemMap.h"
