/**
 * @file Det.h
 * @module Det
 * @brief Default Error Tracer.
 * @description
 *   Records development errors reported by modules when an API is called
 *   with invalid arguments. The record holds the most recent error only.
 *   Production builds may evaluate DET_DEV_ERROR_DETECT to STD_OFF to
 *   remove the checks at every call site.
 * @srs SRS_Det_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DET_H
#define DET_H

#include "Std_Types.h"

#define DET_MODULE_ID                (0x00U)

#define DET_DEV_ERROR_DETECT          (STD_ON)

#define DET_ERROR                    (0x01U)
#define DET_NULL_POINTER             (0x02U)

/**
 * @brief Stored description of one development error.
 */
typedef struct
{
    uint16 ModuleId;
    uint8 InstanceId;
    uint8 ApiId;
    uint8 ErrorId;
    boolean Valid;
} Det_ErrorType;

/**
 * @brief Report a development error.
 * @param[in] ModuleId Identifier of the reporting module.
 * @param[in] InstanceId Instance of the reporting module. Zero for modules
 *                        that have a single instance.
 * @param[in] ApiId Service identifier of the API that detected the error.
 * @param[in] ErrorId Module-specific error code.
 * @return E_OK when the error was recorded, E_NOT_OK when error detection
 *         is disabled.
 * @reentrant Not reentrant: the record is a single shared variable.
 * @isr Callable from interrupt context. A call from task context may be
 *      interrupted by a call from an ISR; the task record is then replaced.
 * @serviceId 0x01
 * @srs SRS_Det_00002
 */
Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId);

/**
 * @brief Read the most recently reported error.
 * @param[out] errorPtr Destination for the stored record. The Valid member
 *                      is STD_FALSE when no error was reported since the
 *                      last call to Det_Clear.
 * @return E_OK when the record was copied, E_NOT_OK when errorPtr is
 *         NULL_PTR.
 * @reentrant Not reentrant: the record is a single shared variable.
 * @isr Callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_Det_00003
 */
Std_ReturnType Det_GetLastError(Det_ErrorType * errorPtr);

/**
 * @brief Forget the most recently reported error.
 * @return void
 * @reentrant Not reentrant: the record is a single shared variable.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_Det_00004
 */
void Det_Clear(void);

#endif /* DET_H */
