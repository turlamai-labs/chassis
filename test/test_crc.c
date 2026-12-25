/**
 * @file test_crc.c
 * @module Test
 * @brief Unit tests of the Crc module.
 * @description
 *   Expected values are the published check values of the CRC-8/SAE-J1850,
 *   CRC-16/CCITT-FALSE and CRC-32/BZIP2 definitions for the string
 *   "123456789".
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "harness.h"
#include "Crc.h"
#include "Det.h"

static const uint8 Test_Reference[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };

TEST_CASE(crc8_reference_string)
{
    uint8 result;

    result = Crc_CalculateCRC8(Test_Reference, 9U, CRC8_START_VALUE);

    CHECK(result == CRC8_REFERENCE_RESULT);
}

TEST_CASE(crc16_reference_string)
{
    uint16 result;

    result = Crc_CalculateCRC16(Test_Reference, 9U, CRC16_START_VALUE);

    CHECK(result == CRC16_REFERENCE_RESULT);
}

TEST_CASE(crc32_reference_string)
{
    uint32 result;

    result = Crc_CalculateCRC32(Test_Reference, 9U, CRC32_START_VALUE);

    CHECK(result == CRC32_REFERENCE_RESULT);
}

TEST_CASE(crc8_continuation_equals_single_pass)
{
    uint8 whole;
    uint8 split;

    whole = Crc_CalculateCRC8(Test_Reference, 9U, CRC8_START_VALUE);
    split = Crc_CalculateCRC8(&Test_Reference[4], 5U,
                              Crc_CalculateCRC8(Test_Reference, 4U, CRC8_START_VALUE));

    CHECK(split == whole);
}

TEST_CASE(crc16_continuation_equals_single_pass)
{
    uint16 whole;
    uint16 split;

    whole = Crc_CalculateCRC16(Test_Reference, 9U, CRC16_START_VALUE);
    split = Crc_CalculateCRC16(&Test_Reference[4], 5U,
                               Crc_CalculateCRC16(Test_Reference, 4U, CRC16_START_VALUE));

    CHECK(split == whole);
}

TEST_CASE(crc32_continuation_equals_single_pass)
{
    uint32 whole;
    uint32 split;

    whole = Crc_CalculateCRC32(Test_Reference, 9U, CRC32_START_VALUE);
    split = Crc_CalculateCRC32(&Test_Reference[4], 5U,
                               Crc_CalculateCRC32(Test_Reference, 4U, CRC32_START_VALUE));

    CHECK(split == whole);
}

TEST_CASE(zero_length_returns_start_value)
{
    uint8 crc8;
    uint16 crc16;
    uint32 crc32;

    crc8 = Crc_CalculateCRC8(Test_Reference, 0U, 0x5AU);
    crc16 = Crc_CalculateCRC16(Test_Reference, 0U, 0x5AA5U);
    crc32 = Crc_CalculateCRC32(Test_Reference, 0U, 0x5AA55AA5UL);

    CHECK(crc8 == 0x5AU);
    CHECK(crc16 == 0x5AA5U);
    CHECK(crc32 == 0x5AA55AA5UL);
}

TEST_CASE(null_pointer_reports_development_error)
{
    Det_ErrorType error;
    uint8 crc8;

    Det_Clear();
    crc8 = Crc_CalculateCRC8(NULL_PTR, 1U, 0x11U);

    CHECK(crc8 == 0x11U);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.Valid == STD_TRUE);
    CHECK(error.ModuleId == CRC_MODULE_ID);
    CHECK(error.ApiId == 0x01U);
    CHECK(error.ErrorId == DET_NULL_POINTER);
}

TEST_CASE(null_pointer_with_zero_length_is_not_an_error)
{
    Det_ErrorType error;
    uint16 crc16;

    Det_Clear();
    crc16 = Crc_CalculateCRC16(NULL_PTR, 0U, 0x1234U);

    CHECK(crc16 == 0x1234U);
    (void)Det_GetLastError(&error);
    CHECK(error.Valid == STD_FALSE);
}

TEST_LIST(Crc,
    TEST_ENTRY(crc8_reference_string),
    TEST_ENTRY(crc16_reference_string),
    TEST_ENTRY(crc32_reference_string),
    TEST_ENTRY(crc8_continuation_equals_single_pass),
    TEST_ENTRY(crc16_continuation_equals_single_pass),
    TEST_ENTRY(crc32_continuation_equals_single_pass),
    TEST_ENTRY(zero_length_returns_start_value),
    TEST_ENTRY(null_pointer_reports_development_error),
    TEST_ENTRY(null_pointer_with_zero_length_is_not_an_error)
);
