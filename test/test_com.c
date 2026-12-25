/**
 * @file test_com.c
 * @module Test
 * @brief Host tests of the communication module.
 * @description
 *   The module runs on top of the real CAN interface and router with a
 *   small table of its own: one transmit PDU of the CAN interface carries
 *   both transmit I-PDUs, two receive PDUs feed the two receive I-PDUs
 *   and the confirmation returns to the cyclic I-PDU. The checks cover
 *   the bit packing of little endian signals (a byte, a value across a
 *   byte boundary, a twelve bit signed value, a boolean with an update
 *   bit), the packing of big endian signals (a byte, a two byte value, a
 *   float), the periodic mode, the direct mode with one repetition under
 *   a minimum delay, the trigger without repetition, the start and stop of
 *   I-PDU groups, the unpacking of received signals with and without an
 *   update bit, the indication callback, the timeout monitoring with and
 *   without an invalidation value, the copy service of the router and the
 *   development errors of the services.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */

#include <string.h>
#include "harness.h"
#include "CanIf.h"
#include "Can.h"
#include "PduR.h"
#include "Com.h"
#include "Com_Cfg.h"
#include "Can_Cfg.h"
#include "CanIf_Cfg.h"
#include "Can_Host.h"
#include "CanSm_Stub.h"
#include "Det.h"

#define HRH_STATUS          (0U)
#define HRH_MEASUREMENT     (1U)
#define HTH_APPLICATION     (0U)
#define CAN_ID_CYCLIC       (0x100U)
#define CAN_ID_STATUS       (0x200U)
#define CAN_ID_MEASUREMENT  (0x201U)

#define GROUP_CYCLIC        (0x00000001UL)
#define GROUP_EVENT         (0x00000002UL)

/** Counter of the timeout notifications, indexed by signal. */
static unsigned int Timeouts[16];
/** Counter of the invalidation notifications, indexed by signal. */
static unsigned int Invalidations[16];
/** Counter of the receptions of the measurement I-PDU. */
extern uint8 Com_MeasurementIndicationCount;
/** Configuration of test/config/Com_Cfg.c. */
extern const Com_ConfigType Com_Configuration;

/* The CAN interface of the test: one transmit PDU, two receive PDUs. */
static const CanIf_ControllerConfigType TestControllers[1] =
{
    { CANIF_CONTROLLER_CANC }
};

static const CanIf_TxPduConfigType TestTxPdus[1] =
{
    { 0U, CANIF_CONTROLLER_CANC, HTH_APPLICATION, CAN_ID_CYCLIC }
};

static const CanIf_RxPduConfigType TestRxPdus[2] =
{
    { 0U, CANIF_CONTROLLER_CANC, HRH_STATUS,      CAN_ID_STATUS,      0x1FFFFFFFU },
    { 1U, CANIF_CONTROLLER_CANC, HRH_MEASUREMENT, CAN_ID_MEASUREMENT, 0x1FFFFFFFU }
};

static const CanIf_ConfigType TestCanIf =
{
    1U, 1U, 2U, TestControllers, TestTxPdus, TestRxPdus
};

/* The routing table of the test. */
static const PduR_RouteType TestRoutes[5] =
{
    { PDUR_SOURCE_COM_TX,    COM_TX_PDU_CYCLIC,     0U,  PDUR_DEST_CANIF },
    { PDUR_SOURCE_COM_TX,    COM_TX_PDU_EVENT,      0U,  PDUR_DEST_CANIF },
    { PDUR_SOURCE_CANIF_RX,  0U,                    COM_RX_PDU_STATUS,      PDUR_DEST_COM },
    { PDUR_SOURCE_CANIF_RX,  1U,                    COM_RX_PDU_MEASUREMENT, PDUR_DEST_COM },
    { PDUR_SOURCE_CANIF_TX,  0U,                    COM_TX_PDU_CYCLIC,      PDUR_DEST_COM }
};

static const PduR_ConfigType TestPduR =
{
    5U, TestRoutes
};

/** Callbacks of the module. */
void Com_SignalTimeoutNotification(Com_SignalIdType SignalId)
{
    if (SignalId < 16U)
    {
        Timeouts[SignalId]++;
    }
}

