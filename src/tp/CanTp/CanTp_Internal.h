/**
 * @file CanTp_Internal.h
 * @module CanTp
 * @brief State and internal services of the CAN transport protocol.
 * @description
 *   The state of one channel and the services shared by the source files
 *   of the module. Nothing in this file is visible outside the module.
 *
 *   A channel works half duplex. The states CANTP_CH_RX_* belong to a
 *   reception, the states CANTP_CH_TX_* to a transmission. Frames are
 *   sent immediately by the service that needs them; only the consecutive
 *   frames of a transmission are sent from CanTp_MainFunction, because
 *   they have to respect the separation time given by the receiver.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef CANTP_INTERNAL_H
#define CANTP_INTERNAL_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "CanTp.h"
#include "CanTp_Types.h"
#include "CanTp_Cfg.h"

/* Upper layer services (PduR). Declared here rather than through their
 * headers because the router is a separate module that may be replaced by
 * another implementation with an identical interface. */
extern BufReq_ReturnType PduR_CanTpStartOfReception(PduIdType id, const PduInfoType * info, RetryType result, PduLengthType * availablePtr);
extern BufReq_ReturnType PduR_CanTpCopyRxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr);
extern void PduR_CanTpRxIndication(PduIdType id, Std_ReturnType result);
extern BufReq_ReturnType PduR_CanTpCopyTxData(PduIdType id, const PduInfoType * info, RetryType * resultPtr, PduLengthType * availablePtr);
extern void PduR_CanTpTxConfirmation(PduIdType id, Std_ReturnType result);

/* Lower layer services (CanIf). */
extern Std_ReturnType CanIf_Transmit(PduIdType TxPduId, const PduInfoType * PduInfoPtr);
extern Std_ReturnType CanIf_CancelTransmit(PduIdType TxPduId);

/* Maximum data length of a single frame in bytes, from the configuration:
 * CANTP_MAX_NPDU_LENGTH, 8 for classic CAN, up to 64 for CAN FD. */
#define CANTP_PCI_LENGTH_NORMAL        (1U)

/* PCI type in the upper nibble of the first PCI byte (ISO 15765-2 Table 13). */
#define CANTP_PCI_SINGLE_FRAME          (0x00U)
#define CANTP_PCI_FIRST_FRAME           (0x10U)
#define CANTP_PCI_CONSECUTIVE_FRAME     (0x20U)
#define CANTP_PCI_FLOW_CONTROL           (0x30U)
#define CANTP_PCI_TYPE_MASK             (0xF0U)

/* Flow status in the lower nibble of the first PCI byte (ISO 15765-2 Table 13). */
#define CANTP_FS_CTS                    (0x00U)
#define CANTP_FS_WAIT                   (0x01U)
#define CANTP_FS_OVFL                   (0x02U)

/* Number of bytes of the PCI of each frame type in normal addressing. */
#define CANTP_PCI_LENGTH_SF             (1U)
#define CANTP_PCI_LENGTH_FF             (2U)
#define CANTP_PCI_LENGTH_CF             (1U)
#define CANTP_PCI_LENGTH_FC             (3U)

/* Address byte in front of the PCI in extended and mixed addressing. */
#define CANTP_ADDRESS_LENGTH            (1U)

/* Largest message length described by a 12-bit first frame length. */
#define CANTP_FF_DL_MAX                 (4095U)

/* Number of bytes a consecutive frame carries in normal addressing. */
#define CANTP_CF_DATA_LENGTH            (CANTP_MAX_NPDU_LENGTH - CANTP_PCI_LENGTH_CF)

/* Sequence numbers count modulo 16 (ISO 15765-2 9.4.4.1). */
#define CANTP_SEQUENCE_MODULO            (16U)
#define CANTP_SEQUENCE_FIRST             (1U)

/* Largest block size that fits into the block size byte. */
#define CANTP_BLOCK_SIZE_MAX             (255U)

/* Service identifiers used in development error reports. */
#define CANTP_SID_INIT                   (0x01U)
#define CANTP_SID_SHUTDOWN              (0x02U)
#define CANTP_SID_MAIN_FUNCTION         (0x03U)
#define CANTP_SID_TRANSMIT               (0x04U)
#define CANTP_SID_CANCEL_TRANSMIT        (0x05U)
#define CANTP_SID_CANCEL_RECEIVE         (0x06U)
#define CANTP_SID_CHANGE_PARAMETER       (0x07U)
#define CANTP_SID_RX_INDICATION          (0x08U)
#define CANTP_SID_TX_CONFIRMATION        (0x09U)

/* STmin: 0x00..0x7F are milliseconds, 0xF2..0xF9 are reserved; values
 * above 0x7F are shortened to the largest millisecond value. */
#define CANTP_STMIN_MAX_MS              (0x7FU)

/**
 * @brief State of a channel.
 */
