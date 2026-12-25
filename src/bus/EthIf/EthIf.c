/**
 * @file EthIf.c
 * @module EthIf
 * @brief Ethernet interface.
 * @description
 *   Keeps the operating mode and the transmit state of every controller,
 *   hands out transmit buffers with room for the VLAN tag of the
 *   controller, inserts the tag on transmit and removes it on reception,
 *   and routes received frames by their EtherType to the user the
 *   configuration names. The driver is called directly, the users through
 *   the callbacks of the configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define ETHIF_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Eth.h"
#include "EthIf.h"
#include "EthIf_Cfg.h"

#ifndef ETHIF_VLAN_SUPPORT
#define ETHIF_VLAN_SUPPORT STD_OFF
#endif

#ifndef ETHIF_DEV_ERROR_DETECT
#define ETHIF_DEV_ERROR_DETECT STD_OFF
#endif

/* Configuration in use. NULL_PTR while the module is not initialized. */
static const EthIf_ConfigType * EthIf_Config = NULL_PTR;

/* Mode of every controller as last requested or reported. */
static EthIf_ControllerModeType EthIf_Modes[ETHIF_MAX_CTRL_COUNT];

/* Transmit state of every controller. */
static EthIf_TxModeStateType EthIf_TxModes[ETHIF_MAX_CTRL_COUNT];

#if (ETHIF_VLAN_SUPPORT == STD_ON)
/* Start address of the buffer of the driver for every transmit buffer that
 * was handed out; the tag is inserted behind the addresses of the frame. */
static Eth_DataType * EthIf_TxBufBase[ETHIF_MAX_CTRL_COUNT][ETHIF_MAX_TX_BUFS];
#endif

/* Length of a VLAN tag: EtherType and the control information. */
#define ETHIF_VLAN_TAG_LEN            (4U)

/* ---------------------------------------------------------------- Helpers */

/**
 * @brief Report a development error when error detection is enabled.
 * @param[in] apiId Service identifier of the reporting service.
 * @param[in] errorId Development error code.
 * @return void
 */
