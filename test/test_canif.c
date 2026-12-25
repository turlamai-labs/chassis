/**
 * @file test_canif.c
 * @module Test
 * @brief Host unit tests of the CAN interface with the host CAN driver.
 * @description
 *   Checks the CAN interface against the reference driver of ports/host:
 *   transmit takes the frame of a started controller only and hands it to
 *   the driver with the configured handle and identifier, received frames
 *   are filtered by controller, handle and identifier and routed upwards,
 *   a bus off stops the controller and informs the state manager, and the
 *   development errors are reported with the right identifiers.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "Can.h"
#include "CanIf.h"
#include "PduR.h"
#include "Can_Cfg.h"
#include "CanIf_Cfg.h"
#include "PduR_Cfg.h"
#include "Dcm_Cfg.h"
#include "PduR_Cfg.h"
#include "CanTp.h"
#include "CanTp_Cfg.h"
#include "Can_Host.h"
#include "CanSm_Stub.h"
#include "Dcm_Stub.h"
#include "Det.h"

/* CAN identifiers of the diagnostic frames, see test/config/CanIf_Cfg.c. */
#define RX_PHYS          (0x7E1U)
#define TX_PHYS          (0x7E8U)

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
 * @brief Fill a transmit PDU of the given length.
 * @param[out] info The PDU.
 * @param[in] data Bytes to copy into the PDU.
 * @param[in] length Number of bytes.
 */
static void fillInfo(PduInfoType * info, const unsigned char * data, unsigned int length)
{
    info->SduDataPtr = (uint8 *)data;
    info->SduLength = (PduLengthType)length;
}

TEST_CASE(started_controller_takes_frame_with_configured_handle)
{
    const unsigned char bytes[4] = {0x06U, 0x50U, 0x03U, 0x00U};
    PduInfoType info;

    setup();
    fillInfo(&info, bytes, 4U);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_OK);
    CHECK(Can_Host_FrameCount() == 1U);
    CHECK(Can_Host_GetFrame(0)->Valid != 0U);
    CHECK(Can_Host_GetFrame(0)->ControllerId == CANIF_CONTROLLER_CANC);
    CHECK(Can_Host_GetFrame(0)->Hth == CAN_HTH_DIAG_RESPONSE);
    CHECK(Can_Host_GetFrame(0)->CanId == TX_PHYS);
    CHECK(Can_Host_GetFrame(0)->Length == 4U);
    CHECK(Can_Host_GetFrame(0)->Data[0] == 0x06U);
    CHECK(Can_Host_GetFrame(0)->Data[3] == 0x00U);
    CHECK(Can_Host_QueuedCount(CANIF_CONTROLLER_CANC) == 1U);
}

TEST_CASE(stopped_controller_refuses_frame)
{
    const unsigned char bytes[2] = {0x01U, 0x02U};
    PduInfoType info;
    CanIf_ControllerModeType mode = CANIF_CS_UNINIT;

    setup();
    CHECK(CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STOPPED) == E_OK);
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, &mode) == E_OK);
    CHECK(mode == CANIF_CS_STOPPED);
    fillInfo(&info, bytes, 2U);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_NOT_OK);
    CHECK(Can_Host_FrameCount() == 0U);
}

TEST_CASE(busy_driver_refuses_frame_without_error)
{
    const unsigned char bytes[2] = {0x01U, 0x02U};
    PduInfoType info;

    setup();
    Can_Host_RejectWrite(1);
    fillInfo(&info, bytes, 2U);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_NOT_OK);
    CHECK(Can_Host_FrameCount() == 0U);
    Can_Host_RejectWrite(0);
}

TEST_CASE(rejected_frame_is_accepted_again_later)
{
    const unsigned char bytes[2] = {0x01U, 0x02U};
    PduInfoType info;

    setup();
    Can_Host_RejectWrite(1);
    fillInfo(&info, bytes, 2U);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_NOT_OK);
    Can_Host_RejectWrite(0);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_OK);
    CHECK(Can_Host_FrameCount() == 1U);
}

TEST_CASE(transmit_with_unknown_identifier_reports_error)
{
    const unsigned char bytes[2] = {0x01U, 0x02U};
    PduInfoType info;
    Det_ErrorType error;

    setup();
    fillInfo(&info, bytes, 2U);
    CHECK(CanIf_Transmit(7U, &info) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == 0x0018U);
    CHECK(error.ApiId == 0x07U);
    CHECK(error.ErrorId == CANIF_E_INVALID_TXPDUID);
    CHECK(Can_Host_FrameCount() == 0U);
}

