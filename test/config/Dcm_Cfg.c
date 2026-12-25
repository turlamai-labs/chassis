/**
 * @file Dcm_Cfg.c
 * @module Dcm
 * @brief Configuration of the diagnostic manager used by the host tests.
 * @description
 *   Stands in for the file the configuration tool (casting) generates for
 *   a project. Two protocol rows (physical and functional requests), three
 *   sessions, security level 1, two readable identifiers and the six
 *   services of the first batch.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#include "Std_Types.h"
#include "Dcm_Cfg.h"
#include "Dcm_Cbk_Stub.h"
#include "Dcm_Services.h"

/* Maximal request lengths of the services; the service identifier and the sub-function or identifier. */
#define DCM_LEN_SID                      (1U)
#define DCM_LEN_SID_AND_SUB_FUNCTION     (2U)
#define DCM_LEN_SID_AND_DID              (3U)
#define DCM_LEN_SID_AND_GROUP            (4U)

static uint8 RxBufferPhysical[32U];
static uint8 RxBufferFunctional[8U];
static uint8 TxBuffer[32U];

static const Dcm_ProtocolRowType ProtocolRows[2] =
{
    { DCM_RX_SDU_DIAG_REQUEST_PHYSICAL, DCM_TX_SDU_DIAG_RESPONSE, STD_FALSE, RxBufferPhysical, 32U },
    { DCM_RX_SDU_DIAG_REQUEST_FUNCTIONAL, DCM_TX_SDU_DIAG_RESPONSE, STD_TRUE, RxBufferFunctional, 8U }
};

static const Dcm_SessionRowType SessionRows[3] =
{
    { DCM_SESSION_DEFAULT, 50U, 5000U },
    { DCM_SESSION_PROGRAMMING, 50U, 5000U },
    { DCM_SESSION_EXTENDED, 50U, 5000U }
};

static const Dcm_SecurityRowType SecurityRows[1] =
{
    { 1U, 4U, Dcm_Cbk_Stub_GetSeed, Dcm_Cbk_Stub_CompareKey }
};

static const Dcm_DidRowType DidRows[2] =
{
    { DCM_CBK_STUB_DID_VERSION_INFO, DCM_SESSION_MASK_ALL, DCM_SECURITY_MASK_ALL, Dcm_Cbk_Stub_ReadDid },
    { DCM_CBK_STUB_DID_SECRET, DCM_SESSION_MASK_EXTENDED, DCM_SECURITY_BIT(1U), Dcm_Cbk_Stub_ReadDid }
};

/* Handlers of the service layer, bound in Dcm_Dsp.c through this table. */
#define DCM_SERVICE(sid, sessions, security, length, suppression, handler) \
    { (sid), (sessions), (security), (length), (suppression), (handler) }

static const Dcm_ServiceRowType ServiceRows[6] =
{
    DCM_SERVICE(0x10U, DCM_SESSION_MASK_ALL, DCM_SECURITY_MASK_ALL, DCM_LEN_SID_AND_SUB_FUNCTION, STD_TRUE, Dcm_DspSessionControl),
    DCM_SERVICE(0x11U, DCM_SESSION_MASK_ALL, DCM_SECURITY_MASK_LOCKED | DCM_SECURITY_BIT(1U), DCM_LEN_SID_AND_SUB_FUNCTION, STD_FALSE, Dcm_DspEcuReset),
    DCM_SERVICE(0x14U, DCM_SESSION_MASK_ALL, DCM_SECURITY_MASK_LOCKED | DCM_SECURITY_BIT(1U), DCM_LEN_SID_AND_GROUP, STD_FALSE, Dcm_DspClearDiagnosticInformation),
    DCM_SERVICE(0x22U, DCM_SESSION_MASK_ALL, DCM_SECURITY_MASK_ALL, DCM_LEN_SID_AND_DID, STD_FALSE, Dcm_DspReadDataByIdentifier),
    DCM_SERVICE(0x27U, DCM_SESSION_MASK_DEFAULT | DCM_SESSION_MASK_EXTENDED, DCM_SECURITY_MASK_ALL, DCM_LEN_SID_AND_SUB_FUNCTION, STD_FALSE, Dcm_DspSecurityAccess),
    DCM_SERVICE(0x3EU, DCM_SESSION_MASK_ALL, DCM_SECURITY_MASK_ALL, DCM_LEN_SID_AND_SUB_FUNCTION, STD_TRUE, Dcm_DspTesterPresent)
};

const Dcm_ConfigType Dcm_Configuration =
{
    2U,
    3U,
    1U,
    2U,
    6U,
    3U,
    5000U,
    TxBuffer,
    32U,
    ProtocolRows,
    SessionRows,
    SecurityRows,
    DidRows,
    ServiceRows
};