void Com_InvalidationNotification(Com_SignalIdType SignalId)
{
    if (SignalId < 16U)
    {
        Invalidations[SignalId]++;
    }
}

/**
 * @brief Bring the stack up with the tables of the test.
 */
static void setup(void)
{
    Can_Host_Reset();
    Can_Host_Start();
    CanIf_Init(&TestCanIf);
    PduR_Init(&TestPduR);
    CanSm_Stub_Reset();
    Det_Clear();
    (void)CanIf_SetControllerMode(CANIF_CONTROLLER_CANC, CANIF_CS_STARTED);
    (void)memset(Timeouts, 0, sizeof(Timeouts));
    (void)memset(Invalidations, 0, sizeof(Invalidations));
    Com_MeasurementIndicationCount = 0U;
    Com_Init(&Com_Configuration);
}

/**
 * @brief Check that the last development error is the given one.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void expect_error(unsigned int apiId, unsigned int errorId)
{
    Det_ErrorType error;

    CHECK(Det_GetLastError(&error) == E_OK);
    CHECK(error.ModuleId == COM_MODULE_ID);
    CHECK(error.ApiId == apiId);
    CHECK(error.ErrorId == errorId);
}

/**
 * @brief Check that no development error was reported since the last clear.
 */
static void expect_no_error(void)
{
    Det_ErrorType error;

    (void)Det_GetLastError(&error);
    CHECK(error.Valid == STD_FALSE);
}

/**
 * @brief Run the receive main function the given number of ticks.
 * @param[in] ticks Number of calls.
 */
static void run_rx(unsigned int ticks)
{
    unsigned int index;

    for (index = 0U; index < ticks; index++)
    {
        Com_MainFunctionRx();
    }
}

/**
 * @brief Deliver a frame to the status I-PDU the way the controller does.
 * @param[in] data Frame data.
 */
static void inject_status(const unsigned char * data)
{
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, HRH_STATUS, CAN_ID_STATUS, data, 8U);
}

/**
 * @brief Run the transmit main function the given number of ticks and drain the driver.
 * @param[in] ticks Number of calls.
 */
static void run_tx(unsigned int ticks)
{
    unsigned int index;

    for (index = 0U; index < ticks; index++)
    {
        Com_MainFunctionTx();
        Can_Host_Process();
    }
}

/**
 * @brief Read the image of an I-PDU through the copy service of the router.
 * @param[in] pduId Identifier of the transmit I-PDU.
 * @param[out] data Image, eight bytes.
 */
static void image_of(unsigned int pduId, unsigned char * data)
{
    PduInfoType info;

    info.SduDataPtr = data;
    info.SduLength = 8U;
    CHECK(Com_TriggerTransmit((PduIdType)pduId, &info) == E_OK);
    CHECK(info.SduLength == 8U);
}

/**
 * @brief Check the eight bytes of a frame.
 * @param[in] index Frame in the host driver.
 * @param[in] expected The eight bytes.
 */
static void expect_frame(unsigned int index, const unsigned char * expected)
{
    const Can_Host_Frame * frame = Can_Host_GetFrame(index);

    CHECK(frame->Valid != 0U);
    CHECK(frame->Length == 8U);
    CHECK(memcmp(frame->Data, expected, 8U) == 0);
}

TEST_CASE(init_packs_the_initial_values)
{
    unsigned char image[8];

    setup();
    image_of(COM_TX_PDU_EVENT, image);
    /* Gear 0, engine speed 0, fan 0, voltage 12.5 (0x41480000 big endian). */
    CHECK(image[0] == 0x00U);
    CHECK(image[1] == 0x00U);
    CHECK(image[2] == 0x00U);
    CHECK(image[3] == 0x00U);
    CHECK(image[4] == 0x41U);
    CHECK(image[5] == 0x48U);
    CHECK(image[6] == 0x00U);
    CHECK(image[7] == 0x00U);
}

