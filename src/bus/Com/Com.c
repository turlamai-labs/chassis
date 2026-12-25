/**
 * @file Com.c
 * @module Com
 * @brief Signal layer of the communication stack: packing, transmission modes and timeout monitoring.
 * @description
 *   Every signal is kept in its own RAM variable. A transmission packs the
 *   transmit signals of the I-PDU into its image bit by bit (little endian
 *   counts from the least significant bit of the start bit, big endian
 *   from the most significant bit, as the DBC numbering does) and hands
 *   the image to the PduR; a reception unpacks the receive signals whose
 *   update bit is set, restarts their timeouts and calls the indication.
 *   The transmit side runs per I-PDU a period timer, a repetition timer
 *   and a minimum-delay timer; the receive side counts the timeouts down.
 * @srs SRS_Com_00001
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define COM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "PduR.h"
#include "Com.h"
#include "Com_Types.h"
#include "Com_Cfg.h"

/* Service identifiers of the development errors. */
#define COM_SID_INIT                 (0x01U)
#define COM_SID_GROUP_START          (0x02U)
#define COM_SID_GROUP_STOP           (0x03U)
#define COM_SID_SEND_SIGNAL          (0x04U)
#define COM_SID_RECEIVE_SIGNAL       (0x05U)
#define COM_SID_TRIGGER_IPDU         (0x06U)
#define COM_SID_TRIGGER_TRANSMIT     (0x07U)
#define COM_SID_RX_INDICATION        (0x08U)
#define COM_SID_TX_CONFIRMATION      (0x09U)
#define COM_SID_MAIN_TX              (0x0AU)
#define COM_SID_MAIN_RX              (0x0BU)

/** State of one transmit I-PDU. */
typedef struct
{
    uint8 Image[COM_PDU_LENGTH_MAX];   /* Bytes handed to the PduR. */
    boolean Started;                   /* The group of the I-PDU is started. */
    boolean TriggerPending;            /* A direct transmission is asked for. */
    boolean RepPending;                /* A repetition waits for the minimum delay. */
    uint16 PeriodTimer;                /* Ticks until the periodic transmission; zero when due. */
    uint16 RepTimer;                   /* Ticks until the next repetition. */
    uint8 RepsLeft;                    /* Repetitions still to send. */
    uint16 DelayTimer;                 /* Ticks until the next transmission is allowed. */
    uint16 Sent;                       /* Transmissions accepted by the PduR. */
    uint16 Failed;                     /* Transmissions the PduR refused. */
} Com_TxIPduType;

/** State of one receive I-PDU. */
typedef struct
{
    uint8 Image[COM_PDU_LENGTH_MAX];   /* Last received bytes. */
} Com_RxIPduType;

/** State of one signal. */
typedef struct
{
    Com_SignalValueType Value;         /* Current value. */
    boolean Updated;                   /* Transmit: the update bit is set since the last transmission. */
    uint16 TimeoutTimer;               /* Receive: ticks left before the timeout; zero when not running. */
} Com_SignalType;

/** The configuration of the last Com_Init; NULL_PTR before it and after Com_DeInit. */
static const Com_ConfigType * Com_ConfigPtr;

