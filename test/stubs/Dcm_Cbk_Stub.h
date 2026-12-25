/**
 * @file Dcm_Cbk_Stub.h
 * @module Dcm
 * @brief Implementation of the application callbacks for the host tests.
 * @description
 *   Stands in for the application: records the sessions it was told about
 *   and the reset it has to execute, serves two data identifiers and one
 *   security level with fixed seed and key.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra Host-only test code. Not subject to MISRA C:2012.
 */
#ifndef DCM_CBK_STUB_H
#define DCM_CBK_STUB_H

#include "Std_Types.h"

/** Data identifiers served by the stub. */
#define DCM_CBK_STUB_DID_VERSION_INFO       (0xF190U)  /* Four bytes, every session. */
#define DCM_CBK_STUB_DID_SECRET             (0x0203U)  /* Four bytes, extended session and level 1 only. */

/** Seed and key of security level 1. */
#define DCM_CBK_STUB_SEED                  {0x11U, 0x22U, 0x33U, 0x44U}
#define DCM_CBK_STUB_KEY                   {0xA5U, 0x5AU, 0xA5U, 0x5AU}

/**
 * @brief Forget every record.
 */
void Dcm_Cbk_Stub_Reset(void);

/**
 * @brief Let the clear callback refuse every group.
 * @param[in] refuse Non-zero to refuse.
 */
void Dcm_Cbk_Stub_RefuseClear(int refuse);

/**
 * @brief Sessions the stub was told about, oldest first.
 * @param[in] index Index of the record.
 * @return Session identifier, 0 when there is no such record.
 */
uint8 Dcm_Cbk_Stub_SessionRecord(unsigned int index);

/**
 * @brief Number of session records.
 * @return Number of records.
 */
unsigned int Dcm_Cbk_Stub_SessionRecordCount(void);

/**
 * @brief Type of the last reset requested, 0 when none.
 * @return Reset type.
 */
uint8 Dcm_Cbk_Stub_LastReset(void);

/**
 * @brief Number of resets requested.
 * @return Number of resets.
 */
unsigned int Dcm_Cbk_Stub_ResetCount(void);

/**
 * @brief Group of the last clear request, 0 when none.
 * @return Group of DTCs.
 */
uint32 Dcm_Cbk_Stub_LastClearGroup(void);

/**
 * @brief Read one of the two identifiers.
 * @param[in] did Identifier.
 * @param[out] data Buffer to fill.
 * @param[in,out] length Capacity on entry, bytes written on exit.
 * @return E_OK, or E_NOT_OK for an unknown identifier.
 */
Std_ReturnType Dcm_Cbk_Stub_ReadDid(uint16 did, uint8 * data, uint16 * length);

/**
 * @brief Produce the seed of level 1.
 * @param[in] level Security level.
 * @param[out] seed Buffer for four bytes.
 * @return E_OK for level 1, otherwise E_NOT_OK.
 */
Std_ReturnType Dcm_Cbk_Stub_GetSeed(uint8 level, uint8 * seed);

/**
 * @brief Compare a key with the key of level 1.
 * @param[in] level Security level.
 * @param[in] key Key of the tester.
 * @param[in] length Length of the key.
 * @return E_OK when the key is correct.
 */
Std_ReturnType Dcm_Cbk_Stub_CompareKey(uint8 level, const uint8 * key, uint8 length);

#endif /* DCM_CBK_STUB_H */
