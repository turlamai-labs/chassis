/**
 * @file SecOC.c
 * @module SecOC
 * @brief Secure onboard communication of interface PDUs.
 * @description
 *   Every secured I-PDU is the authentic I-PDU followed by the low bytes
 *   of a 32-bit freshness counter and the first bytes of an AES-CMAC.
 *   The MAC input is the data identifier, the full freshness value and
 *   the authentic I-PDU; the crypto service computes the MAC from a key
 *   slot. The transmitter counts once per secured I-PDU. The receiver
 *   rebuilds the full freshness value from its last accepted counter and
 *   the received low bytes, so a frame that is older than the last
 *   accepted one can not be replayed. Verification runs in the main
 *   function: the reception only copies the frame into the buffer of its
 *   PDU, one frame per PDU waits at a time. The comparison of the
 *   authenticator is constant time and never tells which byte differs.
 *   The buffers are static; nothing is allocated at run time.
 * @srs SRS_SecOC_00001 SRS_SecOC_00002 SRS_SecOC_00003 SRS_SecOC_00004 SRS_SecOC_00005
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define SECOC_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "Crypto.h"
#include "PduR.h"
#include "SecOC.h"
#include "SecOC_Cfg.h"

#ifndef SECOC_DEV_ERROR_DETECT
#define SECOC_DEV_ERROR_DETECT            (STD_ON)
#endif

#define SECOC_SID_INIT                     (0x01U)
#define SECOC_SID_DEINIT                   (0x02U)
#define SECOC_SID_IF_TRANSMIT              (0x03U)
#define SECOC_SID_RX_INDICATION            (0x04U)
#define SECOC_SID_TX_CONFIRMATION          (0x05U)
#define SECOC_SID_MAIN_FUNCTION            (0x06U)
#define SECOC_SID_VERIFICATION_STATUS      (0x07U)

#define SECOC_DATA_ID_LENGTH              (2U)   /* Bytes of the data identifier in the MAC input. */

/* State of one receive PDU. */
typedef struct
{
    uint8 Pending;                                /* A copied frame waits for the verification. */
    uint8 CounterKnown;                           /* A counter was accepted since SecOC_Init. */
    uint8 Freshness[SECOC_FRESHNESS_VALUE_LENGTH]; /* Low bytes received with the last frame. */
    uint8 Authenticator[SECOC_AUTH_INFO_MAX];      /* Truncated MAC received with the last frame. */
    PduLengthType Length;                         /* Bytes of the authentic I-PDU in the buffer. */
    uint32 LastCounter;                           /* Highest freshness value accepted. */
    SecOC_VerificationStatusType Status;          /* Result of the last verification. */
} SecOC_RxStateType;

/* Configuration of the last SecOC_Init; NULL_PTR before it. */
static const SecOC_ConfigType * SecOC_Config = NULL_PTR;
/* Freshness counter of every transmit PDU; counts once per secured I-PDU. */
static uint32 SecOC_TxCounters[SECOC_TX_PDU_COUNT];
/* Receive buffers: data identifier, freshness value, authentic I-PDU. */
static uint8 SecOC_RxBuffers[SECOC_RX_PDU_COUNT][SECOC_RX_BUFFER_SIZE];
static SecOC_RxStateType SecOC_RxStates[SECOC_RX_PDU_COUNT];
/* One transmit buffer: MAC input first, secured I-PDU afterwards. */
static uint8 SecOC_TxBuffer[SECOC_TX_BUFFER_SIZE];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void SecOC_ReportError(uint8 apiId, uint8 errorId)
{
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)SECOC_MODULE_ID, 0U, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Write a value in big endian order.
 * @param[out] target Buffer of four bytes.
 * @param[in] value The value.
 */
static void SecOC_WriteBe32(uint8 * target, uint32 value)
{
    target[0] = (uint8)(value >> 24);
    target[1] = (uint8)(value >> 16);
    target[2] = (uint8)(value >> 8);
    target[3] = (uint8)value;
}

/**
 * @brief Write the data identifier in big endian order.
 * @param[out] target Buffer of two bytes.
 * @param[in] value The data identifier.
 */
