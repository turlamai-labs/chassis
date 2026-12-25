/**
 * @file Can_Host.h
 * @module Can
 * @brief Test interface of the host reference CAN driver.
 * @description
 *   Services that let a unit test play the bus: deliver a received frame
 *   the way the receive interrupt would, look at the frames the stack
 *   sent, force a bus off, and make the transmit queue reject frames.
 *   Nothing in here is called by the stack itself.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef CAN_HOST_H
#define CAN_HOST_H

#include "Std_Types.h"
#include "Can_GeneralTypes.h"
#include "Can_Types.h"

/** One frame the stack handed to the driver, with the handle it was given. */
typedef struct
{
    unsigned int Valid;
    unsigned int ControllerId;
    Can_HwHandleType Hth;
    Can_IdType CanId;
    unsigned char Data[64];
    unsigned int Length;
} Can_Host_Frame;

/**
 * @brief Forget every recorded frame, queue and event.
 */
void Can_Host_Reset(void);

/**
 * @brief Configure the driver with the test configuration and start
 *        every controller.
 */
void Can_Host_Start(void);

/**
 * @brief Deliver a frame the way the receive interrupt of the controller
 *        would: CanIf_RxIndication is called immediately.
 * @param[in] ControllerId Controller that received the frame.
 * @param[in] Hrh Hardware receive handle the frame arrived on.
 * @param[in] CanId CAN identifier of the frame.
 * @param[in] data Frame data.
 * @param[in] length Data length, 0 to 64.
 */
void Can_Host_InjectRx(unsigned int ControllerId, unsigned int Hrh, unsigned int CanId,
                      const unsigned char * data, unsigned int length);

/**
 * @brief Run one write cycle: every queued frame is reported as sent
 *        (CanIf_TxConfirmation), as the transmit interrupt would.
 */
void Can_Host_Process(void);

/**
 * @brief Frames the stack handed to the driver since the reset, including
 *        the ones already confirmed.
 * @return Number of frames.
 */
unsigned int Can_Host_FrameCount(void);

/**
 * @brief Read the frame with the given index.
 * @param[in] index Index of the frame. Range: 0 to frame count minus one.
 * @return Pointer to the frame. Valid until the next reset.
 */
const Can_Host_Frame * Can_Host_GetFrame(unsigned int index);

/**
 * @brief Frames still waiting in the transmit queue of a controller.
 * @param[in] ControllerId Controller.
 * @return Number of frames.
 */
unsigned int Can_Host_QueuedCount(unsigned int ControllerId);

/**
 * @brief Put a started controller into bus off the way the controller
 *        hardware would: the driver stops the controller and reports
 *        CanIf_ControllerBusOff.
 * @param[in] ControllerId Controller.
 */
void Can_Host_ForceBusOff(unsigned int ControllerId);

/**
 * @brief Set the error state a controller reports.
 * @param[in] ControllerId Controller.
 * @param[in] state Error state.
 * @param[in] txCounter Transmit error counter, 0 to 255.
 * @param[in] rxCounter Receive error counter, 0 to 255.
 */
void Can_Host_SetErrorState(unsigned int ControllerId, Can_ErrorStateType state,
                            unsigned int txCounter, unsigned int rxCounter);

/**
 * @brief Make Can_Write answer CAN_BUSY without queueing.
 * @param[in] busy Non-zero to reject every write.
 */
void Can_Host_RejectWrite(int busy);

/**
 * @brief Number of transmit frames dropped by Can_DeInit or by a bus off
 *        since the reset.
 * @return Number of frames.
 */
unsigned int Can_Host_DroppedCount(void);

#endif /* CAN_HOST_H */
