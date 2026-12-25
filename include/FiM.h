/**
 * @file FiM.h
 * @module FiM
 * @brief Function inhibition manager: inhibits functions whose linked events failed.
 * @description
 *   Every function that must not run in a faulty state is linked to the
 *   diagnostic events that justify the inhibition, each with a mask of
 *   the status bits that inhibit. The main function reads the status of
 *   every linked event with Dem_GetEventStatus and keeps the inhibition
 *   state of every function up to date; a change is reported to the
 *   configured notification. The application asks with
 *   FiM_GetFunctionInhibitionStatus before it runs a function. An event
 *   status that cannot be read inhibits the function: the safe state. The
 *   module is initialized after the diagnostic event manager.
 * @srs SRS_FiM_00001 SRS_FiM_00004 SRS_FiM_00005 SRS_FiM_00006 SRS_FiM_00007
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef FIM_H
#define FIM_H

#include "Std_Types.h"
#include "FiM_Types.h"

/** Identifier of the module for the development error reports. */
#define FIM_MODULE_ID                    (0x0036U)

/** Service identifiers of the development error reports. */
#define FIM_SID_MAIN_FUNCTION            (0x00U)
#define FIM_SID_INIT                     (0x01U)
#define FIM_SID_DE_INIT                  (0x02U)
#define FIM_SID_GET_FUNCTION_INHIBITION_STATUS (0x03U)

/** Development error identifiers. */
#define FIM_E_UNINIT                     (0x01U) /**< Service called before FiM_Init. */
#define FIM_E_PARAM_POINTER              (0x02U) /**< Null pointer parameter. */
#define FIM_E_PARAM_FID                  (0x03U) /**< Unknown function identifier. */
#define FIM_E_INIT_FAILED                (0x04U) /**< Inconsistent configuration. */
#define FIM_E_EVENT_STATUS               (0x05U) /**< An event status could not be read. */

/**
 * @brief Initialize the module with the given configuration.
 * @description The diagnostic event manager must be initialized first.
 * @param[in] ConfigPtr Configuration; must not be NULL_PTR.
 * @return E_OK when the configuration was accepted, E_NOT_OK otherwise.
 */
Std_ReturnType FiM_Init(const FiM_ConfigType * ConfigPtr);

/**
 * @brief De-initialize the module: every function is released and the module is uninitialized.
 */
void FiM_DeInit(void);

/**
 * @brief Read the inhibition state of a function.
 * @param[in] FunctionId Function identifier.
 * @param[out] State Inhibition state; must not be NULL_PTR.
 * @return E_OK when the state was read, E_NOT_OK otherwise.
 */
Std_ReturnType FiM_GetFunctionInhibitionStatus(uint8 FunctionId, FiM_InhibitionStateType * State);

/**
 * @brief Update the inhibition state of every function from the event statuses.
 */
void FiM_MainFunction(void);

#endif /* FIM_H */