static Com_TxIPduType Com_TxIPdus[COM_TX_PDU_MAX];
static Com_RxIPduType Com_RxIPdus[COM_RX_PDU_MAX];
static Com_SignalType Com_Signals[COM_SIGNAL_MAX];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void Com_ReportError(uint8 apiId, uint8 errorId)
{
#if (COM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)COM_MODULE_ID, (uint8)COM_INSTANCE_ID, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Copy a range of bytes.
 * @param[out] to Destination; not NULL_PTR.
 * @param[in] from Source; not NULL_PTR, does not overlap to.
 * @param[in] count Number of bytes.
 */
static void Com_CopyBytes(uint8 * to, const uint8 * from, uint16 count)
{
    uint16 index;

    for (index = 0U; index < count; index++)
    {
        to[index] = from[index];
    }
}

/**
 * @brief Fill a range of bytes with one value.
 * @param[out] to Destination; not NULL_PTR.
 * @param[in] value Value of every byte.
 * @param[in] count Number of bytes.
 */
static void Com_FillBytes(uint8 * to, uint8 value, uint16 count)
{
    uint16 index;

    for (index = 0U; index < count; index++)
    {
        to[index] = value;
    }
}

/**
 * @brief Compare two ranges of bytes.
 * @param[in] first First range; not NULL_PTR.
 * @param[in] second Second range; not NULL_PTR.
 * @param[in] count Number of bytes.
 * @return STD_TRUE when every byte is equal.
 */
static boolean Com_BytesEqual(const uint8 * first, const uint8 * second, uint16 count)
{
    boolean equal = STD_TRUE;
    uint16 index;

    for (index = 0U; (index < count) && equal; index++)
    {
        equal = (first[index] == second[index]) ? STD_TRUE : STD_FALSE;
    }
    return equal;
}

/**
 * @brief View of the value of a signal as bytes.
 * @param[in] value Value in the RAM of the module.
 * @return The value as a byte range.
 */
static const uint8 * Com_ValueBytes(const Com_SignalValueType * value)
{
    return (const uint8 *)value;
}

/**
 * @brief Width of a signal type in bits.
 * @param[in] type Type of the signal.
 * @return Number of bits.
 */
static uint8 Com_TypeBits(Com_SignalDataTypeType type)
{
    uint8 result;

    switch (type)
    {
        case COM_BOOLEAN: result = 1U; break;
        case COM_FLOAT32:
        case COM_UINT32:
        case COM_SINT32:   result = 32U; break;
        case COM_FLOAT64:  result = 64U; break;
        case COM_UINT16:
        case COM_SINT16:   result = 16U; break;
        default:           result = 8U; break;
    }
    return result;
}

/**
 * @brief Locate one bit of a signal in the image.
 * @description
 *   A little endian signal counts its bits up from the start bit (LSB
 *   numbering). A big endian signal starts at the most significant bit
 *   and counts down within the byte; the bit after the least significant
 *   bit of a byte is the most significant bit of the next byte (the
 *   sawtooth numbering of the DBC).
 * @param[in] signal Signal whose position and endianness are used.
 * @param[in] index Bit of the signal, 0 for the least significant bit.
 * @param[out] byte Byte index in the image.
 * @return Mask of the bit within its byte.
 */
static uint8 Com_BitLocation(const Com_SignalConfigType * signal, uint8 index, uint8 * byte)
{
    uint16 position;
    uint8 mask;

    if (signal->Endianness == COM_BIG_ENDIAN)
    {
        /* The least significant value bit is the last bit of the signal. */
        const uint16 line = (uint16)((7U - (signal->BitPosition % 8U)) + (signal->BitLength - 1U - index));

        *byte = (uint8)((signal->BitPosition / 8U) + (line / 8U));
        mask = (uint8)(1U << (7U - (line % 8U)));
    }
    else
    {
        position = (uint16)(signal->BitPosition + index);
        *byte = (uint8)(position / 8U);
        mask = (uint8)(1U << (position % 8U));
    }
    return mask;
}

/**
 * @brief Mask of the update bit of a signal; update bits use the little endian numbering.
 * @param[in] position Bit position of the update bit.
 * @return Mask within the byte.
 */
static uint8 Com_BitMask(uint16 position)
{
    return (uint8)(1U << (position % 8U));
}

/**
 * @brief Byte of the image that holds a bit position.
 * @param[in] position Bit position.
 * @return Byte index.
 */
static uint8 Com_ByteOf(uint16 position)
{
    return (uint8)(position / 8U);
}

/**
 * @brief Write the low bits of a value into the image at the position of the signal.
 * @param[out] image Image to write into.
 * @param[in] signal Signal whose position and length are used.
 * @param[in] raw Value; its low BitLength bits are written, least significant bit first.
 */
static void Com_PackBits(uint8 * image, const Com_SignalConfigType * signal, uint64 raw)
{
    uint8 index;

    for (index = 0U; index < signal->BitLength; index++)
    {
        uint8 byte;
        const uint8 mask = Com_BitLocation(signal, index, &byte);
        uint8 * target = &image[byte];

        if (((raw >> index) & 1UL) != 0UL)
        {
            *target |= mask;
        }
        else
        {
            *target = (uint8)(*target & (uint8)~mask);
        }
    }
}

/**
 * @brief Read the bits of a signal from the image.
 * @param[in] image Image to read from.
 * @param[in] signal Signal whose position and length are used.
 * @return The value, least significant bit first, upper bits zero.
 */
static uint64 Com_UnpackBits(const uint8 * image, const Com_SignalConfigType * signal)
{
    uint64 result = 0UL;
    uint8 index;

    for (index = 0U; index < signal->BitLength; index++)
    {
        uint8 byte;
        const uint8 mask = Com_BitLocation(signal, index, &byte);

        if ((image[byte] & mask) != 0U)
        {
            result |= (uint64)((uint64)1UL << index);
        }
    }
    return result;
}

/**
 * @brief Convert the value of a signal into the raw bits of its type.
 * @param[in] signal Signal configuration.
 * @param[in] value Value in the RAM of the module.
 * @return Raw bits.
 */
static uint64 Com_ValueToRaw(const Com_SignalConfigType * signal, const Com_SignalValueType * value)
{
    uint64 result = 0UL;
    uint32 bits32;
    uint64 bits64;

    switch (signal->Type)
    {
        case COM_BOOLEAN: result = (value->B != 0U) ? 1UL : 0UL; break;
        case COM_UINT8:   result = value->U8; break;
        case COM_UINT16:  result = value->U16; break;
        case COM_UINT32:  result = value->U32; break;
        case COM_SINT8:   result = (uint64)(uint8)value->S8; break;
        case COM_SINT16:  result = (uint64)(uint16)value->S16; break;
        case COM_SINT32:  result = (uint64)value->S32; break;
        case COM_FLOAT32:
            bits32 = 0UL;
            Com_CopyBytes((uint8 *)&bits32, (const uint8 *)&value->F32, (uint16)sizeof(bits32));
            result = bits32;
            break;
        case COM_FLOAT64:
        default:
            bits64 = 0UL;
            Com_CopyBytes((uint8 *)&bits64, (const uint8 *)&value->F64, (uint16)sizeof(bits64));
            result = bits64;
            break;
    }
    return result;
}

/**
 * @brief Convert the raw bits of a signal's type into its value, sign-extending signed types.
 * @param[in] signal Signal configuration.
 * @param[in] raw Raw bits of the signal width.
 * @param[out] value Value in the RAM of the module.
 */
static void Com_RawToValue(const Com_SignalConfigType * signal, uint64 raw, Com_SignalValueType * value)
{
    uint32 bits32;
    uint64 bits64;
    const boolean signedType = ((signal->Type == COM_SINT8) || (signal->Type == COM_SINT16) ||
                                (signal->Type == COM_SINT32)) ? STD_TRUE : STD_FALSE;

    /* A signed signal shorter than its type carries its sign in its top bit: extend it. */
    if (signedType && (signal->BitLength < 64U) &&
        (((raw >> (signal->BitLength - 1U)) & 1UL) != 0UL))
    {
        raw |= ~(((uint64)1UL << signal->BitLength) - 1UL);
    }

    switch (signal->Type)
    {
        case COM_BOOLEAN: value->B = (raw != 0UL) ? (boolean)1U : (boolean)0U; break;
        case COM_UINT8:   value->U8 = (uint8)raw; break;
        case COM_UINT16:  value->U16 = (uint16)raw; break;
        case COM_UINT32:  value->U32 = (uint32)raw; break;
        case COM_SINT8:   value->S8 = (sint8)(uint8)raw; break;
        case COM_SINT16:  value->S16 = (sint16)(uint16)raw; break;
        case COM_SINT32:  value->S32 = (sint32)(uint32)raw; break;
        case COM_FLOAT32:
            bits32 = (uint32)raw;
            Com_CopyBytes((uint8 *)&value->F32, (const uint8 *)&bits32, (uint16)sizeof(value->F32));
            break;
        case COM_FLOAT64:
        default:
            bits64 = raw;
            Com_CopyBytes((uint8 *)&value->F64, (const uint8 *)&bits64, (uint16)sizeof(value->F64));
            break;
    }
}

/**
 * @brief Set a signal to the init or invalidation value of its type.
 * @param[in] signal Signal configuration.
 * @param[in] number The value from the configuration.
 * @param[out] value Value in the RAM of the module.
 */
static void Com_SetFromNumber(const Com_SignalConfigType * signal, float64 number, Com_SignalValueType * value)
{
    switch (signal->Type)
    {
        case COM_BOOLEAN: value->B = (number != 0.0) ? (boolean)1U : (boolean)0U; break;
        case COM_FLOAT32: value->F32 = (float32)number; break;
        case COM_FLOAT64: value->F64 = number; break;
        case COM_UINT8:   value->U8 = (uint8)number; break;
        case COM_UINT16:  value->U16 = (uint16)number; break;
        case COM_UINT32:  value->U32 = (uint32)number; break;
        case COM_SINT8:   value->S8 = (sint8)number; break;
        case COM_SINT16:  value->S16 = (sint16)number; break;
        case COM_SINT32:
        default:          value->S32 = (sint32)number; break;
    }
}

/**
 * @brief Check that a signal fits into its I-PDU and type.
 * @param[in] config Configuration.
 * @param[in] signal Signal to check.
 * @return TRUE when the signal is well formed.
 */
static boolean Com_CheckSignal(const Com_ConfigType * config, const Com_SignalConfigType * signal)
{
    const uint8 * length;
    boolean result;

    if (signal->Direction == COM_TX)
    {
        length = (signal->IPdu < config->TxIPduCount) ? &config->TxIPdus[signal->IPdu].Length : NULL_PTR;
    }
    else
    {
        length = (signal->IPdu < config->RxIPduCount) ? &config->RxIPdus[signal->IPdu].Length : NULL_PTR;
    }

    if (length == NULL_PTR)
    {
        result = STD_FALSE;
    }
    else
    {
        /* Byte of the last bit of the signal; Com_BitLocation knows both numberings. */
        uint8 lastByte;

        (void)Com_BitLocation(signal, (uint8)(signal->BitLength - 1U), &lastByte);

        result = (boolean)(((signal->BitLength >= 1U) && (signal->BitLength <= Com_TypeBits(signal->Type)) &&
                            (lastByte < *length) &&
                            ((signal->Direction == COM_TX) || (signal->Endianness != COM_OPAQUE)) &&
                            (((signal->Type != COM_FLOAT32) && (signal->Type != COM_FLOAT64)) ||
                             (signal->BitLength == Com_TypeBits(signal->Type))) &&
                            ((signal->UpdateBitPosition == COM_NO_UPDATE_BIT) ||
                             (Com_ByteOf(signal->UpdateBitPosition) < *length))) ? STD_TRUE : STD_FALSE);
    }
    return result;
}

/**
 * @brief Find a receive I-PDU by its identifier towards the PduR.
 * @param[in] config Configuration.
 * @param[in] pduId Identifier.
 * @return Index, or the count when unknown.
 */
static uint8 Com_FindRxPdu(const Com_ConfigType * config, PduIdType pduId)
{
    uint8 result = config->RxIPduCount;
    uint8 index;

    for (index = 0U; index < config->RxIPduCount; index++)
    {
        if (config->RxIPdus[index].PduId == pduId)
        {
            result = index;
        }
    }
    return result;
}

/**
 * @brief Find a transmit I-PDU by its identifier towards the PduR.
 * @param[in] config Configuration.
 * @param[in] pduId Identifier.
 * @return Index, or the count when unknown.
 */
static uint8 Com_FindTxPdu(const Com_ConfigType * config, PduIdType pduId)
{
    uint8 result = config->TxIPduCount;
    uint8 index;

    for (index = 0U; index < config->TxIPduCount; index++)
    {
        if (config->TxIPdus[index].PduId == pduId)
        {
            result = index;
        }
    }
    return result;
}

/**
 * @brief Whether the group of a transmit I-PDU is started.
 * @param[in] pdu Index of the I-PDU.
 * @return TRUE when started.
 */
static boolean Com_IsStarted(uint8 pdu)
{
    return Com_TxIPdus[pdu].Started;
}

/**
 * @brief Pack every transmit signal of an I-PDU into an image, update bits included.
 * @param[in] config Configuration.
 * @param[in] pdu Index of the I-PDU.
 * @param[out] image Image to fill.
 * @param[in] clearUpdated TRUE after a transmission: the update bits of the signals go back to zero.
 */
static void Com_PackIpdu(const Com_ConfigType * config, uint8 pdu, uint8 * image, boolean clearUpdated)
{
    uint16 index;

    for (index = 0U; index < config->SignalCount; index++)
    {
        const Com_SignalConfigType * signal = &config->Signals[index];

        if ((signal->Direction == COM_TX) && (signal->IPdu == pdu))
        {
            Com_PackBits(image, signal, Com_ValueToRaw(signal, &Com_Signals[index].Value));
            if (signal->UpdateBitPosition != COM_NO_UPDATE_BIT)
            {
                const uint8 mask = Com_BitMask(signal->UpdateBitPosition);
                uint8 * byte = &image[Com_ByteOf(signal->UpdateBitPosition)];

                if (Com_Signals[index].Updated)
                {
                    *byte |= mask;
                }
                else
                {
                    *byte = (uint8)(*byte & (uint8)~mask);
                }
            }
            if (clearUpdated)
            {
                Com_Signals[index].Updated = STD_FALSE;
            }
        }
    }
}

/**
 * @brief Pack every transmit signal of an I-PDU into its image and send it.
 * @description
 *   The update bits of the signals are cleared with the transmission. When
 *   the router refuses the I-PDU the counters note it and the caller keeps
 *   the pending trigger, so the transmission is repeated at the next tick.
 * @param[in] config Configuration.
 * @param[in] pdu Index of the I-PDU.
 * @return E_OK when the router accepted the I-PDU, its result otherwise.
 */
static Std_ReturnType Com_Transmit(const Com_ConfigType * config, uint8 pdu)
{
    Com_TxIPduType * state = &Com_TxIPdus[pdu];
    PduInfoType info;
    Std_ReturnType result;

    Com_PackIpdu(config, pdu, state->Image, STD_TRUE);

    info.SduDataPtr = state->Image;
    info.SduLength = (PduLengthType)config->TxIPdus[pdu].Length;
    result = PduR_ComTransmit(config->TxIPdus[pdu].PduId, &info);
    if (result == E_OK)
    {
        state->Sent++;
    }
    else
    {
        state->Failed++;
    }
    state->DelayTimer = config->TxIPdus[pdu].MinimumDelay;
    return result;
}

void Com_Init(const Com_ConfigType * ConfigPtr)
{
    uint16 index;
    uint8 pdu;

    if (ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_INIT, COM_E_PARAM_POINTER);
    }
    else if ((ConfigPtr->TxIPduCount > COM_TX_PDU_MAX) || (ConfigPtr->RxIPduCount > COM_RX_PDU_MAX) ||
             (ConfigPtr->SignalCount > COM_SIGNAL_MAX) || (ConfigPtr->GroupCount > COM_GROUP_MAX) ||
             ((ConfigPtr->TxIPduCount > 0U) && (ConfigPtr->TxIPdus == NULL_PTR)) ||
             ((ConfigPtr->RxIPduCount > 0U) && (ConfigPtr->RxIPdus == NULL_PTR)) ||
             ((ConfigPtr->SignalCount > 0U) && (ConfigPtr->Signals == NULL_PTR)))
    {
        Com_ReportError(COM_SID_INIT, COM_E_PARAM);
    }
    else
    {
        boolean valid = STD_TRUE;

        for (pdu = 0U; (pdu < ConfigPtr->TxIPduCount) && valid; pdu++)
        {
            valid = (boolean)((ConfigPtr->TxIPdus[pdu].Group < ConfigPtr->GroupCount) &&
                              (ConfigPtr->TxIPdus[pdu].Length <= COM_PDU_LENGTH_MAX) &&
                              ((ConfigPtr->TxIPdus[pdu].TxMode == COM_TX_MODE_NONE) ||
                               (ConfigPtr->TxIPdus[pdu].TxMode == COM_TX_MODE_DIRECT) ||
                               (ConfigPtr->TxIPdus[pdu].Period > 0U)) ? STD_TRUE : STD_FALSE);
        }
        for (pdu = 0U; (pdu < ConfigPtr->RxIPduCount) && valid; pdu++)
        {
            valid = (ConfigPtr->RxIPdus[pdu].Length <= COM_PDU_LENGTH_MAX) ? STD_TRUE : STD_FALSE;
        }
        for (index = 0U; (index < ConfigPtr->SignalCount) && valid; index++)
        {
            valid = Com_CheckSignal(ConfigPtr, &ConfigPtr->Signals[index]);
        }

        if (!valid)
        {
            Com_ReportError(COM_SID_INIT, COM_E_PARAM);
        }
        else
        {
            Com_ConfigPtr = ConfigPtr;
            Com_FillBytes((uint8 *)Com_TxIPdus, 0U, (uint16)sizeof(Com_TxIPdus));
            Com_FillBytes((uint8 *)Com_RxIPdus, 0U, (uint16)sizeof(Com_RxIPdus));
            Com_FillBytes((uint8 *)Com_Signals, 0U, (uint16)sizeof(Com_Signals));

            for (pdu = 0U; pdu < ConfigPtr->TxIPduCount; pdu++)
            {
                const uint8 fill = (ConfigPtr->TxIPdus[pdu].UnusedAreasDefault) ? 0xFFU : 0x00U;

                Com_FillBytes(Com_TxIPdus[pdu].Image, fill, COM_PDU_LENGTH_MAX);
            }
            for (index = 0U; index < ConfigPtr->SignalCount; index++)
            {
                Com_SetFromNumber(&ConfigPtr->Signals[index], ConfigPtr->Signals[index].InitValue,
                                  &Com_Signals[index].Value);
            }
            /* Build every image once so that Com_TriggerTransmit answers before the first transmission. */
            for (pdu = 0U; pdu < ConfigPtr->TxIPduCount; pdu++)
            {
                Com_PackIpdu(ConfigPtr, pdu, Com_TxIPdus[pdu].Image, STD_FALSE);
            }
        }
    }
}

