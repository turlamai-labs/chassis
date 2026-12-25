/**
 * @file Det.c
 * @module Det
 * @brief Default Error Tracer.
 * @description
 *   Stores the most recently reported development error in a single
 *   record. Error detection can be switched off with DET_DEV_ERROR_DETECT;
 *   every reporting call then returns E_NOT_OK without touching the record.
 * @srs SRS_Det_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Det.h"

#define DET_START_SEC_VAR_ZERO_INIT_8
#include "MemMap.h"

/** The most recently reported error. */
static Det_ErrorType Det_LastError =
{
    0U, 0U, 0U, 0U, STD_FALSE
};

#define DET_STOP_SEC_VAR_ZERO_INIT_8
#include "MemMap.h"

#define DET_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Store one error description in the record.
 * @param[in] moduleId Identifier of the reporting module.
 * @param[in] instanceId Instance of the reporting module.
 * @param[in] apiId Service identifier of the API that detected the error.
 * @param[in] errorId Module-specific error code.
 * @return void
 * @reentrant Not reentrant: writes the shared record.
 * @isr Callable from interrupt context.
 */
static void Det_store(uint16 moduleId, uint8 instanceId, uint8 apiId, uint8 errorId)
{
    Det_LastError.ModuleId = moduleId;
    Det_LastError.InstanceId = instanceId;
    Det_LastError.ApiId = apiId;
    Det_LastError.ErrorId = errorId;
    Det_LastError.Valid = STD_TRUE;
}

/**
 * @brief Copy the record to a caller-provided destination.
 * @param[out] errorPtr Destination. Must not be NULL_PTR.
 * @return void
 * @reentrant Not reentrant: reads the shared record.
 * @isr Callable from interrupt context.
 */
static void Det_load(Det_ErrorType * errorPtr)
{
    errorPtr->ModuleId = Det_LastError.ModuleId;
    errorPtr->InstanceId = Det_LastError.InstanceId;
    errorPtr->ApiId = Det_LastError.ApiId;
    errorPtr->ErrorId = Det_LastError.ErrorId;
    errorPtr->Valid = Det_LastError.Valid;
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    Std_ReturnType result;

#if (DET_DEV_ERROR_DETECT == STD_ON)
    Det_store(ModuleId, InstanceId, ApiId, ErrorId);
    result = E_OK;
#else
    (void)ModuleId;
    (void)InstanceId;
    (void)ApiId;
    (void)ErrorId;
    result = E_NOT_OK;
#endif

    return result;
}

Std_ReturnType Det_GetLastError(Det_ErrorType * errorPtr)
{
    Std_ReturnType result;

    if (errorPtr == NULL_PTR)
    {
        result = E_NOT_OK;
    }
    else
    {
        Det_load(errorPtr);
        result = E_OK;
    }

    return result;
}

void Det_Clear(void)
{
    Det_LastError.Valid = STD_FALSE;
}

#define DET_STOP_SEC_CODE
#include "MemMap.h"
