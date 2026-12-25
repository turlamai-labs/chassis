/**
 * @file Crc.h
 * @module Crc
 * @brief CRC computation services.
 * @description
 *   Computes CRC-8 (SAE J1850, polynomial 0x1D), CRC-16 (CCITT-FALSE,
 *   polynomial 0x1021) and CRC-32 (CRC-32/BZIP2 equivalent, polynomial
 *   0x04C11DB7). All three process the most significant bit first and do
 *   not reflect input or output. The start value of a new calculation is
 *   the initial register value; to continue a calculation over further
 *   data, pass the previous result as the start value. For the reference string "123456789" the
 *   results are 0x37, 0x29B1 and 0xFC891918.
 * @srs SRS_Crc_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CRC_H
#define CRC_H

#include "Std_Types.h"

/**
 * @brief Module identifier reported to the Default Error Tracer.
 */
#define CRC_MODULE_ID            (0x0AU)

/**
 * @brief Initial register value for a new CRC-8 calculation.
 */
#define CRC8_START_VALUE         (0x00U)

/**
 * @brief Initial register value for a new CRC-16 calculation.
 */
#define CRC16_START_VALUE        (0xFFFFU)

/**
 * @brief Initial register value for a new CRC-32 calculation.
 */
#define CRC32_START_VALUE        (0x00000000UL)

/**
 * @brief Expected CRC-8 of the reference string "123456789".
 */
#define CRC8_REFERENCE_RESULT    (0x37U)

/**
 * @brief Expected CRC-16 of the reference string "123456789".
 */
#define CRC16_REFERENCE_RESULT   (0x29B1U)

/**
 * @brief Expected CRC-32 of the reference string "123456789".
 */
#define CRC32_REFERENCE_RESULT   (0xFC891918UL)

/**
 * @brief Compute CRC-8 (SAE J1850, polynomial 0x1D).
 * @param[in] dataPtr Pointer to the first data byte. May be NULL_PTR when
 *                    length is zero.
 * @param[in] length Number of data bytes. Range 0 .. 0xFFFFFFFF.
 * @param[in] startValue Initial register value. Use CRC8_START_VALUE for a
 *                       new calculation or the previous result to continue
 *                       one.
 * @return CRC-8 value, range 0x00 .. 0xFF. When dataPtr is NULL_PTR and
 *         length is not zero, the function reports a development error and
 *         returns startValue unchanged.
 * @pre The memory range [dataPtr, dataPtr + length) is readable.
 * @post No static data is modified.
 * @reentrant Reentrant.
 * @isr Callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_Crc_00002
 */
uint8 Crc_CalculateCRC8(const uint8 * dataPtr, uint32 length, uint8 startValue);

/**
 * @brief Compute CRC-16 (CCITT-FALSE, polynomial 0x1021).
 * @param[in] dataPtr Pointer to the first data byte. May be NULL_PTR when
 *                    length is zero.
 * @param[in] length Number of data bytes. Range 0 .. 0xFFFFFFFF.
 * @param[in] startValue Initial register value. Use CRC16_START_VALUE for a
 *                       new calculation or the previous result to continue
 *                       one.
 * @return CRC-16 value, range 0x0000 .. 0xFFFF. When dataPtr is NULL_PTR and
 *         length is not zero, the function reports a development error and
 *         returns startValue unchanged.
 * @pre The memory range [dataPtr, dataPtr + length) is readable.
 * @post No static data is modified.
 * @reentrant Reentrant.
 * @isr Callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_Crc_00003
 */
uint16 Crc_CalculateCRC16(const uint8 * dataPtr, uint32 length, uint16 startValue);

/**
 * @brief Compute CRC-32 (CRC-32/BZIP2 equivalent: polynomial 0x04C11DB7,
 *        no reflection, register complemented on entry and on exit).
 * @param[in] dataPtr Pointer to the first data byte. May be NULL_PTR when
 *                    length is zero.
 * @param[in] length Number of data bytes. Range 0 .. 0xFFFFFFFF.
 * @param[in] startValue Initial register value. Use CRC32_START_VALUE for a
 *                       new calculation or the previous result to continue
 *                       one.
 * @return CRC-32 value. When dataPtr is NULL_PTR and length is not zero,
 *         the function reports a development error and returns startValue
 *         unchanged.
 * @pre The memory range [dataPtr, dataPtr + length) is readable.
 * @post No static data is modified.
 * @reentrant Reentrant.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_Crc_00004
 */
uint32 Crc_CalculateCRC32(const uint8 * dataPtr, uint32 length, uint32 startValue);

#endif /* CRC_H */