typedef enum
{
    CANTP_CH_IDLE = 0,
    CANTP_CH_RX_WAIT_CF,        /* Consecutive frames expected. Timer: N_Cr. */
    CANTP_CH_TX_WAIT_CONFIRM,   /* Last frame sent, confirmation expected. Timer: N_As. */
    CANTP_CH_TX_WAIT_FC,        /* First frame or a block sent, flow control expected. Timer: N_Bs. */
    CANTP_CH_TX_SEND_CF         /* Consecutive frames to send. Timer: confirmation of the previous frame. */
} CanTp_ChannelStateType;

/**
 * @brief Result of the frame transmission last requested from the CAN
 *        interface.
 */
typedef enum
{
    CANTP_TX_CONF_NONE = 0,
    CANTP_TX_CONF_PENDING,
    CANTP_TX_CONF_OK,
    CANTP_TX_CONF_FAILED
} CanTp_TxConfirmationType;

/**
 * @brief Run-time state of one channel.
 */
typedef struct
{
    CanTp_ChannelStateType State;

    /* Transmission */
    PduIdType TxSdu;                   /* Index of the N-SDU used for the transmission. */
    PduLengthType TxLength;            /* Total length of the message. */
    PduLengthType TxOffset;            /* Bytes of the message already put into frames. */
    uint8 TxFrame[CANTP_MAX_NPDU_LENGTH];
    uint8 TxBlockSize;                 /* Consecutive frames per block; zero: unlimited. */
    uint8 TxBlockCounter;              /* Consecutive frames left in the current block. */
    uint8 TxSequenceNumber;
    uint8 TxStmin;                     /* Separation time announced by the receiver, in cycles. */
    uint8 TxSeparation;                /* Cycles left before the next consecutive frame. */
    uint8 TxWftCounter;                /* Flow control WAIT frames received in a row. */
    CanTp_TxConfirmationType TxConfirmation;
    uint16 TxTimer;                    /* Cycles left to confirm the pending frame (N_As or N_Ar); zero: not running. */
    uint16 TxWaitTimer;                /* Cycles left to receive a flow control frame (N_Bs); zero: not running. */

    /* Reception */
    PduIdType RxSdu;                   /* Index of the N-SDU that received the first frame. */
    PduLengthType RxLength;            /* Total length of the message. */
    PduLengthType RxOffset;            /* Bytes handed over to the upper layer. */
    uint8 RxBlockSize;                 /* Block size announced in the last flow control frame. */
    uint8 RxBlockCounter;              /* Consecutive frames left before the next flow control frame. */
    uint8 RxSequenceNumber;
    uint8 RxWftCounter;                /* Flow control WAIT frames sent in a row. */
    uint8 RxStmin;                     /* Separation time announced in the last flow control frame, in milliseconds. */
    uint16 RxTimer;                    /* Cycles left of N_Cr or N_Ar; zero: not running. */
} CanTp_ChannelState;

/* Services shared between the source files of the module. */

/* Configuration in use. NULL_PTR while the module is not initialized. */
extern const CanTp_ConfigType * CanTp_Config;

/* Run-time state of every channel. */
extern CanTp_ChannelState CanTp_ChannelStates[CANTP_CHANNEL_COUNT];

/**
 * @brief Offset of the protocol control information inside a frame.
 * @param[in] channel Index of the channel.
 * @return Zero for normal addressing, one for extended and mixed addressing.
 */
uint8 CanTp_pciOffset(uint8 channel);

/**
 * @brief Ask the upper layer for a buffer for a newly received message.
 * @param[in] rxSdu Index of the receive N-SDU.
 * @param[in] length Total length of the message.
 * @param[out] availablePtr Buffer space the upper layer can provide. Not NULL_PTR.
 * @return Result of the upper layer: BUFREQ_OK, BUFREQ_BUSY, BUFREQ_OVFL
 *         or BUFREQ_NOT_OK.
 */
BufReq_ReturnType CanTp_startReception(PduIdType rxSdu, PduLengthType length, PduLengthType * availablePtr);

/**
 * @brief Hand received data to the upper layer.
 * @param[in] rxSdu Index of the receive N-SDU.
 * @param[in] data Data to copy.
 * @param[in] length Number of bytes to copy.
 * @return E_OK when the data was accepted, E_NOT_OK otherwise.
 */
Std_ReturnType CanTp_pushRxData(PduIdType rxSdu, uint8 * data, PduLengthType length);

/**
 * @brief Clear the transmission part of a channel.
 * @param[in,out] state State of the channel. Not NULL_PTR.
 * @return void
 */
void CanTp_clearTx(CanTp_ChannelState * state);

/**
 * @brief Clear the reception part of a channel.
 * @param[in,out] state State of the channel. Not NULL_PTR.
 * @return void
 */
void CanTp_clearRx(CanTp_ChannelState * state);

