/**
 * @file CanIf.c
 * @module CanIf
 * @brief CAN interface between the CAN driver and the PDU router.
 * @description
 *   Maps the PDUs of the configuration to the hardware objects of the
 *   controllers: a transmit request becomes one Can_Write call with the
 *   handle of the PDU, a received frame is matched against controller,
 *   receive handle and identifier and handed to the PDU router with the
 *   identifier of the matching PDU. The module keeps the mode of every
 *   controller and forwards the events of the driver (confirmation, bus
 *   off, error state) to the PDU router and the CAN state manager.
 *
 *   The module stores no frame: pointers handed in are passed on and
 *   are valid for the duration of the call only.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define CANIF_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Can.h"
#include "CanIf.h"
#include "CanIf_Cfg.h"
#include "PduR.h"
#include "IdsM.h"

/* Configuration in use. NULL_PTR while the module is not initialized. */
static const CanIf_ConfigType * CanIf_Config = NULL_PTR;

/* Mode of every controller as last requested or reported. */
static CanIf_ControllerModeType CanIf_Modes[CANIF_CONTROLLER_COUNT];

/* ---------------------------------------------------------------- Helpers */

/**
 * @brief Report a development error when error detection is enabled.
 * @param[in] apiId Service identifier of the reporting service.
 * @param[in] errorId Development error code.
 * @return void
 */