static void SecOC_WriteBe16(uint8 * target, uint16 value)
{
    target[0] = (uint8)(value >> 8);
    target[1] = (uint8)value;
}

/**
 * @brief Read the low bytes of a freshness value written in big endian order.
 * @param[in] source Buffer of Length bytes.
 * @param[in] length Number of bytes, 1 to SECOC_FRESHNESS_VALUE_LENGTH.
 * @return The value of the bytes.
 */
static uint32 SecOC_ReadFreshness(const uint8 * source, uint8 length)
{
    uint32 value = 0U;
    uint8 i;

    for (i = 0U; i < length; i++)
    {
        value = (value << 8) | (uint32)source[i];
    }
    return value;
}

/**
 * @brief Check that a PDU entry is usable: freshness length 1..4, authenticator
 *        length even and 4..16.
 * @param[in] freshnessValueLength Low bytes of the freshness value.
 * @param[in] authInfoLength Bytes of the authenticator.
 * @return E_OK when both lengths are valid.
 */
static Std_ReturnType SecOC_CheckLengths(uint8 freshnessValueLength, uint8 authInfoLength)
{
    Std_ReturnType result = E_NOT_OK;

    if ((freshnessValueLength == 0U) || (freshnessValueLength > (uint8)SECOC_FRESHNESS_VALUE_LENGTH))
    {
        /* Reported by the caller. */
    }
    else if ((authInfoLength < 4U) || (authInfoLength > (uint8)SECOC_AUTH_INFO_MAX) || ((authInfoLength & 1U) != 0U))
    {
        /* Reported by the caller. */
    }
    else
    {
        result = E_OK;
    }
    return result;
}

/**
 * @brief Find a transmit PDU by the identifier of the authentic I-PDU.
 * @param[in] txPduId The identifier.
 * @return The entry or NULL_PTR.
 */
static const SecOC_TxPduConfigType * SecOC_FindTx(PduIdType txPduId)
{
    const SecOC_TxPduConfigType * result = NULL_PTR;
    uint8 i;

    for (i = 0U; i < SecOC_Config->SecOCTxPduCount; i++)
    {
        if (SecOC_Config->SecOCTxPdus[i].SecOCTxPduId == txPduId)
        {
            result = &SecOC_Config->SecOCTxPdus[i];
        }
    }
    return result;
}

/**
 * @brief Find a receive PDU by the identifier of the secured I-PDU.
 * @param[in] rxPduId The identifier.
 * @return The entry or NULL_PTR.
 */
static const SecOC_RxPduConfigType * SecOC_FindRx(PduIdType rxPduId)
{
    const SecOC_RxPduConfigType * result = NULL_PTR;
    uint8 i;

    for (i = 0U; i < SecOC_Config->SecOCRxPduCount; i++)
    {
        if (SecOC_Config->SecOCRxPdus[i].SecOCRxPduId == rxPduId)
        {
            result = &SecOC_Config->SecOCRxPdus[i];
        }
    }
    return result;
}

/**
 * @brief Find a transmit PDU by the identifier of the secured I-PDU.
 * @param[in] securedTxPduId The identifier.
 * @return The entry or NULL_PTR.
 */
static const SecOC_TxPduConfigType * SecOC_FindTxSecured(PduIdType securedTxPduId)
{
    const SecOC_TxPduConfigType * result = NULL_PTR;
    uint8 i;

    for (i = 0U; i < SecOC_Config->SecOCTxPduCount; i++)
    {
        if (SecOC_Config->SecOCTxPdus[i].SecOCSecuredTxPduId == securedTxPduId)
        {
            result = &SecOC_Config->SecOCTxPdus[i];
        }
    }
    return result;
}

/**
 * @brief Rebuild the full freshness value of a received frame from the last
 *        accepted counter and the received low bytes.
 * @param[in] state The state of the receive PDU.
 * @param[in] freshnessValueLength Number of low bytes received.
 * @return The smallest counter above the last accepted one that ends with the
 *         received bytes; the last accepted counter when every such value
 *         would be a replay.
 */
