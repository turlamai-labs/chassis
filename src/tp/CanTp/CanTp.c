/**
 * @file CanTp.c
 * @module CanTp
 * @brief Services, transmission and timing of the CAN transport protocol.
 * @description
 *   Life cycle of the module, the transmission of single and multi-frame
 *   messages and the cyclic processing of timers.
 *
 *   A transmission starts with CanTp_Transmit, which pulls the first data
 *   from the upper layer and sends a single frame or a first frame. A
 *   multi-frame message continues when the receiver answers with a flow
 *   control frame: CanTp_MainFunction then sends one consecutive frame per
 *   separation time, block by block, until the message is complete.
 *
 *   Timers count calls of CanTp_MainFunction. Every frame handed to the
 *   CAN interface must be confirmed; TxTimer bounds the time the CAN
 *   interface may take for the confirmation (N_As) or, for a flow control
 *   frame, N_Ar. The upper layer callbacks and the CAN interface services
 *   are declared here rather than through their headers because the
 *   routing and the CAN interface are separate modules that may be
 *   replaced by other implementations with identical interfaces.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define CANTP_START_SEC_CODE
#include "MemMap.h"

#include "CanTp_Internal.h"
#include "Det.h"

/* Configuration in use. NULL_PTR while the module is not initialized. */
const CanTp_ConfigType * CanTp_Config = NULL_PTR;

/* Run-time state of every channel. */
CanTp_ChannelState CanTp_ChannelStates[CANTP_CHANNEL_COUNT];

/* Padded copies of frames are built here before they are handed over. */
static uint8 CanTp_FrameBuffer[CANTP_MAX_NPDU_LENGTH];

/* ---------------------------------------------------------------- Upper layer */

/**
 * @brief Ask the upper layer for a buffer for a newly received message.
 * @param[in] rxSdu Index of the receive N-SDU.
 * @param[in] length Total length of the message.
 * @param[out] availablePtr Buffer space the upper layer can provide. Not NULL_PTR.
 * @return Result of the upper layer: BUFREQ_OK, BUFREQ_BUSY, BUFREQ_OVFL
 *         or BUFREQ_NOT_OK.
 */
BufReq_ReturnType CanTp_startReception(PduIdType rxSdu, PduLengthType length, PduLengthType * availablePtr)
{
    PduInfoType info;

    info.SduDataPtr = NULL_PTR;
    info.SduLength = length;
    return PduR_CanTpStartOfReception(rxSdu, &info, TP_NORETRY, availablePtr);
}

/**
 * @brief Hand received data to the upper layer.
 * @param[in] rxSdu Index of the receive N-SDU.
 * @param[in] data Data to copy.
 * @param[in] length Number of bytes to copy.
 * @return E_OK when the data was accepted, E_NOT_OK otherwise.
 */
Std_ReturnType CanTp_pushRxData(PduIdType rxSdu, uint8 * data, PduLengthType length)
{
    PduInfoType info;
    RetryType retry;
    BufReq_ReturnType result;

    info.SduDataPtr = data;
    info.SduLength = length;
    retry = TP_NORETRY;
    result = PduR_CanTpCopyRxData(rxSdu, &info, &retry);
    return ((result == BUFREQ_OK) || (result == BUFREQ_BUSY)) ? E_OK : E_NOT_OK;
}

/* -------------------------------------------------------------- Lower layer */
/**
 * @brief Send one frame of a channel through the CAN interface.
 * @param[in] channel Index of the channel.
 * @param[in] txSdu Index of the transmit N-SDU that carries the frame.
 * @param[in] frame Data of the frame. At least length bytes.
 * @param[in] length Data length of the frame without padding.
 * @return E_OK when the CAN interface accepted the frame, E_NOT_OK when
 *         the frame was rejected.
 * @details The frame is padded to the configured data length of the
 *      N-SDU. On success the channel waits for the confirmation of this
 *      frame; the caller starts the matching timer.
 */
