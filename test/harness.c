/**
 * @file harness.c
 * @module Test
 * @brief Minimal unit test harness used on the host.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"

/** Number of checks executed. */
static unsigned int Test_RunCount = 0U;

/** Number of checks that failed. */
static unsigned int Test_FailCount = 0U;

int Test_Check(int condition, const char * expression, const char * file, int line)
{
    Test_RunCount++;

    if (condition == 0)
    {
        Test_FailCount++;
        (void)printf("  FAIL %s:%d: %s\n", file, line, expression);
    }

    return condition;
}

int Test_Summary(void)
{
    (void)printf("%u checks, %u failed\n", Test_RunCount, Test_FailCount);

    return (int)Test_FailCount;
}
