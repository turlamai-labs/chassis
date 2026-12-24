/**
 * @file Tpm_Types.h
 * @module Tpm
 * @brief Platform types of the transport layer.
 * @description
 *   The transport layer was written for a banked 16-bit controller and
 *   used its own type names and storage qualifiers. This header maps those
 *   names onto the types of the stack so that the module compiles on
 *   every target. The storage qualifiers are empty: the modules place
 *   their code and data through MemMap.h, not through per-object
 *   qualifiers.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef TPM_TYPES_H
#define TPM_TYPES_H

#include "Std_Types.h"

typedef uint8 s_bool;
typedef uint8 s_uint8;
typedef uint16 s_uint16;
typedef uint32 s_uint32;
typedef uint8 s_imask;
typedef uint32 s_can_id;

#define S_TRUE                  ((s_bool)0x01U)
#define S_FALSE                 ((s_bool)0x00U)
#define S_NULL                  NULL_PTR
#define S_ROM                   const
#define S_TPM_ROM               const
#define S_TPM_RAM
#define S_TPM_ROM_PTR

#define S_FUNC_PRE
#define S_FUNC_SUF

#endif /* TPM_TYPES_H */