Std_ReturnType CanTp_sendFrame(uint8 channel, PduIdType txSdu, const uint8 * frame, uint8 length)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const CanTp_TxNPduType * tx = &CanTp_Config->CanTpTxSdus[txSdu];
    PduInfoType info;
    Std_ReturnType result;
    uint8 frameLength = length;
    uint8 index;

    if ((tx->CanTpTxNPduDlc > frameLength) && (tx->CanTpTxNPduDlc <= CANTP_MAX_NPDU_LENGTH))
    {
        frameLength = tx->CanTpTxNPduDlc;
    }
    for (index = 0U; index < frameLength; index++)
    {
        if (index < length)
        {
            CanTp_FrameBuffer[index] = frame[index];
        }
        else
        {
            CanTp_FrameBuffer[index] = CanTp_Config->CanTpPaddingByte;
        }
    }
    info.SduDataPtr = CanTp_FrameBuffer;
    info.SduLength = (PduLengthType)frameLength;
    result = CanIf_Transmit(tx->CanIfTxPduId, &info);
    if (result == E_OK)
    {
        state->TxConfirmation = CANTP_TX_CONF_PENDING;
    }
    return result;
}

/* ------------------------------------------------------------------- Helpers */

/**
 * @brief Report a development error when error detection is enabled.
 * @param[in] apiId Service identifier of the reporting service.
 * @param[in] errorId Development error code.
 * @return void
 */
