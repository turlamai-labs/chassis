/**
 * @file Fls.h
 * @module Fls
 * @brief Flash driver interface.
 * @description
 *   Every job returns E_OK when the driver accepted it and E_NOT_OK when
 *   the parameters are wrong or the driver is busy; the result of the
 *   accepted job is read with Fls_GetJobResult once Fls_GetStatus is
 *   MEMIF_IDLE. A chip port finishes the job either before the call
 *   returns or in Fls_MainFunction; the user of the driver never assumes
 *   which one. Reads and writes may start at any address; writes program
 *   one page at a time and erase resets whole sectors to 0xFF.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef FLS_H
#define FLS_H

#include "Std_Types.h"
#include "Fls_Types.h"

/**
 * @brief Initialise the driver with the geometry of its flash area.
 * @param[in] ConfigPtr Geometry of the area; must not be NULL_PTR.
 * @return E_OK when the driver was initialised, E_NOT_OK when ConfigPtr is NULL_PTR.
 */
Std_ReturnType Fls_Init(const Fls_ConfigType * ConfigPtr);

/**
 * @brief Copy Length bytes of the flash area to memory.
 * @description The job result is MEMIF_JOB_OK when the range lies inside the area.
 * @param[in] SourceAddress First byte to read, as an offset from the base address.
 * @param[out] TargetAddressPtr Buffer that receives the bytes; must not be NULL_PTR.
 * @param[in] Length Number of bytes to read.
 * @return E_OK when the job was accepted, E_NOT_OK when the driver is busy or a parameter is wrong.
 */
Std_ReturnType Fls_Read(Fls_AddressType SourceAddress, uint8 * TargetAddressPtr, Fls_LengthType Length);

/**
 * @brief Program Length bytes of the flash area.
 * @description Programming clears bits; bytes written over bytes that are not 0xFF are read back and the job result is MEMIF_JOB_FAILED when the flash does not hold the requested data afterwards.
 * @param[in] TargetAddress First byte to program, as an offset from the base address.
 * @param[in] SourceAddressPtr Bytes to program; must not be NULL_PTR.
 * @param[in] Length Number of bytes to program; at most FlsMaxWriteLength.
 * @return E_OK when the job was accepted, E_NOT_OK when the driver is busy or a parameter is wrong.
 */
Std_ReturnType Fls_Write(Fls_AddressType TargetAddress, const uint8 * SourceAddressPtr, Fls_LengthType Length);

/**
 * @brief Compare Length bytes of the flash area with memory.
 * @description The job result is MEMIF_JOB_OK when every byte is equal and MEMIF_JOB_FAILED at the first difference.
 * @param[in] SourceAddress First byte of the flash range, as an offset from the base address.
 * @param[in] TargetAddressPtr Bytes to compare with; must not be NULL_PTR.
 * @param[in] Length Number of bytes to compare.
 * @return E_OK when the job was accepted, E_NOT_OK when the driver is busy or a parameter is wrong.
 */
Std_ReturnType Fls_Compare(Fls_AddressType SourceAddress, const uint8 * TargetAddressPtr, Fls_LengthType Length);

/**
 * @brief Reset the sectors that hold the addressed range to 0xFF.
 * @description Every sector that overlaps [TargetAddress, TargetAddress + Length) is erased.
 * @param[in] TargetAddress First byte of the range, as an offset from the base address.
 * @param[in] Length Number of bytes of the range.
 * @return E_OK when the job was accepted, E_NOT_OK when the driver is busy or a parameter is wrong.
 */
Std_ReturnType Fls_Erase(Fls_AddressType TargetAddress, Fls_LengthType Length);

/**
 * @brief Cancel the job in progress.
 * @description The job result of the canceled job is MEMIF_JOB_CANCELED.
 */
void Fls_Cancel(void);

/**
 * @brief Return the state of the driver.
 * @return MEMIF_IDLE when no job is in progress, MEMIF_BUSY otherwise.
 */
MemIf_StatusType Fls_GetStatus(void);

/**
 * @brief Return the result of the job accepted last.
 * @return The job result; MEMIF_JOB_PENDING when no job finished yet.
 */
MemIf_JobResultType Fls_GetJobResult(void);

/**
 * @brief Progress a job the chip port does not finish inside the service call.
 */
void Fls_MainFunction(void);

#endif /* FLS_H */
