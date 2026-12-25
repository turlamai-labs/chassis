/**
 * @file test_pdur.c
 * @module Test
 * @brief Host unit tests of the PDU router.
 * @description
 *   Checks that every route of the test table hands a PDU to the right
 *   module with the right identifier, that a PDU without a route and a
 *   table with a duplicate key are refused with a development error, and
 *   that the services called before PduR_Init report the uninitialized
 *   state.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "CanIf.h"
#include "PduR.h"
#include "CanTp.h"
#include "Can_Cfg.h"
#include "CanIf_Cfg.h"
#include "PduR_Cfg.h"
#include "Dcm_Cfg.h"
#include "CanTp_Cfg.h"
#include "Can_Host.h"
#include "CanSm_Stub.h"
#include "Dcm_Stub.h"
#include "Det.h"

static unsigned char RxCatch[64];

/**
 * @brief Bring the stack up the way the ECU does at startup.
 */
static void setup(void)
{
    Can_Host_Reset();
    Can_Host_Start();
    CanIf_Init(&CanIf_Configuration);
    PduR_Init(&PduR_Configuration);
    CanSm_Stub_Reset();
    Dcm_Stub_Reset();
    Dcm_Stub_SetRxBuffer(RxCatch, sizeof(RxCatch));
    Det_Clear();
    CanTp_Init(&CanTp_Configuration);
    (void)CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED);
}

/**
 * @brief Fill a PDU with the given bytes.
 * @param[out] info The PDU.
 * @param[in] data Bytes to copy into the PDU.
 * @param[in] length Number of bytes.
 */
static void fillInfo(PduInfoType * info, const unsigned char * data, unsigned int length)
{
    info->SduDataPtr = (uint8 *)data;
    info->SduLength = (PduLengthType)length;
}

TEST_CASE(services_before_init_report_uninit)
{
    const unsigned char bytes[4] = {0x03U, 0x22U, 0xF1U, 0x90U};
    PduInfoType info;
    Det_ErrorType error;

    /* Runs first in this file: the router has not been initialized yet. */
    Can_Host_Reset();
    Det_Clear();
    fillInfo(&info, bytes, 4U);
    CHECK(PduR_DcmTransmit(DCM_TX_SDU_DIAG_RESPONSE, &info) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == 0x002BU);
    CHECK(error.ApiId == 0x02U);
    CHECK(error.ErrorId == PDUR_E_UNINIT);
}

TEST_CASE(request_frame_is_routed_to_transport_layer)
{
    const unsigned char request[4] = {0x03U, 0x22U, 0xF1U, 0x90U};
    PduInfoType info;

    setup();
    fillInfo(&info, request, 4U);
    PduR_CanIfRxIndication(CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL, &info);
    CHECK(Dcm_Stub_RxIndicationCount() == 1U);
    CHECK(Dcm_Stub_RxIndication(0).SduId == DCM_RX_SDU_DIAG_REQUEST_PHYSICAL);
    CHECK(Dcm_Stub_RxLength() == 3U);
    CHECK(RxCatch[0] == 0x22U);
}

TEST_CASE(functional_request_uses_its_own_route)
{
    const unsigned char request[4] = {0x03U, 0x22U, 0xF1U, 0x90U};
    PduInfoType info;

    setup();
    fillInfo(&info, request, 4U);
    PduR_CanIfRxIndication(CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL, &info);
    CHECK(Dcm_Stub_RxIndicationCount() == 1U);
    CHECK(Dcm_Stub_RxIndication(0).SduId == DCM_RX_SDU_DIAG_REQUEST_FUNCTIONAL);
}

TEST_CASE(indication_without_route_reports_error)
{
    const unsigned char request[4] = {0x03U, 0x22U, 0xF1U, 0x90U};
    PduInfoType info;
    Det_ErrorType error;

    setup();
    fillInfo(&info, request, 4U);
    PduR_CanIfRxIndication(9U, &info);
    CHECK(Dcm_Stub_RxIndicationCount() == 0U);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == 0x002BU);
    CHECK(error.ErrorId == PDUR_E_INVALID_ID);
}