void CanTp_reportDetError(uint8 apiId, uint8 errorId)
{
#if (CANTP_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)CANTP_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Convert milliseconds into main function cycles.
 * @param[in] milliseconds Time in milliseconds. Zero yields zero.
 * @return Number of cycles, at least one for any time above zero.
 */
uint16 CanTp_toCycles(uint16 milliseconds)
{
    uint16 period = (uint16)CanTp_Config->CanTpMainFunctionPeriod;
    uint16 cycles = 0U;

    if (milliseconds > 0U)
    {
        cycles = (uint16)(((uint32)milliseconds + (uint32)period - 1UL) / (uint32)period);
    }
    return cycles;
}

/**
 * @brief Offset of the protocol control information inside a frame.
 * @param[in] channel Index of the channel.
 * @return Zero for normal addressing, one for extended and mixed addressing.
 */
uint8 CanTp_pciOffset(uint8 channel)
{
    const CanTp_AddressFormatType format = CanTp_Config->CanTpChannels[channel].CanTpAddressFormat;
    uint8 offset = 0U;

    if (format != CANTP_NORMAL_ADDRESSING)
    {
        offset = CANTP_ADDRESS_LENGTH;
    }
    return offset;
}

/**
 * @brief Number of data bytes a single frame carries on a channel.
 * @param[in] channel Index of the channel.
 * @return Data length of a single frame in bytes.
 */
uint8 CanTp_singleFrameDataLength(uint8 channel)
{
    return (uint8)(CANTP_MAX_NPDU_LENGTH - CANTP_PCI_LENGTH_SF - CanTp_pciOffset(channel));
}

/**
 * @brief Number of data bytes a first frame carries on a channel.
 * @param[in] channel Index of the channel.
 * @return Data length of a first frame in bytes.
 */
uint8 CanTp_firstFrameDataLength(uint8 channel)
{
    return (uint8)(CANTP_MAX_NPDU_LENGTH - CANTP_PCI_LENGTH_FF - CanTp_pciOffset(channel));
}

/**
 * @brief Number of data bytes a consecutive frame carries on a channel.
 * @param[in] channel Index of the channel.
 * @return Data length of a consecutive frame in bytes.
 */
uint8 CanTp_consecutiveFrameDataLength(uint8 channel)
{
    return (uint8)(CANTP_MAX_NPDU_LENGTH - CANTP_PCI_LENGTH_CF - CanTp_pciOffset(channel));
}

/**
 * @brief Convert the STmin byte of a flow control frame into milliseconds.
 * @param[in] stmin Raw STmin byte.
 * @return Separation time in milliseconds from 0 to 127.
 */
static uint8 CanTp_normalizeStmin(uint8 stmin)
{
    uint8 result;

    if (stmin <= CANTP_STMIN_MAX_MS)
    {
        result = stmin;
    }
    else
    {
        /* Values above 0x7F are reserved or mean microseconds; both are
         * treated as the longest supported millisecond value. */
        result = CANTP_STMIN_MAX_MS;
    }
    return result;
}

/**
 * @brief Look up a receive N-SDU by its CAN interface identifier.
 * @param[in] canIfRxPduId Identifier of the frame in the CAN interface.
 * @param[out] rxSdu Index of the receive N-SDU. Not NULL_PTR.
 * @return E_OK when found, E_NOT_OK when no N-SDU uses the identifier.
 */
Std_ReturnType CanTp_findRxSdu(PduIdType canIfRxPduId, PduIdType * rxSdu)
{
    uint8 count = CanTp_Config->CanTpRxSduCount;
    Std_ReturnType result = E_NOT_OK;
    uint8 index;

    for (index = 0U; (index < count) && (result == E_NOT_OK); index++)
    {
        if (CanTp_Config->CanTpRxSdus[index].CanIfRxPduId == canIfRxPduId)
        {
            *rxSdu = (PduIdType)index;
            result = E_OK;
        }
    }
    return result;
}

/**
 * @brief Look up a transmit N-SDU by its CAN interface identifier.
 * @param[in] canIfTxPduId Identifier of the frame in the CAN interface.
 * @param[out] txSdu Index of the transmit N-SDU. Not NULL_PTR.
 * @return E_OK when found, E_NOT_OK when no N-SDU uses the identifier.
 */
Std_ReturnType CanTp_findTxSdu(PduIdType canIfTxPduId, PduIdType * txSdu)
{
    uint8 count = CanTp_Config->CanTpTxSduCount;
    Std_ReturnType result = E_NOT_OK;
    uint8 index;

    for (index = 0U; (index < count) && (result == E_NOT_OK); index++)
    {
        if (CanTp_Config->CanTpTxSdus[index].CanIfTxPduId == canIfTxPduId)
        {
            *txSdu = (PduIdType)index;
            result = E_OK;
        }
    }
    return result;
}

/**
 * @brief Clear the transmission part of a channel.
 * @param[in,out] state State of the channel.
 * @return void
 */
void CanTp_clearTx(CanTp_ChannelState * state)
{
    state->TxSdu = 0U;
    state->TxLength = 0UL;
    state->TxOffset = 0UL;
    state->TxBlockSize = 0U;
    state->TxBlockCounter = 0U;
    state->TxSequenceNumber = CANTP_SEQUENCE_FIRST;
    state->TxStmin = 0U;
    state->TxSeparation = 0U;
    state->TxWftCounter = 0U;
    state->TxConfirmation = CANTP_TX_CONF_NONE;
    state->TxTimer = 0U;
    state->TxWaitTimer = 0U;
}

/**
 * @brief Clear the reception part of a channel.
 * @param[in,out] state State of the channel.
 * @return void
 */
void CanTp_clearRx(CanTp_ChannelState * state)
{
    state->RxSdu = 0U;
    state->RxLength = 0UL;
    state->RxOffset = 0UL;
    state->RxBlockSize = 0U;
    state->RxBlockCounter = 0U;
    state->RxSequenceNumber = CANTP_SEQUENCE_FIRST;
    state->RxWftCounter = 0U;
    state->RxStmin = 0U;
    state->RxTimer = 0U;
}

/**
 * @brief Tell whether a channel is transmitting.
 * @param[in] state State of the channel.
 * @return TRUE in any transmission state, FALSE otherwise.
 */
static boolean CanTp_isTransmitting(const CanTp_ChannelState * state)
{
    boolean result;

    if ((state->State == CANTP_CH_TX_WAIT_CONFIRM) || (state->State == CANTP_CH_TX_WAIT_FC) || (state->State == CANTP_CH_TX_SEND_CF))
    {
        result = STD_TRUE;
    }
    else
    {
        result = STD_FALSE;
    }
    return result;
}

/**
 * @brief Copy data from the upper layer into the frame of a transmission.
 * @param[in] channel Index of the channel.
 * @param[in] dataLength Number of bytes to copy. Range: 1 to the data length of the frame.
 * @param[in] dataOffset Position of the data behind the start of the PCI.
 * @return E_OK when the data was copied, E_NOT_OK when the upper layer
 *         cannot provide it.
 * @details The data is placed behind the protocol control information of
 *      the frame buffer of the channel.
 */
static Std_ReturnType CanTp_pullTxData(uint8 channel, uint8 dataLength, uint8 dataOffset)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    PduInfoType info;
    RetryType retry;
    PduLengthType available = 0UL;
    BufReq_ReturnType result;

    info.SduDataPtr = &state->TxFrame[dataOffset];
    info.SduLength = (PduLengthType)dataLength;
    retry = TP_NORETRY;
    result = PduR_CanTpCopyTxData(state->TxSdu, &info, &retry, &available);
    return ((result == BUFREQ_OK) || (result == BUFREQ_BUSY)) ? E_OK : E_NOT_OK;
}

/* --------------------------------------------------------------- Life cycle */

/**
 * @brief Initialize the transport layer.
 * @param[in] ConfigPtr Configuration of the ECU. Not NULL_PTR.
 * @return void
 */
