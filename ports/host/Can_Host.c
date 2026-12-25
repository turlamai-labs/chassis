/**
 * @file Can_Host.c
 * @module Can
 * @brief Host reference implementation of the CAN driver interface.
 * @description
 *   A software model of the CAN controllers of the test configuration.
 *   Every controller has a mode, an error state, a transmit queue of the
 *   configured depth and a counter of frames it dropped. There is no
 *   bus: a test delivers received frames with Can_Host_InjectRx and lets
 *   the queue drain with Can_Host_Process. The driver keeps the contract
 *   of Can.h, so the unit tests of CanIf, PduR and CanTp run against the
 *   same calls a real driver makes.
 *
 *   The host model records every frame it accepts with the handle and
 *   the controller, so a test can check what the stack sent.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include "Std_Types.h"
#include "Det.h"
#include "Can.h"
#include "Can_Cfg.h"
#include "Can_Host.h"

#define CAN_HOST_MAX_FRAMES           (64U)
#define CAN_HOST_MAX_QUEUE            (16U)
#define CAN_HOST_MAX_CONTROLLERS      (4U)
#define CAN_HOST_MAX_DATA             (64U)

/** One frame in the transmit queue; the data lives next to it. */
typedef struct
{
    PduIdType swPduHandle;
    uint8 Length;
    unsigned char Data[CAN_HOST_MAX_DATA];
} Can_Host_QueueEntry;

/** Model of one controller. */
typedef struct
{
    Can_ControllerStateType Mode;
    uint32 Baudrate;
    Can_ErrorStateType ErrorState;
    uint8 TxErrorCounter;
    uint8 RxErrorCounter;
    Can_Host_QueueEntry Queue[CAN_HOST_MAX_QUEUE];
    unsigned int QueueCount;
    unsigned int Dropped;
} Can_Host_Controller;

static const Can_ConfigType * Model = NULL_PTR;
static Can_Host_Controller Controllers[CAN_HOST_MAX_CONTROLLERS];
static Can_Host_Frame Frames[CAN_HOST_MAX_FRAMES];
static unsigned int FrameCount;
static int RejectWrite;

/**
 * @brief Position of a controller in the configuration.
 * @param[in] ControllerId Identifier of the controller.
 * @return Position, or -1 when the identifier is not configured.
 */
static int host_position(CanControllerIdType ControllerId)
{
    int position = -1;
    unsigned int index;

    for (index = 0U; (Model != NULL_PTR) && (index < Model->CanControllerCount) && (position < 0); index++)
    {
        if (Model->CanControllers[index].CanControllerId == ControllerId)
        {
            position = (int)index;
        }
    }
    return position;
}

/**
 * @brief Drop every queued frame of a controller.
 * @param[in] position Position of the controller.
 * @return void
 */
static void host_drop_queue(int position)
{
    Controllers[position].Dropped += Controllers[position].QueueCount;
    Controllers[position].QueueCount = 0U;
}

/* ------------------------------------------------------------ driver API */

void Can_Init(const Can_ConfigType * Cfg)
{
    unsigned int position;

    if (Cfg == NULL_PTR)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x01U, CAN_E_PARAM_POINTER);
    }
    else
    {
        Model = Cfg;
        for (position = 0U; position < Cfg->CanControllerCount; position++)
        {
            Controllers[position].Mode = CAN_CS_STOPPED;
            Controllers[position].Baudrate = Cfg->CanControllers[position].CanControllerDefaultBaudrate;
            Controllers[position].ErrorState = CAN_ERRORSTATE_ACTIVE;
            Controllers[position].TxErrorCounter = 0U;
            Controllers[position].RxErrorCounter = 0U;
            Controllers[position].QueueCount = 0U;
            Controllers[position].Dropped = 0U;
        }
    }
}

void Can_DeInit(void)
{
    unsigned int position;

    for (position = 0U; (Model != NULL_PTR) && (position < Model->CanControllerCount); position++)
    {
        host_drop_queue((int)position);
        Controllers[position].Mode = CAN_CS_UNINIT;
    }
    Model = NULL_PTR;
}

Std_ReturnType Can_SetControllerMode(CanControllerIdType Controller, Can_ControllerStateType Transition)
{
    Std_ReturnType result = E_NOT_OK;
    int position = host_position(Controller);
    Can_ControllerStateType current;
    boolean allowed;

    if (Model == NULL_PTR)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x03U, CAN_E_UNINIT);
    }
    else if (position < 0)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x03U, CAN_E_INVALID_CONTROLLER);
    }
    else
    {
        current = Controllers[position].Mode;
        allowed = STD_FALSE;
        if (current == CAN_CS_STOPPED)
        {
            allowed = ((Transition == CAN_CS_STARTED) || (Transition == CAN_CS_SLEEP)) ? STD_TRUE : STD_FALSE;
        }
        else if (Transition == CAN_CS_STOPPED)
        {
            allowed = STD_TRUE;
        }
        else
        {
            allowed = STD_FALSE;
        }
        if (allowed == STD_FALSE)
        {
            (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x03U, CAN_E_TRANSITION);
        }
        else
        {
            Controllers[position].Mode = Transition;
            result = E_OK;
        }
    }
    return result;
}

