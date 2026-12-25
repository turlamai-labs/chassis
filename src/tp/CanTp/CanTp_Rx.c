/**
 * @file CanTp_Rx.c
 * @module CanTp
 * @brief Reception of the CAN transport protocol.
 * @description
 *   Processing of received frames in the context of the receive
 *   indication of the CAN interface.
 *
 *   A single frame is handed to the upper layer at once. A first frame
 *   makes the module ask the upper layer for a buffer of the complete
 *   message size; when the upper layer cannot provide it, a flow control
 *   frame with overflow is sent and the reception is not started.
 *   Otherwise the first flow control frame is sent and consecutive frames
 *   are copied into the buffer of the upper layer as they arrive, one
 *   block after the other.
 *
 *   A frame that is malformed or not addressed to this ECU is ignored
 *   silently. A message that was started and then fails is reported to
 *   the upper layer with E_NOT_OK.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define CANTP_START_SEC_CODE
#include "MemMap.h"

#include "CanTp_Internal.h"

/**
 * @brief Abort a reception: tell the sender to stop and report the
 *        failure to the upper layer.
 * @param[in] channel Index of the channel.
 * @param[in] rxSdu Index of the receive N-SDU that received the message.
 * @return void
 */
static void CanTp_abortReception(uint8 channel, PduIdType rxSdu)
{
    (void)CanTp_sendFlowControl(channel, CANTP_FS_OVFL, 0U);
    if (CanTp_ChannelStates[channel].State == CANTP_CH_RX_WAIT_CF)
    {
        CanTp_finishReception(channel, E_NOT_OK);
    }
    else
    {
        PduR_CanTpRxIndication(rxSdu, E_NOT_OK);
    }
}

/**
 * @brief Handle a single frame.
 * @param[in] channel Index of the channel.
 * @param[in] rxSdu Index of the receive N-SDU that received the frame.
 * @param[in] data Frame data.
 * @param[in] length Data length of the frame.
 * @return void
 */
static void CanTp_receiveSingleFrame(uint8 channel, PduIdType rxSdu, uint8 * data, uint8 length)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const uint8 offset = CanTp_pciOffset(channel);
    const uint8 maxLength = CanTp_singleFrameDataLength(channel);
    const uint8 dataLength = (uint8)(data[offset] & 0x0FU);
    PduLengthType available = 0UL;
    Std_ReturnType reception = E_NOT_OK;
    BufReq_ReturnType result;

    if (state->State != CANTP_CH_IDLE)
    {
        /* The channel is busy with another message. */
    }
    else if ((dataLength == 0U) || (dataLength > maxLength) || (length < (uint8)(offset + CANTP_PCI_LENGTH_SF + dataLength)))
    {
        /* Malformed single frame. */
    }
    else
    {
        result = CanTp_startReception(rxSdu, dataLength, &available);
        if ((result == BUFREQ_OK) || (result == BUFREQ_BUSY))
        {
            if (CanTp_pushRxData(rxSdu, &data[offset + CANTP_PCI_LENGTH_SF], dataLength) == E_OK)
            {
                reception = E_OK;
            }
        }
        PduR_CanTpRxIndication(rxSdu, reception);
    }
}

/**
 * @brief Choose the block size announced in the flow control frame of a
 *        reception.
 * @param[in] channel Index of the channel.
 * @param[in] remaining Bytes of the message still to be received after the first frame.
 * @param[in] available Buffer space the upper layer provided for the rest of the message.
 * @return Block size from 1 to 255, zero for an unlimited block.
 * @details The configured block size is used as configured. With a block
 *      size of zero the upper layer decides: when its buffer is smaller
 *      than the rest of the message, the block is cut to fit into the
 *      buffer, so that the upper layer can consume data between blocks.
 */
static uint8 CanTp_selectBlockSize(uint8 channel, PduLengthType remaining, PduLengthType available)
{
    const uint8 configured = CanTp_Config->CanTpChannels[channel].CanTpRxBlockSize;
    uint8 result = configured;

    if ((configured == 0U) && (available < remaining) && (available > 0UL))
    {
        PduLengthType frames = available / (PduLengthType)CanTp_consecutiveFrameDataLength(channel);
        if (frames < 1UL)
        {
            frames = 1UL;
        }
        result = (frames > (PduLengthType)CANTP_BLOCK_SIZE_MAX) ? (uint8)CANTP_BLOCK_SIZE_MAX : (uint8)frames;
    }
    return result;
}

/**
 * @brief Handle a first frame.
 * @param[in] channel Index of the channel.
 * @param[in] rxSdu Index of the receive N-SDU that received the frame.
 * @param[in] data Frame data.
 * @param[in] length Data length of the frame.
 * @return void
 */