TEST_CASE(little_endian_signals_are_packed_bit_by_bit)
{
    unsigned char image[8];
    uint8 speed = 0x5AU;
    uint16 distance = 0x1234U;
    sint16 temperature = -7;
    boolean headlight = 1U;
    boolean first = 0U;

    setup();
        CHECK(Com_SendSignal(COM_SIG_SPEED, &speed) == E_OK);
    CHECK(Com_SendSignal(COM_SIG_DISTANCE, &distance) == E_OK);
    CHECK(Com_SendSignal(COM_SIG_TEMPERATURE, &temperature) == E_OK);
    CHECK(Com_ReceiveSignal(COM_SIG_HEADLIGHT, &first) == COM_SERVICE_NOT_AVAILABLE);
    CHECK(Com_SendSignal(COM_SIG_HEADLIGHT, &headlight) == E_OK);
    image_of(COM_TX_PDU_CYCLIC, image);
    /* Speed fills byte 0; distance crosses the boundary of bytes 1 and 2. */
    CHECK(image[0] == 0x5AU);
    CHECK(image[1] == 0x34U);
    CHECK(image[2] == 0x12U);
    /* -7 in twelve bits is 0xFF9: byte 3 and the low nibble of byte 4. */
    CHECK(image[3] == 0xF9U);
    /* The boolean is bit 4 of byte 4 and its update bit is bit 7. */
    CHECK(image[4] == 0x9FU);
    CHECK(image[5] == 0x00U);
    /* A transmit signal cannot be read back. */
    CHECK(Com_ReceiveSignal(COM_SIG_SPEED, &speed) == COM_SERVICE_NOT_AVAILABLE);
}

TEST_CASE(big_endian_signals_are_packed_like_the_dbc)
{
    unsigned char image[8];
    uint8 gear = 3U;
    uint16 engine = 0x1234U;
    float32 voltage = -2.5F;
    uint8 fan = 0xA5U;

    setup();
    CHECK(Com_SendSignal(COM_SIG_GEAR, &gear) == E_OK);
    CHECK(Com_SendSignal(COM_SIG_ENGINE_SPEED, &engine) == E_OK);
    CHECK(Com_SendSignal(COM_SIG_VOLTAGE, &voltage) == E_OK);
    CHECK(Com_SendSignal(COM_SIG_FAN, &fan) == E_OK);
    image_of(COM_TX_PDU_EVENT, image);
    CHECK(image[0] == 0x03U);        /* gear, byte 0 */
    CHECK(image[1] == 0x12U);        /* engine speed, high byte (start bit 15) */
    CHECK(image[2] == 0x34U);        /* engine speed, low byte */
    CHECK(image[3] == 0xA5U);        /* fan */
    CHECK(image[4] == 0xC0U);        /* -2.5 is 0xC0200000 */
    CHECK(image[5] == 0x20U);
    CHECK(image[6] == 0x00U);
    CHECK(image[7] == 0x00U);
}

TEST_CASE(periodic_ipdu_sends_every_period_after_the_group_starts)
{
    setup();
    Com_IpduGroupStart(GROUP_CYCLIC, STD_TRUE);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 1U);
    run_tx(9U);
    CHECK(Can_Host_FrameCount() == 1U);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 2U);

    /* Without the initialize flag the first frame waits for one period. */
    setup();
    Com_IpduGroupStart(GROUP_CYCLIC, STD_FALSE);
    run_tx(9U);
    CHECK(Can_Host_FrameCount() == 0U);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 1U);
    expect_no_error();
}

TEST_CASE(group_stop_ends_the_periodic_transmission)
{
    setup();
    Com_IpduGroupStart(GROUP_CYCLIC, STD_TRUE);
    run_tx(1U);
    Com_IpduGroupStop(GROUP_CYCLIC);
    run_tx(20U);
    CHECK(Can_Host_FrameCount() == 1U);
    /* A stopped group does not transmit on trigger either. */
    CHECK(Com_TriggerIPduTransmit(COM_TX_PDU_CYCLIC) == COM_SERVICE_NOT_AVAILABLE);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 1U);
}