void CanTp_Init(const CanTp_ConfigType * ConfigPtr)
{
    uint8 index;

    if (ConfigPtr == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_INIT, CANTP_E_PARAM_POINTER);
    }
    else if ((ConfigPtr->CanTpChannelCount > CANTP_CHANNEL_COUNT) ||
             (ConfigPtr->CanTpRxSduCount > CANTP_RX_SDU_COUNT) ||
             (ConfigPtr->CanTpTxSduCount > CANTP_TX_SDU_COUNT))
    {
        CanTp_Config = NULL_PTR;
        CanTp_reportDetError(CANTP_SID_INIT, CANTP_E_INIT_FAILED);
    }
    else
    {
        CANTP_ENTER_EXCLUSIVE_AREA();
        for (index = 0U; index < CANTP_CHANNEL_COUNT; index++)
        {
            CanTp_clearTx(&CanTp_ChannelStates[index]);
            CanTp_clearRx(&CanTp_ChannelStates[index]);
            CanTp_ChannelStates[index].State = CANTP_CH_IDLE;
        }
        CanTp_Config = ConfigPtr;
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
}

/**
 * @brief Put the transport layer into the uninitialized state.
 * @return void
 */
void CanTp_Shutdown(void)
{
    uint8 index;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_SHUTDOWN, CANTP_E_UNINIT);
    }
    else
    {
        CANTP_ENTER_EXCLUSIVE_AREA();
        CanTp_Config = NULL_PTR;
        for (index = 0U; index < CANTP_CHANNEL_COUNT; index++)
        {
            CanTp_clearTx(&CanTp_ChannelStates[index]);
            CanTp_clearRx(&CanTp_ChannelStates[index]);
            CanTp_ChannelStates[index].State = CANTP_CH_IDLE;
        }
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
}

/* ------------------------------------------------------------- Transmission */

/**
 * @brief Send a single frame for the transmission of a channel.
 * @param[in] channel Index of the channel. State is CANTP_CH_IDLE.
 * @return E_OK when the frame was handed to the CAN interface, E_NOT_OK
 *         when the upper layer or the CAN interface rejected it.
 */
static Std_ReturnType CanTp_sendSingleFrame(uint8 channel)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const uint8 offset = CanTp_pciOffset(channel);
    const uint8 length = (uint8)state->TxLength;
    Std_ReturnType result;

    if (CanTp_pullTxData(channel, length, (uint8)(offset + CANTP_PCI_LENGTH_SF)) == E_NOT_OK)
    {
        result = E_NOT_OK;
    }
    else
    {
        state->TxFrame[offset] = (uint8)(CANTP_PCI_SINGLE_FRAME | length);
        state->TxOffset = state->TxLength;
        state->State = CANTP_CH_TX_WAIT_CONFIRM;
        result = CanTp_sendFrame(channel, state->TxSdu, state->TxFrame, (uint8)((uint8)(offset + CANTP_PCI_LENGTH_SF) + length));
        state->TxTimer = CanTp_toCycles(CanTp_Config->CanTpChannels[channel].CanTpNas);
    }
    return result;
}

/**
 * @brief Send the first frame of a multi-frame transmission.
 * @param[in] channel Index of the channel. State is CANTP_CH_IDLE.
 * @return E_OK when the frame was handed to the CAN interface, E_NOT_OK
 *         when the upper layer, the message length or the CAN interface
 *         rejected it.
 */
static Std_ReturnType CanTp_sendFirstFrame(uint8 channel)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const uint8 offset = CanTp_pciOffset(channel);
    const uint8 dataLength = CanTp_firstFrameDataLength(channel);
    Std_ReturnType result;

    if (CanTp_pullTxData(channel, dataLength, (uint8)(offset + CANTP_PCI_LENGTH_FF)) == E_NOT_OK)
    {
        result = E_NOT_OK;
    }
    else
    {
        state->TxFrame[offset] = (uint8)(CANTP_PCI_FIRST_FRAME | ((state->TxLength >> 8) & 0x0FUL));
        state->TxFrame[offset + 1U] = (uint8)(state->TxLength & 0xFFUL);
        state->TxOffset = (PduLengthType)dataLength;
        state->TxSequenceNumber = CANTP_SEQUENCE_FIRST;
        state->State = CANTP_CH_TX_WAIT_FC;
        state->TxWaitTimer = CanTp_toCycles(CanTp_Config->CanTpChannels[channel].CanTpNbs);
        result = CanTp_sendFrame(channel, state->TxSdu, state->TxFrame, (uint8)((uint8)(offset + CANTP_PCI_LENGTH_FF) + dataLength));
    }
    return result;
}