static void EthIf_reportDetError(uint8 apiId, uint8 errorId)
{
#if (ETHIF_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)ETHIF_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Return the configuration row of one controller.
 * @param[in] CtrlIdx Identifier of the controller.
 * @return The row, or NULL_PTR when the controller is not configured.
 */
static const EthIf_ControllerConfigType * EthIf_findCtrl(uint8 CtrlIdx)
{
    const EthIf_ControllerConfigType * row = NULL_PTR;
    uint8 index;

    if ((EthIf_Config != NULL_PTR) && (CtrlIdx < EthIf_Config->EthIfCtrlCount))
    {
        for (index = 0U; index < EthIf_Config->EthIfCtrlCount; index++)
        {
            if (EthIf_Config->EthIfCtrls[index].EthIfCtrlIdx == CtrlIdx)
            {
                row = &EthIf_Config->EthIfCtrls[index];
            }
        }
    }
    return row;
}

/**
 * @brief Return the user of one EtherType.
 * @param[in] FrameType EtherType of a frame.
 * @return The callback of the user, or NULL_PTR when no user takes the frames.
 */
static EthIf_RxIndicationFuncType EthIf_findUser(Eth_FrameType FrameType)
{
    EthIf_RxIndicationFuncType user = NULL_PTR;
    uint8 index;

    for (index = 0U; index < EthIf_Config->EthIfRxDispatchCount; index++)
    {
        if (EthIf_Config->EthIfRxDispatch[index].EthIfFrameType == FrameType)
        {
            user = EthIf_Config->EthIfRxDispatch[index].EthIfRxIndication;
        }
    }
    return user;
}

/* --------------------------------------------------------------- Services */

/**
 * @brief Initialize the interface with the configuration.
 * @param[in] ConfigPtr Configuration of the ECU. Must not be NULL_PTR.
 * @return void
 */
void EthIf_Init(const EthIf_ConfigType * ConfigPtr)
{
    uint8 index;

    EthIf_Config = NULL_PTR;
    for (index = 0U; index < ETHIF_MAX_CTRL_COUNT; index++)
    {
        EthIf_Modes[index] = ETHIF_CS_UNINIT;
        EthIf_TxModes[index] = ETHIF_TX_OFFLINE;
    }
    if ((ConfigPtr == NULL_PTR) || (ConfigPtr->EthIfCtrlCount > ETHIF_MAX_CTRL_COUNT)
        || (ConfigPtr->EthIfCtrls == NULL_PTR))
    {
        EthIf_reportDetError(0x01U, ETHIF_E_PARAM_POINTER);
    }
    else
    {
        EthIf_Config = ConfigPtr;
        for (index = 0U; index < ConfigPtr->EthIfCtrlCount; index++)
        {
            const uint8 ctrl = ConfigPtr->EthIfCtrls[index].EthIfCtrlIdx;

            if (ctrl < ETHIF_MAX_CTRL_COUNT)
            {
                EthIf_Modes[ctrl] = ETHIF_CS_DOWN;
                EthIf_TxModes[ctrl] = ConfigPtr->EthIfCtrls[index].EthIfCtrlTxModeState;
            }
        }
    }
}

/**
 * @brief Change the operating mode of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] CtrlMode Requested mode.
 * @return E_OK when the controller changed into the requested mode, E_NOT_OK otherwise.
 */
Std_ReturnType EthIf_SetControllerMode(uint8 CtrlIdx, EthIf_ControllerModeType CtrlMode)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR))
    {
        EthIf_reportDetError(0x02U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_INVALID_CTRL));
    }
    else if (CtrlMode == ETHIF_CS_UNINIT)
    {
        EthIf_reportDetError(0x02U, ETHIF_E_INVALID_CTRL);
    }
    else
    {
        const Eth_ModeType driverMode = (CtrlMode == ETHIF_CS_ACTIVE) ? ETH_MODE_ACTIVE : ETH_MODE_DOWN;

        if (Eth_SetControllerMode(CtrlIdx, driverMode) == E_OK)
        {
            EthIf_Modes[CtrlIdx] = CtrlMode;
            result = E_OK;
        }
    }
    return result;
}

