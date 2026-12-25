/**
 * @file Dcm_Cbk_Stub.h
 * @module Dcm
 * @brief Implementation of the application callbacks for the host tests.
 * @description
 *   Stands in for the application: records the sessions it was told about
 *   and the reset it has to execute, serves two data identifiers and one
 *   security level with fixed seed and key.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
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
#define DCM_CBK_STUB_MAX_WRITE           (8U)
#define DCM_CBK_STUB_ROUTINE              (0x0301U)
#define DCM_CBK_STUB_DTC_FAILED           (0x123457UL) /* The event the setup reports as failed. */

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

/**
 * @brief Let the write callback refuse the next writes.
 * @param[in] refuse Non-zero to refuse.
 */
void Dcm_Cbk_Stub_RefuseWrite(int refuse);

/**
 * @brief Data of the last write.
 * @param[out] data Buffer to fill.
 * @param[in] capacity Capacity of the buffer.
 * @return Number of bytes written, 0 when nothing was written.
 */
unsigned int Dcm_Cbk_Stub_LastWrite(uint8 * data, unsigned int capacity);

/**
 * @brief Control type and communication type of the last request.
 * @param[out] type Communication type.
 * @return Control type, 0xFF when there was no request.
 */
uint8 Dcm_Cbk_Stub_LastCommunicationControl(uint8 * type);

/**
 * @brief Let the communication callback refuse the next requests.
 * @param[in] refuse Non-zero to refuse.
 */
void Dcm_Cbk_Stub_RefuseCommunicationControl(int refuse);

/**
 * @brief Routine control of the last request.
 * @param[out] options Options after the identifier.
 * @param[out] length Length of the options.
 * @return Control, 0xFF when there was no request.
 */
uint8 Dcm_Cbk_Stub_LastRoutineControl(const uint8 ** options, uint32 * length);

/**
 * @brief Input or output control of the last request.
 * @param[out] did Identifier.
 * @param[out] state State after the parameter.
 * @param[out] length Length of the state.
 * @return Control parameter, 0xFF when there was no request.
 */
uint8 Dcm_Cbk_Stub_LastIoControl(uint16 * did, const uint8 ** state, uint32 * length);

/**
 * @brief Write the writable identifier and remember the data.
 * @param[in] did Identifier, ignored.
 * @param[in] data Data of the tester.
 * @param[in] length Length of the data.
 * @return E_OK unless refused or longer than eight bytes.
 */
Std_ReturnType Dcm_Cbk_Stub_WriteSecret(uint16 did, const uint8 * data, uint32 length);

/**
 * @brief Set the time the get time callback reports.
 * @param[in] UnixTime Seconds since 1970.
 */
void Dcm_Cbk_Stub_SetTime(uint32 UnixTime);

/**
 * @brief Let the get time callback report no time.
 * @param[in] refuse Non-zero to fail.
 */
void Dcm_Cbk_Stub_RefuseTime(int refuse);

#endif /* DCM_CBK_STUB_H */

/**
 * @brief Let the request download callback fail every range.
 * @param[in] refuse Non-zero to fail.
 */
void Dcm_Cbk_Stub_RefuseDownload(int refuse);

/**
 * @brief Let the transfer data callback fail every block.
 * @param[in] refuse Non-zero to fail.
 */
void Dcm_Cbk_Stub_RefuseTransfer(int refuse);

/**
 * @brief Let the request transfer exit callback fail.
 * @param[in] refuse Non-zero to fail.
 */
void Dcm_Cbk_Stub_RefuseExit(int refuse);

/**
 * @brief Number of bytes the transfer data callback wrote since the last download.
 * @return The number of bytes.
 */
uint32 Dcm_Cbk_Stub_DownloadWritten(void);