void Com_DeInit(void)
{
    Com_ConfigPtr = NULL_PTR;
}

void Com_IpduGroupStart(Com_IPduGroupVectorType IPduGroupVector, boolean Initialize)
{
    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_GROUP_START, COM_E_UNINIT);
    }
    else
    {
        uint8 pdu;

        for (pdu = 0U; pdu < Com_ConfigPtr->TxIPduCount; pdu++)
        {
            if (((IPduGroupVector & (uint32)1UL << Com_ConfigPtr->TxIPdus[pdu].Group) != 0UL) &&
                (!Com_TxIPdus[pdu].Started))
            {
                Com_TxIPdus[pdu].Started = STD_TRUE;
                Com_TxIPdus[pdu].TriggerPending = STD_FALSE;
                Com_TxIPdus[pdu].RepPending = STD_FALSE;
                Com_TxIPdus[pdu].RepsLeft = 0U;
                Com_TxIPdus[pdu].DelayTimer = 0U;
                Com_TxIPdus[pdu].PeriodTimer = (Initialize) ? 0U : Com_ConfigPtr->TxIPdus[pdu].Period;
            }
        }
    }
}

void Com_IpduGroupStop(Com_IPduGroupVectorType IPduGroupVector)
{
    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_GROUP_STOP, COM_E_UNINIT);
    }
    else
    {
        uint8 pdu;

        for (pdu = 0U; pdu < Com_ConfigPtr->TxIPduCount; pdu++)
        {
            if (((IPduGroupVector & ((uint32)1UL << Com_ConfigPtr->TxIPdus[pdu].Group)) != 0UL) &&
                (Com_TxIPdus[pdu].Started))
            {
                Com_TxIPdus[pdu].Started = STD_FALSE;
                Com_TxIPdus[pdu].TriggerPending = STD_FALSE;
                Com_TxIPdus[pdu].RepPending = STD_FALSE;
                Com_TxIPdus[pdu].RepsLeft = 0U;
            }
        }
    }
}

