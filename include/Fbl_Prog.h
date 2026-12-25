/**
 * @file Fbl_Prog.h
 * @module Fbl_Prog
 * @brief Programming side of the flash boot loader: download and verification routines.
 * @description
 *   Fbl_Prog sits between the diagnostic callbacks of Dcm_Cbk.h and the
 *   FBL. It implements the three download callbacks of the Dcm (0x34,
 *   0x36, 0x37): a download must stay inside one image slot, is erased
 *   in blocks of the flash, and is written through Fls. It implements
 *   two routine controls of the programming session: the programming
 *   dependency check (0xFF01) is handed to the project, and the memory
 *   check (0xFF02) runs the signature verification of the FBL on the
 *   downloaded slot. When the memory check passes, the security
 *   version of the new image becomes the anti-rollback counter of the
 *   ECU, so an older image can no longer boot or be verified. The
 *   counter is stored by the project callbacks; a block in Fee or
 *   one-time programmable bits both fit.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef FBL_PROG_H
#define FBL_PROG_H
#include "Std_Types.h"
#include "Fls.h"
#include "Dcm_Types.h"

#define FBL_PROG_MODULE_ID               (0x002AU)
#define FBL_PROG_E_UNINIT                (0x01U)  /* Service called before Fbl_Prog_Init. */
#define FBL_PROG_E_PARAM_POINTER         (0x02U)  /* Required pointer is NULL_PTR. */
#define FBL_PROG_E_INIT_FAILED           (0x03U)  /* Target slot or erase block is not usable. */

/** ISO 14229 routine identifiers of the programming session. */
#define FBL_PROG_RID_CHECK_DEPENDENCIES  (0xFF01U)
#define FBL_PROG_RID_CHECK_MEMORY        (0xFF02U)

/** Result byte of the memory check routine: the Fbl_VerifyResultType of the slot. */
#define FBL_PROG_MEMORY_OK               (0x00U)

typedef Std_ReturnType (*Fbl_ProgCheckDependenciesType)(void);
typedef Std_ReturnType (*Fbl_ProgReadCounterType)(uint32 * VersionPtr);
typedef Std_ReturnType (*Fbl_ProgCommitCounterType)(uint32 Version);

/**
 * @brief Configuration of the programming side of the FBL.
 */
typedef struct
{
    uint8 FblProgTargetSlot;                              /* Index in FblSlots a download writes to. */
    Fls_LengthType FblProgEraseBlockSize;                  /* Erase granularity of the flash in bytes. */
    Fbl_ProgCheckDependenciesType FblProgCheckDependencies; /* Project check that the ECU may run the new image. */
    Fbl_ProgReadCounterType FblProgReadCounter;            /* Reads the persisted anti-rollback counter. */
    Fbl_ProgCommitCounterType FblProgCommitCounter;         /* Persists a raised anti-rollback counter. */
} Fbl_ProgConfigType;

/**
 * @brief Bind the configuration and end any download.
 * @description The FBL must be initialised before. The target slot must
 *   exist and the erase block size must not be zero; otherwise
 *   FBL_PROG_E_INIT_FAILED is reported and the previous configuration
 *   stays bound.
 * @serviceId 0x01
 * @srs SRS_Fbl_00006
 * @param[in] ConfigPtr Configuration; must not be NULL_PTR.
 * @return E_OK when the configuration was bound, E_NOT_OK when it was rejected.
 */
Std_ReturnType Fbl_Prog_Init(const Fbl_ProgConfigType * ConfigPtr);
/**
 * @brief Dcm_Cbk_RequestDownload: erase the announced range of the target slot.
 * @description The range must lie inside the target slot, start at an
 *   erase block and cover whole erase blocks; it is erased through Fls.
 * @serviceId 0x02
 * @srs SRS_Fbl_00006
 * @param[in] Address First flash address of the download.
 * @param[in] Size Number of bytes the tester announced.
 * @return 0 when the range was erased, otherwise the negative response code.
 */
uint8 Fbl_Prog_RequestDownload(uint32 Address, uint32 Size);
/**
 * @brief Dcm_Cbk_TransferData: write one block at the end of the download.
 * @description The address must be the first byte after the bytes
 *   written so far.
 * @serviceId 0x03
 * @srs SRS_Fbl_00006
 * @param[in] Address Flash address of the block.
 * @param[in] Data Block bytes.
 * @param[in] Length Number of bytes.
 * @return 0 when the block was written, otherwise the negative response code.
 */
uint8 Fbl_Prog_TransferData(uint32 Address, const uint8 * Data, uint32 Length);
/**
 * @brief Dcm_Cbk_RequestTransferExit: end a download that is complete.
 * @description Every announced byte must have been written.
 * @serviceId 0x04
 * @srs SRS_Fbl_00006
 * @param[in] Address First flash address of the download.
 * @param[in] Transferred Number of bytes written.
 * @param[in] Size Number of bytes the tester announced.
 * @return 0 when the download ended, otherwise the negative response code.
 */
uint8 Fbl_Prog_RequestTransferExit(uint32 Address, uint32 Transferred, uint32 Size);
/**
 * @brief Dcm_Cbk_RoutineControl for the programming routines.
 * @description Both routines only accept DCM_ROUTINE_START without
 *   options. The memory check answers one result byte: 0 when the
 *   image of the target slot verified, otherwise its Fbl_VerifyResultType.
 * @serviceId 0x05
 * @srs SRS_Fbl_00007 SRS_Fbl_00008
 * @param[in] Control One of DCM_ROUTINE_*.
 * @param[in] RoutineId Identifier of the routine.
 * @param[in] Data Options the tester sent after the identifier.
 * @param[in] Length Length of the options in bytes.
 * @param[out] Result Buffer for the result record of the routine.
 * @param[in,out] ResultLength Capacity of the buffer on entry, number of
 *                 bytes written on exit; zero for no record.
 * @param[in] ResultCapacity Unused; kept for the callback signature.
 * @return 0 when the routine accepted the control, otherwise the negative
 *         response code to send.
 */
uint8 Fbl_Prog_RoutineControl(uint8 Control, uint16 RoutineId, const uint8 * Data, uint32 Length,
                              uint8 * Result, uint32 * ResultLength, uint32 ResultCapacity);

#endif /* FBL_PROG_H */