/**
 * @brief Read the operating mode of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] CtrlModePtr Mode of the controller. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_GetControllerMode(uint8 CtrlIdx, EthIf_ControllerModeType * CtrlModePtr)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR) || (CtrlModePtr == NULL_PTR))
    {
        EthIf_reportDetError(0x03U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_PARAM_POINTER));
    }
    else
    {
        *CtrlModePtr = EthIf_Modes[CtrlIdx];
        result = E_OK;
    }
    return result;
}

/**
 * @brief Set the transmit state of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] TxModeState Requested transmit state.
 * @return E_OK when the state was set, E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_SetTxModeState(uint8 CtrlIdx, EthIf_TxModeStateType TxModeState)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR))
    {
        EthIf_reportDetError(0x04U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_INVALID_CTRL));
    }
    else
    {
        EthIf_TxModes[CtrlIdx] = TxModeState;
        result = E_OK;
    }
    return result;
}

/**
 * @brief Read the duplex mode of the link of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] DuplexModePtr Duplex mode of the link. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_GetDuplexMode(uint8 CtrlIdx, Eth_DuplexModeType * DuplexModePtr)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR) || (DuplexModePtr == NULL_PTR))
    {
        EthIf_reportDetError(0x05U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_PARAM_POINTER));
    }
    else
    {
        result = Eth_GetDuplexMode(CtrlIdx, DuplexModePtr);
    }
    return result;
}

/**
 * @brief Read the speed of the link of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] BusSpeedPtr Speed of the link. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_GetBusSpeed(uint8 CtrlIdx, Eth_BusSpeedType * BusSpeedPtr)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR) || (BusSpeedPtr == NULL_PTR))
    {
        EthIf_reportDetError(0x06U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_PARAM_POINTER));
    }
    else
    {
        result = Eth_GetBusSpeed(CtrlIdx, BusSpeedPtr);
    }
    return result;
}

/**
 * @brief Read the physical address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes for the address. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_GetPhysAddr(uint8 CtrlIdx, uint8 * PhysAddrPtr)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR) || (PhysAddrPtr == NULL_PTR))
    {
        EthIf_reportDetError(0x07U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_PARAM_POINTER));
    }
    else
    {
        result = Eth_GetPhysAddr(CtrlIdx, PhysAddrPtr);
    }
    return result;
}

/**
 * @brief Set the physical address of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes with the address. Must not be NULL_PTR.
 * @return E_OK when the address was set, E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_SetPhysAddr(uint8 CtrlIdx, const uint8 * PhysAddrPtr)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR) || (PhysAddrPtr == NULL_PTR))
    {
        EthIf_reportDetError(0x08U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_PARAM_POINTER));
    }
    else
    {
        result = Eth_SetPhysAddr(CtrlIdx, PhysAddrPtr);
    }
    return result;
}

/**
 * @brief Add a physical address to or remove it from the filter of one controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] PhysAddrPtr ETH_PHYS_ADDR_LEN bytes with the address. Must not be NULL_PTR.
 * @param[in] FilterAction Whether the address is accepted afterwards.
 * @return E_OK when the filter was changed, E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_UpdatePhysAddrFilter(uint8 CtrlIdx, const uint8 * PhysAddrPtr,
                                           Eth_FilterActionType FilterAction)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR) || (PhysAddrPtr == NULL_PTR))
    {
        EthIf_reportDetError(0x09U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_PARAM_POINTER));
    }
    else
    {
        result = Eth_UpdatePhysAddrFilter(CtrlIdx, PhysAddrPtr, FilterAction);
    }
    return result;
}

/**
 * @brief Provide one transmit buffer of a controller.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[out] BufIdxPtr Index of the buffer. Must not be NULL_PTR.
 * @param[in,out] LenPtr Capacity of the buffer in bytes on exit. Must not be NULL_PTR.
 * @param[out] BufPtrPtr Start of the buffer. Must not be NULL_PTR.
 * @return BUFREQ_OK, BUFREQ_BUSY or BUFREQ_NOT_OK.
 */
BufReq_ReturnType EthIf_ProvideTxBuffer(uint8 CtrlIdx, Eth_BufIdxType * BufIdxPtr, uint16 * LenPtr,
                                     Eth_DataType ** BufPtrPtr)
{
    BufReq_ReturnType result = BUFREQ_NOT_OK;
    const EthIf_ControllerConfigType * row = EthIf_findCtrl(CtrlIdx);

    if ((EthIf_Config == NULL_PTR) || (row == NULL_PTR) || (BufIdxPtr == NULL_PTR) || (LenPtr == NULL_PTR)
        || (BufPtrPtr == NULL_PTR))
    {
        EthIf_reportDetError(0x10U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_PARAM_POINTER));
    }
    else if ((EthIf_Modes[CtrlIdx] != ETHIF_CS_ACTIVE) || (EthIf_TxModes[CtrlIdx] != ETHIF_TX_ONLINE))
    {
        EthIf_reportDetError(0x10U, ETHIF_E_INVALID_CTRL);
    }
    else
    {
        result = Eth_ProvideTxBuffer(CtrlIdx, BufIdxPtr, LenPtr, BufPtrPtr);
#if (ETHIF_VLAN_SUPPORT == STD_ON)
        if ((result == BUFREQ_OK) && (row->EthIfCtrlVlanId != 0U) && (*BufIdxPtr < ETHIF_MAX_TX_BUFS)
            && (*LenPtr >= ETHIF_VLAN_TAG_LEN))
        {
            EthIf_TxBufBase[CtrlIdx][*BufIdxPtr] = *BufPtrPtr;
            /* The tag goes behind the addresses: the frame moves four bytes. */
            *LenPtr = (uint16)(*LenPtr - ETHIF_VLAN_TAG_LEN);
        }
#endif
    }
    return result;
}

