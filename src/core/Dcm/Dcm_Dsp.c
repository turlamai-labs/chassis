/**
 * @file Dcm_Dsp.c
 * @module Dcm
 * @brief Diagnostic service layer: the service table and its handlers.
 * @description
 *   One table decides which service runs in which session at which security
 *   level (Dcm_Types.h, Dcm_ServiceRowType). Dcm_DspProcessRequest looks
 *   the request up and applies the checks that are the same for every
 *   service; each handler then only parses its parameters, calls the
 *   application and writes its response. Negative response codes follow
 *   ISO 14229-1.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#define DCM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Dcm.h"
#include "Dcm_Cbk.h"
#include "Dcm_Internal.h"
#include "Dcm_Services.h"
#include "IdsM.h"

/* Service identifiers of ISO 14229. */
#define DCM_SID_DIAGNOSTIC_SESSION_CONTROL   (0x10U)
#define DCM_SID_ECU_RESET                    (0x11U)
#define DCM_SID_READ_DTC_INFORMATION        (0x19U)
#define DCM_SID_COMMUNICATION_CONTROL        (0x28U)
#define DCM_SID_CLEAR_DIAGNOSTIC_INFORMATION (0x14U)
#define DCM_SID_READ_DATA_BY_IDENTIFIER      (0x22U)
#define DCM_SID_WRITE_DATA_BY_IDENTIFIER     (0x2EU)
#define DCM_SID_SECURITY_ACCESS              (0x27U)
#define DCM_SID_INPUT_OUTPUT_CONTROL_BY_IDENTIFIER (0x2FU)
#define DCM_SID_ROUTINE_CONTROL              (0x31U)
#define DCM_SID_TESTER_PRESENT               (0x3EU)

/* Sub-functions of service 0x19. */
#define DCM_DTC_REPORT_NUMBER_BY_STATUS_MASK (0x01U)
#define DCM_DTC_REPORT_BY_STATUS_MASK        (0x02U)

/* Positive response identifiers: service identifier plus 0x40. */
#define DCM_POSITIVE_OFFSET                  (0x40U)

/**
 * @brief Tell whether a service answers a functionally addressed request.
 * @param[in] serviceId Service identifier of the request.
 * @return STD_TRUE for DiagnosticSessionControl and TesterPresent, else STD_FALSE.
 */
static boolean Dcm_answersFunctional(uint8 serviceId)
{
    return (boolean)((serviceId == DCM_SID_DIAGNOSTIC_SESSION_CONTROL)
                     || (serviceId == DCM_SID_TESTER_PRESENT));
}

/**
 * @brief Service 0x10: switch the diagnostic session.
 * @return 0, or 0x12 for a session the ECU does not have.
 */
uint8 Dcm_DspSessionControl(const uint8 * Request, uint32 RequestLength,
                                      uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    const Dcm_SessionRowType * row = Dcm_DslFindSession(subFunction);

    (void)RequestLength;
    if (row == NULL_PTR)
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 6U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        /* P2 is reported in milliseconds, P2* in units of ten milliseconds. */
        const uint16 p2Star = (uint16)(row->DcmP2StarServerMaxMs / 10U);

        Dcm_Session = row->DcmSessionId;
        Dcm_Security = 0U;
        Dcm_WrongKeys = 0U;
        Dcm_SeedLevel = 0U;
        Dcm_DslRestartS3();
        Dcm_Cbk_SessionChanged(row->DcmSessionId);

        Response[0] = (uint8)(DCM_SID_DIAGNOSTIC_SESSION_CONTROL + DCM_POSITIVE_OFFSET);
        Response[1] = subFunction;
        Response[2] = (uint8)(row->DcmP2ServerMaxMs >> 8);
        Response[3] = (uint8)(row->DcmP2ServerMaxMs & 0xFFU);
        Response[4] = (uint8)(p2Star >> 8);
        Response[5] = (uint8)(p2Star & 0xFFU);
        *ResponseLength = 6U;
    }
    return nrc;
}

/**
 * @brief Service 0x11: reset the ECU once the answer has been sent.
 * @return 0, or 0x12 for a reset type the ECU does not have.
 */