static uint32 SecOC_RebuildCounter(const SecOC_RxStateType * state, uint8 freshnessValueLength)
{
    uint32 truncated = SecOC_ReadFreshness(state->Freshness, freshnessValueLength);
    uint32 candidate = truncated;

    if ((state->CounterKnown != 0U) && (freshnessValueLength < (uint8)SECOC_FRESHNESS_VALUE_LENGTH))
    {
        uint32 mask = (1U << (uint32)freshnessValueLength * 8U) - 1U;

        candidate = (state->LastCounter & ~mask) | truncated;
        if (candidate <= state->LastCounter)
        {
            candidate = candidate + mask + 1U;
        }
    }
    return candidate;
}

/**
 * @brief Compare the first Length bytes of two buffers without an early exit.
 * @param[in] first First buffer.
 * @param[in] second Second buffer.
 * @param[in] length Number of bytes.
 * @return E_OK when the bytes are equal.
 */
static Std_ReturnType SecOC_EqualConstantTime(const uint8 * first, const uint8 * second, uint8 length)
{
    uint8 difference = 0U;
    uint8 i;

    for (i = 0U; i < length; i++)
    {
        difference = (uint8)(difference | (uint8)(first[i] ^ second[i]));
    }
    return (difference == 0U) ? E_OK : E_NOT_OK;
}

/**
 * @brief Check the configuration: counts, lengths, buffer sizes and duplicate
 *        identifiers.
 * @param[in] config The configuration.
 * @return E_OK when the configuration can be used.
 */
static Std_ReturnType SecOC_CheckConfig(const SecOC_ConfigType * config)
{
    Std_ReturnType result = E_OK;
    uint8 i;
    uint8 j;

    if ((config->SecOCTxPduCount > (uint8)SECOC_TX_PDU_COUNT) || (config->SecOCRxPduCount > (uint8)SECOC_RX_PDU_COUNT)
        || ((config->SecOCTxPduCount == 0U) && (config->SecOCRxPduCount == 0U))
        || ((config->SecOCTxPduCount != 0U) && (config->SecOCTxPdus == NULL_PTR))
        || ((config->SecOCRxPduCount != 0U) && (config->SecOCRxPdus == NULL_PTR)))
    {
        result = E_NOT_OK;
    }
    for (i = 0U; (i < config->SecOCTxPduCount) && (result == E_OK); i++)
    {
        const SecOC_TxPduConfigType * pdu = &config->SecOCTxPdus[i];

        if ((SecOC_CheckLengths(pdu->SecOCFreshnessValueLength, pdu->SecOCAuthInfoLength) != E_OK)
            || (pdu->SecOCAuthPduMaxLength > (PduLengthType)SECOC_TX_BUFFER_SIZE)
            || ((pdu->SecOCAuthPduMaxLength + (PduLengthType)pdu->SecOCFreshnessValueLength
                 + (PduLengthType)pdu->SecOCAuthInfoLength) > (PduLengthType)SECOC_TX_BUFFER_SIZE))
        {
            result = E_NOT_OK;
        }
        for (j = (uint8)(i + 1U); (j < config->SecOCTxPduCount) && (result == E_OK); j++)
        {
            if ((pdu->SecOCTxPduId == config->SecOCTxPdus[j].SecOCTxPduId)
                || (pdu->SecOCSecuredTxPduId == config->SecOCTxPdus[j].SecOCSecuredTxPduId)
                || (pdu->SecOCTxPduId == config->SecOCTxPdus[j].SecOCSecuredTxPduId)
                || (pdu->SecOCSecuredTxPduId == config->SecOCTxPdus[j].SecOCTxPduId))
            {
                result = E_NOT_OK;
            }
        }
    }
    for (i = 0U; (i < config->SecOCRxPduCount) && (result == E_OK); i++)
    {
        const SecOC_RxPduConfigType * pdu = &config->SecOCRxPdus[i];

        if ((SecOC_CheckLengths(pdu->SecOCFreshnessValueLength, pdu->SecOCAuthInfoLength) != E_OK)
            || (pdu->SecOCAuthPduMaxLength > (PduLengthType)(SECOC_RX_BUFFER_SIZE - SECOC_MAC_PREFIX_LENGTH)))
        {
            result = E_NOT_OK;
        }
        for (j = (uint8)(i + 1U); (j < config->SecOCRxPduCount) && (result == E_OK); j++)
        {
            if ((pdu->SecOCRxPduId == config->SecOCRxPdus[j].SecOCRxPduId)
                || (pdu->SecOCAuthenticRxPduId == config->SecOCRxPdus[j].SecOCAuthenticRxPduId)
                || (pdu->SecOCRxPduId == config->SecOCRxPdus[j].SecOCAuthenticRxPduId)
                || (pdu->SecOCAuthenticRxPduId == config->SecOCRxPdus[j].SecOCRxPduId))
            {
                result = E_NOT_OK;
            }
        }
    }
    return result;
}