Std_ReturnType Com_SendSignal(Com_SignalIdType SignalId, const void * SignalDataPtr)
{
    Std_ReturnType result;

    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_SEND_SIGNAL, COM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (SignalId >= Com_ConfigPtr->SignalCount)
    {
        Com_ReportError(COM_SID_SEND_SIGNAL, COM_E_PARAM);
        result = E_NOT_OK;
    }
    else if (SignalDataPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_SEND_SIGNAL, COM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const Com_SignalConfigType * signal = &Com_ConfigPtr->Signals[SignalId];

        if (signal->Direction != COM_TX)
        {
            result = COM_SERVICE_NOT_AVAILABLE;
        }
        else
        {
            Com_SignalValueType previous = Com_Signals[SignalId].Value;
            boolean changed;

            switch (signal->Type)
            {
                case COM_BOOLEAN: Com_Signals[SignalId].Value.B = (*(const boolean *)SignalDataPtr) ? 1U : 0U; break;
                case COM_FLOAT32: Com_Signals[SignalId].Value.F32 = *(const float32 *)SignalDataPtr; break;
                case COM_FLOAT64: Com_Signals[SignalId].Value.F64 = *(const float64 *)SignalDataPtr; break;
                case COM_UINT8:   Com_Signals[SignalId].Value.U8 = *(const uint8 *)SignalDataPtr; break;
                case COM_UINT16:  Com_Signals[SignalId].Value.U16 = *(const uint16 *)SignalDataPtr; break;
                case COM_UINT32:  Com_Signals[SignalId].Value.U32 = *(const uint32 *)SignalDataPtr; break;
                case COM_SINT8:   Com_Signals[SignalId].Value.S8 = *(const sint8 *)SignalDataPtr; break;
                case COM_SINT16:  Com_Signals[SignalId].Value.S16 = *(const sint16 *)SignalDataPtr; break;
                case COM_SINT32:
                default:          Com_Signals[SignalId].Value.S32 = *(const sint32 *)SignalDataPtr; break;
            }
            changed = (Com_BytesEqual((const uint8 *)&previous, Com_ValueBytes(&Com_Signals[SignalId].Value),
                                      (uint16)sizeof(previous)) == STD_FALSE) ? STD_TRUE : STD_FALSE;
            Com_Signals[SignalId].Updated = STD_TRUE;
            result = E_OK;

            if (((signal->TransferProperty == COM_TRIGGERED) ||
                 (signal->TransferProperty == COM_TRIGGERED_WITHOUT_REPETITION) ||
                 ((signal->TransferProperty == COM_TRIGGERED_ON_CHANGE) && changed)) &&
                ((Com_ConfigPtr->TxIPdus[signal->IPdu].TxMode == COM_TX_MODE_DIRECT) ||
                 (Com_ConfigPtr->TxIPdus[signal->IPdu].TxMode == COM_TX_MODE_MIXED)) &&
                Com_IsStarted(signal->IPdu))
            {
                Com_TxIPduType * state = &Com_TxIPdus[signal->IPdu];

                state->TriggerPending = STD_TRUE;
                if (signal->TransferProperty != COM_TRIGGERED_WITHOUT_REPETITION)
                {
                    state->RepsLeft = Com_ConfigPtr->TxIPdus[signal->IPdu].Repetitions;
                }
            }
        }
    }
    return result;
}

