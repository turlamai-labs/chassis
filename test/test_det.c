/**
 * @file test_det.c
 * @module Test
 * @brief Unit tests of the Det module.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"
#include "Det.h"

TEST_CASE(report_stores_all_fields)
{
    Det_ErrorType error;

    Det_Clear();
    CHECK(Det_ReportError(0x0AU, 2U, 3U, 4U) == E_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.Valid == STD_TRUE);
    CHECK(error.ModuleId == 0x0AU);
    CHECK(error.InstanceId == 2U);
    CHECK(error.ApiId == 3U);
    CHECK(error.ErrorId == 4U);
}

TEST_CASE(clear_marks_record_invalid)
{
    Det_ErrorType error;

    (void)Det_ReportError(0x0AU, 0U, 0U, 0U);
    Det_Clear();
    (void)Det_GetLastError(&error);

    CHECK(error.Valid == STD_FALSE);
}

TEST_CASE(only_the_latest_error_is_kept)
{
    Det_ErrorType error;

    (void)Det_ReportError(1U, 0U, 0U, 0U);
    (void)Det_ReportError(2U, 0U, 0U, 0U);
    (void)Det_GetLastError(&error);

    CHECK(error.ModuleId == 2U);
}

TEST_CASE(get_with_null_pointer_fails)
{
    CHECK(Det_GetLastError(NULL_PTR) == E_NOT_OK);
}

TEST_LIST(Det,
    TEST_ENTRY(report_stores_all_fields),
    TEST_ENTRY(clear_marks_record_invalid),
    TEST_ENTRY(only_the_latest_error_is_kept),
    TEST_ENTRY(get_with_null_pointer_fails)
);