void SecOC_Init(const SecOC_ConfigType * ConfigPtr)
{
    uint8 i;

    SecOC_Config = NULL_PTR;
    for (i = 0U; i < (uint8)SECOC_TX_PDU_COUNT; i++)
    {
        SecOC_TxCounters[i] = 0U;
    }
    for (i = 0U; i < (uint8)SECOC_RX_PDU_COUNT; i++)
    {
        SecOC_RxStates[i].Pending = 0U;
        SecOC_RxStates[i].CounterKnown = 0U;
        SecOC_RxStates[i].LastCounter = 0U;
        SecOC_RxStates[i].Length = 0U;
        SecOC_RxStates[i].Status = SECOC_VERIFICATION_NOT_VERIFIED;
    }
    if (ConfigPtr == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_INIT, SECOC_E_PARAM_POINTER);
    }
    else if (SecOC_CheckConfig(ConfigPtr) != E_OK)
    {
        SecOC_ReportError(SECOC_SID_INIT, SECOC_E_INIT_FAILED);
    }
    else
    {
        SecOC_Config = ConfigPtr;
    }
}

void SecOC_DeInit(void)
{
    SecOC_Config = NULL_PTR;
}

Std_ReturnType SecOC_IfTransmit(PduIdType SecOCTxPduId, const PduInfoType * PduInfoPtr)
{
    const SecOC_TxPduConfigType * pdu;
    PduInfoType secured;
    uint8 tag[SECOC_AUTH_INFO_MAX];
    uint8 tagLength = (uint8)SECOC_AUTH_INFO_MAX;
    PduLengthType length;
    PduLengthType i;
    uint32 counter;
    uint8 index;
    Std_ReturnType result = E_NOT_OK;

    if (SecOC_Config == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_IF_TRANSMIT, SECOC_E_UNINIT);
    }
    else if ((PduInfoPtr == NULL_PTR) || ((PduInfoPtr->SduDataPtr == NULL_PTR) && (PduInfoPtr->SduLength != 0U)))
    {
        SecOC_ReportError(SECOC_SID_IF_TRANSMIT, SECOC_E_PARAM_POINTER);
    }
    else
    {
        pdu = SecOC_FindTx(SecOCTxPduId);
        if (pdu == NULL_PTR)
        {
            SecOC_ReportError(SECOC_SID_IF_TRANSMIT, SECOC_E_INVALID_ID);
        }
        else if (PduInfoPtr->SduLength > pdu->SecOCAuthPduMaxLength)
        {
            SecOC_ReportError(SECOC_SID_IF_TRANSMIT, SECOC_E_INVALID_LENGTH);
        }
        else
        {
            length = PduInfoPtr->SduLength;
            index = (uint8)(pdu - SecOC_Config->SecOCTxPdus);
            counter = SecOC_TxCounters[index] + 1U;
            SecOC_TxCounters[index] = counter;

            /* MAC input: data identifier, full freshness value, authentic I-PDU. */
            SecOC_WriteBe16(&SecOC_TxBuffer[0], pdu->SecOCDataId);
            SecOC_WriteBe32(&SecOC_TxBuffer[SECOC_DATA_ID_LENGTH], counter);
            for (i = 0U; i < length; i++)
            {
                SecOC_TxBuffer[SECOC_MAC_PREFIX_LENGTH + i] = PduInfoPtr->SduDataPtr[i];
            }
            if (Crypto_AesCmac(pdu->SecOCKeyId, SecOC_TxBuffer, (uint16)(SECOC_MAC_PREFIX_LENGTH + length), tag,
                              &tagLength, STD_TRUE) != E_OK)
            {
                SecOC_ReportError(SECOC_SID_IF_TRANSMIT, SECOC_E_CRYPTO_FAILURE);
            }
            else
            {
                /* Secured I-PDU: authentic I-PDU, low bytes of the freshness value, truncated MAC. */
                for (i = 0U; i < length; i++)
                {
                    SecOC_TxBuffer[i] = SecOC_TxBuffer[SECOC_MAC_PREFIX_LENGTH + i];
                }
                for (i = 0U; i < (PduLengthType)pdu->SecOCFreshnessValueLength; i++)
                {
                    SecOC_TxBuffer[length + i] = (uint8)(counter
                        >> (8U * (uint32)(pdu->SecOCFreshnessValueLength - 1U - i)));
                }
                for (i = 0U; i < (PduLengthType)pdu->SecOCAuthInfoLength; i++)
                {
                    SecOC_TxBuffer[length + pdu->SecOCFreshnessValueLength + i] = tag[i];
                }
                secured.SduDataPtr = SecOC_TxBuffer;
                secured.SduLength = length + (PduLengthType)pdu->SecOCFreshnessValueLength + (PduLengthType)pdu->SecOCAuthInfoLength;
                result = PduR_SecOCTransmit(pdu->SecOCSecuredTxPduId, &secured);
            }
        }
    }
    return result;
}