Std_ReturnType Com_ReceiveSignal(Com_SignalIdType SignalId, void * SignalDataPtr)
{
    Std_ReturnType result;

    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_RECEIVE_SIGNAL, COM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (SignalId >= Com_ConfigPtr->SignalCount)
    {
        Com_ReportError(COM_SID_RECEIVE_SIGNAL, COM_E_PARAM);
        result = E_NOT_OK;
    }
    else if (SignalDataPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_RECEIVE_SIGNAL, COM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const Com_SignalConfigType * signal = &Com_ConfigPtr->Signals[SignalId];
        const Com_SignalValueType * value = &Com_Signals[SignalId].Value;

        if (signal->Direction != COM_RX)
        {
            result = COM_SERVICE_NOT_AVAILABLE;
        }
        else
        {
            switch (signal->Type)
            {
                case COM_BOOLEAN: *(boolean *)SignalDataPtr = (value->B != 0U) ? 1U : 0U; break;
                case COM_FLOAT32: *(float32 *)SignalDataPtr = value->F32; break;
                case COM_FLOAT64: *(float64 *)SignalDataPtr = value->F64; break;
                case COM_UINT8:   *(uint8 *)SignalDataPtr = value->U8; break;
                case COM_UINT16:  *(uint16 *)SignalDataPtr = value->U16; break;
                case COM_UINT32:  *(uint32 *)SignalDataPtr = value->U32; break;
                case COM_SINT8:   *(sint8 *)SignalDataPtr = value->S8; break;
                case COM_SINT16:  *(sint16 *)SignalDataPtr = value->S16; break;
                case COM_SINT32:
                default:          *(sint32 *)SignalDataPtr = value->S32; break;
            }
            result = E_OK;
        }
    }
    return result;
}