Std_ReturnType Can_GetControllerMode(CanControllerIdType Controller, Can_ControllerStateType * ControllerModePtr)
{
    Std_ReturnType result = E_NOT_OK;
    int position = host_position(Controller);

    if (ControllerModePtr == NULL_PTR)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x04U, CAN_E_PARAM_POINTER);
    }
    else if (position < 0)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x04U, CAN_E_INVALID_CONTROLLER);
    }
    else
    {
        *ControllerModePtr = Controllers[position].Mode;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Can_GetControllerErrorState(CanControllerIdType Controller, Can_ErrorStateType * ErrorStatePtr)
{
    Std_ReturnType result = E_NOT_OK;
    int position = host_position(Controller);

    if (ErrorStatePtr == NULL_PTR)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x05U, CAN_E_PARAM_POINTER);
    }
    else if (position < 0)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x05U, CAN_E_INVALID_CONTROLLER);
    }
    else
    {
        *ErrorStatePtr = Controllers[position].ErrorState;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Can_GetControllerTxErrorCounter(CanControllerIdType Controller, uint8 * TxErrorCounterPtr)
{
    Std_ReturnType result = E_NOT_OK;
    int position = host_position(Controller);

    if (TxErrorCounterPtr == NULL_PTR)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x06U, CAN_E_PARAM_POINTER);
    }
    else if (position < 0)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x06U, CAN_E_INVALID_CONTROLLER);
    }
    else
    {
        *TxErrorCounterPtr = Controllers[position].TxErrorCounter;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Can_GetControllerRxErrorCounter(CanControllerIdType Controller, uint8 * RxErrorCounterPtr)
{
    Std_ReturnType result = E_NOT_OK;
    int position = host_position(Controller);

    if (RxErrorCounterPtr == NULL_PTR)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x07U, CAN_E_PARAM_POINTER);
    }
    else if (position < 0)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x07U, CAN_E_INVALID_CONTROLLER);
    }
    else
    {
        *RxErrorCounterPtr = Controllers[position].RxErrorCounter;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Can_SetBaudrate(CanControllerIdType Controller, uint32 Baudrate)
{
    Std_ReturnType result = E_NOT_OK;
    int position = host_position(Controller);

    if (position < 0)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x08U, CAN_E_INVALID_CONTROLLER);
    }
    else if (Controllers[position].Mode == CAN_CS_STOPPED)
    {
        Controllers[position].Baudrate = Baudrate;
        result = E_OK;
    }
    return result;
}

Std_ReturnType Can_GetBaudrate(CanControllerIdType Controller, uint32 * BaudratePtr)
{
    Std_ReturnType result = E_NOT_OK;
    int position = host_position(Controller);

    if (BaudratePtr == NULL_PTR)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x09U, CAN_E_PARAM_POINTER);
    }
    else if (position < 0)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x09U, CAN_E_INVALID_CONTROLLER);
    }
    else
    {
        *BaudratePtr = Controllers[position].Baudrate;
        result = E_OK;
    }
    return result;
}

/**
 * @brief Find the transmit object with a handle.
 * @param[in] Hth Hardware transmit handle.
 * @return Index of the object in CanHths, or -1 when no object has the handle.
 */
static int host_hth_index(Can_HwHandleType Hth)
{
    int found = -1;
    unsigned int object;

    for (object = 0U; (Model != NULL_PTR) && (object < Model->CanHthCount) && (found < 0); object++)
    {
        if (Model->CanHths[object].CanHandle == Hth)
        {
            found = (int)object;
        }
    }
    return found;
}

Can_ReturnType Can_Write(Can_HwHandleType Hth, const Can_PduType * PduInfo)
{
    Can_ReturnType result = CAN_NOT_OK;
    int position;
    int object;

    if ((PduInfo == NULL_PTR) || (PduInfo->sdu == NULL_PTR))
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x0AU, CAN_E_PARAM_POINTER);
    }
    else if (PduInfo->length > CAN_HOST_MAX_DATA)
    {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x0AU, CAN_E_PARAM_DATA_LENGTH);
    }
    else
    {
        object = host_hth_index(Hth);
        position = (object >= 0) ? host_position(Model->CanHths[object].CanControllerRef) : -1;
        if ((object < 0) || (position < 0) || (Controllers[position].Mode != CAN_CS_STARTED))
        {
            (void)Det_ReportError(CAN_MODULE_ID, 0U, 0x0AU, CAN_E_INVALID_HTH);
        }
        else if ((RejectWrite != 0) || (Controllers[position].QueueCount >= Model->CanControllers[position].CanTxQueueSize) ||
                 (Controllers[position].QueueCount >= CAN_HOST_MAX_QUEUE))
        {
            result = CAN_BUSY;
        }
        else
        {
            Can_Host_QueueEntry * entry = &Controllers[position].Queue[Controllers[position].QueueCount];
            unsigned int index;
            entry->swPduHandle = PduInfo->swPduHandle;
            entry->Length = PduInfo->length;
            for (index = 0U; index < PduInfo->length; index++)
            {
                entry->Data[index] = PduInfo->sdu[index];
            }
            Controllers[position].QueueCount++;
            if (FrameCount < CAN_HOST_MAX_FRAMES)
            {
                Frames[FrameCount].Valid = 1U;
                Frames[FrameCount].ControllerId = Model->CanControllers[position].CanControllerId;
                Frames[FrameCount].Hth = Hth;
                Frames[FrameCount].CanId = Model->CanHths[object].CanId;
                Frames[FrameCount].Length = PduInfo->length;
                for (index = 0U; index < PduInfo->length; index++)
                {
                    Frames[FrameCount].Data[index] = PduInfo->sdu[index];
                }
                FrameCount++;
            }
            result = CAN_OK;
        }
    }
    return result;
}