TEST_CASE(answer_of_the_manager_reaches_the_bus)
{
    const unsigned char answer[4] = {0x06U, 0x50U, 0x03U, 0x00U};
    PduInfoType info;

    setup();
    Dcm_Stub_SetTxSource(answer, 4U);
    fillInfo(&info, answer, 4U);
    CHECK(PduR_DcmTransmit(DCM_TX_SDU_DIAG_RESPONSE, &info) == E_OK);
    CHECK(Can_Host_FrameCount() == 1U);
    CHECK(Can_Host_GetFrame(0)->CanId == 0x7E8U);
    /* Single frame of four bytes of data: PCI 0x04, then the answer. */
    CHECK(Can_Host_GetFrame(0)->Data[0] == 0x04U);
    CHECK(Can_Host_GetFrame(0)->Data[1] == 0x06U);
    CHECK(Can_Host_GetFrame(0)->Data[2] == 0x50U);
    /* Confirmation: driver -> CAN interface -> router -> transport layer -> manager. */
    Dcm_Stub_Run(10U);
    CHECK(Dcm_Stub_TxConfirmationCount() == 1U);
    CHECK(Dcm_Stub_TxConfirmation(0).SduId == DCM_TX_SDU_DIAG_RESPONSE);
    CHECK(Dcm_Stub_TxConfirmation(0).Result == (int)E_OK);
}

TEST_CASE(transmit_without_route_reports_error)
{
    const unsigned char answer[4] = {0x06U, 0x50U, 0x03U, 0x00U};
    PduInfoType info;
    Det_ErrorType error;

    setup();
    fillInfo(&info, answer, 4U);
    CHECK(PduR_DcmTransmit(9U, &info) == E_NOT_OK);
    CHECK(Can_Host_FrameCount() == 0U);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == PDUR_E_INVALID_ID);
}

TEST_CASE(transmit_with_null_data_reports_error)
{
    Det_ErrorType error;

    setup();
    CHECK(PduR_DcmTransmit(DCM_TX_SDU_DIAG_RESPONSE, NULL_PTR) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == PDUR_E_PARAM_POINTER);
}

TEST_CASE(null_configuration_is_refused)
{
    Det_ErrorType error;

    setup();
    Det_Clear();
    PduR_Init(NULL_PTR);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ApiId == 0x01U);
    CHECK(error.ErrorId == PDUR_E_PARAM_POINTER);
}

TEST_CASE(table_with_duplicate_key_is_refused)
{
    const PduR_RouteType routes[3U] =
    {
        { PDUR_SOURCE_CANIF_RX, CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL, CANTP_RX_SDU_DIAG_REQUEST_PHYSICAL, PDUR_DEST_CANTP },
        { PDUR_SOURCE_CANIF_RX, CANIF_RX_PDU_DIAG_REQUEST_FUNCTIONAL, CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL, PDUR_DEST_CANTP },
        { PDUR_SOURCE_CANIF_RX, CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL, CANTP_RX_SDU_DIAG_REQUEST_FUNCTIONAL, PDUR_DEST_CANTP }
    };
    const PduR_ConfigType duplicate = { 3U, routes };
    const unsigned char request[4] = {0x03U, 0x22U, 0xF1U, 0x90U};
    PduInfoType info;
    Det_ErrorType error;

    setup();
    Det_Clear();
    PduR_Init(&duplicate);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == PDUR_E_INIT_FAILED);
    /* The previous table stays active, so the physical request still reaches its PDU. */
    fillInfo(&info, request, 4U);
    PduR_CanIfRxIndication(CANIF_RX_PDU_DIAG_REQUEST_PHYSICAL, &info);
    CHECK(Dcm_Stub_RxIndicationCount() == 1U);
    CHECK(Dcm_Stub_RxIndication(0).SduId == DCM_RX_SDU_DIAG_REQUEST_PHYSICAL);
}

TEST_LIST(PduR,
    TEST_ENTRY(services_before_init_report_uninit),
    TEST_ENTRY(request_frame_is_routed_to_transport_layer),
    TEST_ENTRY(functional_request_uses_its_own_route),
    TEST_ENTRY(indication_without_route_reports_error),
    TEST_ENTRY(answer_of_the_manager_reaches_the_bus),
    TEST_ENTRY(transmit_without_route_reports_error),
    TEST_ENTRY(transmit_with_null_data_reports_error),
    TEST_ENTRY(null_configuration_is_refused),
    TEST_ENTRY(table_with_duplicate_key_is_refused)
);