static void CanIf_reportDetError(uint8 apiId, uint8 errorId)
{
#if (CANIF_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)CANIF_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Translate a CAN interface mode into the mode of the driver.
 * @param[in] mode Mode of the CAN interface. CANIF_CS_UNINIT is never passed.
 * @return Mode of the driver.
 */
static Can_ControllerStateType CanIf_toDriverMode(CanIf_ControllerModeType mode)
{
    Can_ControllerStateType result = CAN_CS_STOPPED;

    switch (mode)
    {
        case CANIF_CS_STARTED:
            result = CAN_CS_STARTED;
            break;
        case CANIF_CS_SLEEP:
            result = CAN_CS_SLEEP;
            break;
        case CANIF_CS_UNINIT:
        case CANIF_CS_STOPPED:
        default:
            result = CAN_CS_STOPPED;
            break;
    }
    return result;
}

/**
 * @brief Translate the mode of the driver into a CAN interface mode.
 * @param[in] mode Mode of the driver.
 * @return Mode of the CAN interface.
 */
static CanIf_ControllerModeType CanIf_fromDriverMode(Can_ControllerStateType mode)
{
    CanIf_ControllerModeType result = CANIF_CS_STOPPED;

    switch (mode)
    {
        case CAN_CS_STARTED:
            result = CANIF_CS_STARTED;
            break;
        case CAN_CS_SLEEP:
            result = CANIF_CS_SLEEP;
            break;
        case CAN_CS_UNINIT:
        case CAN_CS_STOPPED:
        default:
            result = CANIF_CS_STOPPED;
            break;
    }
    return result;
}

/**
 * @brief Find a controller in the configuration.
 * @param[in] ControllerId Identifier of the controller.
 * @return Index of the controller, or -1 when it is not configured.
 */
static int CanIf_findController(uint8 ControllerId)
{
    int found = -1;
    uint8 index;

    for (index = 0U; (index < CanIf_Config->CanIfControllerCount) && (found < 0); index++)
    {
        if (CanIf_Config->CanIfControllers[index].CanIfControllerId == ControllerId)
        {
            found = (int)index;
        }
    }
    return found;
}

/**
 * @brief Find a transmit PDU in the configuration.
 * @param[in] CanTxPduId Identifier of the PDU.
 * @return The PDU, or NULL_PTR when the identifier is out of range.
 */
static const CanIf_TxPduConfigType * CanIf_findTxPdu(PduIdType CanTxPduId)
{
    const CanIf_TxPduConfigType * found = NULL_PTR;
    uint8 index;

    for (index = 0U; (index < CanIf_Config->CanIfTxPduCount) && (found == NULL_PTR); index++)
    {
        if (CanIf_Config->CanIfTxPdus[index].CanIfTxPduId == CanTxPduId)
        {
            found = &CanIf_Config->CanIfTxPdus[index];
        }
    }
    return found;
}

/**
 * @brief Find the receive PDU a received frame belongs to.
 * @param[in] ControllerId Controller the frame arrived on.
 * @param[in] Hrh Handle the frame arrived on.
 * @param[in] CanId Identifier of the frame.
 * @return The PDU, or NULL_PTR when no PDU matches controller, handle and identifier.
 */
static const CanIf_RxPduConfigType * CanIf_findRxPdu(CanControllerIdType ControllerId, Can_HwHandleType Hrh, Can_IdType CanId)
{
    const CanIf_RxPduConfigType * found = NULL_PTR;
    const CanIf_RxPduConfigType * pdu;
    uint8 index;

    for (index = 0U; (index < CanIf_Config->CanIfRxPduCount) && (found == NULL_PTR); index++)
    {
        pdu = &CanIf_Config->CanIfRxPdus[index];
        if ((pdu->CanIfRxPduControllerRef == ControllerId) &&
            (pdu->CanIfRxPduHrhRef == Hrh) &&
            ((CanId & pdu->CanIfRxPduCanIdMask) == (pdu->CanIfRxPduCanId & pdu->CanIfRxPduCanIdMask)))
        {
            found = pdu;
        }
    }
    return found;
}

/* ------------------------------------------------------------- Services */

void CanIf_Init(const CanIf_ConfigType * ConfigPtr)
{
    uint8 index;

    if ((ConfigPtr == NULL_PTR) || (ConfigPtr->CanIfControllerCount != (uint8)CANIF_CONTROLLER_COUNT))
    {
        CanIf_reportDetError(0x01U, (ConfigPtr == NULL_PTR) ? CANIF_E_PARAM_POINTER : CANIF_E_INIT_FAILED);
    }
    else
    {
        CanIf_Config = ConfigPtr;
        for (index = 0U; index < CANIF_CONTROLLER_COUNT; index++)
        {
            CanIf_Modes[index] = CANIF_CS_STOPPED;
        }
    }
}

Std_ReturnType CanIf_SetControllerMode(uint8 ControllerId, CanIf_ControllerModeType ControllerMode)
{
    Std_ReturnType result = E_NOT_OK;
    int position;
    CanIf_ControllerModeType current;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x02U, CANIF_E_UNINIT);
    }
    else if (ControllerMode == CANIF_CS_UNINIT)
    {
        CanIf_reportDetError(0x02U, CANIF_E_TRANSITION);
    }
    else
    {
        position = CanIf_findController(ControllerId);
        if (position < 0)
        {
            CanIf_reportDetError(0x02U, CANIF_E_PARAM_CONTROLLERID);
        }
        else
        {
            current = CanIf_Modes[position];
            if ((current == CANIF_CS_SLEEP) && (ControllerMode != CANIF_CS_STOPPED))
            {
                /* Sleep is only left through stopped, so the controller wakes up in a defined state. */
                (void)Can_SetControllerMode((CanControllerIdType)ControllerId, CAN_CS_STOPPED);
                current = CANIF_CS_STOPPED;
            }
            if ((ControllerMode != CANIF_CS_STARTED) || (current == CANIF_CS_STOPPED) || (current == CANIF_CS_STARTED))
            {
                result = Can_SetControllerMode((CanControllerIdType)ControllerId, CanIf_toDriverMode(ControllerMode));
                if (result == E_OK)
                {
                    CanIf_Modes[position] = ControllerMode;
                }
            }
            else
            {
                CanIf_reportDetError(0x02U, CANIF_E_TRANSITION);
            }
        }
    }
    return result;
}

