/**
 * @file Can_GeneralTypes.h
 * @module Can
 * @brief Types of the CAN driver interface shared with the CAN interface.
 * @description
 *   Controller identifiers, hardware handles, CAN identifiers, controller
 *   states and the frame structure exchanged with the CAN interface. The
 *   names follow the AUTOSAR SWS Can so that the driver of a project can
 *   be replaced without changes in CanIf.
 *
 *   A hardware receive handle (HRH) stands for one hardware receive
 *   object of a controller, a hardware transmit handle (HTH) for one
 *   hardware transmit object. CanIf maps every PDU it knows to one of
 *   each; the driver itself knows nothing about PDUs.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CAN_GENERAL_TYPES_H
#define CAN_GENERAL_TYPES_H

#include "Std_Types.h"
#include "ComStack_Types.h"

/** Identifier of a CAN controller of the ECU. Index into the controller list of the configuration. */
typedef uint8 CanControllerIdType;

/** Handle of one hardware receive object (HRH) or transmit object (HTH). */
typedef uint8 Can_HwHandleType;

/** CAN identifier. Bits 0 to 28 carry the identifier; the flags below mark an extended or a remote frame. */
typedef uint32 Can_IdType;

/** The identifier is a 29-bit extended identifier. */
#define CAN_ID_EXTENDED              (0x20000000UL)
/** The frame is a remote frame (RTR). */
#define CAN_ID_RTR                   (0x40000000UL)
/** Mask of the identifier bits of a Can_IdType. */
#define CAN_ID_MASK                  (0x1FFFFFFFUL)

/**
 * @brief State of the whole CAN driver module.
 */
typedef enum
{
    CAN_UNINIT = 0,      /* Can_Init has not been called. */
    CAN_READY            /* Controllers are configured and wait for Can_SetControllerMode. */
} Can_StateType;

/**
 * @brief Operating mode of one CAN controller.
 */
typedef enum
{
    CAN_CS_UNINIT = 0,   /* Not initialized. */
    CAN_CS_STOPPED,      /* Initialized, not taking part in bus communication. */
    CAN_CS_STARTED,      /* Taking part in bus communication. */
    CAN_CS_SLEEP         /* Sleep mode; left with a wakeup event. */
} Can_ControllerStateType;

/**
 * @brief Error state of one CAN controller as defined by ISO 11898-1 (error active, error passive, bus off).
 */
typedef enum
{
    CAN_ERRORSTATE_ACTIVE = 0,
    CAN_ERRORSTATE_PASSIVE,
    CAN_ERRORSTATE_BUSOFF
} Can_ErrorStateType;

/**
 * @brief Result of a write request to a controller.
 */
typedef enum
{
    CAN_OK = 0,          /* The frame was copied into the transmit queue. */
    CAN_NOT_OK,          /* The controller did not accept the frame. */
    CAN_BUSY             /* The transmit queue is full; the caller repeats later. */
} Can_ReturnType;

/**
 * @brief Receive information of a frame handed to the CAN interface.
 */
typedef struct
{
    CanControllerIdType ControllerId; /* Controller that received the frame. */
    Can_HwHandleType Hrh;              /* Hardware receive handle the frame arrived on. */
    Can_IdType CanId;                  /* CAN identifier with its flags. */
} Can_HwType;

/**
 * @brief One CAN frame: the PDU identifier, the data and its length.
 */
typedef struct
{
    PduIdType swPduHandle; /* Identifier the CAN interface handed to Can_Write; given back on confirmation. */
    uint8 length;          /* Number of data bytes, 0 to 64. */
    uint8 * sdu;           /* Data. Not NULL_PTR. */
} Can_PduType;

#endif /* CAN_GENERAL_TYPES_H */