/**
 * @brief Send the next consecutive frame of a transmission.
 * @param[in] channel Index of the channel. State is CANTP_CH_TX_SEND_CF.
 * @return E_OK when the frame was handed to the CAN interface, E_NOT_OK
 *         when the upper layer or the CAN interface rejected it.
 * @details After the frame the channel either waits for the confirmation
 *      of the last frame, for the next flow control frame at the end of a
 *      block, or for the separation time before the next frame.
 */
static Std_ReturnType CanTp_sendConsecutiveFrame(uint8 channel)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const uint8 offset = CanTp_pciOffset(channel);
    const uint8 dataLength = CanTp_consecutiveFrameDataLength(channel);
    PduLengthType remaining = state->TxLength - state->TxOffset;
    uint8 length = (remaining < (PduLengthType)dataLength) ? (uint8)remaining : dataLength;
    Std_ReturnType result;

    if (CanTp_pullTxData(channel, length, (uint8)(offset + CANTP_PCI_LENGTH_CF)) == E_NOT_OK)
    {
        result = E_NOT_OK;
    }
    else
    {
        state->TxFrame[offset] = (uint8)(CANTP_PCI_CONSECUTIVE_FRAME | state->TxSequenceNumber);
        state->TxOffset += (PduLengthType)length;
        state->TxSequenceNumber = (uint8)((state->TxSequenceNumber + 1U) % CANTP_SEQUENCE_MODULO);
        result = CanTp_sendFrame(channel, state->TxSdu, state->TxFrame, (uint8)((uint8)(offset + CANTP_PCI_LENGTH_CF) + length));
        state->TxTimer = CanTp_toCycles(CanTp_Config->CanTpChannels[channel].CanTpNas);
        /* The next consecutive frame, if any, follows after the separation time. */
        state->TxSeparation = (uint8)CanTp_toCycles(state->TxStmin);
        if (state->TxOffset >= state->TxLength)
        {
            state->State = CANTP_CH_TX_WAIT_CONFIRM;
        }
        else if (state->TxBlockSize != 0U)
        {
            state->TxBlockCounter--;
            if (state->TxBlockCounter == 0U)
            {
                state->State = CANTP_CH_TX_WAIT_FC;
                state->TxWaitTimer = CanTp_toCycles(CanTp_Config->CanTpChannels[channel].CanTpNbs);
            }
        }
        else
        {
            /* Unlimited block: the next frame follows after the separation time. */
        }
    }
    return result;
}

/**
 * @brief Finish a transmission and report the result to the upper layer.
 * @param[in] channel Index of the channel.
 * @param[in] result Result of the transmission.
 * @return void
 */
void CanTp_finishTransmission(uint8 channel, Std_ReturnType result)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    PduIdType txSdu = state->TxSdu;
    CanTp_ChannelStateType previous = state->State;

    CanTp_clearTx(state);
    if ((previous == CANTP_CH_TX_WAIT_CONFIRM) || (previous == CANTP_CH_TX_WAIT_FC) || (previous == CANTP_CH_TX_SEND_CF))
    {
        state->State = CANTP_CH_IDLE;
        (void)PduR_CanTpTxConfirmation(txSdu, result);
    }
}

/**
 * @brief Start the transmission of a message.
 * @param[in] CanTpTxSduId Index of the transmit N-SDU.
 * @param[in] PduInfoPtr Length of the message. SduDataPtr is not used. Not NULL_PTR.
 * @return E_OK when the transmission started, E_NOT_OK when the channel
 *         is busy, the identifier is invalid or the module is not
 *         initialized.
 */