Std_ReturnType CanIf_GetControllerMode(uint8 ControllerId, CanIf_ControllerModeType * ControllerModePtr)
{
    Std_ReturnType result = E_NOT_OK;
    int position;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x03U, CANIF_E_UNINIT);
    }
    else if (ControllerModePtr == NULL_PTR)
    {
        CanIf_reportDetError(0x03U, CANIF_E_PARAM_POINTER);
    }
    else
    {
        position = CanIf_findController(ControllerId);
        if (position < 0)
        {
            CanIf_reportDetError(0x03U, CANIF_E_PARAM_CONTROLLERID);
        }
        else
        {
            *ControllerModePtr = CanIf_Modes[position];
            result = E_OK;
        }
    }
    return result;
}

Std_ReturnType CanIf_GetControllerErrorState(uint8 ControllerId, Can_ErrorStateType * ErrorStatePtr)
{
    Std_ReturnType result;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x04U, CANIF_E_UNINIT);
        result = E_NOT_OK;
    }
    else if ((ErrorStatePtr == NULL_PTR) || (CanIf_findController(ControllerId) < 0))
    {
        CanIf_reportDetError(0x04U, (ErrorStatePtr == NULL_PTR) ? CANIF_E_PARAM_POINTER : CANIF_E_PARAM_CONTROLLERID);
        result = E_NOT_OK;
    }
    else
    {
        result = Can_GetControllerErrorState((CanControllerIdType)ControllerId, ErrorStatePtr);
    }
    return result;
}

Std_ReturnType CanIf_GetControllerTxErrorCounter(uint8 ControllerId, uint8 * TxErrorCounterPtr)
{
    Std_ReturnType result;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x05U, CANIF_E_UNINIT);
        result = E_NOT_OK;
    }
    else if ((TxErrorCounterPtr == NULL_PTR) || (CanIf_findController(ControllerId) < 0))
    {
        CanIf_reportDetError(0x05U, (TxErrorCounterPtr == NULL_PTR) ? CANIF_E_PARAM_POINTER : CANIF_E_PARAM_CONTROLLERID);
        result = E_NOT_OK;
    }
    else
    {
        result = Can_GetControllerTxErrorCounter((CanControllerIdType)ControllerId, TxErrorCounterPtr);
    }
    return result;
}

Std_ReturnType CanIf_GetControllerRxErrorCounter(uint8 ControllerId, uint8 * RxErrorCounterPtr)
{
    Std_ReturnType result;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x06U, CANIF_E_UNINIT);
        result = E_NOT_OK;
    }
    else if ((RxErrorCounterPtr == NULL_PTR) || (CanIf_findController(ControllerId) < 0))
    {
        CanIf_reportDetError(0x06U, (RxErrorCounterPtr == NULL_PTR) ? CANIF_E_PARAM_POINTER : CANIF_E_PARAM_CONTROLLERID);
        result = E_NOT_OK;
    }
    else
    {
        result = Can_GetControllerRxErrorCounter((CanControllerIdType)ControllerId, RxErrorCounterPtr);
    }
    return result;
}

Std_ReturnType CanIf_Transmit(PduIdType CanTxPduId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType result = E_NOT_OK;
    const CanIf_TxPduConfigType * pdu;
    Can_PduType frame;
    int position;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x07U, CANIF_E_UNINIT);
    }
    else if ((PduInfoPtr == NULL_PTR) || (PduInfoPtr->SduDataPtr == NULL_PTR) || (PduInfoPtr->SduLength > 64U))
    {
        CanIf_reportDetError(0x07U, CANIF_E_PARAM_POINTER);
    }
    else
    {
        pdu = CanIf_findTxPdu(CanTxPduId);
        if (pdu == NULL_PTR)
        {
            CanIf_reportDetError(0x07U, CANIF_E_INVALID_TXPDUID);
        }
        else
        {
            position = CanIf_findController(pdu->CanIfTxPduControllerRef);
            if ((position >= 0) && (CanIf_Modes[position] == CANIF_CS_STARTED))
            {
                frame.swPduHandle = pdu->CanIfTxPduId;
                frame.length = (uint8)PduInfoPtr->SduLength;
                frame.sdu = PduInfoPtr->SduDataPtr;
                result = (Can_Write(pdu->CanIfTxPduHthRef, &frame) == CAN_OK) ? E_OK : E_NOT_OK;
            }
        }
    }
    return result;
}

