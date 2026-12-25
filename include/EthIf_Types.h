/**
 * @file EthIf_Types.h
 * @module EthIf
 * @brief Configuration types of the Ethernet interface.
 * @description
 *   The configuration names every controller with the VLAN identifier its
 *   frames carry and its transmit state, and routes every EtherType the ECU
 *   handles to the user that receives its frames.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef ETHIF_TYPES_H
#define ETHIF_TYPES_H

#include "Std_Types.h"
#include "Eth_GeneralTypes.h"

/** Identifier of the module in development error reports. */
#define ETHIF_MODULE_ID               (0x002EU)

/** Controllers the interface can manage at most. */
#define ETHIF_MAX_CTRL_COUNT          (4U)

/** Transmit buffers of one controller the interface can keep the start address of. */
#define ETHIF_MAX_TX_BUFS             (16U)

/**
 * @brief Operating mode of a controller as seen by the Ethernet interface.
 */
typedef enum
{
    ETHIF_CS_UNINIT = 0,  /* EthIf_Init has not been called. */
    ETHIF_CS_DOWN,        /* Controller initialized, not communicating. */
    ETHIF_CS_ACTIVE       /* Controller communicating. */
} EthIf_ControllerModeType;

/**
 * @brief Transmit state of a controller as seen by the Ethernet interface.
 */
typedef enum
{
    ETHIF_TX_OFFLINE = 0, /* Frames of the users are dropped. */
    ETHIF_TX_ONLINE       /* Frames of the users are sent. */
} EthIf_TxModeStateType;

/**
 * @brief One controller the Ethernet interface manages.
 */
typedef struct
{
    uint8 EthIfCtrlIdx;                  /* Identifier of the controller, also used towards the driver. */
    uint16 EthIfCtrlVlanId;              /* VLAN identifier of the frames of the controller; 0 for untagged frames. */
    EthIf_TxModeStateType EthIfCtrlTxModeState; /* Transmit state after EthIf_Init. */
} EthIf_ControllerConfigType;

/**
 * @brief Hands a received frame of one EtherType to its user.
 * @param[in] CtrlIdx Identifier of the controller that received the frame.
 * @param[in] FrameType EtherType of the frame without a VLAN tag.
 * @param[in] DataPtr Frame bytes, destination address first.
 * @param[in] LenByte Length of the frame in bytes, without FCS.
 * @return void
 */
typedef void (* EthIf_RxIndicationFuncType)(uint8 CtrlIdx, Eth_FrameType FrameType, const Eth_DataType * DataPtr,
                                            uint16 LenByte);

/**
 * @brief Tells a user that a frame was sent.
 * @param[in] CtrlIdx Identifier of the controller that sent the frame.
 * @param[in] BufIdx Index of the transmit buffer of the frame.
 * @return void
 */
typedef void (* EthIf_TxConfirmationFuncType)(uint8 CtrlIdx, Eth_BufIdxType BufIdx);

/**
 * @brief One EtherType and the user that receives its frames.
 */
typedef struct
{
    Eth_FrameType EthIfFrameType;        /* EtherType of the frames. */
    EthIf_RxIndicationFuncType EthIfRxIndication; /* User of the frames. */
} EthIf_RxDispatchType;

/**
 * @brief Complete configuration of the Ethernet interface.
 */
typedef struct
{
    uint8 EthIfCtrlCount;                 /* Number of entries in EthIfCtrls. */
    uint8 EthIfRxDispatchCount;           /* Number of entries in EthIfRxDispatch. */
    const EthIf_ControllerConfigType * EthIfCtrls;
    const EthIf_RxDispatchType * EthIfRxDispatch;
    EthIf_TxConfirmationFuncType EthIfTxConfirmation; /* Called for every sent frame; NULL_PTR when no user needs it. */
} EthIf_ConfigType;

#endif /* ETHIF_TYPES_H */
