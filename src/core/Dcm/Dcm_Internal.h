/**
 * @file Dcm_Internal.h
 * @module Dcm
 * @brief State of the diagnostic manager shared by its two layers.
 * @description
 *   Dcm_Dsl.c owns the state and the buffers, Dcm_Dsp.c only reads the
 *   request and writes the response. Both are compiled as one module.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef DCM_INTERNAL_H
#define DCM_INTERNAL_H

#include "Std_Types.h"
#include "Dcm.h"
#include "Crypto.h"

/** Active session and security level; written by the service layer only. */
extern uint8 Dcm_Session;
extern uint8 Dcm_Security;

/**
 * @brief Process one complete request.
 * @param[in] Request Request starting with the service identifier.
 * @param[in] RequestLength Length of the request in bytes.
 * @param[in] Functional The request was functionally addressed.
 * @param[out] Response Buffer for the response.
 * @param[out] ResponseLength Number of bytes written.
 * @param[in] ResponseCapacity Capacity of the response buffer.
 * @return 0 for a positive response, otherwise the NRC or DCM_NRC_NO_RESPONSE.
 */
uint8 Dcm_DspProcessRequest(const uint8 * Request, uint32 RequestLength, boolean Functional,
                            uint8 * Response, uint32 * ResponseLength, uint32 ResponseCapacity);

/**
 * @brief Look up a session row.
 * @param[in] Session Session identifier.
 * @return The row or NULL_PTR.
 */
const Dcm_SessionRowType * Dcm_DslFindSession(uint8 Session);

/**
 * @brief Look up a security row.
 * @param[in] Level Security level.
 * @return The row or NULL_PTR.
 */
const Dcm_SecurityRowType * Dcm_DslFindSecurity(uint8 Level);

/**
 * @brief The configuration Dcm_Init received.
 * @return The configuration.
 */
const Dcm_ConfigType * Dcm_DslConfig(void);

/**
 * @brief Restart the S3 time of the active session.
 */
void Dcm_DslRestartS3(void);

/**
 * @brief Switch the session and reset the security state and any download.
 * @param[in] session The new diagnostic session.
 */
void Dcm_DslEnterSession(uint8 session);

/**
 * @brief Execute a reset once the positive response has been transmitted.
 * @param[in] ResetType One of DCM_RESET_*.
 */
void Dcm_DslRequestReset(uint8 ResetType);

/** Number of wrong keys since the last seed; written by the service layer. */
extern uint8 Dcm_WrongKeys;

/** 1 while a download is in progress: 0x34 was accepted and 0x37 is pending. */
extern uint8 Dcm_DownloadActive;
/** First address, announced size, bytes written so far and next block sequence counter of the download. */
extern uint32 Dcm_DownloadAddress;
extern uint32 Dcm_DownloadSize;
extern uint32 Dcm_DownloadTransferred;
extern uint8 Dcm_DownloadBlockCounter;
/** Largest data part of one block the buffers can take. */
extern uint16 Dcm_DownloadMaxBlockSize;

/**
 * @brief Bytes every block of a download carries after its data.
 * @param[in] Config The configuration of the diagnostic manager.
 * @return The length of the MAC or the signature, 0 when the blocks are not protected.
 */
uint8 Dcm_DspDownloadProofLength(const Dcm_ConfigType * Config);

/** 1 when a certificate was accepted and the challenge of 0x29 is open. */
extern uint8 Dcm_AuthPending;

/** The open challenge of 0x29, CRYPTO_SHA256_DIGEST_SIZE bytes. */
extern uint8 Dcm_AuthChallenge[CRYPTO_SHA256_DIGEST_SIZE];

/** Level whose seed was requested last, 0 when none. */
extern uint8 Dcm_SeedLevel;

#endif /* DCM_INTERNAL_H */
