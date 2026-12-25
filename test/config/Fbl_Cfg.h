/**
 * @file Fbl_Cfg.h
 * @module Fbl
 * @brief Fbl configuration of the test program: two image slots.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test configuration. Not subject to MISRA C:2012.
 */
#ifndef FBL_CFG_H
#define FBL_CFG_H
#include "Std_Types.h"
#include "Fbl_Types.h"
#define FBL_DEV_ERROR_DETECT                (STD_ON)
/* Slots of the test; the slots and the callbacks are defined in test_fbl.c. */
#define FBL_SLOT_COUNT                      (2U)
extern const Fbl_ConfigType Fbl_Configuration;
#endif /* FBL_CFG_H */