Std_ReturnType Com_TriggerIPduTransmit(PduIdType PduId)
{
    Std_ReturnType result;

    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_TRIGGER_IPDU, COM_E_UNINIT);
        result = E_NOT_OK;
    }
    else
    {
        const uint8 pdu = Com_FindTxPdu(Com_ConfigPtr, PduId);

        if (pdu >= Com_ConfigPtr->TxIPduCount)
        {
            Com_ReportError(COM_SID_TRIGGER_IPDU, COM_E_PARAM);
            result = E_NOT_OK;
        }
        else if (!Com_TxIPdus[pdu].Started)
        {
            result = COM_SERVICE_NOT_AVAILABLE;
        }
        else
        {
            Com_TxIPdus[pdu].TriggerPending = STD_TRUE;
            Com_TxIPdus[pdu].RepsLeft = Com_ConfigPtr->TxIPdus[pdu].Repetitions;
            result = E_OK;
        }
    }
    return result;
}

Std_ReturnType Com_TriggerTransmit(PduIdType TxPduId, PduInfoType * PduInfoPtr)
{
    Std_ReturnType result;

    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_TRIGGER_TRANSMIT, COM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_TRIGGER_TRANSMIT, COM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const uint8 pdu = Com_FindTxPdu(Com_ConfigPtr, TxPduId);

        if (pdu >= Com_ConfigPtr->TxIPduCount)
        {
            Com_ReportError(COM_SID_TRIGGER_TRANSMIT, COM_E_PARAM);
            result = E_NOT_OK;
        }
        else if ((PduInfoPtr->SduDataPtr == NULL_PTR) || (PduInfoPtr->SduLength < Com_ConfigPtr->TxIPdus[pdu].Length))
        {
            Com_ReportError(COM_SID_TRIGGER_TRANSMIT, COM_E_PARAM_POINTER);
            result = E_NOT_OK;
        }
        else
        {
            Com_PackIpdu(Com_ConfigPtr, pdu, Com_TxIPdus[pdu].Image, STD_FALSE);
            Com_CopyBytes(PduInfoPtr->SduDataPtr, Com_TxIPdus[pdu].Image, Com_ConfigPtr->TxIPdus[pdu].Length);
            PduInfoPtr->SduLength = (PduLengthType)Com_ConfigPtr->TxIPdus[pdu].Length;
            result = E_OK;
        }
    }
    return result;
}