Std_ReturnType CanTp_Transmit(PduIdType CanTpTxSduId, const PduInfoType * PduInfoPtr)
{
    CanTp_ChannelState * state;
    const CanTp_ChannelType * channelConfig;
    uint8 channel;
    Std_ReturnType result = E_NOT_OK;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_TRANSMIT, CANTP_E_UNINIT);
    }
    else if (CanTpTxSduId >= (PduIdType)CanTp_Config->CanTpTxSduCount)
    {
        CanTp_reportDetError(CANTP_SID_TRANSMIT, CANTP_E_INVALID_ID);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_TRANSMIT, CANTP_E_PARAM_POINTER);
    }
    else
    {
        channel = CanTp_Config->CanTpTxSdus[CanTpTxSduId].CanTpChannel;
        channelConfig = &CanTp_Config->CanTpChannels[channel];
        state = &CanTp_ChannelStates[channel];
        CANTP_ENTER_EXCLUSIVE_AREA();
        if ((state->State == CANTP_CH_IDLE) &&
            (channelConfig->CanTpChannelMode != CANTP_RECEIVE_ONLY) &&
            (PduInfoPtr->SduLength > 0UL) &&
            (PduInfoPtr->SduLength <= CANTP_FF_DL_MAX))
        {
            CanTp_clearTx(state);
            state->TxSdu = CanTpTxSduId;
            state->TxLength = PduInfoPtr->SduLength;
            if (state->TxLength <= (PduLengthType)CanTp_singleFrameDataLength(channel))
            {
                result = CanTp_sendSingleFrame(channel);
            }
            else
            {
                result = CanTp_sendFirstFrame(channel);
            }
            if (result != E_OK)
            {
                CanTp_clearTx(state);
                state->State = CANTP_CH_IDLE;
            }
        }
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
    return result;
}

/**
 * @brief Cancel an ongoing transmission.
 * @param[in] CanTpTxSduId Index of the transmit N-SDU.
 * @return E_OK when the request was accepted or no transmission was
 *         ongoing, E_NOT_OK when the identifier is invalid or the module
 *         is not initialized.
 */
Std_ReturnType CanTp_CancelTransmitRequest(PduIdType CanTpTxSduId)
{
    CanTp_ChannelState * state;
    uint8 channel;
    Std_ReturnType result = E_OK;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_CANCEL_TRANSMIT, CANTP_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanTpTxSduId >= (PduIdType)CanTp_Config->CanTpTxSduCount)
    {
        CanTp_reportDetError(CANTP_SID_CANCEL_TRANSMIT, CANTP_E_INVALID_ID);
        result = E_NOT_OK;
    }
    else
    {
        channel = CanTp_Config->CanTpTxSdus[CanTpTxSduId].CanTpChannel;
        state = &CanTp_ChannelStates[channel];
        CANTP_ENTER_EXCLUSIVE_AREA();
        if ((CanTp_isTransmitting(state)) && (state->TxSdu == CanTpTxSduId))
        {
            (void)CanIf_CancelTransmit(CanTp_Config->CanTpTxSdus[CanTpTxSduId].CanIfTxPduId);
            CanTp_clearTx(state);
            state->State = CANTP_CH_IDLE;
        }
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
    return result;
}

/**
 * @brief Change a flow control parameter of an ongoing reception.
 * @param[in] CanTpSduId Index of the receive N-SDU that receives the message.
 * @param[in] Parameter Parameter to change: TP_STMIN or TP_BS.
 * @param[in] Value New value: STmin from 0 to 127 milliseconds; block size from 0 to 255.
 * @return E_OK when the parameter was changed, E_NOT_OK when no
 *         reception is ongoing on the channel, the identifier is invalid
 *         or the module is not initialized.
 */
Std_ReturnType CanTp_ChangeParameter(PduIdType CanTpSduId, TPParameterType Parameter, uint16 Value)
{
    CanTp_ChannelState * state;
    uint8 channel;
    Std_ReturnType result = E_NOT_OK;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_CHANGE_PARAMETER, CANTP_E_UNINIT);
    }
    else if (CanTpSduId >= (PduIdType)CanTp_Config->CanTpRxSduCount)
    {
        CanTp_reportDetError(CANTP_SID_CHANGE_PARAMETER, CANTP_E_INVALID_ID);
    }
    else
    {
        channel = CanTp_Config->CanTpRxSdus[CanTpSduId].CanTpChannel;
        state = &CanTp_ChannelStates[channel];
        CANTP_ENTER_EXCLUSIVE_AREA();
        if ((state->State == CANTP_CH_RX_WAIT_CF) && (state->RxSdu == CanTpSduId))
        {
            switch (Parameter)
            {
                case TP_STMIN:
                    if (Value <= (uint16)CANTP_STMIN_MAX_MS)
                    {
                        state->RxStmin = (uint8)Value;
                        result = E_OK;
                    }
                    break;
                case TP_BS:
                    if (Value <= 255U)
                    {
                        state->RxBlockSize = (uint8)Value;
                        result = E_OK;
                    }
                    break;
                default:
                    break;
            }
        }
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
    return result;
}

/* ------------------------------------------------------------ Confirmation */

