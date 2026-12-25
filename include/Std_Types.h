/**
 * @file Std_Types.h
 * @module Std_Types
 * @brief Platform-independent scalar types shared by all modules.
 * @description
 *   Fixed-width integer types are taken from <stdint.h> so that every
 *   compiler derives them from the same standard definitions. The short
 *   names below are the only spelling used inside the stack. The boolean
 *   type is an eight-bit unsigned integer with the values STD_TRUE and
 *   STD_FALSE. Function return values use Std_ReturnType.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef STD_TYPES_H
#define STD_TYPES_H

#include <stddef.h>
#include <stdint.h>

typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;

typedef int8_t sint8;
typedef int16_t sint16;
typedef int32_t sint32;
typedef int64_t sint64;

typedef uint8_t boolean;
typedef float float32;
typedef double float64;

typedef uint8 Std_ReturnType;

#define STD_TRUE                ((boolean)0x01U)
#define STD_FALSE               ((boolean)0x00U)

#define STD_HIGH                ((boolean)0x01U)
#define STD_LOW                 ((boolean)0x00U)

/* Configuration switches. No cast: they are compared by the pre-processor. */
#define STD_ON                  0x01U
#define STD_OFF                 0x00U

#define E_OK                    ((Std_ReturnType)0x00U)
#define E_NOT_OK                ((Std_ReturnType)0x01U)

#define NULL_PTR                ((void *)0)

#endif /* STD_TYPES_H */