void SecOC_RxIndication(PduIdType SecOCRxPduId, const PduInfoType * PduInfoPtr)
{
    const SecOC_RxPduConfigType * pdu;
    SecOC_RxStateType * state;
    uint8 index;
    PduLengthType trailer;
    PduLengthType length;
    PduLengthType i;

    if (SecOC_Config == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_RX_INDICATION, SECOC_E_UNINIT);
    }
    else if (PduInfoPtr == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_RX_INDICATION, SECOC_E_PARAM_POINTER);
    }
    else
    {
        pdu = SecOC_FindRx(SecOCRxPduId);
        if (pdu == NULL_PTR)
        {
            SecOC_ReportError(SECOC_SID_RX_INDICATION, SECOC_E_INVALID_ID);
        }
        else
        {
            index = (uint8)(pdu - SecOC_Config->SecOCRxPdus);
            state = &SecOC_RxStates[index];
            trailer = (PduLengthType)pdu->SecOCFreshnessValueLength + (PduLengthType)pdu->SecOCAuthInfoLength;
            if (state->Pending == 0U)
            {
                if ((PduInfoPtr->SduLength < trailer) || (PduInfoPtr->SduDataPtr == NULL_PTR))
                {
                    state->Status = SECOC_VERIFICATION_FAILED;
                }
                else
                {
                    length = PduInfoPtr->SduLength - trailer;
                    if (length > pdu->SecOCAuthPduMaxLength)
                    {
                        state->Status = SECOC_VERIFICATION_FAILED;
                    }
                    else
                    {
                        /* Buffer: data identifier, freshness value (filled in by the verification), authentic I-PDU. */
                        SecOC_WriteBe16(&SecOC_RxBuffers[index][0], pdu->SecOCDataId);
                        SecOC_WriteBe32(&SecOC_RxBuffers[index][SECOC_DATA_ID_LENGTH], 0U);
                        for (i = 0U; i < length; i++)
                        {
                            SecOC_RxBuffers[index][SECOC_MAC_PREFIX_LENGTH + i] = PduInfoPtr->SduDataPtr[i];
                        }
                        for (i = 0U; i < (PduLengthType)pdu->SecOCFreshnessValueLength; i++)
                        {
                            state->Freshness[i] = PduInfoPtr->SduDataPtr[length + i];
                        }
                        for (i = 0U; i < (PduLengthType)pdu->SecOCAuthInfoLength; i++)
                        {
                            state->Authenticator[i] = PduInfoPtr->SduDataPtr[length
                                + (PduLengthType)pdu->SecOCFreshnessValueLength + i];
                        }
                        state->Length = length;
                        state->Pending = 1U;
                    }
                }
            }
            /* A second frame of the same PDU before the verification is dropped. */
        }
    }
}

