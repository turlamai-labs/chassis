/**
 * @file Crc.c
 * @module Crc
 * @brief CRC computation services.
 * @description
 *   The algorithms process the data one nibble at a time using a table
 *   with sixteen entries per polynomial. Each table entry is the remainder
 *   of the polynomial division of one four-bit pattern. For every nibble
 *   the nibble enters at the most significant end of the register, the
 *   register is shifted by four bits and the table row selected by the four
 *   bits that leave the register is XORed in. The tables were verified
 *   against a bit-by-bit calculation with the reference string "123456789".
 * @srs SRS_Crc_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Crc.h"
#include "Det.h"

#define CRC_START_SEC_CONST
#include "MemMap.h"

/** Lookup table for CRC-8, polynomial 0x1D */
static const uint8 Crc_Table8[16] =
{
    0x00U, 0x1DU, 0x3AU, 0x27U, 0x74U, 0x69U, 0x4EU, 0x53U,
    0xE8U, 0xF5U, 0xD2U, 0xCFU, 0x9CU, 0x81U, 0xA6U, 0xBBU
};

/** Lookup table for CRC-16, polynomial 0x1021 */
static const uint16 Crc_Table16[16] =
{
    0x0000U, 0x1021U, 0x2042U, 0x3063U, 0x4084U, 0x50A5U, 0x60C6U, 0x70E7U,
    0x8108U, 0x9129U, 0xA14AU, 0xB16BU, 0xC18CU, 0xD1ADU, 0xE1CEU, 0xF1EFU
};

/** Lookup table for CRC-32, polynomial 0x04C11DB7 */
static const uint32 Crc_Table32[16] =
{
    0x00000000UL, 0x04C11DB7UL, 0x09823B6EUL, 0x0D4326D9UL,
    0x130476DCUL, 0x17C56B6BUL, 0x1A864DB2UL, 0x1E475005UL,
    0x2608EDB8UL, 0x22C9F00FUL, 0x2F8AD6D6UL, 0x2B4BCB61UL,
    0x350C9B64UL, 0x31CD86D3UL, 0x3C8EA00AUL, 0x384FBDBDUL
};

#define CRC_STOP_SEC_CONST
#include "MemMap.h"

#define CRC_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Process one nibble of a CRC-8 calculation.
 * @param[in] crc Current register value. Range 0x00 .. 0xFF.
 * @param[in] nibble Four bits to process. Range 0x0 .. 0xF.
 * @return Updated register value. Range 0x00 .. 0xFF.
 * @reentrant Reentrant.
 * @isr Callable from interrupt context.
 */
static uint8 Crc_step8(uint8 crc, uint8 nibble)
{
    uint8 mixed;

    mixed = (uint8)(crc ^ (uint8)(nibble << 4U));
    mixed = (uint8)((uint8)(mixed << 4U) ^ Crc_Table8[(uint8)(mixed >> 4U)]);

    return mixed;
}

/**
 * @brief Process one nibble of a CRC-16 calculation.
 * @param[in] crc Current register value. Range 0x0000 .. 0xFFFF.
 * @param[in] nibble Four bits to process. Range 0x0 .. 0xF.
 * @return Updated register value. Range 0x0000 .. 0xFFFF.
 * @reentrant Reentrant.
 * @isr Callable from interrupt context.
 */
static uint16 Crc_step16(uint16 crc, uint8 nibble)
{
    uint16 mixed;

    mixed = (uint16)(crc ^ (uint16)((uint16)nibble << 12U));
    mixed = (uint16)((uint16)(mixed << 4U) ^ Crc_Table16[(uint8)(mixed >> 12U)]);

    return mixed;
}

/**
 * @brief Process one nibble of a CRC-32 calculation.
 * @param[in] crc Current register value.
 * @param[in] nibble Four bits to process. Range 0x0 .. 0xF.
 * @return Updated register value.
 * @reentrant Reentrant.
 * @isr Callable from interrupt context.
 */
static uint32 Crc_step32(uint32 crc, uint8 nibble)
{
    uint32 mixed;

    mixed = crc ^ (uint32)((uint32)nibble << 28U);
    mixed = (mixed << 4U) ^ Crc_Table32[(uint8)(mixed >> 28U)];

    return mixed;
}

uint8 Crc_CalculateCRC8(const uint8 * dataPtr, uint32 length, uint8 startValue)
{
    uint8 crc;
    uint32 index;

    crc = startValue;

    if ((dataPtr == NULL_PTR) && (length > 0U))
    {
        (void)Det_ReportError(CRC_MODULE_ID, 0U, 0x01U, DET_NULL_POINTER);
    }
    else
    {
        for (index = 0U; index < length; index++)
        {
            crc = Crc_step8(crc, (uint8)(dataPtr[index] >> 4U));
            crc = Crc_step8(crc, dataPtr[index]);
        }
    }

    return crc;
}

uint16 Crc_CalculateCRC16(const uint8 * dataPtr, uint32 length, uint16 startValue)
{
    uint16 crc;
    uint32 index;

    crc = startValue;

    if ((dataPtr == NULL_PTR) && (length > 0U))
    {
        (void)Det_ReportError(CRC_MODULE_ID, 0U, 0x02U, DET_NULL_POINTER);
    }
    else
    {
        for (index = 0U; index < length; index++)
        {
            crc = Crc_step16(crc, (uint8)(dataPtr[index] >> 4U));
            crc = Crc_step16(crc, dataPtr[index]);
        }
    }

    return crc;
}

uint32 Crc_CalculateCRC32(const uint8 * dataPtr, uint32 length, uint32 startValue)
{
    uint32 crc;
    uint32 index;

    /* The register is complemented on entry and on exit. A new calculation
     * that starts with zero therefore has the register value 0xFFFFFFFF
     * and yields the CRC-32/BZIP2 result. */
    crc = startValue ^ 0xFFFFFFFFUL;

    if ((dataPtr == NULL_PTR) && (length > 0U))
    {
        (void)Det_ReportError(CRC_MODULE_ID, 0U, 0x03U, DET_NULL_POINTER);
        crc = startValue;
    }
    else
    {
        for (index = 0U; index < length; index++)
        {
            crc = Crc_step32(crc, (uint8)(dataPtr[index] >> 4U));
            crc = Crc_step32(crc, dataPtr[index]);
        }
        crc = crc ^ 0xFFFFFFFFUL;
    }

    return crc;
}

#define CRC_STOP_SEC_CODE
#include "MemMap.h"
