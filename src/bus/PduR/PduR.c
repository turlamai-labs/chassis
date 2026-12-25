/**
 * @file PduR.c
 * @module PduR
 * @brief PDU router: forwards PDUs between the modules of the communication stack.
 * @description
 *   Every entry point looks up the route of the PDU in the table and
 *   calls the matching service of the destination module with the
 *   identifier the destination uses. Which service is called follows
 *   from where the PDU comes from: a received frame is an indication, a
 *   confirmed frame is a confirmation, a diagnostic answer is a transmit
 *   request, and a received or sent N-SDU additionally uses the buffer
 *   request and copy services of the diagnostic manager.
 *
 *   The module has no state besides the table and the result of the
 *   initialization check; it never stores a PDU. The secure onboard
 *   communication is both a source (PduR_SecOCTransmit, PduR_SecOCIfRxIndication)
 *   and a destination of routes. The signal layer is a source of application
 *   I-PDUs (PduR_ComTransmit) and a destination of received frames and
 *   confirmations (Com_RxIndication, Com_TxConfirmation). The CAN network
 *   management is a source of NM PDUs (PduR_CanNmTransmit) and a destination
 *   of received NM PDUs and confirmations (CanNm_RxIndication, CanNm_TxConfirmation).
 * @srs SRS_PduR_00001 SRS_PduR_00002 SRS_PduR_00003 SRS_PduR_00004 SRS_PduR_00005 SRS_PduR_00006 SRS_PduR_00007
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define PDUR_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "CanIf.h"
#include "CanTp.h"
#include "SecOC.h"
#include "DoIP.h"
#include "Com.h"
#include "CanNm.h"
#include "PduR.h"
#include "PduR_Cfg.h"

/* Routing table in use. NULL_PTR while the module is not initialized. */
static const PduR_ConfigType * PduR_Config = NULL_PTR;

/* ---------------------------------------------------------------- Helpers */

/**
 * @brief Report a development error when error detection is enabled.
 * @param[in] apiId Service identifier of the reporting service.
 * @param[in] errorId Development error code.
 * @return void
 */
static void PduR_reportDetError(uint8 apiId, uint8 errorId)
{
#if (PDUR_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)PDUR_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Find the route of a PDU.
 * @param[in] source Module and direction the PDU comes from.
 * @param[in] srcPduId Identifier the source module uses.
 * @return The route, or NULL_PTR when the table has none for the PDU.
 */
static const PduR_RouteType * PduR_findRoute(PduR_SourceType source, PduIdType srcPduId)
{
    const PduR_RouteType * found = NULL_PTR;
    uint8 index;

    for (index = 0U; (index < PduR_Config->PduRRouteCount) && (found == NULL_PTR); index++)
    {
        if ((PduR_Config->PduRRoutes[index].Source == source) &&
            (PduR_Config->PduRRoutes[index].SrcPduId == srcPduId))
        {
            found = &PduR_Config->PduRRoutes[index];
        }
    }
    return found;
}

/**
 * @brief Check that no two routes of a table share a key.
 * @param[in] table Routing table. Not NULL_PTR.
 * @return E_OK when every key is unique, E_NOT_OK otherwise.
 */
static Std_ReturnType PduR_tableIsUnique(const PduR_ConfigType * table)
{
    Std_ReturnType result = E_OK;
    uint8 first;
    uint8 second;
    const PduR_RouteType * a;
    const PduR_RouteType * b;

    for (first = 0U; (first < table->PduRRouteCount) && (result == E_OK); first++)
    {
        a = &table->PduRRoutes[first];
        for (second = (uint8)(first + 1U); (second < table->PduRRouteCount) && (result == E_OK); second++)
        {
            b = &table->PduRRoutes[second];
            if ((a->Source == b->Source) && (a->SrcPduId == b->SrcPduId))
            {
                result = E_NOT_OK;
            }
        }
    }
    return result;
}

/* ------------------------------------------------------------- Services */

void PduR_Init(const PduR_ConfigType * ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        PduR_reportDetError(0x01U, PDUR_E_PARAM_POINTER);
    }
    else if (PduR_tableIsUnique(ConfigPtr) == E_NOT_OK)
    {
        PduR_reportDetError(0x01U, PDUR_E_INIT_FAILED);
    }
    else
    {
        PduR_Config = ConfigPtr;
    }
}