static void CanTp_receiveFirstFrame(uint8 channel, PduIdType rxSdu, uint8 * data, uint8 length)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const CanTp_ChannelType * channelConfig = &CanTp_Config->CanTpChannels[channel];
    const CanTp_RxNPduType * rx = &CanTp_Config->CanTpRxSdus[rxSdu];
    const uint8 offset = CanTp_pciOffset(channel);
    const uint8 dataLength = CanTp_firstFrameDataLength(channel);
    const PduLengthType maxLength = (PduLengthType)CanTp_singleFrameDataLength(channel);
    PduLengthType messageLength;
    PduLengthType available = 0UL;
    uint8 blockSize;
    BufReq_ReturnType result;

    if (state->State != CANTP_CH_IDLE)
    {
        /* The channel is busy with another message. */
    }
    else if (rx->CanTpRxTaType == CANTP_FUNCTIONAL)
    {
        /* A functional group does not get flow control: multi-frame
         * messages on a functional N-SDU are not supported. */
    }
    else if (length < (uint8)(offset + CANTP_PCI_LENGTH_FF + dataLength))
    {
        /* Too short for a first frame with the maximum payload. */
    }
    else
    {
        messageLength = (PduLengthType)(((uint16)(data[offset] & 0x0FU) << 8) | data[offset + 1U]);
        if ((messageLength == 0UL) || (messageLength <= maxLength))
        {
            /* A length of zero announces a 32-bit length, which is not
             * supported; a multi-frame message is longer than a single frame. */
        }
        else
        {
            result = CanTp_startReception(rxSdu, messageLength, &available);
            if ((result != BUFREQ_OK) && (result != BUFREQ_BUSY))
            {
                (void)CanTp_sendFlowControl(channel, CANTP_FS_OVFL, 0U);
            }
            else if (CanTp_pushRxData(rxSdu, &data[offset + CANTP_PCI_LENGTH_FF], dataLength) == E_NOT_OK)
            {
                (void)CanTp_sendFlowControl(channel, CANTP_FS_OVFL, 0U);
                PduR_CanTpRxIndication(rxSdu, E_NOT_OK);
            }
            else
            {
                blockSize = CanTp_selectBlockSize(channel, messageLength - (PduLengthType)dataLength, available);
                state->RxSdu = rxSdu;
                state->RxLength = messageLength;
                state->RxOffset = (PduLengthType)dataLength;
                state->RxSequenceNumber = CANTP_SEQUENCE_FIRST;
                state->RxWftCounter = 0U;
                state->RxStmin = channelConfig->CanTpRxSTmin;
                state->RxBlockSize = blockSize;
                state->RxBlockCounter = blockSize;
                state->State = CANTP_CH_RX_WAIT_CF;
                state->RxTimer = CanTp_toCycles(channelConfig->CanTpNcr);
                if (CanTp_sendFlowControl(channel, CANTP_FS_CTS, blockSize) != E_OK)
                {
                    CanTp_finishReception(channel, E_NOT_OK);
                }
            }
        }
    }
}

/**
 * @brief Handle a consecutive frame.
 * @param[in] channel Index of the channel.
 * @param[in] rxSdu Index of the receive N-SDU that received the frame.
 * @param[in] data Frame data.
 * @param[in] length Data length of the frame.
 * @return void
 */
static void CanTp_receiveConsecutiveFrame(uint8 channel, PduIdType rxSdu, uint8 * data, uint8 length)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    const uint8 offset = CanTp_pciOffset(channel);
    const uint8 dataLength = CanTp_consecutiveFrameDataLength(channel);
    PduLengthType remaining;
    uint8 frameLength;

    if (state->State != CANTP_CH_RX_WAIT_CF)
    {
        /* No reception on this channel. */
    }
    else if ((data[offset] & 0x0FU) != state->RxSequenceNumber)
    {
        CanTp_abortReception(channel, rxSdu);
    }
    else
    {
        remaining = state->RxLength - state->RxOffset;
        frameLength = (remaining < (PduLengthType)dataLength) ? (uint8)remaining : dataLength;
        if (length < (uint8)(offset + CANTP_PCI_LENGTH_CF + frameLength))
        {
            CanTp_abortReception(channel, rxSdu);
        }
        else if (CanTp_pushRxData(rxSdu, &data[offset + CANTP_PCI_LENGTH_CF], frameLength) == E_NOT_OK)
        {
            CanTp_abortReception(channel, rxSdu);
        }
        else
        {
            state->RxOffset += (PduLengthType)frameLength;
            state->RxSequenceNumber = (uint8)((state->RxSequenceNumber + 1U) % CANTP_SEQUENCE_MODULO);
            if (state->RxOffset >= state->RxLength)
            {
                CanTp_finishReception(channel, E_OK);
            }
            else
            {
                if (state->RxBlockSize != 0U)
                {
                    if (state->RxBlockCounter > 0U)
                    {
                        state->RxBlockCounter--;
                    }
                    if (state->RxBlockCounter == 0U)
                    {
                        state->RxBlockCounter = state->RxBlockSize;
                        if (CanTp_sendFlowControl(channel, CANTP_FS_CTS, state->RxBlockSize) != E_OK)
                        {
                            CanTp_finishReception(channel, E_NOT_OK);
                        }
                    }
                }
                state->RxTimer = CanTp_toCycles(CanTp_Config->CanTpChannels[channel].CanTpNcr);
            }
        }
    }
}

/**
 * @brief Finish a reception and report the result to the upper layer.
 * @param[in] channel Index of the channel.
 * @param[in] result Result of the reception.
 * @return void
 */
