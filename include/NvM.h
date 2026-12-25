/**
 * @file NvM.h
 * @module NvM
 * @brief NVRAM manager.
 * @description
 *   A request is queued and NvM_MainFunction runs it: a write stores
 *   the bytes of the RAM block (or the given buffer) in the Fee, a read
 *   copies the stored bytes into the RAM block (or the given buffer) and
 *   checks the result of the Fee. A block with a redundant copy is
 *   written to both Fee blocks and read from the one that is consistent.
 *   A block with initial values gets them when the Fee holds no valid
 *   data and nothing was written since the start-up. The result of the
 *   last request of a block is read with NvM_GetErrorStatus; the
 *   callbacks of the configuration are called after every finished job.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef NVM_H
#define NVM_H

#include "Std_Types.h"
#include "NvM_Types.h"

/**
 * @brief Initialise the manager.
 * @description Every block's status becomes NVM_REQ_NOT_OK; the Fee must be initialised before.
 * @param[in] ConfigPtr Configuration; must not be NULL_PTR.
 * @return E_OK when the manager is ready, E_NOT_OK when the configuration is wrong.
 */
Std_ReturnType NvM_Init(const NvM_ConfigType * ConfigPtr);

/**
 * @brief Return the manager to its start-up state.
 * @return E_OK.
 */
Std_ReturnType NvM_DeInit(void);

/**
 * @brief Queue the write of a block.
 * @description The bytes are read by NvM_MainFunction, so the buffer must stay valid until then. A write replaces an older queued write of the same block.
 * @param[in] BlockId Identifier of the block.
 * @param[in] SrcPtr Bytes to store; NULL_PTR for the RAM block of the descriptor.
 * @return E_OK when the request was queued, E_NOT_OK when the block is not writable or a parameter is wrong.
 */
Std_ReturnType NvM_WriteBlock(NvM_BlockIdType BlockId, const uint8 * SrcPtr);

/**
 * @brief Queue the read of a block.
 * @description A read replaces an older queued read of the same block.
 * @param[in] BlockId Identifier of the block.
 * @param[out] DestPtr Buffer that receives the bytes; NULL_PTR for the RAM block of the descriptor.
 * @return E_OK when the request was queued, E_NOT_OK when a parameter is wrong.
 */
Std_ReturnType NvM_ReadBlock(NvM_BlockIdType BlockId, uint8 * DestPtr);

/**
 * @brief Mark a block as deleted in the Fee.
 * @description Both Fee blocks of a redundant block are invalidated.
 * @param[in] BlockId Identifier of the block.
 * @return E_OK when the block is invalidated, E_NOT_OK when a parameter is wrong or the Fee failed.
 */
Std_ReturnType NvM_InvalidateNvBlock(NvM_BlockIdType BlockId);

/**
 * @brief Remove every queued request.
 * @description The status of the blocks whose requests were removed becomes NVM_REQ_CANCELED.
 */
void NvM_CancelJobs(void);

/**
 * @brief Return the result of the last request of a block.
 * @param[in] BlockId Identifier of the block.
 * @param[out] RequestResultPtr Receives the result; must not be NULL_PTR.
 * @return E_OK when the result was read, E_NOT_OK when a parameter is wrong.
 */
Std_ReturnType NvM_GetErrorStatus(NvM_BlockIdType BlockId, NvM_RequestResultType * RequestResultPtr);

/**
 * @brief Run the queued requests: writes before reads, one request at a time.
 */
void NvM_MainFunction(void);

#endif /* NVM_H */

/** Development errors of the manager, reported with the module identifier of the NvM. */
#define NVM_E_UNINIT                         (0x01U)
#define NVM_E_INVALID_BLOCK_ID               (0x02U)
#define NVM_E_INVALID_PARAM                  (0x03U)
#define NVM_E_INIT_FAILED                    (0x04U)
#define NVM_E_PARAM_POINTER                  (0x05U)