/**
 * @brief Queue a transmit buffer of a controller for sending.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] BufIdx Index of the buffer, as EthIf_ProvideTxBuffer returned it.
 * @param[in] FrameType EtherType of the frame without a VLAN tag.
 * @param[in] TxThreshold Whether the frame leaves with the next burst.
 * @param[in] LenByte Length of the frame in the buffer, without FCS.
 * @param[in] CrcMode Where the frame check sequence goes.
 * @return E_OK when the buffer was queued, E_NOT_OK otherwise.
 */
Std_ReturnType EthIf_Transmit(uint8 CtrlIdx, Eth_BufIdxType BufIdx, Eth_FrameType FrameType,
                              boolean TxThreshold, uint16 LenByte, Eth_CrcModeType CrcMode)
{
    Std_ReturnType result = E_NOT_OK;
    Eth_FrameType wireType = FrameType;
    const EthIf_ControllerConfigType * row = EthIf_findCtrl(CtrlIdx);

    if ((EthIf_Config == NULL_PTR) || (row == NULL_PTR))
    {
        EthIf_reportDetError(0x11U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_INVALID_CTRL));
    }
    else if (EthIf_Modes[CtrlIdx] != ETHIF_CS_ACTIVE)
    {
        EthIf_reportDetError(0x11U, ETHIF_E_INVALID_CTRL);
        (void)Eth_DropTxBuffer(CtrlIdx, BufIdx);
    }
    else if (EthIf_TxModes[CtrlIdx] != ETHIF_TX_ONLINE)
    {
        /* Offline: the frame is dropped and its buffer released. */
        (void)Eth_DropTxBuffer(CtrlIdx, BufIdx);
        result = E_OK;
    }
    else
    {
#if (ETHIF_VLAN_SUPPORT == STD_ON)
        if ((row->EthIfCtrlVlanId != 0U) && (FrameType != ETH_FRAME_TYPE_VLAN) && (BufIdx < ETHIF_MAX_TX_BUFS)
            && (EthIf_TxBufBase[CtrlIdx][BufIdx] != NULL_PTR))
        {
            Eth_DataType * frame = EthIf_TxBufBase[CtrlIdx][BufIdx];
            const uint16 header = (uint16)(2U * ETH_PHYS_ADDR_LEN);
            uint16 move;

            for (move = LenByte; move > header; move--)
            {
                frame[(uint16)(move + ETHIF_VLAN_TAG_LEN - 1U)] = frame[move - 1U];
            }
            frame[header] = (uint8)(ETH_FRAME_TYPE_VLAN >> 8);
            frame[header + 1U] = (uint8)(ETH_FRAME_TYPE_VLAN & 0x00FFU);
            frame[header + 2U] = 0U;
            frame[header + 3U] = (uint8)row->EthIfCtrlVlanId;
            LenByte = (uint16)(LenByte + ETHIF_VLAN_TAG_LEN);
            wireType = ETH_FRAME_TYPE_VLAN;
        }
#endif
        result = Eth_Transmit(CtrlIdx, BufIdx, wireType, TxThreshold, LenByte, CrcMode);
    }
    return result;
}

/**
 * @brief Release a transmit buffer that will not be sent.
 * @param[in] CtrlIdx Identifier of the controller. Range: 0 to EthIfCtrlCount minus one.
 * @param[in] BufIdx Index of the buffer, as EthIf_ProvideTxBuffer returned it.
 * @return E_OK when the buffer was released, E_NOT_OK after a development error.
 */
