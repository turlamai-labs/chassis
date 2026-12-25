/**
 * @file ComStack_Types.h
 * @module ComStack
 * @brief Types shared by the communication stack modules.
 * @description
 *   Identifiers, lengths, buffer request results and retry information of
 *   the communication stack. The names and the semantics follow the
 *   AUTOSAR SWS so that a module of this stack can be replaced by, or
 *   replace, a module of a commercial AUTOSAR stack without changes in
 *   the modules above or below it.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef COMSTACK_TYPES_H
#define COMSTACK_TYPES_H

#include "Std_Types.h"

/** Identifier of an SDU in the routing tables. */
typedef uint16 PduIdType;

/** Length of an SDU in bytes. */
typedef uint32 PduLengthType;

/**
 * @brief Result of a request for buffer space from an upper layer.
 */
typedef enum
{
    BUFREQ_OK = 0,      /* Data copied, buffer still has room. */
    BUFREQ_BUSY,        /* Data copied, buffer is now full. */
    BUFREQ_OVFL,        /* Data does not fit into the buffer at all. */
    BUFREQ_NOT_OK       /* The upper layer cannot receive at all. */
} BufReq_ReturnType;

/**
 * @brief Retry information exchanged between transport and upper layer.
 */
typedef enum
{
    TP_DATACONF = 0,    /* All data of the request has been confirmed. */
    TP_NORETRY,         /* No retry of the copy is needed. */
    TP_CONFPENDING      /* A confirmation is still pending. */
} RetryType;

/**
 * @brief Transport protocol parameter that can be changed at run time.
 */
typedef enum
{
    TP_STMIN = 0,
    TP_BS
} TPParameterType;

/**
 * @brief Description of one SDU: its data and its length.
 */
typedef struct
{
    uint8 * SduDataPtr;
    PduLengthType SduLength;
} PduInfoType;

#endif /* COMSTACK_TYPES_H */
