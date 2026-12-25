/**
 * @file Com_Cfg.c
 * @module Com_Cfg
 * @brief Configuration of the communication module of the host tests.
 * @description
 *   Two transmit I-PDUs and two receive I-PDUs of eight bytes each carry
 *   thirteen signals. The cyclic I-PDU (group 0) is sent every ten ticks
 *   and holds little endian signals: a byte, a two byte value across a
 *   byte boundary, a twelve bit signed value and a boolean with an update
 *   bit. The event I-PDU (group 1) is sent on trigger with one repetition
 *   and holds big endian signals: a byte, a two byte value, a float and
 *   a byte whose change sends the I-PDU once without repetition. The
 *   receive I-PDUs mirror the layout; one signal times out with an
 *   invalidation value, one carries an update bit and a timeout.
 *
 *   The file is written by hand: the casting schema of Com does not exist
 *   yet, and tools/joint-build.rkt keeps the files casting does not
 *   generate.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#include "Std_Types.h"
#include "Com_Types.h"

/** Number of receptions of the measurement I-PDU. */
uint8 Com_MeasurementIndicationCount = 0U;

/** Called after every reception of the measurement I-PDU; the test reads the counter. */
static void Com_MeasurementIndication(PduIdType ComRxPduId)
{
    (void)ComRxPduId;
    Com_MeasurementIndicationCount++;
}

/** Cyclic transmit I-PDU, group 0. */
#define CYCLIC_PERIOD    (10U)
#define CYCLIC_LENGTH    (8U)

static const Com_TxIPduConfigType ComTxIPdus[2] =
{
    {
        COM_TX_PDU_CYCLIC,              /* PduId */
        CYCLIC_LENGTH,                  /* Length */
        0U,                             /* Group */
        COM_TX_MODE_PERIODIC,           /* TxMode */
        CYCLIC_PERIOD,                  /* Period */
        0U,                             /* RepetitionPeriod */
        0U,                             /* Repetitions */
        0U,                             /* MinimumDelay */
        STD_FALSE                       /* UnusedAreasDefault */
    },
    {
        COM_TX_PDU_EVENT,               /* PduId */
        CYCLIC_LENGTH,                  /* Length */
        1U,                             /* Group */
        COM_TX_MODE_DIRECT,             /* TxMode */
        0U,                             /* Period */
        2U,                             /* RepetitionPeriod */
        1U,                             /* Repetitions */
        3U,                             /* MinimumDelay */
        STD_FALSE                       /* UnusedAreasDefault */
    }
};

/** Receive I-PDUs. */
static const Com_RxIPduConfigType ComRxIPdus[2] =
{
    {
        COM_RX_PDU_STATUS,              /* PduId */
        CYCLIC_LENGTH,                  /* Length */
        NULL_PTR                        /* Indication */
    },
    {
        COM_RX_PDU_MEASUREMENT,         /* PduId */
        CYCLIC_LENGTH,                  /* Length */
        Com_MeasurementIndication       /* Indication */
    }
};

/** Signals; the order is the one of the COM_SIG_* identifiers of Com_Cfg.h. */
static const Com_SignalConfigType ComSignals[13] =
{
    /* Tx, cyclic, little endian. */
    { COM_TX, 0U, 0U,   8U,  COM_UINT8,  COM_LITTLE_ENDIAN, COM_NO_UPDATE_BIT, COM_PENDING,                        0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_SPEED */
    { COM_TX, 0U, 8U,   16U, COM_UINT16, COM_LITTLE_ENDIAN, COM_NO_UPDATE_BIT, COM_PENDING,                        0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_DISTANCE */
    { COM_TX, 0U, 24U,  12U, COM_SINT16, COM_LITTLE_ENDIAN, COM_NO_UPDATE_BIT, COM_PENDING,                        0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_TEMPERATURE */
    { COM_TX, 0U, 36U,  1U,  COM_BOOLEAN, COM_LITTLE_ENDIAN, 39U,               COM_TRIGGERED_ON_CHANGE,           0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_HEADLIGHT */
    /* Tx, event, big endian. */
    { COM_TX, 1U, 7U,   8U,  COM_UINT8,  COM_BIG_ENDIAN,    COM_NO_UPDATE_BIT, COM_TRIGGERED,                     0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_GEAR */
    { COM_TX, 1U, 15U,  16U, COM_UINT16, COM_BIG_ENDIAN,    COM_NO_UPDATE_BIT, COM_PENDING,                       0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_ENGINE_SPEED */
    { COM_TX, 1U, 39U,  32U, COM_FLOAT32, COM_BIG_ENDIAN,   COM_NO_UPDATE_BIT, COM_PENDING,                       0U, STD_FALSE, 12.5,   0.0 },  /* COM_SIG_VOLTAGE */
    { COM_TX, 1U, 31U,  8U,  COM_UINT8,  COM_BIG_ENDIAN,    COM_NO_UPDATE_BIT, COM_TRIGGERED_WITHOUT_REPETITION,  0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_FAN */
    /* Rx, status I-PDU, little endian. */
    { COM_RX, 0U, 0U,   8U,  COM_UINT8,  COM_LITTLE_ENDIAN, COM_NO_UPDATE_BIT, COM_NONE,                          0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_DOOR */
    { COM_RX, 0U, 8U,   16U, COM_SINT16, COM_LITTLE_ENDIAN, COM_NO_UPDATE_BIT, COM_NONE,                          5U, STD_TRUE,  0.0,   -1.0 },  /* COM_SIG_WHEEL_SPEED */
    { COM_RX, 0U, 31U,  1U,  COM_BOOLEAN, COM_LITTLE_ENDIAN, 24U,               COM_NONE,                          3U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_BRAKE */
    /* Rx, measurement I-PDU, big endian. */
    { COM_RX, 1U, 7U,   8U,  COM_UINT8,  COM_BIG_ENDIAN,    COM_NO_UPDATE_BIT, COM_NONE,                          0U, STD_FALSE, 0.0,    0.0 },  /* COM_SIG_PEDAL */
    { COM_RX, 1U, 39U,  32U, COM_FLOAT32, COM_BIG_ENDIAN,   COM_NO_UPDATE_BIT, COM_NONE,                          0U, STD_FALSE, 0.0,    0.0 }   /* COM_SIG_PRESSURE */
};

/** Configuration handed to Com_Init. */
const Com_ConfigType Com_Configuration =
{
    2U,                              /* TxIPduCount */
    2U,                              /* RxIPduCount */
    13U,                             /* SignalCount */
    2U,                              /* GroupCount */
    ComTxIPdus,                      /* TxIPdus */
    ComRxIPdus,                      /* RxIPdus */
    ComSignals                       /* Signals */
};
