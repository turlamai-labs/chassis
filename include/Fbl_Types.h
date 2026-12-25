/**
 * @file Fbl_Types.h
 * @module Fbl
 * @brief Types of the flash boot loader.
 * @description
 *   An application image starts with a fixed header and ends with an
 *   ECDSA P-256 signature. The signature is taken over SHA-256 of the
 *   header followed by the payload, so the length and the security
 *   version in the header cannot be changed without breaking it. The
 *   FBL verifies the image from the flash with the Crypto service and
 *   the public key of a key slot; the private key never enters the
 *   ECU. Multi-byte fields of the header are little-endian.
 *
 *       offset  size  content
 *       0       8     magic "CHASIMG", 0x00
 *       8       2     format version, 1
 *       10      2     header size, 64
 *       12      4     image length: header and payload, without the signature
 *       16      4     security version: anti-rollback counter, increases per release
 *       20      4     flags: bit 0 set when the image is complete, other bits zero
 *       24      40    reserved, zero
 *       64      n     payload
 *       64 + n  64    signature r || s
 *
 *   The image length is a multiple of 8 so that the flashing writes the
 *   image in whole flash pages.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#ifndef FBL_TYPES_H
#define FBL_TYPES_H
#define FBL_MODULE_ID                   (0x0029U)
#include "Std_Types.h"
#include "Fls.h"

/** Size of the image header in bytes. */
#define FBL_HEADER_SIZE                 (64U)
/** Size of the ECDSA P-256 signature r || s in bytes. */
#define FBL_SIGNATURE_SIZE             (64U)
/** Format version of the image written by the signing tool. */
#define FBL_FORMAT_VERSION              (1U)
/** Flag of a complete image; an image without it was not activated. */
#define FBL_FLAG_COMPLETE               (0x00000001UL)

/**
 * @brief Result of the verification of one image.
 */
typedef enum
{
    FBL_IMAGE_UNKNOWN = 0,     /* Not verified since the last Fbl_Init. */
    FBL_IMAGE_VALID,          /* Header, signature and security version accepted. */
    FBL_IMAGE_EMPTY,          /* The slot holds no image header. */
    FBL_IMAGE_INVALID         /* Header, signature or security version rejected. */
} Fbl_ImageStateType;

/**
 * @brief Reason the last verification of a slot failed; FBL_VERIFY_OK when it passed.
 */
typedef enum
{
    FBL_VERIFY_OK = 0,
    FBL_VERIFY_READ_FAILED,        /* Fls_Read did not deliver the requested bytes. */
    FBL_VERIFY_EMPTY_SLOT,         /* The start of the slot is erased flash: no image was installed. */
    FBL_VERIFY_NO_HEADER,          /* Magic wrong: the slot holds data that is not an image. */
    FBL_VERIFY_BAD_LENGTH,         /* Image length inconsistent with the header or the slot. */
    FBL_VERIFY_INCOMPLETE,         /* The complete flag is not set. */
    FBL_VERIFY_ROLLBACK,           /* Security version below the minimum of the ECU. */
    FBL_VERIFY_HASH_FAILED,        /* The Crypto service could not hash the image. */
    FBL_VERIFY_SIGNATURE_REJECTED   /* The signature does not match the public key. */
} Fbl_VerifyResultType;

/**
 * @brief One image slot in the flash.
 */
typedef struct
{
    Fls_AddressType FblBaseAddress;       /* Offset of the first header byte in the Fls area. */
    Fls_LengthType FblSize;               /* Size of the slot; the image with signature must fit. */
    Fls_AddressType FblEntryAddress;      /* Value handed to the start callback; the chip port decides what it means. */
} Fbl_SlotType;

/**
 * @brief Project callback that hands over to the application.
 * @description The FBL has verified the image before it calls the callback.
 *   The callback does not return when the application starts; when it
 *   returns, Fbl_StartApplication reports FBL_E_START_FAILED.
 * @param[in] EntryAddress FblEntryAddress of the started slot.
 */
typedef void (*Fbl_StartApplicationType)(Fls_AddressType EntryAddress);

/**
 * @brief Project callback that returns the lowest security version the ECU accepts.
 * @description The value comes from a counter the ECU keeps across flashes
 *   and resets (OTP, a protected NvM block or a monotonic counter). The
 *   FBL refuses an image whose security version is lower.
 * @return The minimum accepted security version.
 */
typedef uint32 (*Fbl_GetMinimumSecurityVersionType)(void);

/**
 * @brief Complete configuration of the boot loader.
 */
typedef struct
{
    uint8 FblSlotCount;                                   /* Number of entries in FblSlots (1..255). */
    uint8 FblVerificationKeyId;                            /* Crypto key slot with the image verification public key. */
    const Fbl_SlotType * FblSlots;                         /* Image slots, in the order the FBL tries them. */
    Fbl_StartApplicationType FblStartApplication;         /* Chip port handover to the application. */
    Fbl_GetMinimumSecurityVersionType FblGetMinimumSecurityVersion;  /* Anti-rollback counter of the ECU. */
} Fbl_ConfigType;

#endif /* FBL_TYPES_H */
