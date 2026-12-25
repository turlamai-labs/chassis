/**
 * @file StbM_Host.c
 * @module StbM_Host
 * @brief Reference counter of the synchronized time base manager for host tests.
 * @description
 *   Every counter is a 64 bit nanosecond counter that only moves when the
 *   test advances it; the rate correction scales the advance in parts per
 *   million with a remainder that is carried over, so a correction of a
 *   few ppm over many advances adds up exactly. The file implements the
 *   counter port of StbM.h (StbM_CountGet, StbM_CountSetRateCorrection,
 *   StbM_CountGetRateCorrection).
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "StbM.h"
#include "StbM_Host.h"

/** State of one host counter. */
typedef struct
{
    uint64 Count;              /* Nanoseconds counted so far, rate correction included. */
    sint32 RateCorrection;     /* Parts per million applied to every advance. */
    uint64 Remainder;          /* Nanoseconds of a fractional advance carried over. */
} StbM_Host_CounterType;

static StbM_Host_CounterType Counters[STBM_HOST_COUNTERS];

void StbM_Host_Reset(void)
{
    unsigned int index;

    for (index = 0U; index < STBM_HOST_COUNTERS; index++)
    {
        Counters[index].Count = 0UL;
        Counters[index].RateCorrection = 0;
        Counters[index].Remainder = 0UL;
    }
}

void StbM_Host_Advance(unsigned int countId, unsigned long nanoseconds)
{
    if (countId < STBM_HOST_COUNTERS)
    {
        /* scaled = ns * (1e6 + ppm) + remainder; the integral part counts, the rest waits. */
        const uint64 scaled = ((uint64)nanoseconds * (uint64)(1000000L + (sint64)Counters[countId].RateCorrection)) +
                              Counters[countId].Remainder;

        Counters[countId].Count += scaled / 1000000UL;
        Counters[countId].Remainder = scaled % 1000000UL;
    }
}

/* ------------------------------------------------------------ Counter port */

Std_ReturnType StbM_CountGet(StbM_CountIdType countId, uint64 * countPtr)
{
    Std_ReturnType result;

    if ((countId >= STBM_HOST_COUNTERS) || (countPtr == NULL_PTR))
    {
        result = E_NOT_OK;
    }
    else
    {
        *countPtr = Counters[countId].Count;
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_CountSetRateCorrection(StbM_CountIdType countId, sint32 rateCorrection)
{
    Std_ReturnType result;

    if (countId >= STBM_HOST_COUNTERS)
    {
        result = E_NOT_OK;
    }
    else
    {
        Counters[countId].RateCorrection = rateCorrection;
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_CountGetRateCorrection(StbM_CountIdType countId, sint32 * rateCorrectionPtr)
{
    Std_ReturnType result;

    if ((countId >= STBM_HOST_COUNTERS) || (rateCorrectionPtr == NULL_PTR))
    {
        result = E_NOT_OK;
    }
    else
    {
        *rateCorrectionPtr = Counters[countId].RateCorrection;
        result = E_OK;
    }
    return result;
}
