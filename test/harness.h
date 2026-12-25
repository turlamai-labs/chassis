/**
 * @file harness.h
 * @module Test
 * @brief Minimal unit test harness used on the host.
 * @description
 *   Each test file defines test cases with TEST_CASE and a list of them
 *   with TEST_LIST. The single runner in main.c executes every list entry
 *   and prints one line per case. The process exit code is zero only when
 *   every check passed.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H

#include <stdio.h>

typedef void (*Test_Case)(void);

/** Descriptor of one test case. */
typedef struct
{
    const char * Name;
    Test_Case Case;
} Test_Entry;

/**
 * @brief Record the result of one check.
 * @param[in] condition Non-zero when the check passed.
 * @param[in] expression Text of the checked expression.
 * @param[in] file Source file of the check.
 * @param[in] line Source line of the check.
 * @return Non-zero when the check passed.
 */
int Test_Check(int condition, const char * expression, const char * file, int line);

/**
 * @brief Print the summary line and return the overall result.
 * @return Number of failed checks.
 */
int Test_Summary(void);

/**
 * @brief Define a test case function.
 */
#define TEST_CASE(name) static void name(void)

/**
 * @brief Evaluate a condition and count it as one check.
 */
#define CHECK(condition) \
    (void)Test_Check((condition) ? 1 : 0, #condition, __FILE__, __LINE__)

/**
 * @brief Terminate the test file with the list of its test cases.
 *        The tag names the list: Test_Entries_<tag> and Test_EntryCount_<tag>.
 */
#define TEST_LIST(tag, ...) \
    const Test_Entry Test_Entries_##tag[] = { __VA_ARGS__ }; \
    const unsigned int Test_EntryCount_##tag = (unsigned int)(sizeof(Test_Entries_##tag) / sizeof(Test_Entries_##tag[0]))

/**
 * @brief List entry for one test case.
 */
#define TEST_ENTRY(name) { #name, name }

#endif /* TEST_HARNESS_H */
