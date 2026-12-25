/**
 * @file Com_Cfg.h
 * @module Com_Cfg
 * @brief Preprocessor configuration of the communication module.
 * @description
 *   The project provides this header. The values below are the ones of the
 *   test configuration: four transmit and four receive I-PDUs of at most
 *   eight bytes, sixteen signals and four I-PDU groups. One tick of the
 *   main functions is one millisecond.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef COM_CFG_H
#define COM_CFG_H

/** Development error detection: the services report to the Det. */
#define COM_DEV_ERROR_DETECT         (STD_ON)

/** Longest transmit and receive I-PDU lists. */
#define COM_TX_PDU_MAX               (4U)
#define COM_RX_PDU_MAX               (4U)

/** Longest signal table. */
#define COM_SIGNAL_MAX               (16U)

/** Number of I-PDU groups the configuration may name; the group vector has this many bits. */
#define COM_GROUP_MAX                (4U)

/** Longest I-PDU image in bytes. */
#define COM_PDU_LENGTH_MAX           (8U)

/** Identifiers of the transmit I-PDUs towards the PduR. */
#define COM_TX_PDU_CYCLIC             (10U)
#define COM_TX_PDU_EVENT             (11U)

/** Identifiers of the receive I-PDUs towards the PduR. */
#define COM_RX_PDU_STATUS             (20U)
#define COM_RX_PDU_MEASUREMENT        (21U)

/** Indices of the signals in the signal table of Com_Cfg.c. */
#define COM_SIG_SPEED                (0U)   /* Tx, cyclic, UINT8 little endian. */
#define COM_SIG_DISTANCE             (1U)   /* Tx, cyclic, UINT16 little endian across two bytes. */
#define COM_SIG_TEMPERATURE          (2U)   /* Tx, cyclic, SINT16 of 12 bits little endian. */
#define COM_SIG_HEADLIGHT            (3U)   /* Tx, cyclic, BOOLEAN with an update bit. */
#define COM_SIG_GEAR                 (4U)   /* Tx, event, UINT8 big endian. */
#define COM_SIG_ENGINE_SPEED         (5U)   /* Tx, event, UINT16 big endian. */
#define COM_SIG_VOLTAGE              (6U)   /* Tx, event, FLOAT32 big endian. */
#define COM_SIG_FAN                  (7U)   /* Tx, event, UINT8 big endian, one transmission without repetition. */
#define COM_SIG_DOOR                (8U)   /* Rx, status, UINT8 little endian. */
#define COM_SIG_WHEEL_SPEED         (9U)   /* Rx, status, SINT16 little endian with timeout and invalidation value. */
#define COM_SIG_BRAKE               (10U)  /* Rx, status, BOOLEAN with an update bit and a timeout. */
#define COM_SIG_PEDAL               (11U)  /* Rx, measurement, UINT8 big endian. */
#define COM_SIG_PRESSURE            (12U)  /* Rx, measurement, FLOAT32 big endian. */

#endif /* COM_CFG_H */
