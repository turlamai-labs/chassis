/**
 * @file WdgM.h
 * @module WdgM
 * @brief Watchdog manager: alive supervision of the supervised entities and trigger of the watchdog.
 * @description
 *   Every supervised entity reports that it is alive with
 *   WdgM_CheckpointReached. The manager counts the indications of one
 *   reference cycle and compares them with the expected number and the
 *   margins; a number outside the margins is a failed supervision. The
 *   global state becomes FAILED and the supervision deadline gets shorter
 *   with every failed cycle; when all entities are correct again the
 *   deadline starts anew. When the deadline reaches zero the state is
 *   EXPIRED: the manager stops triggering the watchdog and the controller
 *   resets. The watchdog itself is behind the two port functions at the
 *   end of this file (trigger and mode); ports/host/WdgM_Host.c is the
 *   reference for the host tests. In the suspend mode the watchdog is
 *   triggered without supervision (flashing), in the off mode nothing
 *   happens.
 * @srs SRS_WdgM_00001 SRS_WdgM_00002 SRS_WdgM_00003 SRS_WdgM_00004 SRS_WdgM_00005 SRS_WdgM_00006 SRS_WdgM_00007 SRS_WdgM_00008
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef WDGM_H
#define WDGM_H

#include "Std_Types.h"
#include "WdgM_Types.h"

/** Service identifiers of the development error reports. */
#define WDGM_SID_MAIN_FUNCTION            (0x00U)
#define WDGM_SID_SET_MODE                 (0x01U)
#define WDGM_SID_GET_MODE                 (0x02U)
#define WDGM_SID_CHECKPOINT_REACHED       (0x03U)
#define WDGM_SID_UPDATE_DEADLINE          (0x04U)
#define WDGM_SID_GET_GLOBAL_STATE         (0x05U)
#define WDGM_SID_DE_INIT                  (0x06U)
#define WDGM_SID_INIT                     (0x07U)

/** Error identifiers of the development error reports. */
#define WDGM_E_UNINIT                     (0x01U) /* Service called before WdgM_Init. */
#define WDGM_E_PARAM_SE                   (0x02U) /* Supervised entity outside the configuration. */
#define WDGM_E_PARAM_CHECKPOINT           (0x03U) /* Checkpoint outside the configuration of the entity. */
#define WDGM_E_PARAM_POINTER              (0x04U) /* Null pointer passed to a service. */
#define WDGM_E_PARAM_MODE                (0x05U) /* Mode outside the enumeration. */
#define WDGM_E_INIT_FAILED                (0x06U) /* WdgM_Init rejected the configuration. */
#define WDGM_E_MODE_ALREADY_SET           (0x07U) /* WdgM_SetMode asked for the current mode. */

/**
 * @brief Initialize the supervision and set the initial mode.
 * @details Checks the configuration: identifiers equal to the index, non-zero reference cycles and deadline, margins that do not overlap (expected minus minimum not negative, minimum not greater than maximum). A failed check reports WDGM_E_INIT_FAILED and leaves the module uninitialized.
 * @param[in] ConfigPtr Configuration. Must not be NULL_PTR.
 * @return void
 * @reentrant Not reentrant: writes the state of every entity.
 * @isr Not callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_WdgM_00002
 */
void WdgM_Init(const WdgM_ConfigType * ConfigPtr);

/**
 * @brief Stop the supervision and switch the watchdog off.
 * @return void
 * @reentrant Not reentrant: writes the state of the module.
 * @isr Not callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_WdgM_00003
 */
void WdgM_DeInit(void);

/**
 * @brief Set the mode of the watchdog manager.
 * @details RESET and SUSPEND start the supervision anew with the full deadline; OFF stops it. The port sets the watchdog mode. The current mode is rejected with WDGM_E_MODE_ALREADY_SET.
 * @param[in] mode New mode.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the module.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_WdgM_00003
 */
Std_ReturnType WdgM_SetMode(WdgM_ModeType mode);

/**
 * @brief Read the mode of the watchdog manager.
 * @param[out] modePtr Mode. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_WdgM_00003
 */
Std_ReturnType WdgM_GetMode(WdgM_ModeType * modePtr);

/**
 * @brief Report that a supervised entity reached a checkpoint.
 * @details The call is one alive indication of the entity; checkpoints are counted only in the reset mode.
 * @param[in] SEId Identifier of the supervised entity.
 * @param[in] CheckpointId Identifier of the checkpoint inside the entity.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant only for different entities; the counters are not atomic.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_WdgM_00004
 */
Std_ReturnType WdgM_CheckpointReached(uint8 SEId, uint8 CheckpointId);

/**
 * @brief Restart the supervision deadline of one supervised entity.
 * @details Used for entities whose alive supervision is disabled: the project confirms them explicitly.
 * @param[in] SEId Identifier of the supervised entity.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the deadline.
 * @isr Not callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_WdgM_00006
 */
Std_ReturnType WdgM_UpdateDeadline(uint8 SEId);

/**
 * @brief Read the global supervision state.
 * @param[out] statePtr Global state. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_WdgM_00005
 */
Std_ReturnType WdgM_GetGlobalState(WdgM_GlobalStateType * statePtr);

/**
 * @brief Count one tick: evaluate the reference cycles, update the global state and trigger the watchdog.
 * @return void
 * @reentrant Not reentrant: writes the state of the module.
 * @isr Not callable from interrupt context.
 * @serviceId 0x00
 * @srs SRS_WdgM_00005 SRS_WdgM_00006 SRS_WdgM_00007
 */
void WdgM_MainFunction(void);

/* ------------------------------------------------------------ watchdog port */

/**
 * @brief Trigger the watchdog. Implemented by the project (the watchdog interface).
 * @return void
 * @isr Callable from interrupt context.
 */
void WdgM_WdgTrigger(void);

/**
 * @brief Switch the mode of the watchdog. Implemented by the project (the watchdog interface).
 * @param[in] mode Mode of the watchdog manager.
 * @return E_OK when the watchdog accepted the mode, E_NOT_OK otherwise.
 * @isr Not callable from interrupt context.
 */
Std_ReturnType WdgM_WdgSetMode(WdgM_ModeType mode);

#endif /* WDGM_H */