/**
 * @brief Store the confirmation of a sent frame.
 * @param[in] CanTpTxPduId Identifier of the frame in the CAN interface.
 * @param[in] Result E_OK when the frame was sent, E_NOT_OK when it failed.
 * @return void
 */
void CanTp_TxConfirmation(PduIdType CanTpTxPduId, Std_ReturnType Result)
{
    CanTp_ChannelState * state;
    PduIdType txSdu = 0U;
    uint8 channel;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_TX_CONFIRMATION, CANTP_E_UNINIT);
    }
    else if (CanTp_findTxSdu(CanTpTxPduId, &txSdu) == E_NOT_OK)
    {
        CanTp_reportDetError(CANTP_SID_TX_CONFIRMATION, CANTP_E_INVALID_ID);
    }
    else
    {
        channel = CanTp_Config->CanTpTxSdus[txSdu].CanTpChannel;
        state = &CanTp_ChannelStates[channel];
        CANTP_ENTER_EXCLUSIVE_AREA();
        if (state->TxConfirmation == CANTP_TX_CONF_PENDING)
        {
            state->TxConfirmation = (Result == E_OK) ? CANTP_TX_CONF_OK : CANTP_TX_CONF_FAILED;
            state->TxTimer = 0U;
        }
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
}

/* --------------------------------------------------------------------- Timer */

/**
 * @brief Count down the timer of a frame confirmation and mark the frame
 *        as failed when it expired.
 * @param[in,out] state State of the channel.
 * @return void
 */
static void CanTp_watchConfirmation(CanTp_ChannelState * state)
{
    if ((state->TxConfirmation == CANTP_TX_CONF_PENDING) && (state->TxTimer > 0U))
    {
        state->TxTimer--;
        if (state->TxTimer == 0U)
        {
            state->TxConfirmation = CANTP_TX_CONF_FAILED;
        }
    }
}

/**
 * @brief Process the timers and send the next frame of every channel.
 * @return void
 */
void CanTp_MainFunction(void)
{
    CanTp_ChannelState * state;
    uint8 channel;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_MAIN_FUNCTION, CANTP_E_UNINIT);
    }
    else
    {
        for (channel = 0U; channel < CanTp_Config->CanTpChannelCount; channel++)
        {
            state = &CanTp_ChannelStates[channel];
            CANTP_ENTER_EXCLUSIVE_AREA();
            CanTp_watchConfirmation(state);
            switch (state->State)
            {
                case CANTP_CH_RX_WAIT_CF:
                    if (state->TxConfirmation == CANTP_TX_CONF_FAILED)
                    {
                        /* The flow control frame could not be sent. */
                        CanTp_finishReception(channel, E_NOT_OK);
                    }
                    else if (state->RxTimer > 0U)
                    {
                        state->RxTimer--;
                        if (state->RxTimer == 0U)
                        {
                            CanTp_finishReception(channel, E_NOT_OK);
                        }
                    }
                    else
                    {
                        /* No timeout configured: wait for the next consecutive frame. */
                    }
                    break;
                case CANTP_CH_TX_WAIT_CONFIRM:
                    if (state->TxConfirmation == CANTP_TX_CONF_FAILED)
                    {
                        CanTp_finishTransmission(channel, E_NOT_OK);
                    }
                    else if (state->TxConfirmation == CANTP_TX_CONF_OK)
                    {
                        /* The last frame of the message is on the bus. */
                        CanTp_finishTransmission(channel, E_OK);
                    }
                    else
                    {
                        /* Confirmation still pending; the timer is watched above. */
                    }
                    break;
                case CANTP_CH_TX_WAIT_FC:
                    if (state->TxConfirmation == CANTP_TX_CONF_FAILED)
                    {
                        CanTp_finishTransmission(channel, E_NOT_OK);
                    }
                    else if (state->TxWaitTimer > 0U)
                    {
                        state->TxWaitTimer--;
                        if (state->TxWaitTimer == 0U)
                        {
                            /* No flow control frame arrived in time (N_Bs). */
                            CanTp_finishTransmission(channel, E_NOT_OK);
                        }
                    }
                    else
                    {
                        /* The first frame is on the bus; flow control is awaited. */
                    }
                    break;
                case CANTP_CH_TX_SEND_CF:
                    if (state->TxConfirmation == CANTP_TX_CONF_FAILED)
                    {
                        CanTp_finishTransmission(channel, E_NOT_OK);
                    }
                    else if (state->TxSeparation > 0U)
                    {
                        state->TxSeparation--;
                    }
                    else if (state->TxConfirmation == CANTP_TX_CONF_PENDING)
                    {
                        /* The previous frame is still on the way. */
                    }
                    else
                    {
                        if (CanTp_sendConsecutiveFrame(channel) == E_NOT_OK)                        {
                            CanTp_finishTransmission(channel, E_NOT_OK);
                        }
                    }
                    break;
                default:
                    break;
            }
            CANTP_EXIT_EXCLUSIVE_AREA();
        }
    }
}

