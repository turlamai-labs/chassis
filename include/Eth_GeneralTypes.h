/**
 * @file Eth_GeneralTypes.h
 * @module Eth
 * @brief Platform-independent types of the Ethernet driver interface.
 * @description
 *   Buffer indexes, EtherTypes, controller modes and the other types the
 *   Ethernet driver, the Ethernet interface and their users exchange.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef ETH_GENERAL_TYPES_H
#define ETH_GENERAL_TYPES_H

#include "Std_Types.h"

/** Index of a transmit buffer of a controller; ETH_INVALID_BUFIDX when there is none. */
typedef uint8 Eth_BufIdxType;
#define ETH_INVALID_BUFIDX             (0xFFU)

/** EtherType of a frame, network byte order value in host order. */
typedef uint16 Eth_FrameType;

/** One byte of a frame. */
typedef uint8 Eth_DataType;

/** Length of an Ethernet physical address. */
#define ETH_PHYS_ADDR_LEN              (6U)

/** EtherTypes of the frame families the stack handles. */
#define ETH_FRAME_TYPE_IPV4            (0x0800U)
#define ETH_FRAME_TYPE_ARP             (0x0806U)
#define ETH_FRAME_TYPE_VLAN             (0x8100U)
#define ETH_FRAME_TYPE_IPV6            (0x86DDU)

/**
 * @brief Operating mode of an Ethernet controller.
 */
typedef enum
{
    ETH_MODE_DOWN = 0,   /* Controller does not send or receive. */
    ETH_MODE_ACTIVE      /* Controller sends and receives. */
} Eth_ModeType;

/**
 * @brief Duplex mode of the link of a controller.
 */
typedef enum
{
    ETH_HALF_DUPLEX = 0,
    ETH_FULL_DUPLEX
} Eth_DuplexModeType;

/**
 * @brief Speed of the link of a controller.
 */
typedef enum
{
    ETH_SPEED_10MBIT = 0,
    ETH_SPEED_100MBIT,
    ETH_SPEED_1000MBIT
} Eth_BusSpeedType;

/**
 * @brief Media-independent interface mode of a controller.
 */
typedef enum
{
    ETH_MII_10MBIT_HALF_DUPLEX = 0,
    ETH_MII_10MBIT_FULL_DUPLEX,
    ETH_MII_100MBIT_HALF_DUPLEX,
    ETH_MII_100MBIT_FULL_DUPLEX
} Eth_MiiConfigType;

/**
 * @brief Position of the frame check sequence a transmit call expects.
 */
typedef enum
{
    ETH_CRC_INTERMEDIATE = 0,  /* The frame continues; the FCS is not appended. */
    ETH_CRC_END                /* The frame ends; the driver appends the FCS. */
} Eth_CrcModeType;

/**
 * @brief Action on the physical address filter of a controller.
 */
typedef enum
{
    ETH_ADD_TO_FILTER = 0,    /* Frames with the address are accepted. */
    ETH_REMOVE_FROM_FILTER    /* Frames with the address are not accepted any more. */
} Eth_FilterActionType;

#endif /* ETH_GENERAL_TYPES_H */