TEST_CASE(direct_ipdu_sends_on_trigger_and_repeats_after_the_minimum_delay)
{
    uint8 gear = 2U;

    setup();
    Com_IpduGroupStart(GROUP_EVENT, STD_TRUE);
    run_tx(5U);
    CHECK(Can_Host_FrameCount() == 0U);
    CHECK(Com_SendSignal(COM_SIG_GEAR, &gear) == E_OK);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 1U);
    expect_frame(0U, (const unsigned char[]){ 0x02U, 0x00U, 0x00U, 0x00U, 0x41U, 0x48U, 0x00U, 0x00U });
    /* The repetition waits two ticks, the minimum delay is three: it goes out on the third. */
    run_tx(2U);
    CHECK(Can_Host_FrameCount() == 1U);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 2U);
    run_tx(10U);
    CHECK(Can_Host_FrameCount() == 2U);
}

TEST_CASE(trigger_without_repetition_sends_once)
{
    uint8 fan = 1U;

    setup();
    Com_IpduGroupStart(GROUP_EVENT, STD_TRUE);
    CHECK(Com_SendSignal(COM_SIG_FAN, &fan) == E_OK);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 1U);
    run_tx(10U);
    CHECK(Can_Host_FrameCount() == 1U);
}

TEST_CASE(pending_signal_does_not_start_a_transmission)
{
    uint16 engine = 0x0102U;

    setup();
    Com_IpduGroupStart(GROUP_EVENT, STD_TRUE);
    CHECK(Com_SendSignal(COM_SIG_ENGINE_SPEED, &engine) == E_OK);
    run_tx(5U);
    CHECK(Can_Host_FrameCount() == 0U);
    CHECK(Com_TriggerIPduTransmit(COM_TX_PDU_EVENT) == E_OK);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 1U);
    expect_frame(0U, (const unsigned char[]){ 0x00U, 0x01U, 0x02U, 0x00U, 0x41U, 0x48U, 0x00U, 0x00U });
}

TEST_CASE(update_bit_is_set_until_the_next_transmission)
{
    unsigned char image[8];
    boolean headlight = 1U;

    setup();
    image_of(COM_TX_PDU_CYCLIC, image);
    CHECK(image[4] == 0x00U);
    CHECK(Com_SendSignal(COM_SIG_HEADLIGHT, &headlight) == E_OK);
    image_of(COM_TX_PDU_CYCLIC, image);
    CHECK(image[4] == 0x90U);
    Com_IpduGroupStart(GROUP_CYCLIC, STD_TRUE);
    run_tx(1U);
    expect_frame(0U, (const unsigned char[]){ 0x00U, 0x00U, 0x00U, 0x00U, 0x90U, 0x00U, 0x00U, 0x00U });
    image_of(COM_TX_PDU_CYCLIC, image);
    CHECK(image[4] == 0x10U);
    run_tx(10U);
    expect_frame(1U, (const unsigned char[]){ 0x00U, 0x00U, 0x00U, 0x00U, 0x10U, 0x00U, 0x00U, 0x00U });
}

TEST_CASE(received_signals_are_unpacked_and_the_indication_is_called)
{
    uint8 door = 0U;
    sint16 wheel = 0;
    boolean brake = 0U;
    uint8 pedal = 0U;
    float32 pressure = 0.0F;

    setup();
    inject_status((const unsigned char[]){ 0x2AU, 0xFEU, 0xFFU, 0x81U, 0x00U, 0x00U, 0x00U, 0x00U });
    CHECK(Com_ReceiveSignal(COM_SIG_DOOR, &door) == E_OK);
    CHECK(door == 0x2AU);
    CHECK(Com_ReceiveSignal(COM_SIG_WHEEL_SPEED, &wheel) == E_OK);
    CHECK(wheel == -2);
    CHECK(Com_ReceiveSignal(COM_SIG_BRAKE, &brake) == E_OK);
    CHECK(brake == 1U);

    /* The update bit of the brake is clear: the frame changes the door only. */
    inject_status((const unsigned char[]){ 0x2BU, 0xFEU, 0xFFU, 0x80U, 0x00U, 0x00U, 0x00U, 0x00U });
    CHECK(Com_ReceiveSignal(COM_SIG_DOOR, &door) == E_OK);
    CHECK(door == 0x2BU);
    CHECK(Com_ReceiveSignal(COM_SIG_BRAKE, &brake) == E_OK);
    CHECK(brake == 1U);

    /* Big endian receive signals and the indication of the measurement I-PDU. */
    CHECK(Com_MeasurementIndicationCount == 0U);
    Can_Host_InjectRx(CANIF_CONTROLLER_CANC, HRH_MEASUREMENT, CAN_ID_MEASUREMENT,
                      (const unsigned char[]){ 0x40U, 0x00U, 0x00U, 0x00U, 0x41U, 0x48U, 0x00U, 0x00U }, 8U);
    CHECK(Com_MeasurementIndicationCount == 1U);
    CHECK(Com_ReceiveSignal(COM_SIG_PEDAL, &pedal) == E_OK);
    CHECK(pedal == 0x40U);
    CHECK(Com_ReceiveSignal(COM_SIG_PRESSURE, &pressure) == E_OK);
    CHECK(pressure == 12.5F);
    expect_no_error();
}

