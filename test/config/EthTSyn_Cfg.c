/**
 * @file EthTSyn_Cfg.c
 * @module EthTSyn_Cfg
 * @brief Test configuration of the Ethernet time synchronization.
 * @description
 *   One time domain on controller 0 of the Ethernet test configuration,
 *   PTP domain 0, synchronizing the global time base of the StbM test
 *   configuration. The link delay is measured every five ticks and a
 *   request waits three ticks for its answer.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "StbM_Types.h"
#include "EthIf_Cfg.h"
#include "StbM_Cfg.h"
#include "EthTSyn_Types.h"
#include "EthTSyn_Cfg.h"

/** The time domain of the test. */
static const EthTSyn_TimeDomainCfgType EthTSyn_TestDomains[1] =
{
    { ETHIF_CTRL_0, 0U, { 0x02U, 0x00U, 0x12U, 0x34U, 0x00U, 0x01U, 0x00U, 0x01U }, 1U,
      STBM_TIME_BASE_GLOBAL, 10U, 5U, 3U }
};

/** Configuration of the module. */
const EthTSyn_ConfigType EthTSyn_Configuration =
{
    1U, EthTSyn_TestDomains
};
