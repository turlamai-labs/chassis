/**
 * @file CanSm_Stub.h
 * @module Test
 * @brief Simulation of the CAN state manager for the host tests.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef TEST_CANSM_STUB_H
#define TEST_CANSM_STUB_H

#include "Std_Types.h"
#include "Can_GeneralTypes.h"
#include "CanIf_Types.h"

/** Last bus off reported by the CAN interface. */
typedef struct
{
    int Valid;
    unsigned int ControllerId;
} CanSm_Stub_BusOffType;

/**
 * @brief Forget every recorded notification.
 */
void CanSm_Stub_Reset(void);

/**
 * @brief Number of bus off notifications since the reset.
 * @return Number of notifications.
 */
unsigned int CanSm_Stub_BusOffCount(void);

/**
 * @brief Read a bus off notification.
 * @param[in] index Index of the notification.
 * @return Pointer to the notification. Valid until the next reset.
 */
const CanSm_Stub_BusOffType * CanSm_Stub_BusOffRecord(unsigned int index);

/**
 * @brief Error state and controller identifier of the last error state
 *        notification.
 * @param[out] controllerId Controller the notification was for.
 * @param[out] state Error state that was reported.
 * @return E_OK when a notification arrived, E_NOT_OK otherwise.
 */
Std_ReturnType CanSm_Stub_LastErrorState(unsigned int * controllerId, Can_ErrorStateType * state);

/**
 * @brief Mode and controller identifier of the last mode indication.
 * @param[out] controllerId Controller the indication was for.
 * @param[out] mode Mode that was reported.
 * @return E_OK when an indication arrived, E_NOT_OK otherwise.
 */
Std_ReturnType CanSm_Stub_LastMode(unsigned int * controllerId, CanIf_ControllerModeType * mode);

/* Services of the CAN state manager called by the CAN interface; implemented here. */
void CanSm_ControllerBusOff(uint8 ControllerId);
void CanSm_ControllerErrorStateNotification(uint8 ControllerId, Can_ErrorStateType ErrorState);
void CanSm_ControllerModeIndication(uint8 ControllerId, CanIf_ControllerModeType ControllerMode);

#endif /* TEST_CANSM_STUB_H */