TEST_CASE(timeout_sets_the_invalidation_value_and_notifies)
{
    sint16 wheel = 0;
    boolean brake = 0U;

    setup();
    run_rx(5U);
    CHECK(Timeouts[COM_SIG_WHEEL_SPEED] == 0U);
    inject_status((const unsigned char[]){ 0x00U, 0xFEU, 0xFFU, 0x81U, 0x00U, 0x00U, 0x00U, 0x00U });
    run_rx(4U);
    CHECK(Timeouts[COM_SIG_WHEEL_SPEED] == 0U);
    CHECK(Timeouts[COM_SIG_BRAKE] == 1U);
    CHECK(Invalidations[COM_SIG_BRAKE] == 0U);
    CHECK(Com_ReceiveSignal(COM_SIG_BRAKE, &brake) == E_OK);
    CHECK(brake == 1U);
    run_rx(1U);
    CHECK(Timeouts[COM_SIG_WHEEL_SPEED] == 1U);
    CHECK(Invalidations[COM_SIG_WHEEL_SPEED] == 1U);
    CHECK(Com_ReceiveSignal(COM_SIG_WHEEL_SPEED, &wheel) == E_OK);
    CHECK(wheel == -1);
    /* The notification comes once per reception. */
    run_rx(10U);
    CHECK(Timeouts[COM_SIG_WHEEL_SPEED] == 1U);
    /* A new reception restarts the timeout. */
    inject_status((const unsigned char[]){ 0x00U, 0xFEU, 0xFFU, 0x81U, 0x00U, 0x00U, 0x00U, 0x00U });
    CHECK(Com_ReceiveSignal(COM_SIG_WHEEL_SPEED, &wheel) == E_OK);
    CHECK(wheel == -2);
    run_rx(5U);
    CHECK(Timeouts[COM_SIG_WHEEL_SPEED] == 2U);
}