uint8 Dcm_DspEcuReset(const uint8 * Request, uint32 RequestLength,
                                uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);

    (void)RequestLength;
    if ((subFunction < DCM_RESET_HARD_RESET) || (subFunction > DCM_RESET_SOFT_RESET))
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 2U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        Dcm_DslRequestReset(subFunction);
        Response[0] = (uint8)(DCM_SID_ECU_RESET + DCM_POSITIVE_OFFSET);
        Response[1] = subFunction;
        *ResponseLength = 2U;
    }
    return nrc;
}

/**
 * @brief Service 0x14: clear the DTC status of a group.
 * @return 0, or 0x31 for a group the ECU does not have.
 */
uint8 Dcm_DspClearDiagnosticInformation(const uint8 * Request, uint32 RequestLength,
                                                  uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    uint32 group;

    if (RequestLength != 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        group = ((uint32)Request[1] << 16) | ((uint32)Request[2] << 8) | (uint32)Request[3];
        if (Dcm_Cbk_ClearDiagnosticInformation(group) != E_OK)
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (ResponseCapacity < 1U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else
        {
            Response[0] = (uint8)(DCM_SID_CLEAR_DIAGNOSTIC_INFORMATION + DCM_POSITIVE_OFFSET);
            *ResponseLength = 1U;
        }
    }
    return nrc;
}

/**
 * @brief Service 0x22: read one or more data identifiers.
 * @return 0, 0x13, 0x14, 0x33 or 0x31.
 */
uint8 Dcm_DspReadDataByIdentifier(const uint8 * Request, uint32 RequestLength,
                                             uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    uint32 position = 1U;

    if ((RequestLength < 3U) || ((RequestLength % 2U) == 0U))
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        *ResponseLength = 1U;
        while ((nrc == 0U) && (position < RequestLength))
        {
            const uint16 did = (uint16)(((uint16)Request[position] << 8) | (uint16)Request[position + 1U]);
            const Dcm_DidRowType * row = NULL_PTR;
            uint8 index;

            for (index = 0U; index < Dcm_DslConfig()->DcmDidRowCount; index++)
            {
                if (Dcm_DslConfig()->DcmDidRows[index].DcmDid == did)
                {
                    row = &Dcm_DslConfig()->DcmDidRows[index];
                }
            }
            if (row == NULL_PTR)
            {
                nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
            }
            else if (((row->DcmSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
                     || ((row->DcmSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U))
            {
                nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
            }
            else if ((ResponseCapacity - *ResponseLength) < 2U)
            {
                nrc = DCM_NRC_RESPONSE_TOO_LONG;
            }
            else
            {
                uint16 length = (uint16)(ResponseCapacity - *ResponseLength - 2U);

                Response[*ResponseLength] = Request[position];
                Response[*ResponseLength + 1U] = Request[position + 1U];
                if (row->DcmRead(did, &Response[*ResponseLength + 2U], &length) != E_OK)
                {
                    nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
                }
                else if (length > (uint16)(ResponseCapacity - *ResponseLength - 2U))
                {
                    nrc = DCM_NRC_RESPONSE_TOO_LONG;
                }
                else
                {
                    *ResponseLength += (uint32)length + 2U;
                }
            }
            position += 2U;
        }
        if (nrc == 0U)
        {
            Response[0] = (uint8)(DCM_SID_READ_DATA_BY_IDENTIFIER + DCM_POSITIVE_OFFSET);
        }
    }
    return nrc;
}

/**
 * @brief Service 0x27: request a seed or send a key.
 * @return 0, 0x12, 0x22, 0x24, 0x35 or 0x36.
 */
uint8 Dcm_DspSecurityAccess(const uint8 * Request, uint32 RequestLength,
                                      uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    const boolean requestSeed = (boolean)((subFunction & 1U) != 0U);
    const uint8 level = (uint8)((requestSeed ? (subFunction + 1U) : subFunction) / 2U);
    const Dcm_SecurityRowType * row = Dcm_DslFindSecurity(level);

    if (Dcm_WrongKeys >= Dcm_DslConfig()->DcmSecurityAttemptsMax)
    {
        nrc = DCM_NRC_EXCEEDED_ATTEMPTS;
    }
    else if ((subFunction == 0U) || (row == NULL_PTR))
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (RequestLength < 2U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (requestSeed)
    {
        if (Dcm_Security >= level)
        {
            nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
        }
        else if (ResponseCapacity < (uint32)(2U + row->DcmSeedLength))
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else if (row->DcmGetSeed(level, &Response[2]) != E_OK)
        {
            nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
        }
        else
        {
            Dcm_SeedLevel = level;
            Response[0] = (uint8)(DCM_SID_SECURITY_ACCESS + DCM_POSITIVE_OFFSET);
            Response[1] = subFunction;
            *ResponseLength = (uint32)(2U + row->DcmSeedLength);
        }
    }
    else if (Dcm_SeedLevel != level)
    {
        nrc = DCM_NRC_REQUEST_SEQUENCE_ERROR;
    }
    else
    {
        const uint8 keyLength = (uint8)(RequestLength - 2U);

        if (row->DcmCompareKey(level, &Request[2], keyLength) == E_OK)
        {
            Dcm_Security = level;
            Dcm_WrongKeys = 0U;
            Dcm_SeedLevel = 0U;
            IdsM_SecurityAccess(level, STD_TRUE);
            Response[0] = (uint8)(DCM_SID_SECURITY_ACCESS + DCM_POSITIVE_OFFSET);
            Response[1] = subFunction;
            *ResponseLength = 2U;
        }
        else
        {
            Dcm_WrongKeys++;
            Dcm_SeedLevel = 0U;
            IdsM_SecurityAccess(level, STD_FALSE);
            nrc = (Dcm_WrongKeys >= Dcm_DslConfig()->DcmSecurityAttemptsMax)
                      ? DCM_NRC_EXCEEDED_ATTEMPTS : DCM_NRC_INVALID_KEY;
        }
    }
    return nrc;
}

/**
 * @brief Service 0x3E: keep the session alive.
 * @return 0, DCM_NRC_NO_RESPONSE when the answer is suppressed, or 0x12.
 */
uint8 Dcm_DspTesterPresent(const uint8 * Request, uint32 RequestLength,
                                     uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);

    (void)RequestLength;
    if (subFunction != 0U)
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 2U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        Dcm_DslRestartS3();
        Response[0] = (uint8)(DCM_SID_TESTER_PRESENT + DCM_POSITIVE_OFFSET);
        Response[1] = 0U;
        *ResponseLength = 2U;
    }
    return nrc;
}

/**
 * @brief Find the row of a data identifier.
 * @param[in] did Identifier to find.
 * @return The row, or NULL_PTR when the identifier is not configured.
 */
static const Dcm_DidRowType * Dcm_findDid(uint16 did)
{
    const Dcm_DidRowType * row = NULL_PTR;
    uint8 index;

    for (index = 0U; index < Dcm_DslConfig()->DcmDidRowCount; index++)
    {
        if (Dcm_DslConfig()->DcmDidRows[index].DcmDid == did)
        {
            row = &Dcm_DslConfig()->DcmDidRows[index];
        }
    }
    return row;
}

uint8 Dcm_DspWriteDataByIdentifier(const uint8 * Request, uint32 RequestLength,
                                   uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        const uint16 did = (uint16)(((uint16)Request[1] << 8) | (uint16)Request[2]);
        const Dcm_DidRowType * row = Dcm_findDid(did);
        if ((row == NULL_PTR) || (row->DcmWrite == NULL_PTR))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (((row->DcmWriteSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
                 || ((row->DcmWriteSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U))
        {
            nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
        }
        else if (ResponseCapacity < 3U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else if (row->DcmWrite(did, &Request[3], RequestLength - 3U) != E_OK)
        {
            nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
        }
        else
        {
            Response[0] = (uint8)(DCM_SID_WRITE_DATA_BY_IDENTIFIER + DCM_POSITIVE_OFFSET);
            Response[1] = Request[1];
            Response[2] = Request[2];
            *ResponseLength = 3U;
        }
    }
    return nrc;
}

uint8 Dcm_DspCommunicationControl(const uint8 * Request, uint32 RequestLength,
                                  uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    if (RequestLength != 3U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if ((subFunction > DCM_COMMUNICATION_DISABLE_RX_TX)
             || ((Request[2] & (~((uint8)DCM_COMMUNICATION_TYPE_NORMAL_AND_NETWORK_MANAGEMENT))) != 0U))
    {
        nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
    }
    else if (ResponseCapacity < 2U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        nrc = Dcm_Cbk_CommunicationControl(subFunction, Request[2]);
        if (nrc == 0U)
        {
            Response[0] = (uint8)(DCM_SID_COMMUNICATION_CONTROL + DCM_POSITIVE_OFFSET);
            Response[1] = subFunction;
            *ResponseLength = 2U;
        }
    }
    return nrc;
}

uint8 Dcm_DspReadDtcInformation(const uint8 * Request, uint32 RequestLength,
                                uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    uint8 availability = 0U;
    if (RequestLength != 3U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if (Dcm_Cbk_GetDtcStatusAvailability(&availability) != E_OK)
    {
        nrc = DCM_NRC_CONDITIONS_NOT_CORRECT;
    }
    else
    {
        const uint8 statusMask = Request[2];
        uint16 count = 0U;
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
        if (subFunction == DCM_DTC_REPORT_NUMBER_BY_STATUS_MASK)
        {
            if (ResponseCapacity >= 6U)
            {
                nrc = (Dcm_Cbk_CountDtcsByStatusMask(statusMask, &count) == E_OK)
                          ? 0U : DCM_NRC_CONDITIONS_NOT_CORRECT;
                if (nrc == 0U)
                {
                    Response[0] = (uint8)(DCM_SID_READ_DTC_INFORMATION + DCM_POSITIVE_OFFSET);
                    Response[1] = subFunction;
                    Response[2] = availability;
                    Response[3] = (uint8)(count >> 8);
                    Response[4] = (uint8)(count & 0xFFU);
                    *ResponseLength = 5U;
                }
            }
        }
        else if (subFunction == DCM_DTC_REPORT_BY_STATUS_MASK)
        {
            uint16 index = 0U;
            uint32 dtc = 0U;
            uint8 status = 0U;
            nrc = 0U;
            *ResponseLength = 3U;
            while ((nrc == 0U) && (Dcm_Cbk_GetDtcByStatusMask(statusMask, index, &dtc, &status) == E_OK))
            {
                if ((ResponseCapacity - *ResponseLength) < 4U)
                {
                    nrc = DCM_NRC_RESPONSE_TOO_LONG;
                }
                else
                {
                    Response[*ResponseLength] = (uint8)(dtc >> 16);
                    Response[*ResponseLength + 1U] = (uint8)(dtc >> 8);
                    Response[*ResponseLength + 2U] = (uint8)dtc;
                    Response[*ResponseLength + 3U] = status;
                    *ResponseLength += 4U;
                    index++;
                }
            }
            if (nrc == 0U)
            {
                Response[0] = (uint8)(DCM_SID_READ_DTC_INFORMATION + DCM_POSITIVE_OFFSET);
                Response[1] = subFunction;
                Response[2] = availability;
            }
        }
        else
        {
            nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
        }
    }
    return nrc;
}

uint8 Dcm_DspRoutineControl(const uint8 * Request, uint32 RequestLength,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 subFunction = (uint8)(Request[1] & 0x7FU);
    if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else if ((subFunction < DCM_ROUTINE_START) || (subFunction > DCM_ROUTINE_REQUEST_RESULTS))
    {
        nrc = DCM_NRC_SUBFUNCTION_NOT_SUPPORTED;
    }
    else if (ResponseCapacity < 4U)
    {
        nrc = DCM_NRC_RESPONSE_TOO_LONG;
    }
    else
    {
        const uint16 routineId = (uint16)(((uint16)Request[2] << 8) | (uint16)Request[3]);
        uint32 resultLength = ResponseCapacity - 4U;
        nrc = Dcm_Cbk_RoutineControl(subFunction, routineId, &Request[4], RequestLength - 4U,
                                     &Response[4], &resultLength, ResponseCapacity - 4U);
        if ((nrc == 0U) && (resultLength > (ResponseCapacity - 4U)))
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else if (nrc == 0U)
        {
            Response[0] = (uint8)(DCM_SID_ROUTINE_CONTROL + DCM_POSITIVE_OFFSET);
            Response[1] = subFunction;
            Response[2] = Request[2];
            Response[3] = Request[3];
            *ResponseLength = 4U + resultLength;
        }
    }
    return nrc;
}

uint8 Dcm_DspInputOutputControlByIdentifier(const uint8 * Request, uint32 RequestLength,
                                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    if (RequestLength < 4U)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        const uint16 did = (uint16)(((uint16)Request[1] << 8) | (uint16)Request[2]);
        const uint8 controlParameter = Request[3];
        const Dcm_DidRowType * row = Dcm_findDid(did);
        if (controlParameter > DCM_IO_CONTROL_SHORT_TERM_ADJUSTMENT)
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if ((row == NULL_PTR) || (row->DcmWrite == NULL_PTR))
        {
            nrc = DCM_NRC_REQUEST_OUT_OF_RANGE;
        }
        else if (((row->DcmWriteSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
                 || ((row->DcmWriteSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U))
        {
            nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
        }
        else if (ResponseCapacity < 4U)
        {
            nrc = DCM_NRC_RESPONSE_TOO_LONG;
        }
        else
        {
            nrc = Dcm_Cbk_InputOutputControl(did, controlParameter, &Request[4], RequestLength - 4U);
            if (nrc == 0U)
            {
                Response[0] = (uint8)(DCM_SID_INPUT_OUTPUT_CONTROL_BY_IDENTIFIER + DCM_POSITIVE_OFFSET);
                Response[1] = Request[1];
                Response[2] = Request[2];
                Response[3] = controlParameter;
                *ResponseLength = 4U;
            }
        }
    }
    return nrc;
}

uint8 Dcm_DspProcessRequest(const uint8 * Request, uint32 RequestLength, boolean Functional,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity)
{
    uint8 nrc = 0U;
    const uint8 serviceId = Request[0];
    const Dcm_ServiceRowType * row = NULL_PTR;
    uint8 index;

    *ResponseLength = 0U;
    for (index = 0U; index < Dcm_DslConfig()->DcmServiceRowCount; index++)
    {
        if (Dcm_DslConfig()->DcmServiceRows[index].DcmServiceId == serviceId)
        {
            row = &Dcm_DslConfig()->DcmServiceRows[index];
        }
    }

    if (Functional && !Dcm_answersFunctional(serviceId))
    {
        nrc = DCM_NRC_NO_RESPONSE;
    }
    else if (row == NULL_PTR)
    {
        nrc = DCM_NRC_SERVICE_NOT_SUPPORTED;
    }
    else if ((row->DcmSessionMask & DCM_SESSION_BIT(Dcm_Session)) == 0U)
    {
        nrc = DCM_NRC_SERVICE_NOT_SUPPORTED_IN_SESSION;
    }
    else if ((row->DcmSecurityMask & DCM_SECURITY_BIT(Dcm_Security)) == 0U)
    {
        nrc = DCM_NRC_SECURITY_ACCESS_DENIED;
    }
    else if (RequestLength < (uint32)row->DcmMinRequestLength)
    {
        nrc = DCM_NRC_INCORRECT_MESSAGE_LENGTH;
    }
    else
    {
        nrc = row->DcmHandler(Request, RequestLength, Response, ResponseLength, ResponseCapacity);
        if ((nrc == 0U) && row->DcmSubFunctionSuppression && (RequestLength > 1U) && ((Request[1] & 0x80U) != 0U))
        {
            nrc = DCM_NRC_NO_RESPONSE;
        }
    }
    return nrc;
}

#define DCM_STOP_SEC_CODE
#include "MemMap.h"
