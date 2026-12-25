/**
 * @file Com_Cbk_Stub.c
 * @module Com
 * @brief Notifications of the communication module for the test programs that do not test it.
 * @description
 *   The communication module calls two notifications of the application
 *   when a receive signal times out. The test programs that only link the
 *   module because it is part of the router need these symbols; the
 *   program that tests the module defines its own.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "Com.h"

void Com_SignalTimeoutNotification(Com_SignalIdType SignalId)
{
    (void)SignalId;
}

void Com_InvalidationNotification(Com_SignalIdType SignalId)
{
    (void)SignalId;
}