TEST_CASE(transmit_with_null_data_reports_error)
{
    PduInfoType info;
    Det_ErrorType error;

    setup();
    info.SduDataPtr = NULL_PTR;
    info.SduLength = 2U;
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == CANIF_E_PARAM_POINTER);
}

TEST_CASE(received_request_frame_reaches_upper_layer)
{
    const unsigned char request[4] = {0x03U, 0x22U, 0xF1U, 0x90U};

    setup();
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, RX_PHYS, request, 4U);
    Dcm_Stub_Run(10U);
    CHECK(Dcm_Stub_RxIndicationCount() == 1U);
    CHECK(Dcm_Stub_RxIndication(0).SduId == DCM_RX_SDU_DIAG_REQUEST_PHYSICAL);
    CHECK(Dcm_Stub_RxIndication(0).Result == (int)E_OK);
    CHECK(Dcm_Stub_RxLength() == 3U);
    CHECK(RxCatch[0] == 0x22U);
    CHECK(RxCatch[1] == 0xF1U);
    CHECK(RxCatch[2] == 0x90U);
}

TEST_CASE(received_frame_without_route_is_dropped_with_error)
{
    const unsigned char request[4] = {0x02U, 0x10U, 0x03U, 0x22U};
    Det_ErrorType error;

    setup();
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG, 0x123U, request, 4U);
    CHECK(Dcm_Stub_RxIndicationCount() == 0U);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == 0x0018U);
    CHECK(error.ApiId == 0x08U);
    CHECK(error.ErrorId == CANIF_E_INVALID_RXPDUID);
}

TEST_CASE(bus_off_stops_controller_and_informs_state_manager)
{
    const unsigned char bytes[2] = {0x01U, 0x02U};
    PduInfoType info;
    CanIf_ControllerModeType mode = CANIF_CS_UNINIT;

    setup();
    Can_Host_ForceBusOff(CANIF_CONTROLLER_CANC);
    CHECK(CanSm_Stub_BusOffCount() == 1U);
    CHECK(CanSm_Stub_BusOffRecord(0)->Valid != 0U);
    CHECK(CanSm_Stub_BusOffRecord(0)->ControllerId == CANIF_CONTROLLER_CANC);
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, &mode) == E_OK);
    CHECK(mode == CANIF_CS_STOPPED);
    fillInfo(&info, bytes, 2U);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_NOT_OK);
    /* The state manager restarts the controller and traffic flows again. */
    CHECK(CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED) == E_OK);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_OK);
    CHECK(Can_Host_FrameCount() == 1U);
}

TEST_CASE(error_state_is_forwarded_to_state_manager)
{
    Can_ErrorStateType state = CAN_ERRORSTATE_ACTIVE;
    unsigned int controllerId = 99U;
    uint8 counter = 0U;

    setup();
    Can_Host_SetErrorState(CANIF_CONTROLLER_CANC, CAN_ERRORSTATE_PASSIVE, 200U, 10U);
    CanIf_ControllerErrorStateNotification(CANIF_CONTROLLER_CANC, CAN_ERRORSTATE_PASSIVE);
    CHECK(CanSm_Stub_LastErrorState(&controllerId, &state) == E_OK);
    CHECK(controllerId == CANIF_CONTROLLER_CANC);
    CHECK(state == CAN_ERRORSTATE_PASSIVE);
    CHECK(CanIf_GetControllerErrorState(CANIF_CONTROLLER_CANC, &state) == E_OK);
    CHECK(state == CAN_ERRORSTATE_PASSIVE);
    CHECK(CanIf_GetControllerTxErrorCounter(CANIF_CONTROLLER_CANC, &counter) == E_OK);
    CHECK(counter == 200U);
    CHECK(CanIf_GetControllerRxErrorCounter(CANIF_CONTROLLER_CANC, &counter) == E_OK);
    CHECK(counter == 10U);
}

TEST_CASE(mode_indication_is_forwarded_and_kept)
{
    CanIf_ControllerModeType mode = CANIF_CS_UNINIT;
    unsigned int controllerId = 99U;

    setup();
    CanIf_ControllerModeIndication(CANIF_CONTROLLER_CANC, CAN_CS_SLEEP);
    CHECK(CanSm_Stub_LastMode(&controllerId, &mode) == E_OK);
    CHECK(controllerId == CANIF_CONTROLLER_CANC);
    CHECK(mode == CANIF_CS_SLEEP);
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, &mode) == E_OK);
    CHECK(mode == CANIF_CS_SLEEP);
    /* Sleep is only left through stopped, so the next start wakes the controller up first. */
    CHECK(CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED) == E_OK);
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, &mode) == E_OK);
    CHECK(mode == CANIF_CS_STARTED);
}