/* ------------------------------------------------------------ Flow control */

/**
 * @brief Send a flow control frame for an ongoing reception.
 * @param[in] channel Index of the channel.
 * @param[in] flowStatus Flow status: CANTP_FS_CTS, CANTP_FS_WAIT or CANTP_FS_OVFL.
 * @param[in] blockSize Block size announced with a CTS frame.
 * @return E_OK when the frame was handed to the CAN interface, E_NOT_OK
 *         when it was rejected.
 */
Std_ReturnType CanTp_sendFlowControl(uint8 channel, uint8 flowStatus, uint8 blockSize)
{
    const CanTp_ChannelType * channelConfig = &CanTp_Config->CanTpChannels[channel];
    const PduIdType fcSdu = channelConfig->CanTpTxFcSduId;
    uint8 offset = CanTp_pciOffset(channel);
    uint8 frame[CANTP_MAX_NPDU_LENGTH];
    Std_ReturnType result;

    frame[0U] = CanTp_Config->CanTpTxSdus[fcSdu].CanTpTxAddress;
    frame[offset] = (uint8)(CANTP_PCI_FLOW_CONTROL | flowStatus);
    if (flowStatus == CANTP_FS_CTS)
    {
        frame[offset + 1U] = blockSize;
        frame[offset + 2U] = CanTp_ChannelStates[channel].RxStmin;
    }
    else
    {
        /* Block size and STmin are meaningless in WAIT and OVFL frames. */
        frame[offset + 1U] = 0U;
        frame[offset + 2U] = 0U;
    }
    result = CanTp_sendFrame(channel, fcSdu, frame, (uint8)((uint8)(offset + CANTP_PCI_LENGTH_FC)));
    if (result == E_OK)
    {
        CanTp_ChannelStates[channel].TxTimer = CanTp_toCycles(channelConfig->CanTpNar);
    }
    return result;
}

/**
 * @brief Apply a flow control frame received by a transmitting channel.
 * @param[in] channel Index of the channel. State is CANTP_CH_TX_WAIT_FC.
 * @param[in] data Frame data.
 * @param[in] length Data length of the frame.
 * @return void
 */
void CanTp_processFlowControl(uint8 channel, const uint8 * data, uint8 length)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const CanTp_ChannelType * channelConfig = &CanTp_Config->CanTpChannels[channel];
    const uint8 offset = CanTp_pciOffset(channel);
    uint8 flowStatus;

    if (length < (uint8)(offset + CANTP_PCI_LENGTH_FC))
    {
        /* Too short for a flow control frame: ignored. */
    }
    else
    {
        flowStatus = (uint8)(data[offset] & 0x0FU);
        if (flowStatus == CANTP_FS_CTS)
        {
            state->TxBlockSize = data[offset + 1U];
            state->TxBlockCounter = state->TxBlockSize;
            state->TxStmin = CanTp_normalizeStmin(data[offset + 2U]);
            state->TxSeparation = (uint8)CanTp_toCycles(state->TxStmin);
            state->TxWftCounter = 0U;
            state->State = CANTP_CH_TX_SEND_CF;
            state->TxTimer = 0U;
            state->TxWaitTimer = 0U;
        }
        else if (flowStatus == CANTP_FS_WAIT)
        {
            state->TxWftCounter++;
            if (state->TxWftCounter > channelConfig->CanTpWftMaxCounter)
            {
                CanTp_finishTransmission(channel, E_NOT_OK);
            }
            else
            {
                /* The receiver asked to wait: the N_Bs time starts again. */
                state->TxWaitTimer = CanTp_toCycles(channelConfig->CanTpNbs);
            }
        }
        else if (flowStatus == CANTP_FS_OVFL)
        {
            CanTp_finishTransmission(channel, E_NOT_OK);
        }
        else
        {
            /* Reserved flow status: ignored, the N_Bs time keeps running. */
        }
    }
}

#define CANTP_STOP_SEC_CODE
#include "MemMap.h"
