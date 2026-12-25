/**
 * @file main_dcm.c
 * @module Test
 * @brief Runner of the diagnostic manager tests.
 * @description
 *   The diagnostic manager defines the router callbacks the diagnostic
 *   stub of the first test program also defines, so it gets its own
 *   program with the real CAN chain underneath.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"

/** Test list of test_secoc.c. */
extern const Test_Entry Test_Entries_SecOC[];
extern const unsigned int Test_EntryCount_SecOC;

static void run_list(const Test_Entry * entries, unsigned int count)
{
    unsigned int index;

    for (index = 0U; index < count; index++)
    {
        (void)printf("- %s\n", entries[index].Name);
        entries[index].Case();
    }
}

int main(void)
{
    run_list(Test_Entries_SecOC, Test_EntryCount_SecOC);

    return (Test_Summary() == 0) ? 0 : 1;
}