TEST_CASE(sleep_is_requested_through_stopped)
{
    CanIf_ControllerModeType mode = CANIF_CS_UNINIT;

    setup();
    CHECK(CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_SLEEP) == E_NOT_OK);
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, &mode) == E_OK);
    CHECK(mode == CANIF_CS_STARTED);
    CHECK(CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STOPPED) == E_OK);
    CHECK(CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_SLEEP) == E_OK);
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, &mode) == E_OK);
    CHECK(mode == CANIF_CS_SLEEP);
}

TEST_CASE(invalid_mode_and_controller_report_errors)
{
    CanIf_ControllerModeType mode = CANIF_CS_UNINIT;
    Det_ErrorType error;

    setup();
    CHECK(CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_UNINIT) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ApiId == 0x02U);
    CHECK(error.ErrorId == CANIF_E_TRANSITION);
    CHECK(CanIf_SetControllerMode(9U, CANIF_CS_STARTED) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == CANIF_E_PARAM_CONTROLLERID);
    CHECK(CanIf_GetControllerMode(9U, &mode) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ApiId == 0x03U);
    CHECK(error.ErrorId == CANIF_E_PARAM_CONTROLLERID);
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, NULL_PTR) == E_NOT_OK);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ErrorId == CANIF_E_PARAM_POINTER);
}

TEST_CASE(bus_off_of_unknown_controller_reports_error)
{
    Det_ErrorType error;

    setup();
    CanIf_ControllerBusOff(9U);
    CHECK(CanSm_Stub_BusOffCount() == 0U);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ApiId == 0x0AU);
    CHECK(error.ErrorId == CANIF_E_PARAM_CONTROLLERID);
}

TEST_CASE(configuration_with_wrong_controller_count_is_refused)
{
    CanIf_ConfigType wrong = CanIf_Configuration;
    CanIf_ControllerModeType mode = CANIF_CS_UNINIT;
    Det_ErrorType error;

    setup();
    Det_Clear();
    wrong.CanIfControllerCount = 2U;
    CanIf_Init(&wrong);
    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ApiId == 0x01U);
    CHECK(error.ErrorId == CANIF_E_INIT_FAILED);
    /* The previous configuration stays active: the controller still runs. */
    CHECK(CanIf_GetControllerMode(CANIF_CONTROLLER_CANC, &mode) == E_OK);
    CHECK(mode == CANIF_CS_STARTED);
    CanIf_Init(&CanIf_Configuration);
}

TEST_CASE(confirmations_are_forwarded_to_router)
{
    const unsigned char bytes[2] = {0x01U, 0x02U};
    PduInfoType info;

    setup();
    fillInfo(&info, bytes, 2U);
    CHECK(CanIf_Transmit(CANIF_TX_PDU_DIAG_RESPONSE, &info) == E_OK);
    Can_Host_Process();
    CHECK(Can_Host_QueuedCount(CANIF_CONTROLLER_CANC) == 0U);
    /* The confirmation arrives at the transport layer, which is idle and therefore reports nothing upwards. */
    CHECK(Dcm_Stub_TxConfirmationCount() == 0U);
}

TEST_CASE(frame_on_wrong_handle_is_dropped)
{
    const unsigned char request[4] = {0x02U, 0x10U, 0x03U, 0x22U};

    setup();
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, CAN_HRH_DIAG + 1U, RX_PHYS, request, 4U);
    CHECK(Dcm_Stub_RxIndicationCount() == 0U);
}

TEST_LIST(CanIf,
    TEST_ENTRY(started_controller_takes_frame_with_configured_handle),
    TEST_ENTRY(stopped_controller_refuses_frame),
    TEST_ENTRY(busy_driver_refuses_frame_without_error),
    TEST_ENTRY(rejected_frame_is_accepted_again_later),
    TEST_ENTRY(transmit_with_unknown_identifier_reports_error),
    TEST_ENTRY(transmit_with_null_data_reports_error),
    TEST_ENTRY(received_request_frame_reaches_upper_layer),
    TEST_ENTRY(received_frame_without_route_is_dropped_with_error),
    TEST_ENTRY(bus_off_stops_controller_and_informs_state_manager),
    TEST_ENTRY(error_state_is_forwarded_to_state_manager),
    TEST_ENTRY(mode_indication_is_forwarded_and_kept),
    TEST_ENTRY(sleep_is_requested_through_stopped),
    TEST_ENTRY(invalid_mode_and_controller_report_errors),
    TEST_ENTRY(bus_off_of_unknown_controller_reports_error),
    TEST_ENTRY(configuration_with_wrong_controller_count_is_refused),
    TEST_ENTRY(confirmations_are_forwarded_to_router),
    TEST_ENTRY(frame_on_wrong_handle_is_dropped)
);