void Com_RxIndication(PduIdType RxPduId, const PduInfoType * PduInfoPtr)
{
    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_RX_INDICATION, COM_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_RX_INDICATION, COM_E_PARAM_POINTER);
    }
    else
    {
        const uint8 pdu = Com_FindRxPdu(Com_ConfigPtr, RxPduId);

        if (pdu >= Com_ConfigPtr->RxIPduCount)
        {
            Com_ReportError(COM_SID_RX_INDICATION, COM_E_PARAM);
        }
        else
        {
            const uint8 length = Com_ConfigPtr->RxIPdus[pdu].Length;
            uint16 index;

            Com_FillBytes(Com_RxIPdus[pdu].Image, 0U, COM_PDU_LENGTH_MAX);
            Com_CopyBytes(Com_RxIPdus[pdu].Image, PduInfoPtr->SduDataPtr,
                          (uint8)((PduInfoPtr->SduLength < length) ? PduInfoPtr->SduLength : length));

            for (index = 0U; index < Com_ConfigPtr->SignalCount; index++)
            {
                const Com_SignalConfigType * signal = &Com_ConfigPtr->Signals[index];

                if ((signal->Direction == COM_RX) && (signal->IPdu == pdu))
                {
                    boolean updated = STD_TRUE;

                    if (signal->UpdateBitPosition != COM_NO_UPDATE_BIT)
                    {
                        const uint8 mask = Com_BitMask(signal->UpdateBitPosition);

                        updated = ((Com_RxIPdus[pdu].Image[Com_ByteOf(signal->UpdateBitPosition)] & mask) != 0U) ?
                                  STD_TRUE : STD_FALSE;
                    }
                    if (updated)
                    {
                        Com_RawToValue(signal, Com_UnpackBits(Com_RxIPdus[pdu].Image, signal), &Com_Signals[index].Value);
                        Com_Signals[index].Updated = STD_TRUE;
                        if (signal->Timeout > 0U)
                        {
                            Com_Signals[index].TimeoutTimer = signal->Timeout;
                        }
                    }
                }
            }
            if (Com_ConfigPtr->RxIPdus[pdu].Indication != NULL_PTR)
            {
                Com_ConfigPtr->RxIPdus[pdu].Indication(RxPduId);
            }
        }
    }
}

