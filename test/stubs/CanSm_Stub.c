/**
 * @file CanSm_Stub.c
 * @module Test
 * @brief Simulation of the CAN state manager for the host tests.
 * @description
 *   Counts the notifications the CAN interface gives the CAN state manager
 *   and keeps the last error state and mode for inspection. Nothing in here
 *   is called by the stack itself.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include "Std_Types.h"
#include "CanSm_Stub.h"

#define CANSM_STUB_MAX_BUSOFFS     (8U)

static CanSm_Stub_BusOffType BusOffs[CANSM_STUB_MAX_BUSOFFS];
static unsigned int BusOffCount;
static int ErrorStateValid;
static unsigned int ErrorStateController;
static Can_ErrorStateType LastErrorState;
static int ModeValid;
static unsigned int ModeController;
static CanIf_ControllerModeType Mode;

void CanSm_Stub_Reset(void)
{
    unsigned int index;

    for (index = 0U; index < CANSM_STUB_MAX_BUSOFFS; index++)
    {
        BusOffs[index].Valid = 0;
        BusOffs[index].ControllerId = 0U;
    }
    BusOffCount = 0U;
    ErrorStateValid = 0;
    ErrorStateController = 0U;
    LastErrorState = CAN_ERRORSTATE_ACTIVE;
    ModeValid = 0;
    ModeController = 0U;
    Mode = CANIF_CS_UNINIT;
}

unsigned int CanSm_Stub_BusOffCount(void)
{
    return BusOffCount;
}

const CanSm_Stub_BusOffType * CanSm_Stub_BusOffRecord(unsigned int index)
{
    const CanSm_Stub_BusOffType * result = NULL_PTR;

    if (index < CANSM_STUB_MAX_BUSOFFS)
    {
        result = &BusOffs[index];
    }
    return result;
}

Std_ReturnType CanSm_Stub_LastErrorState(unsigned int * controllerId, Can_ErrorStateType * state)
{
    Std_ReturnType result = E_NOT_OK;

    if ((ErrorStateValid != 0) && (controllerId != NULL_PTR) && (state != NULL_PTR))
    {
        *controllerId = ErrorStateController;
        *state = LastErrorState;
        result = E_OK;
    }
    return result;
}

Std_ReturnType CanSm_Stub_LastMode(unsigned int * controllerId, CanIf_ControllerModeType * mode)
{
    Std_ReturnType result = E_NOT_OK;

    if ((ModeValid != 0) && (controllerId != NULL_PTR) && (mode != NULL_PTR))
    {
        *controllerId = ModeController;
        *mode = Mode;
        result = E_OK;
    }
    return result;
}

/* Services of the CAN state manager called by the CAN interface. */

void CanSm_ControllerBusOff(uint8 ControllerId)
{
    if (BusOffCount < CANSM_STUB_MAX_BUSOFFS)
    {
        BusOffs[BusOffCount].Valid = 1;
        BusOffs[BusOffCount].ControllerId = (unsigned int)ControllerId;
        BusOffCount++;
    }
}

void CanSm_ControllerErrorStateNotification(uint8 ControllerId, Can_ErrorStateType ErrorState)
{
    ErrorStateValid = 1;
    ErrorStateController = (unsigned int)ControllerId;
    LastErrorState = ErrorState;
}

void CanSm_ControllerModeIndication(uint8 ControllerId, CanIf_ControllerModeType ControllerMode)
{
    ModeValid = 1;
    ModeController = (unsigned int)ControllerId;
    Mode = ControllerMode;
}