Std_ReturnType EthIf_DropTxBuffer(uint8 CtrlIdx, Eth_BufIdxType BufIdx)
{
    Std_ReturnType result = E_NOT_OK;

    if ((EthIf_Config == NULL_PTR) || (EthIf_findCtrl(CtrlIdx) == NULL_PTR))
    {
        EthIf_reportDetError(0x12U, (uint8)((EthIf_Config == NULL_PTR) ? ETHIF_E_UNINIT : ETHIF_E_INVALID_CTRL));
    }
    else
    {
        result = Eth_DropTxBuffer(CtrlIdx, BufIdx);
    }
    return result;
}

/**
 * @brief The driver confirms that it sent a frame.
 * @param[in] CtrlIdx Identifier of the controller that sent the frame.
 * @param[in] BufIdx Index of the transmit buffer of the frame.
 * @return void
 */
void EthIf_TxConfirmation(uint8 CtrlIdx, Eth_BufIdxType BufIdx)
{
    if ((EthIf_Config != NULL_PTR) && (EthIf_Config->EthIfTxConfirmation != NULL_PTR)
        && (EthIf_findCtrl(CtrlIdx) != NULL_PTR))
    {
        EthIf_Config->EthIfTxConfirmation(CtrlIdx, BufIdx);
    }
}

/**
 * @brief The driver hands over a frame it received.
 * @param[in] CtrlIdx Identifier of the controller that received the frame.
 * @param[in] FrameType EtherType of the frame as it arrived.
 * @param[in] IsTcAvailable Whether the frame carries a time synchronization message.
 * @param[in] DataPtr Frame bytes, destination address first; belongs to the driver.
 * @param[in] LenByte Length of the frame in bytes, without FCS.
 * @return void
 */
void EthIf_RxIndication(uint8 CtrlIdx, Eth_FrameType FrameType, boolean IsTcAvailable,
                        Eth_DataType * DataPtr, uint16 LenByte)
{
    Eth_FrameType userType = FrameType;
    Eth_DataType * userData = DataPtr;
    uint16 userLen = LenByte;
    const EthIf_ControllerConfigType * row = EthIf_findCtrl(CtrlIdx);

    (void)IsTcAvailable;
#if (ETHIF_VLAN_SUPPORT == STD_ON)
    if ((FrameType == ETH_FRAME_TYPE_VLAN) && (row != NULL_PTR) && (DataPtr != NULL_PTR))
    {
        /* The tag sits behind the destination and the source address. */
        const uint16 tag = (uint16)(2U * ETH_PHYS_ADDR_LEN);
        const uint16 vlanId = (uint16)(((uint16)DataPtr[tag + 2U] << 8) | (uint16)DataPtr[tag + 3U]);

        if ((LenByte >= (uint16)(tag + ETHIF_VLAN_TAG_LEN + 2U)) && (vlanId == row->EthIfCtrlVlanId))
        {
            /* The EtherType and the payload move over the tag; the buffer of
             * the driver is not needed any more after this indication. */
            uint16 move;
            for (move = tag; move < (uint16)(LenByte - ETHIF_VLAN_TAG_LEN); move++)
            {
                DataPtr[move] = DataPtr[move + ETHIF_VLAN_TAG_LEN];
            }
            userType = (Eth_FrameType)(((uint16)DataPtr[tag] << 8) | (uint16)DataPtr[tag + 1U]);
            userLen = (uint16)(LenByte - ETHIF_VLAN_TAG_LEN);
        }
        else
        {
            EthIf_reportDetError(0x14U, ETHIF_E_INVALID_VLAN);
            userType = 0U;
            userData = NULL_PTR;
            userLen = 0U;
        }
    }
#endif
    if ((row != NULL_PTR) && (userData != NULL_PTR) && (userLen >= (2U * ETH_PHYS_ADDR_LEN) + 2U))
    {
        EthIf_RxIndicationFuncType user = EthIf_findUser(userType);

        /* Frames of an EtherType without a user are dropped. */
        if (user != NULL_PTR)
        {
            user(CtrlIdx, userType, userData, userLen);
        }
    }
}

#define ETHIF_STOP_SEC_CODE
#include "MemMap.h"