void Com_TxConfirmation(PduIdType TxPduId, Std_ReturnType Result)
{
    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_TX_CONFIRMATION, COM_E_UNINIT);
    }
    else if (Com_FindTxPdu(Com_ConfigPtr, TxPduId) >= Com_ConfigPtr->TxIPduCount)
    {
        Com_ReportError(COM_SID_TX_CONFIRMATION, COM_E_PARAM);
    }
    else
    {
        /* A refused confirmation is counted only; the next periodic or direct transmission repeats the I-PDU. */
        if (Result != E_OK)
        {
            Com_TxIPdus[Com_FindTxPdu(Com_ConfigPtr, TxPduId)].Failed++;
        }
    }
}

void Com_MainFunctionTx(void)
{
    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_MAIN_TX, COM_E_UNINIT);
    }
    else
    {
        uint8 pdu;

        for (pdu = 0U; pdu < Com_ConfigPtr->TxIPduCount; pdu++)
        {
            Com_TxIPduType * state = &Com_TxIPdus[pdu];
            const Com_TxIPduConfigType * config = &Com_ConfigPtr->TxIPdus[pdu];

            if (state->Started)
            {
                boolean want = STD_FALSE;

                if (state->DelayTimer > 0U)
                {
                    state->DelayTimer--;
                }
                if (((config->TxMode == COM_TX_MODE_PERIODIC) || (config->TxMode == COM_TX_MODE_MIXED)) &&
                    (state->PeriodTimer > 0U))
                {
                    state->PeriodTimer--;
                }
                if ((state->PeriodTimer == 0U) &&
                    ((config->TxMode == COM_TX_MODE_PERIODIC) || (config->TxMode == COM_TX_MODE_MIXED)))
                {
                    want = STD_TRUE;
                }
                if ((state->TriggerPending) || (state->RepPending))
                {
                    want = STD_TRUE;
                }
                else if (state->RepsLeft > 0U)
                {
                    if (state->RepTimer > 0U)
                    {
                        state->RepTimer--;
                    }
                    if (state->RepTimer == 0U)
                    {
                        state->RepsLeft--;
                        state->RepPending = STD_TRUE;
                        want = STD_TRUE;
                    }
                }

                if (want && (state->DelayTimer == 0U))
                {
                    const boolean triggered = state->TriggerPending;

                    if (Com_Transmit(Com_ConfigPtr, pdu) == E_OK)
                    {
                        state->TriggerPending = STD_FALSE;
                        state->RepPending = STD_FALSE;
                        if (triggered)
                        {
                            state->RepTimer = config->RepetitionPeriod;
                        }
                    }
                    if (state->PeriodTimer == 0U)
                    {
                        state->PeriodTimer = config->Period;
                    }
                }
            }
        }
    }
}

void Com_MainFunctionRx(void)
{
    if (Com_ConfigPtr == NULL_PTR)
    {
        Com_ReportError(COM_SID_MAIN_RX, COM_E_UNINIT);
    }
    else
    {
        uint16 index;

        for (index = 0U; index < Com_ConfigPtr->SignalCount; index++)
        {
            if (Com_Signals[index].TimeoutTimer > 0U)
            {
                Com_Signals[index].TimeoutTimer--;
                if (Com_Signals[index].TimeoutTimer == 0U)
                {
                    const Com_SignalConfigType * signal = &Com_ConfigPtr->Signals[index];

                    Com_SignalTimeoutNotification((Com_SignalIdType)index);
                    if (signal->HasInvalidationValue)
                    {
                        Com_SetFromNumber(signal, signal->InvalidationValue, &Com_Signals[index].Value);
                        Com_InvalidationNotification((Com_SignalIdType)index);
                    }
                }
            }
        }
    }
}

#include "MemMap.h"
#ifdef COM_STOP_SEC_CODE
#undef COM_STOP_SEC_CODE
#endif