void Can_MainFunction_Write(void)
{
    unsigned int position;
    unsigned int index;

    for (position = 0U; (Model != NULL_PTR) && (position < Model->CanControllerCount); position++)
    {
        for (index = 0U; index < Controllers[position].QueueCount; index++)
        {
            CanIf_TxConfirmation(Controllers[position].Queue[index].swPduHandle);
        }
        Controllers[position].QueueCount = 0U;
    }
}

/* ------------------------------------------------------------ host model */

void Can_Host_Reset(void)
{
    unsigned int index;

    for (index = 0U; index < CAN_HOST_MAX_FRAMES; index++)
    {
        Frames[index].Valid = 0U;
        Frames[index].ControllerId = 0U;
        Frames[index].Hth = 0U;
        Frames[index].CanId = 0U;
        Frames[index].Length = 0U;
    }
    FrameCount = 0U;
    RejectWrite = 0;
    Model = NULL_PTR;
}

void Can_Host_Start(void)
{
    Can_Init(&Can_Configuration);
}

void Can_Host_InjectRx(unsigned int ControllerId, unsigned int Hrh, unsigned int CanId,
                      const unsigned char * data, unsigned int length)
{
    Can_HwType mailbox;
    Can_PduType pdu;
    unsigned char buffer[CAN_HOST_MAX_DATA];
    unsigned int index;

    if (length > CAN_HOST_MAX_DATA)
    {
        length = CAN_HOST_MAX_DATA;
    }
    for (index = 0U; index < length; index++)
    {
        buffer[index] = data[index];
    }
    mailbox.ControllerId = (CanControllerIdType)ControllerId;
    mailbox.Hrh = (Can_HwHandleType)Hrh;
    mailbox.CanId = (Can_IdType)CanId;
    pdu.swPduHandle = 0U;
    pdu.length = (uint8)length;
    pdu.sdu = buffer;
    CanIf_RxIndication((uint8)Hrh, &mailbox, &pdu);
}

void Can_Host_Process(void)
{
    Can_MainFunction_Write();
}

void Can_Host_ForceBusOff(unsigned int ControllerId)
{
    int position = host_position((CanControllerIdType)ControllerId);

    if (position >= 0)
    {
        host_drop_queue(position);
        Controllers[position].Mode = CAN_CS_STOPPED;
        Controllers[position].ErrorState = CAN_ERRORSTATE_BUSOFF;
        CanIf_ControllerBusOff((uint8)ControllerId);
    }
}

void Can_Host_SetErrorState(unsigned int ControllerId, Can_ErrorStateType state,
                            unsigned int txCounter, unsigned int rxCounter)
{
    int position = host_position((CanControllerIdType)ControllerId);

    if (position >= 0)
    {
        Controllers[position].ErrorState = state;
        Controllers[position].TxErrorCounter = (uint8)txCounter;
        Controllers[position].RxErrorCounter = (uint8)rxCounter;
    }
}

void Can_Host_RejectWrite(int busy)
{
    RejectWrite = (busy != 0) ? 1 : 0;
}

unsigned int Can_Host_DroppedCount(void)
{
    unsigned int total = 0U;
    unsigned int position;

    for (position = 0U; (Model != NULL_PTR) && (position < Model->CanControllerCount); position++)
    {
        total += Controllers[position].Dropped;
    }
    return total;
}

unsigned int Can_Host_FrameCount(void)
{
    return FrameCount;
}

const Can_Host_Frame * Can_Host_GetFrame(unsigned int index)
{
    return (index < CAN_HOST_MAX_FRAMES) ? &Frames[index] : &Frames[0];
}

unsigned int Can_Host_QueuedCount(unsigned int ControllerId)
{
    int position = host_position((CanControllerIdType)ControllerId);
    return ((position >= 0) && (Model != NULL_PTR)) ? Controllers[position].QueueCount : 0U;
}