/**
 * @brief Report a development error when error detection is enabled.
 * @param[in] apiId Service identifier of the reporting service.
 * @param[in] errorId Development error code.
 * @return void
 */
void CanTp_reportDetError(uint8 apiId, uint8 errorId);

/**
 * @brief Convert a time in milliseconds into main function cycles.
 * @param[in] milliseconds Time in milliseconds. Zero yields zero.
 * @return Number of cycles, at least one for any time above zero.
 */
uint16 CanTp_toCycles(uint16 milliseconds);

/**
 * @brief Send one frame of a channel through the CAN interface.
 * @param[in] channel Index of the channel.
 * @param[in] txSdu Index of the transmit N-SDU that carries the frame.
 * @param[in] frame Data of the frame.
 * @param[in] length Data length of the frame without padding.
 * @return E_OK when the CAN interface accepted the frame, E_NOT_OK when
 *         the frame was rejected.
 * @details Pads the frame to the configured length and starts the timer
 *      of the channel.
 */
Std_ReturnType CanTp_sendFrame(uint8 channel, PduIdType txSdu, const uint8 * frame, uint8 length);

/**
 * @brief Finish a reception and report the result to the upper layer.
 * @param[in] channel Index of the channel.
 * @param[in] result Result of the reception, E_OK or E_NOT_OK.
 * @return void
 * @details Resets the reception state of the channel. When the channel
 *      is idle and result is E_NOT_OK nothing is reported.
 */
void CanTp_finishReception(uint8 channel, Std_ReturnType result);

/**
 * @brief Finish a transmission and report the result to the upper layer.
 * @param[in] channel Index of the channel.
 * @param[in] result Result of the transmission, E_OK or E_NOT_OK.
 * @return void
 */
void CanTp_finishTransmission(uint8 channel, Std_ReturnType result);

/**
 * @brief Send a flow control frame for an ongoing reception.
 * @param[in] channel Index of the channel.
 * @param[in] flowStatus Flow status: CANTP_FS_CTS, CANTP_FS_WAIT or
 *            CANTP_FS_OVFL.
 * @param[in] blockSize Block size announced with a CTS frame.
 * @return E_OK when the frame was handed to the CAN interface, E_NOT_OK
 *         when it was rejected.
 */
Std_ReturnType CanTp_sendFlowControl(uint8 channel, uint8 flowStatus, uint8 blockSize);

/**
 * @brief Process a frame received on a channel.
 * @param[in] channel Index of the channel.
 * @param[in] rxSdu Index of the receive N-SDU that received the frame.
 * @param[in] data Frame data. Not NULL_PTR.
 * @param[in] length Data length of the frame. Range: 1 to CANTP_MAX_NPDU_LENGTH.
 * @return void
 */
void CanTp_receiveFrame(uint8 channel, PduIdType rxSdu, uint8 * data, uint8 length);

/**
 * @brief Number of data bytes a first frame carries on a channel.
 * @param[in] channel Index of the channel.
 * @return Data length of a first frame in bytes.
 */
uint8 CanTp_firstFrameDataLength(uint8 channel);

/**
 * @brief Number of data bytes a consecutive frame carries on a channel.
 * @param[in] channel Index of the channel.
 * @return Data length of a consecutive frame in bytes.
 */
uint8 CanTp_consecutiveFrameDataLength(uint8 channel);

/**
 * @brief Process a flow control frame received on a channel.
 * @param[in] channel Index of the channel. State is CANTP_CH_TX_WAIT_FC.
 * @param[in] data Frame data.
 * @param[in] length Data length of the frame.
 * @return void
 */
void CanTp_processFlowControl(uint8 channel, const uint8 * data, uint8 length);

/**
 * @brief Number of data bytes a single frame carries on a channel.
 * @param[in] channel Index of the channel.
 * @return Data length of a single frame in bytes.
 */
uint8 CanTp_singleFrameDataLength(uint8 channel);

/**
 * @brief Give the index of the receive N-SDU that owns a CAN interface
 *        receive identifier.
 * @param[in] canIfRxPduId Identifier of the frame in the CAN interface.
 * @param[out] rxSdu Index of the receive N-SDU. Not NULL_PTR.
 * @return E_OK when found, E_NOT_OK when no N-SDU uses the identifier.
 */
Std_ReturnType CanTp_findRxSdu(PduIdType canIfRxPduId, PduIdType * rxSdu);

/**
 * @brief Give the index of the transmit N-SDU that owns a CAN interface
 *        transmit identifier.
 * @param[in] canIfTxPduId Identifier of the frame in the CAN interface.
 * @param[out] txSdu Index of the transmit N-SDU. Not NULL_PTR.
 * @return E_OK when found, E_NOT_OK when no N-SDU uses the identifier.
 */
Std_ReturnType CanTp_findTxSdu(PduIdType canIfTxPduId, PduIdType * txSdu);

#endif /* CANTP_INTERNAL_H */
