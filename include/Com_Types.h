/**
 * @file Com_Types.h
 * @module Com_Types
 * @brief Types of the communication module: signals, I-PDUs, groups and the configuration.
 * @description
 *   The configuration follows the parameters of AUTOSAR SWS Com: a signal
 *   is described by its direction, its I-PDU, its start bit in the DBC
 *   numbering (least significant bit for little endian, most significant
 *   bit for big endian), its bit length, its type, its endianness, an
 *   optional update bit, its transfer property, its timeout and its
 *   invalidation value. A transmit I-PDU carries a mode (none, periodic,
 *   direct or mixed), the period, the repetition and the minimum delay; a
 *   receive I-PDU carries an optional indication callback.
 * @srs SRS_Com_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef COM_TYPES_H
#define COM_TYPES_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "Com_Cfg.h"

#define COM_MODULE_ID                 (0x0012U)
#define COM_INSTANCE_ID               (0x00U)

/** Development errors of the module. */
#define COM_E_UNINIT                  (0x01U)  /* Service called before Com_Init. */
#define COM_E_PARAM                   (0x02U)  /* Identifier or value out of range. */
#define COM_E_PARAM_POINTER           (0x03U)  /* NULL pointer where data is required. */

/** Returned when the signal or I-PDU cannot be served in the current state. */
#define COM_SERVICE_NOT_AVAILABLE     ((Std_ReturnType)0x3FU)

/** Identifier of a signal: its index in the signal table of the configuration. */
typedef uint16 Com_SignalIdType;

/** Bit vector of I-PDU groups; bit n selects the group with the index n. */
typedef uint32 Com_IPduGroupVectorType;

/** Types of a signal; the order is the one of AUTOSAR. */
typedef enum
{
    COM_BOOLEAN = 0,
    COM_FLOAT32,
    COM_FLOAT64,
    COM_UINT8,
    COM_UINT16,
    COM_UINT32,
    COM_SINT8,
    COM_SINT16,
    COM_SINT32
} Com_SignalDataTypeType;

/** Byte order of a signal; opaque is reserved for arrays and not used here. */
typedef enum
{
    COM_LITTLE_ENDIAN = 0,
    COM_BIG_ENDIAN,
    COM_OPAQUE
} Com_SignalEndiannessType;

/** Direction of a signal. */
typedef enum
{
    COM_TX = 0,
    COM_RX
} Com_SignalDirectionType;

/** How a transmit signal influences its I-PDU. */
typedef enum
{
    COM_TRIGGERED = 0,              /* Starts a direct transmission of the I-PDU. */
    COM_TRIGGERED_WITHOUT_REPETITION, /* Starts one transmission, no repetitions. */
    COM_TRIGGERED_ON_CHANGE,        /* Starts a direct transmission when the value changes. */
    COM_PENDING,                    /* Sent with the next transmission of the I-PDU. */
    COM_NONE                        /* Never starts a transmission. */
} Com_TransferPropertyType;

/** Transmission mode of a transmit I-PDU. */
typedef enum
{
    COM_TX_MODE_NONE = 0,           /* Only on Com_TriggerIPduTransmit. */
    COM_TX_MODE_PERIODIC,           /* Every period. */
    COM_TX_MODE_DIRECT,             /* On trigger, then the repetitions. */
    COM_TX_MODE_MIXED               /* Periodic and on trigger. */
} Com_TxModeModeType;

/** One signal of the configuration. */
typedef struct
{
    Com_SignalDirectionType Direction;   /* Transmit or receive. */
    uint8 IPdu;                          /* Index in the transmit or receive I-PDU table. */
    uint16 BitPosition;                  /* Start bit in DBC numbering. */
    uint8 BitLength;                     /* Length in bits, at most the width of the type. */
    Com_SignalDataTypeType Type;         /* Type of the value. */
    Com_SignalEndiannessType Endianness; /* Byte order of the signal. */
    uint8 UpdateBitPosition;             /* Bit position of the update bit, COM_NO_UPDATE_BIT when none. */
    Com_TransferPropertyType TransferProperty; /* Meaning for the transmission (transmit signals). */
    uint16 Timeout;                      /* Receive: ticks of Com_MainFunctionRx before the timeout, 0 disables it. */
    boolean HasInvalidationValue;        /* Receive: the invalidation value is used when the signal times out. */
    float64 InitValue;                   /* Value after Com_Init. */
    float64 InvalidationValue;           /* Receive: value set on timeout when HasInvalidationValue is set. */
} Com_SignalConfigType;

/** Position of the update bit when a signal has none. */
#define COM_NO_UPDATE_BIT            (0xFFU)

/** One transmit I-PDU of the configuration. */
typedef struct
{
    PduIdType PduId;                     /* Identifier towards PduR. */
    uint8 Length;                        /* Length of the I-PDU in bytes. */
    uint8 Group;                         /* Index of the I-PDU group, 0 to COM_GROUP_MAX minus 1. */
    Com_TxModeModeType TxMode;           /* Transmission mode. */
    uint16 Period;                       /* Ticks of Com_MainFunctionTx between two periodic transmissions. */
    uint16 RepetitionPeriod;             /* Ticks between the first direct transmission and its repetitions. */
    uint8 Repetitions;                   /* Repetitions after the first direct transmission. */
    uint16 MinimumDelay;                 /* Ticks between two transmissions of the I-PDU, 0 disables it. */
    boolean UnusedAreasDefault;          /* Fill the bits no signal uses with one instead of zero. */
} Com_TxIPduConfigType;

/** Callback of a received I-PDU; called after every signal of the I-PDU was updated. */
typedef void (* Com_RxIndicationType)(PduIdType ComRxPduId);

/** One receive I-PDU of the configuration. */
typedef struct
{
    PduIdType PduId;                     /* Identifier towards PduR. */
    uint8 Length;                        /* Length of the I-PDU in bytes. */
    Com_RxIndicationType Indication;     /* Reception event, may be NULL_PTR. */
} Com_RxIPduConfigType;

/** Configuration of the module, generated by casting. */
typedef struct
{
    uint8 TxIPduCount;                   /* Number of entries in TxIPdus. */
    uint8 RxIPduCount;                   /* Number of entries in RxIPdus. */
    uint16 SignalCount;                  /* Number of entries in Signals. */
    uint8 GroupCount;                    /* Number of I-PDU groups; the groups are identified by their index. */
    const Com_TxIPduConfigType * TxIPdus;
    const Com_RxIPduConfigType * RxIPdus;
    const Com_SignalConfigType * Signals;
} Com_ConfigType;

/** Value of a signal in the RAM of the module. */
typedef union
{
    boolean B;
    float32 F32;
    float64 F64;
    uint8 U8;
    uint16 U16;
    uint32 U32;
    sint8 S8;
    sint16 S16;
    sint32 S32;
} Com_SignalValueType;

#endif /* COM_TYPES_H */