Std_ReturnType PduR_DcmTransmit(PduIdType DcmTxPduId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType result = E_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x02U, PDUR_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        PduR_reportDetError(0x02U, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_DCM_TX, DcmTxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x02U, PDUR_E_INVALID_ID);
        }
        else
        {
            switch (route->DestModule)
            {
                case PDUR_DEST_CANTP:
                    result = CanTp_Transmit(route->DestPduId, PduInfoPtr);
                    break;
                case PDUR_DEST_CANIF:
                    result = CanIf_Transmit(route->DestPduId, PduInfoPtr);
                    break;
                case PDUR_DEST_DOIP:
                    result = DoIP_Transmit(route->DestPduId, PduInfoPtr);
                    break;
                case PDUR_DEST_DCM:
                default:
                    /* The diagnostic manager is a source of answers, never a destination of a transmit request. */
                    PduR_reportDetError(0x02U, PDUR_E_INVALID_ID);
                    break;
            }
        }
    }
    return result;
}

void PduR_CanIfRxIndication(PduIdType CanIfRxPduId, const PduInfoType * PduInfoPtr)
{
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x03U, PDUR_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        PduR_reportDetError(0x03U, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANIF_RX, CanIfRxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x03U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_CANTP)
        {
            CanTp_RxIndication(route->DestPduId, PduInfoPtr);
        }
        else if (route->DestModule == PDUR_DEST_SECOC)
        {
            SecOC_RxIndication(route->DestPduId, PduInfoPtr);
        }
        else if (route->DestModule == PDUR_DEST_COM)
        {
            Com_RxIndication(route->DestPduId, PduInfoPtr);
        }
        else if (route->DestModule == PDUR_DEST_CANNM)
        {
            CanNm_RxIndication(route->DestPduId, PduInfoPtr);
        }
        else
        {
            /* A frame goes to a transport protocol, to the secure onboard communication or to the signal layer; the diagnostic manager only receives complete N-SDUs. */
            PduR_reportDetError(0x03U, PDUR_E_INVALID_ID);
        }
    }
}

void PduR_CanIfTxConfirmation(PduIdType CanIfTxPduId, Std_ReturnType Result)
{
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x04U, PDUR_E_UNINIT);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANIF_TX, CanIfTxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x04U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_CANTP)
        {
            CanTp_TxConfirmation(route->DestPduId, Result);
        }
        else if (route->DestModule == PDUR_DEST_SECOC)
        {
            SecOC_TxConfirmation(route->DestPduId, Result);
        }
        else if (route->DestModule == PDUR_DEST_COM)
        {
            Com_TxConfirmation(route->DestPduId, Result);
        }
        else if (route->DestModule == PDUR_DEST_CANNM)
        {
            CanNm_TxConfirmation(route->DestPduId);
        }
        else
        {
            PduR_reportDetError(0x04U, PDUR_E_INVALID_ID);
        }
    }
}

Std_ReturnType PduR_ComTransmit(PduIdType ComTxPduId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType result = E_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x11U, PDUR_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        PduR_reportDetError(0x11U, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_COM_TX, ComTxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x11U, PDUR_E_INVALID_ID);
        }
        else
        {
            switch (route->DestModule)
            {
                case PDUR_DEST_CANIF:
                    result = CanIf_Transmit(route->DestPduId, PduInfoPtr);
                    break;
                case PDUR_DEST_CANTP:
                    result = CanTp_Transmit(route->DestPduId, PduInfoPtr);
                    break;
                case PDUR_DEST_SECOC:
                    result = SecOC_IfTransmit(route->DestPduId, PduInfoPtr);
                    break;
                case PDUR_DEST_DCM:
                case PDUR_DEST_DOIP:
                case PDUR_DEST_COM:
                default:
                    /* The signal layer is the source of application I-PDUs; it is not a destination of a transmit request. */
                    PduR_reportDetError(0x11U, PDUR_E_INVALID_ID);
                    break;
            }
        }
    }
    return result;
}