void SecOC_TxConfirmation(PduIdType SecOCTxPduId, Std_ReturnType Result)
{
    if (SecOC_Config == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_TX_CONFIRMATION, SECOC_E_UNINIT);
    }
    else if (SecOC_FindTxSecured(SecOCTxPduId) == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_TX_CONFIRMATION, SECOC_E_INVALID_ID);
    }
    else
    {
        /* The router copied the secured I-PDU before it was queued; there is nothing to release. */
        (void)Result;
    }
}

void SecOC_MainFunction(void)
{
    uint8 i;

    if (SecOC_Config == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_MAIN_FUNCTION, SECOC_E_UNINIT);
    }
    else
    {
        for (i = 0U; i < SecOC_Config->SecOCRxPduCount; i++)
        {
            const SecOC_RxPduConfigType * pdu = &SecOC_Config->SecOCRxPdus[i];
            SecOC_RxStateType * state = &SecOC_RxStates[i];
            uint8 tag[SECOC_AUTH_INFO_MAX];
            uint8 tagLength;
            uint32 counter;
            Std_ReturnType verified = E_NOT_OK;

            if (state->Pending != 0U)
            {
                state->Pending = 0U;
                counter = SecOC_RebuildCounter(state, pdu->SecOCFreshnessValueLength);
                if ((state->CounterKnown != 0U) && (counter <= state->LastCounter))
                {
                    /* Every full value ending with the received bytes is a replay. */
                }
                else
                {
                    SecOC_WriteBe32(&SecOC_RxBuffers[i][SECOC_DATA_ID_LENGTH], counter);
                    tagLength = pdu->SecOCAuthInfoLength;
                    if (Crypto_AesCmac(pdu->SecOCKeyId, SecOC_RxBuffers[i],
                                      (uint16)(SECOC_MAC_PREFIX_LENGTH + state->Length), tag, &tagLength, STD_TRUE) == E_OK)
                    {
                        if (SecOC_EqualConstantTime(tag, state->Authenticator, pdu->SecOCAuthInfoLength) == E_OK)
                        {
                            verified = E_OK;
                        }
                    }
                }
                if (verified == E_OK)
                {
                    PduInfoType authentic;

                    state->Status = SECOC_VERIFICATION_SUCCESS;
                    state->LastCounter = counter;
                    state->CounterKnown = 1U;
                    authentic.SduDataPtr = &SecOC_RxBuffers[i][SECOC_MAC_PREFIX_LENGTH];
                    authentic.SduLength = state->Length;
                    PduR_SecOCIfRxIndication(pdu->SecOCAuthenticRxPduId, &authentic);
                }
                else
                {
                    state->Status = SECOC_VERIFICATION_FAILED;
                }
            }
        }
    }
}

SecOC_VerificationStatusType SecOC_VerificationStatus(PduIdType SecOCRxPduId)
{
    SecOC_VerificationStatusType result = SECOC_VERIFICATION_NOT_VERIFIED;

    if (SecOC_Config == NULL_PTR)
    {
        SecOC_ReportError(SECOC_SID_VERIFICATION_STATUS, SECOC_E_UNINIT);
    }
    else
    {
        const SecOC_RxPduConfigType * pdu = SecOC_FindRx(SecOCRxPduId);

        if (pdu == NULL_PTR)
        {
            SecOC_ReportError(SECOC_SID_VERIFICATION_STATUS, SECOC_E_INVALID_ID);
        }
        else
        {
            result = SecOC_RxStates[pdu - SecOC_Config->SecOCRxPdus].Status;
        }
    }
    return result;
}

#define SECOC_STOP_SEC_CODE
#include "MemMap.h"
