/**
 * @file Fbl.h
 * @module Fbl
 * @brief Interface of the flash boot loader.
 * @description
 *   The FBL owns the decision whether the application may start. On
 *   start-up the project calls Fbl_VerifyImage for each slot in the
 *   order of the configuration; the first slot that becomes
 *   FBL_IMAGE_VALID is started with Fbl_StartApplication. When no
 *   slot is valid the FBL stays active and offers the diagnostic
 *   services for flashing. The verification reads the image from the
 *   flash through Fls in chunks, hashes it with the Crypto service and
 *   verifies the signature with the public key of a Crypto key slot;
 *   the FBL holds no private key. The security version of the image
 *   must reach the minimum the project returns, so an older signed
 *   image cannot be installed to undo a fix. The verification is
 *   synchronous and blocking: the FBL runs it before the scheduler
 *   and the communication start.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef FBL_H
#define FBL_H
#include "Std_Types.h"
#include "Fls.h"
#include "Fbl_Types.h"

#define FBL_E_UNINIT                     (0x01U)  /* Service called before Fbl_Init. */
#define FBL_E_PARAM_POINTER              (0x02U)  /* Required pointer is NULL_PTR. */
#define FBL_E_INIT_FAILED                (0x03U)  /* A slot is empty, overlapping or does not fit the image layout. */
#define FBL_E_INVALID_SLOT               (0x04U)  /* Slot id outside the configuration. */
#define FBL_E_NOT_VERIFIED               (0x05U)  /* Fbl_StartApplication on a slot that is not FBL_IMAGE_VALID. */
#define FBL_E_START_FAILED               (0x06U)  /* The start callback returned. */

/**
 * @brief Bind the configuration and mark every slot as not verified.
 * @description Fls and Crypto must be initialised before. Every slot
 *   must hold at least one header and one signature and must not
 *   overlap another slot; otherwise FBL_E_INIT_FAILED is reported and
 *   the previous configuration stays bound.
 * @serviceId 0x01
 * @srs SRS_Fbl_00001
 * @param[in] ConfigPtr Configuration; must not be NULL_PTR.
 * @return E_OK when the configuration was bound, E_NOT_OK when it was rejected.
 */
Std_ReturnType Fbl_Init(const Fbl_ConfigType * ConfigPtr);

/**
 * @brief Verify the image of one slot from the flash.
 * @description The image is complete when the header is well formed,
 *   the complete flag is set, the security version reaches the
 *   minimum of the ECU and the signature matches the public key. The
 *   result is kept for Fbl_GetImageState and Fbl_GetVerifyResult.
 *   Verifying again replaces the previous result.
 * @serviceId 0x02
 * @srs SRS_Fbl_00002 SRS_Fbl_00003 SRS_Fbl_00004
 * @param[in] SlotId Index of the slot in FblSlots.
 * @return E_OK when the image is valid, E_NOT_OK when it was rejected or the slot id is wrong.
 */
Std_ReturnType Fbl_VerifyImage(uint8 SlotId);

/**
 * @brief Return the state of one slot after its last verification.
 * @serviceId 0x03
 * @srs SRS_Fbl_00002
 * @param[in] SlotId Index of the slot in FblSlots.
 * @return The state; FBL_IMAGE_UNKNOWN for a wrong slot id or before the first verification.
 */
Fbl_ImageStateType Fbl_GetImageState(uint8 SlotId);

/**
 * @brief Return the reason the last verification of one slot failed.
 * @serviceId 0x04
 * @srs SRS_Fbl_00002
 * @param[in] SlotId Index of the slot in FblSlots.
 * @return The reason; FBL_VERIFY_OK when the image is valid or nothing was verified.
 */
Fbl_VerifyResultType Fbl_GetVerifyResult(uint8 SlotId);

/**
 * @brief Start the application of one verified slot.
 * @description The image of the slot must be FBL_IMAGE_VALID. The
 *   start callback receives the entry address of the slot and does not
 *   return; when it returns the FBL reports FBL_E_START_FAILED.
 * @serviceId 0x05
 * @srs SRS_Fbl_00005
 * @param[in] SlotId Index of the slot in FblSlots.
 * @return E_OK when the callback returned after a successful handover, E_NOT_OK when the image is not valid or the start failed.
 */
Std_ReturnType Fbl_StartApplication(uint8 SlotId);
/**
 * @brief Return the flash range of one slot.
 * @serviceId 0x06
 * @srs SRS_Fbl_00001
 * @param[in] SlotId Index of the slot in FblSlots.
 * @param[out] BaseAddressPtr Receives the first flash address of the slot.
 * @param[out] SizePtr Receives the size of the slot in bytes.
 * @return E_OK when the slot exists, E_NOT_OK for a wrong slot id or before Fbl_Init.
 */
Std_ReturnType Fbl_GetSlotRange(uint8 SlotId, Fls_AddressType * BaseAddressPtr, Fls_LengthType * SizePtr);
/**
 * @brief Return the security version of the verified image of one slot.
 * @description Only a slot that is FBL_IMAGE_VALID has a version the
 *   signature covers; every other state returns E_NOT_OK.
 * @serviceId 0x07
 * @srs SRS_Fbl_00004
 * @param[in] SlotId Index of the slot in FblSlots.
 * @param[out] VersionPtr Receives the security version from the image header.
 * @return E_OK when the image of the slot is valid, E_NOT_OK otherwise.
 */
Std_ReturnType Fbl_GetSecurityVersion(uint8 SlotId, uint32 * VersionPtr);

#endif /* FBL_H */
