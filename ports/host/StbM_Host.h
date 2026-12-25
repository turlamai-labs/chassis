/**
 * @file StbM_Host.h
 * @module StbM_Host
 * @brief Reference counter of the synchronized time base manager for host tests.
 * @description
 *   Every counter is a 64 bit nanosecond counter that only moves when the
 *   test advances it; the rate correction set through the counter port
 *   scales the advance in parts per million. The counters implement the
 *   port of StbM.h so the module is tested against the same calls a real
 *   counter driver makes.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#ifndef STBM_HOST_H
#define STBM_HOST_H

#include "Std_Types.h"

/** Number of counters of the host model. */
#define STBM_HOST_COUNTERS     (2U)

/** Clear every counter and its rate correction. */
void StbM_Host_Reset(void);

/**
 * @brief Advance a counter by nominal nanoseconds; the rate correction scales them.
 * @param[in] countId Identifier of the counter.
 * @param[in] nanoseconds Nominal nanoseconds to add.
 */
void StbM_Host_Advance(unsigned int countId, unsigned long nanoseconds);

#endif /* STBM_HOST_H */