TEST_CASE(services_report_their_development_errors)
{
    uint8 value = 1U;
    unsigned char image[8];
    PduInfoType info;
    Com_ConfigType broken;

    info.SduDataPtr = image;
    info.SduLength = 8U;
    Com_DeInit();
    Det_Clear();
    CHECK(Com_SendSignal(COM_SIG_SPEED, &value) == E_NOT_OK);
    expect_error(0x04U, COM_E_UNINIT);
    CHECK(Com_ReceiveSignal(COM_SIG_DOOR, &value) == E_NOT_OK);
    expect_error(0x05U, COM_E_UNINIT);
    CHECK(Com_TriggerIPduTransmit(COM_TX_PDU_CYCLIC) == E_NOT_OK);
    expect_error(0x06U, COM_E_UNINIT);
    CHECK(Com_TriggerTransmit(COM_TX_PDU_CYCLIC, &info) == E_NOT_OK);
    expect_error(0x07U, COM_E_UNINIT);
    Com_MainFunctionTx();
    expect_error(0x0AU, COM_E_UNINIT);
    Com_MainFunctionRx();
    expect_error(0x0BU, COM_E_UNINIT);

    Com_Init(NULL_PTR);
    expect_error(0x01U, COM_E_PARAM_POINTER);
    (void)memcpy(&broken, &Com_Configuration, sizeof(broken));
    broken.TxIPduCount = 0U;
    broken.TxIPdus = NULL_PTR;
    broken.SignalCount = 13U;
    Com_Init(&broken);
    expect_error(0x01U, COM_E_PARAM);
    broken = Com_Configuration;
    Com_Init(&broken);

    CHECK(Com_SendSignal(99U, &value) == E_NOT_OK);
    expect_error(0x04U, COM_E_PARAM);
    CHECK(Com_SendSignal(COM_SIG_SPEED, NULL_PTR) == E_NOT_OK);
    expect_error(0x04U, COM_E_PARAM_POINTER);
    CHECK(Com_ReceiveSignal(99U, &value) == E_NOT_OK);
    expect_error(0x05U, COM_E_PARAM);
    CHECK(Com_ReceiveSignal(COM_SIG_DOOR, NULL_PTR) == E_NOT_OK);
    expect_error(0x05U, COM_E_PARAM_POINTER);
    CHECK(Com_TriggerIPduTransmit(99U) == E_NOT_OK);
    expect_error(0x06U, COM_E_PARAM);
    CHECK(Com_TriggerTransmit(99U, &info) == E_NOT_OK);
    expect_error(0x07U, COM_E_PARAM);
    info.SduDataPtr = image;
    info.SduLength = 3U;
    CHECK(Com_TriggerTransmit(COM_TX_PDU_CYCLIC, &info) == E_NOT_OK);
    expect_error(0x07U, COM_E_PARAM_POINTER);
    Com_RxIndication(COM_RX_PDU_STATUS, NULL_PTR);
    expect_error(0x08U, COM_E_PARAM_POINTER);
    Com_RxIndication(99U, &info);
    expect_error(0x08U, COM_E_PARAM);
    Com_TxConfirmation(99U, E_OK);
    expect_error(0x09U, COM_E_PARAM);
    Com_DeInit();
    CHECK(Com_SendSignal(COM_SIG_SPEED, &value) == E_NOT_OK);
    expect_error(0x04U, COM_E_UNINIT);
}

TEST_CASE(refused_transmission_is_counted_not_reported)
{
    uint8 gear = 7U;

    setup();
    Com_IpduGroupStart(GROUP_EVENT, STD_TRUE);
    CHECK(Com_SendSignal(COM_SIG_GEAR, &gear) == E_OK);
    Can_Host_RejectWrite(1);
    Com_MainFunctionTx();
    Can_Host_Process();
    Can_Host_RejectWrite(0);
    CHECK(Can_Host_FrameCount() == 0U);
    /* The refused trigger stays pending; the minimum delay of three ticks then applies. */
    run_tx(2U);
    CHECK(Can_Host_FrameCount() == 0U);
    run_tx(1U);
    CHECK(Can_Host_FrameCount() == 1U);
}

TEST_LIST(Com, TEST_ENTRY(init_packs_the_initial_values),
              TEST_ENTRY(little_endian_signals_are_packed_bit_by_bit),
              TEST_ENTRY(big_endian_signals_are_packed_like_the_dbc),
              TEST_ENTRY(periodic_ipdu_sends_every_period_after_the_group_starts),
              TEST_ENTRY(group_stop_ends_the_periodic_transmission),
              TEST_ENTRY(direct_ipdu_sends_on_trigger_and_repeats_after_the_minimum_delay),
              TEST_ENTRY(trigger_without_repetition_sends_once),
              TEST_ENTRY(pending_signal_does_not_start_a_transmission),
              TEST_ENTRY(update_bit_is_set_until_the_next_transmission),
              TEST_ENTRY(received_signals_are_unpacked_and_the_indication_is_called),
              TEST_ENTRY(timeout_sets_the_invalidation_value_and_notifies),
              TEST_ENTRY(services_report_their_development_errors),
              TEST_ENTRY(refused_transmission_is_counted_not_reported));