void CanIf_RxIndication(uint8 Hrh, Can_HwType * Mailbox, const Can_PduType * PduInfoPtr)
{
    const CanIf_RxPduConfigType * pdu;
    PduInfoType info;

    if ((CanIf_Config == NULL_PTR) || (Mailbox == NULL_PTR) || (PduInfoPtr == NULL_PTR))
    {
        CanIf_reportDetError(0x08U, (CanIf_Config == NULL_PTR) ? CANIF_E_UNINIT : CANIF_E_PARAM_POINTER);
    }
    else
    {
        (void)Hrh;
        pdu = CanIf_findRxPdu(Mailbox->ControllerId, Mailbox->Hrh, Mailbox->CanId);
        if (pdu == NULL_PTR)
        {
            CanIf_reportDetError(0x08U, CANIF_E_INVALID_RXPDUID);
            /* A frame nobody asked for is an incident the intrusion detection may watch. */
            IdsM_UnexpectedFrame((CanControllerIdType)Mailbox->ControllerId, Mailbox->CanId);
        }
        else
        {
            info.SduDataPtr = PduInfoPtr->sdu;
            info.SduLength = (PduLengthType)PduInfoPtr->length;
            IdsM_RxIndication(pdu->CanIfRxPduId);
            PduR_CanIfRxIndication(pdu->CanIfRxPduId, &info);
        }
    }
}

void CanIf_TxConfirmation(PduIdType CanTxPduId)
{
    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x09U, CANIF_E_UNINIT);
    }
    else if (CanIf_findTxPdu(CanTxPduId) == NULL_PTR)
    {
        CanIf_reportDetError(0x09U, CANIF_E_INVALID_TXPDUID);
    }
    else
    {
        PduR_CanIfTxConfirmation(CanTxPduId, E_OK);
    }
}

void CanIf_ControllerBusOff(uint8 ControllerId)
{
    int position;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x0AU, CANIF_E_UNINIT);
    }
    else
    {
        position = CanIf_findController(ControllerId);
        if (position < 0)
        {
            CanIf_reportDetError(0x0AU, CANIF_E_PARAM_CONTROLLERID);
        }
        else
        {
            /* Bus off leaves the controller stopped; the state manager decides when it is started again. */
            CanIf_Modes[position] = CANIF_CS_STOPPED;
            CanSm_ControllerBusOff((CanControllerIdType)ControllerId);
            IdsM_BusOffNotification((CanControllerIdType)ControllerId);
        }
    }
}

void CanIf_ControllerErrorStateNotification(uint8 ControllerId, Can_ErrorStateType ErrorState)
{
    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x0BU, CANIF_E_UNINIT);
    }
    else if (CanIf_findController(ControllerId) < 0)
    {
        CanIf_reportDetError(0x0BU, CANIF_E_PARAM_CONTROLLERID);
    }
    else
    {
        CanSm_ControllerErrorStateNotification((CanControllerIdType)ControllerId, ErrorState);
    }
}

void CanIf_ControllerModeIndication(uint8 ControllerId, Can_ControllerStateType ControllerMode)
{
    int position;

    if (CanIf_Config == NULL_PTR)
    {
        CanIf_reportDetError(0x0CU, CANIF_E_UNINIT);
    }
    else
    {
        position = CanIf_findController(ControllerId);
        if (position < 0)
        {
            CanIf_reportDetError(0x0CU, CANIF_E_PARAM_CONTROLLERID);
        }
        else
        {
            CanIf_Modes[position] = CanIf_fromDriverMode(ControllerMode);
            CanSm_ControllerModeIndication((CanControllerIdType)ControllerId, CanIf_Modes[position]);
        }
    }
}

#define CANIF_STOP_SEC_CODE
#include "MemMap.h"