void CanTp_finishReception(uint8 channel, Std_ReturnType result)
{
    CanTp_ChannelState * state = &CanTp_ChannelStates[channel];
    PduIdType rxSdu = state->RxSdu;

    if (state->State == CANTP_CH_RX_WAIT_CF)
    {
        CanTp_clearRx(state);
        state->State = CANTP_CH_IDLE;
        PduR_CanTpRxIndication(rxSdu, result);
    }
}

/**
 * @brief Cancel an ongoing reception.
 * @param[in] CanTpRxSduId Index of the receive N-SDU.
 * @return E_OK when the request was accepted or no reception was
 *         ongoing, E_NOT_OK when the identifier is invalid or the module
 *         is not initialized.
 */
Std_ReturnType CanTp_CancelReceiveRequest(PduIdType CanTpRxSduId)
{
    CanTp_ChannelState * state;
    uint8 channel;
    Std_ReturnType result = E_OK;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_CANCEL_RECEIVE, CANTP_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (CanTpRxSduId >= (PduIdType)CanTp_Config->CanTpRxSduCount)
    {
        CanTp_reportDetError(CANTP_SID_CANCEL_RECEIVE, CANTP_E_INVALID_ID);
        result = E_NOT_OK;
    }
    else
    {
        channel = CanTp_Config->CanTpRxSdus[CanTpRxSduId].CanTpChannel;
        state = &CanTp_ChannelStates[channel];
        CANTP_ENTER_EXCLUSIVE_AREA();
        if ((state->State == CANTP_CH_RX_WAIT_CF) && (state->RxSdu == CanTpRxSduId))
        {
            CanTp_clearRx(state);
            state->State = CANTP_CH_IDLE;
        }
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
    return result;
}

/**
 * @brief Process a frame received on a channel.
 * @param[in] channel Index of the channel.
 * @param[in] rxSdu Index of the receive N-SDU that received the frame.
 * @param[in] data Frame data. Not NULL_PTR.
 * @param[in] length Data length of the frame.
 * @return void
 */
void CanTp_receiveFrame(uint8 channel, PduIdType rxSdu, uint8 * data, uint8 length)
{
    const CanTp_RxNPduType * rx = &CanTp_Config->CanTpRxSdus[rxSdu];
    const uint8 offset = CanTp_pciOffset(channel);
    uint8 pciType;

    if (length <= offset)
    {
        /* Too short to carry a PCI. */
    }
    else if ((offset != 0U) && (data[0U] != rx->CanTpRxAddress))
    {
        /* Extended or mixed addressing: the frame is not for this ECU. */
    }
    else
    {
        pciType = (uint8)(data[offset] & CANTP_PCI_TYPE_MASK);
        switch (pciType)
        {
            case CANTP_PCI_SINGLE_FRAME:
                CanTp_receiveSingleFrame(channel, rxSdu, data, length);
                break;
            case CANTP_PCI_FIRST_FRAME:
                CanTp_receiveFirstFrame(channel, rxSdu, data, length);
                break;
            case CANTP_PCI_CONSECUTIVE_FRAME:
                CanTp_receiveConsecutiveFrame(channel, rxSdu, data, length);
                break;
            case CANTP_PCI_FLOW_CONTROL:
                CanTp_processFlowControl(channel, data, length);
                break;
            default:
                /* The mask leaves no other value. */
                break;
        }
    }
}

/**
 * @brief Report the reception of a frame to the transport layer.
 * @param[in] CanTpRxPduId Identifier of the frame in the CAN interface.
 * @param[in] PduInfoPtr Frame data and data length. Not NULL_PTR.
 * @return void
 */
void CanTp_RxIndication(PduIdType CanTpRxPduId, const PduInfoType * PduInfoPtr)
{
    PduIdType rxSdu = 0U;
    uint8 channel;

    if (CanTp_Config == NULL_PTR)
    {
        CanTp_reportDetError(CANTP_SID_RX_INDICATION, CANTP_E_UNINIT);
    }
    else if ((PduInfoPtr == NULL_PTR) || (PduInfoPtr->SduDataPtr == NULL_PTR))
    {
        CanTp_reportDetError(CANTP_SID_RX_INDICATION, CANTP_E_PARAM_POINTER);
    }
    else if (CanTp_findRxSdu(CanTpRxPduId, &rxSdu) == E_NOT_OK)
    {
        CanTp_reportDetError(CANTP_SID_RX_INDICATION, CANTP_E_INVALID_ID);
    }
    else if (PduInfoPtr->SduLength <= (PduLengthType)CANTP_MAX_NPDU_LENGTH)
    {
        channel = CanTp_Config->CanTpRxSdus[rxSdu].CanTpChannel;
        CANTP_ENTER_EXCLUSIVE_AREA();
        CanTp_receiveFrame(channel, rxSdu, PduInfoPtr->SduDataPtr, (uint8)PduInfoPtr->SduLength);
        CANTP_EXIT_EXCLUSIVE_AREA();
    }
    else
    {
        /* Longer than one frame: ignored. */
    }
}

#define CANTP_STOP_SEC_CODE
#include "MemMap.h"
