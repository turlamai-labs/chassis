/**
 * @file Fee.h
 * @module Fee
 * @brief Flash EEPROM emulation.
 * @description
 *   The emulation stores every block as a record: a header page followed
 *   by the data, both page-aligned. The newest record of a block wins.
 *   Records are appended to the active sector; when it is full the live
 *   blocks are copied into the next sector, which becomes the active one,
 *   and the other sectors are erased, so the wear spreads over the
 *   sectors. Every service runs its job to completion before it returns;
 *   the job result is kept for Fee_GetJobResult.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef FEE_H
#define FEE_H

#include "Std_Types.h"
#include "Fls_Types.h"
#include "Fee_Types.h"

/**
 * @brief Initialise the emulation and rebuild the index of the blocks.
 * @description Every sector is scanned for records; the newest record of every block is the one read afterwards. An erased region (no sector header) is formatted: every sector is erased and the first one becomes the active sector.
 * @param[in] ConfigPtr Configuration; must not be NULL_PTR.
 * @return E_OK when the emulation is ready, E_NOT_OK when the configuration is wrong.
 */
Std_ReturnType Fee_Init(const Fee_ConfigType * ConfigPtr);

/**
 * @brief Return the emulation to its start-up state.
 * @return E_OK.
 */
Std_ReturnType Fee_DeInit(void);

/**
 * @brief Write a block.
 * @description The write is skipped when the newest record already holds the same bytes. When the active sector has no room for the record, the live blocks are moved to the next sector first.
 * @param[in] BlockNumber Number of the block.
 * @param[in] DataPtr Bytes to store; must not be NULL_PTR.
 * @param[in] Length Bytes to store; at most the size of the block.
 * @return E_OK when the block was stored, E_NOT_OK when a parameter is wrong or the record does not fit into an empty sector.
 */
Std_ReturnType Fee_Write(Fee_BlockNumberType BlockNumber, const uint8 * DataPtr, uint16 Length);

/**
 * @brief Read a block.
 * @description The job result is MEMIF_BLOCK_INCONSISTENT when the block was never written or was invalidated.
 * @param[in] BlockNumber Number of the block.
 * @param[out] DataPtr Buffer that receives the bytes; must not be NULL_PTR.
 * @param[in] Length Capacity of the buffer; at most the size of the block.
 * @return E_OK when the job was accepted, E_NOT_OK when a parameter is wrong.
 */
Std_ReturnType Fee_Read(Fee_BlockNumberType BlockNumber, uint8 * DataPtr, uint16 Length);

/**
 * @brief Mark a block as deleted without erasing the flash.
 * @description The status byte of its newest record is cleared; a later read reports MEMIF_BLOCK_INCONSISTENT.
 * @param[in] BlockNumber Number of the block.
 * @return E_OK when the block is invalidated, E_NOT_OK when a parameter is wrong.
 */
Std_ReturnType Fee_InvalidateBlock(Fee_BlockNumberType BlockNumber);

/**
 * @brief Forget a block until the next write.
 * @description Only the index is changed; the flash is untouched. The next Fee_Write of the block stores the bytes even when they equal the forgotten record.
 * @param[in] BlockNumber Number of the block.
 * @return E_OK when the block is forgotten, E_NOT_OK when a parameter is wrong.
 */
Std_ReturnType Fee_EraseImmediateBlock(Fee_BlockNumberType BlockNumber);

/**
 * @brief Return the state of the emulation.
 * @return MEMIF_IDLE.
 */
MemIf_StatusType Fee_GetStatus(void);

/**
 * @brief Return the result of the job accepted last.
 * @return The job result.
 */
MemIf_JobResultType Fee_GetJobResult(void);

/**
 * @brief Progress a job; nothing to do, every job finishes inside its service.
 */
void Fee_MainFunction(void);

#endif /* FEE_H */

/** Development errors of the emulation, reported with the module identifier of the Fee. */
#define FEE_E_UNINIT                         (0x01U)
#define FEE_E_INVALID_BLOCK_NO              (0x02U)
#define FEE_E_INVALID_PARAM                  (0x03U)
#define FEE_E_INIT_FAILED                    (0x04U)
#define FEE_E_PARAM_POINTER                  (0x05U)
