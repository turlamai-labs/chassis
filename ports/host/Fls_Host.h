/**
 * @file Fls_Host.h
 * @module Fls
 * @brief Test interface of the host reference flash driver.
 * @description
 *   Services that let a unit test look at the simulated flash and reset
 *   it to the state after power-off. Nothing in here is called by the
 *   stack itself.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#ifndef FLS_HOST_H
#define FLS_HOST_H

#include "Std_Types.h"

/** Size of the simulated flash area in bytes. */
#define FLS_HOST_SIZE                      (65536U)

/**
 * @brief Reset the simulated flash to the erased state (every byte 0xFF).
 */
void Fls_Host_Reset(void);

/**
 * @brief Return the simulated flash bytes.
 * @return Pointer to the first byte; the area holds FLS_HOST_SIZE bytes.
 */
uint8 * Fls_Host_Bytes(void);

/**
 * @brief Return the number of erase jobs the driver executed since the last reset.
 * @return Erase job count.
 */
uint32 Fls_Host_EraseCount(void);

/**
 * @brief Return the number of write jobs the driver executed since the last reset.
 * @return Write job count.
 */
uint32 Fls_Host_WriteCount(void);

#endif /* FLS_HOST_H */
