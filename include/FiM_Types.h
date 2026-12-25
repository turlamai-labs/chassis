/**
 * @file FiM_Types.h
 * @module FiM
 * @brief Types of the function inhibition manager.
 * @description
 *   A function is inhibited when at least one of the events linked to it
 *   has one of the status bits in the inhibit mask of the link. The
 *   status bits are those of the event status byte of the diagnostic
 *   event manager (Dem_Types.h).
 * @srs SRS_FiM_00002 SRS_FiM_00003
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef FIM_TYPES_H
#define FIM_TYPES_H

#include "Std_Types.h"
#include "Dem_Types.h"

/** Inhibition state of a function. */
typedef enum
{
    FIM_RELEASED = 0, /**< The function may run. */
    FIM_INHIBITED = 1  /**< The function must not run. */
} FiM_InhibitionStateType;

/** Link between one event and one function. */
typedef struct
{
    Dem_EventIdType FiMEventId; /**< Event whose status is read. */
    uint8 FiMInhibitMask;       /**< Status bits that inhibit the function. */
} FiM_EventToFunctionType;

/** Configuration of one inhibited function. */
typedef struct
{
    uint8 FiMFunctionId;                     /**< Identifier of the function. */
    uint8 FiMEventCount;                     /**< Number of the linked events. */
    const FiM_EventToFunctionType * FiMEvents; /**< Linked events. */
} FiM_FunctionConfigType;

/** Configuration of the module. */
typedef struct
{
    uint8 FiMFunctionCount;                   /**< Number of the functions. */
    const FiM_FunctionConfigType * FiMFunctions; /**< Inhibited functions. */
    void (*FiMNotification)(uint8 FunctionId, FiM_InhibitionStateType State); /**< State change notification, may be NULL_PTR. */
} FiM_ConfigType;

#endif /* FIM_TYPES_H */