Std_ReturnType PduR_CanNmTransmit(PduIdType CanNmTxPduId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType result = E_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x12U, PDUR_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        PduR_reportDetError(0x12U, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANNM_TX, CanNmTxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x12U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_CANIF)
        {
            result = CanIf_Transmit(route->DestPduId, PduInfoPtr);
        }
        else
        {
            /* NM PDUs go to the CAN interface; the router does not route them elsewhere. */
            PduR_reportDetError(0x12U, PDUR_E_INVALID_ID);
        }
    }
    return result;
}

BufReq_ReturnType PduR_CanTpStartOfReception(PduIdType CanTpRxSduId, const PduInfoType * Info,
                                             RetryType Result, PduLengthType * AvailableBufferSizePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x05U, PDUR_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (AvailableBufferSizePtr == NULL_PTR))
    {
        PduR_reportDetError(0x05U, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANTP_RX, CanTpRxSduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x05U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            answer = Dcm_StartOfReception(route->DestPduId, Info, Result, AvailableBufferSizePtr);
        }
        else
        {
            PduR_reportDetError(0x05U, PDUR_E_INVALID_ID);
        }
    }
    return answer;
}

BufReq_ReturnType PduR_CanTpCopyRxData(PduIdType CanTpRxSduId, const PduInfoType * Data, RetryType * RetryPtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x06U, PDUR_E_UNINIT);
    }
    else if ((Data == NULL_PTR) || (RetryPtr == NULL_PTR))
    {
        PduR_reportDetError(0x06U, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANTP_RX, CanTpRxSduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x06U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            answer = Dcm_CopyRxData(route->DestPduId, Data, RetryPtr);
        }
        else
        {
            PduR_reportDetError(0x06U, PDUR_E_INVALID_ID);
        }
    }
    return answer;
}

void PduR_CanTpRxIndication(PduIdType CanTpRxSduId, Std_ReturnType Result)
{
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x07U, PDUR_E_UNINIT);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANTP_RX, CanTpRxSduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x07U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            Dcm_TpRxIndication(route->DestPduId, Result);
        }
        else
        {
            PduR_reportDetError(0x07U, PDUR_E_INVALID_ID);
        }
    }
}

BufReq_ReturnType PduR_CanTpCopyTxData(PduIdType CanTpTxSduId, const PduInfoType * Info, RetryType * RetryPtr,
                                       PduLengthType * AvailableBufferSizePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x08U, PDUR_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (RetryPtr == NULL_PTR) || (AvailableBufferSizePtr == NULL_PTR))
    {
        PduR_reportDetError(0x08U, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANTP_TX, CanTpTxSduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x08U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            answer = Dcm_CopyTxData(route->DestPduId, Info, RetryPtr, AvailableBufferSizePtr);
        }
        else
        {
            PduR_reportDetError(0x08U, PDUR_E_INVALID_ID);
        }
    }
    return answer;
}

void PduR_CanTpTxConfirmation(PduIdType CanTpTxSduId, Std_ReturnType Result)
{
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x09U, PDUR_E_UNINIT);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_CANTP_TX, CanTpTxSduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x09U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            Dcm_TxConfirmation(route->DestPduId, Result);
        }
        else
        {
            PduR_reportDetError(0x09U, PDUR_E_INVALID_ID);
        }
    }
}

/**
 * @brief Hand a secured I-PDU of the secure onboard communication to the bus interface.
 * @srs SRS_PduR_00006
 */
Std_ReturnType PduR_SecOCTransmit(PduIdType SecOCTxPduId, const PduInfoType * PduInfoPtr)
{
    Std_ReturnType result = E_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x0AU, PDUR_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        PduR_reportDetError(0x0AU, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_SECOC_TX, SecOCTxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x0AU, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_CANIF)
        {
            result = CanIf_Transmit(route->DestPduId, PduInfoPtr);
        }
        else
        {
            /* A secured I-PDU of the interface type goes to a bus interface. */
            PduR_reportDetError(0x0AU, PDUR_E_INVALID_ID);
        }
    }
    return result;
}

/**
 * @brief Hand an authentic I-PDU that the secure onboard communication verified to the next module.
 * @srs SRS_PduR_00006
 */
void PduR_SecOCIfRxIndication(PduIdType SecOCRxPduId, const PduInfoType * PduInfoPtr)
{
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x0BU, PDUR_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        PduR_reportDetError(0x0BU, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_SECOC_RX, SecOCRxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x0BU, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_CANIF)
        {
            /* Gateway: the verified I-PDU leaves the ECU on another bus. */
            (void)CanIf_Transmit(route->DestPduId, PduInfoPtr);
        }
        else if (route->DestModule == PDUR_DEST_COM)
        {
            Com_RxIndication(route->DestPduId, PduInfoPtr);
        }
        else
        {
            /* An authentic I-PDU of the interface type goes to a bus interface or to the signal layer. */
            PduR_reportDetError(0x0BU, PDUR_E_INVALID_ID);
        }
    }
}

/* ---- DoIP: the diagnostic messages of the DoIP server, routed like the N-SDUs of CanTp ---- */

BufReq_ReturnType PduR_DoIPStartOfReception(PduIdType DoIPRxPduId, const PduInfoType * Info, RetryType Result,
                                            PduLengthType * AvailableBufferSizePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x0CU, PDUR_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (AvailableBufferSizePtr == NULL_PTR))
    {
        PduR_reportDetError(0x0CU, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_DOIP_RX, DoIPRxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x0CU, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            answer = Dcm_StartOfReception(route->DestPduId, Info, Result, AvailableBufferSizePtr);
        }
        else
        {
            PduR_reportDetError(0x0CU, PDUR_E_INVALID_ID);
        }
    }
    return answer;
}

BufReq_ReturnType PduR_DoIPCopyRxData(PduIdType DoIPRxPduId, const PduInfoType * Info, RetryType * RetryPtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x0DU, PDUR_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (RetryPtr == NULL_PTR))
    {
        PduR_reportDetError(0x0DU, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_DOIP_RX, DoIPRxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x0DU, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            answer = Dcm_CopyRxData(route->DestPduId, Info, RetryPtr);
        }
        else
        {
            PduR_reportDetError(0x0DU, PDUR_E_INVALID_ID);
        }
    }
    return answer;
}

void PduR_DoIPRxIndication(PduIdType DoIPRxPduId, Std_ReturnType Result)
{
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x0EU, PDUR_E_UNINIT);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_DOIP_RX, DoIPRxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x0EU, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            Dcm_TpRxIndication(route->DestPduId, Result);
        }
        else
        {
            PduR_reportDetError(0x0EU, PDUR_E_INVALID_ID);
        }
    }
}

BufReq_ReturnType PduR_DoIPCopyTxData(PduIdType DoIPTxPduId, const PduInfoType * Info, RetryType * RetryPtr,
                                      PduLengthType * AvailableBufferSizePtr)
{
    BufReq_ReturnType answer = BUFREQ_NOT_OK;
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x0FU, PDUR_E_UNINIT);
    }
    else if ((Info == NULL_PTR) || (RetryPtr == NULL_PTR) || (AvailableBufferSizePtr == NULL_PTR))
    {
        PduR_reportDetError(0x0FU, PDUR_E_PARAM_POINTER);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_DOIP_TX, DoIPTxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x0FU, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            answer = Dcm_CopyTxData(route->DestPduId, Info, RetryPtr, AvailableBufferSizePtr);
        }
        else
        {
            PduR_reportDetError(0x0FU, PDUR_E_INVALID_ID);
        }
    }
    return answer;
}

void PduR_DoIPTxConfirmation(PduIdType DoIPTxPduId, Std_ReturnType Result)
{
    const PduR_RouteType * route;

    if (PduR_Config == NULL_PTR)
    {
        PduR_reportDetError(0x10U, PDUR_E_UNINIT);
    }
    else
    {
        route = PduR_findRoute(PDUR_SOURCE_DOIP_TX, DoIPTxPduId);
        if (route == NULL_PTR)
        {
            PduR_reportDetError(0x10U, PDUR_E_INVALID_ID);
        }
        else if (route->DestModule == PDUR_DEST_DCM)
        {
            Dcm_TxConfirmation(route->DestPduId, Result);
        }
        else
        {
            PduR_reportDetError(0x10U, PDUR_E_INVALID_ID);
        }
    }
}

#define PDUR_STOP_SEC_CODE
#include "MemMap.h"
