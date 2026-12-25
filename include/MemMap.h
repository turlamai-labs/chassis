/**
 * @file MemMap.h
 * @module MemMap
 * @brief Memory section control for module source files.
 * @description
 *   A module source file selects a section by defining the matching START
 *   macro and including this file, and ends the section by defining the
 *   matching STOP macro and including this file again. This file has no
 *   include guard on purpose: every include must take effect.
 *
 *   The default mapping below is empty and leaves everything in the
 *   compiler's default sections, which is what host unit tests need. A
 *   target port provides its own MemMap.h that defines the same macros
 *   with the target-specific pragmas. Every macro is undefined after use
 *   so that a stale START macro cannot leak into the next module.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

/* Executable code */
#ifdef CRC_START_SEC_CODE
#undef CRC_START_SEC_CODE
#endif

#ifdef CRC_STOP_SEC_CODE
#undef CRC_STOP_SEC_CODE
#endif

#ifdef DET_START_SEC_CODE
#undef DET_START_SEC_CODE
#endif

#ifdef DET_STOP_SEC_CODE
#undef DET_STOP_SEC_CODE
#endif

/* Constants placed in non-volatile memory */
#ifdef CRC_START_SEC_CONST
#undef CRC_START_SEC_CONST
#endif

#ifdef CRC_STOP_SEC_CONST
#undef CRC_STOP_SEC_CONST
#endif

/* Variables initialized to zero */
#ifdef DET_START_SEC_VAR_ZERO_INIT_8
#undef DET_START_SEC_VAR_ZERO_INIT_8
#endif

#ifdef DET_STOP_SEC_VAR_ZERO_INIT_8
#undef DET_STOP_SEC_VAR_ZERO_INIT_8
#endif

#ifdef FBL_START_SEC_VAR_ZERO_INIT_8
#undef FBL_START_SEC_VAR_ZERO_INIT_8
#endif

#ifdef FBL_STOP_SEC_VAR_ZERO_INIT_8
#undef FBL_STOP_SEC_VAR_ZERO_INIT_8
#endif

#ifdef FBL_PROG_START_SEC_VAR_ZERO_INIT_8
#undef FBL_PROG_START_SEC_VAR_ZERO_INIT_8
#endif

#ifdef FBL_PROG_STOP_SEC_VAR_ZERO_INIT_8
#undef FBL_PROG_STOP_SEC_VAR_ZERO_INIT_8
#endif

/* Transport protocol (CanTp) */

/* Executable code */
#ifdef TPM_START_SEC_CODE
#undef TPM_START_SEC_CODE
#endif

#ifdef TPM_STOP_SEC_CODE
#undef TPM_STOP_SEC_CODE
#endif

/* Configuration data */
#ifdef TPM_START_SEC_CONFIG_DATA
#undef TPM_START_SEC_CONFIG_DATA
#endif

#ifdef TPM_STOP_SEC_CONFIG_DATA
#undef TPM_STOP_SEC_CONFIG_DATA
#endif

/* Transport protocol (CanTp) */

/* Executable code */
#ifdef CANTP_START_SEC_CODE
#undef CANTP_START_SEC_CODE
#endif

#ifdef CANTP_STOP_SEC_CODE
#undef CANTP_STOP_SEC_CODE
#endif

/* Configuration data */
#ifdef CANTP_START_SEC_CONFIG_DATA
#undef CANTP_START_SEC_CONFIG_DATA
#endif

#ifdef CANTP_STOP_SEC_CONFIG_DATA
#undef CANTP_STOP_SEC_CONFIG_DATA
#endif

/* CAN interface (CanIf) and PDU router (PduR); both only have code,
   their configuration is generated in <Module>_Cfg.c. */

#ifdef CANIF_START_SEC_CODE
#undef CANIF_START_SEC_CODE
#endif

#ifdef CANIF_STOP_SEC_CODE
#undef CANIF_STOP_SEC_CODE
#endif

#ifdef PDUR_START_SEC_CODE
#undef PDUR_START_SEC_CODE
#endif

#ifdef PDUR_STOP_SEC_CODE
#undef PDUR_STOP_SEC_CODE
#endif

/* Ethernet driver interface (Eth) */
#ifdef ETH_START_SEC_CODE
#undef ETH_START_SEC_CODE
#endif

#ifdef ETH_STOP_SEC_CODE
#undef ETH_STOP_SEC_CODE
#endif

/* Ethernet interface (EthIf) */
#ifdef ETHIF_START_SEC_CODE
#undef ETHIF_START_SEC_CODE
#endif

#ifdef ETHIF_STOP_SEC_CODE
#undef ETHIF_STOP_SEC_CODE
#endif

#ifdef ETHIF_START_SEC_VAR_ZERO_INIT_8
#undef ETHIF_START_SEC_VAR_ZERO_INIT_8
#endif

#ifdef ETHIF_STOP_SEC_VAR_ZERO_INIT_8
#undef ETHIF_STOP_SEC_VAR_ZERO_INIT_8
#endif

/* TCP/IP abstraction (TcpIp) */
#ifdef TCPIP_START_SEC_CODE
#undef TCPIP_START_SEC_CODE
#endif

#ifdef TCPIP_STOP_SEC_CODE
#undef TCPIP_STOP_SEC_CODE
#endif

#ifdef TCPIP_START_SEC_VAR_ZERO_INIT_8
#undef TCPIP_START_SEC_VAR_ZERO_INIT_8
#endif

#ifdef TCPIP_STOP_SEC_VAR_ZERO_INIT_8
#undef TCPIP_STOP_SEC_VAR_ZERO_INIT_8
#endif

/* Socket adaptor (SoAd) */
#ifdef SOAD_START_SEC_CODE
#undef SOAD_START_SEC_CODE
#endif

#ifdef SOAD_STOP_SEC_CODE
#undef SOAD_STOP_SEC_CODE
#endif

#ifdef SOAD_START_SEC_VAR_ZERO_INIT_8
#undef SOAD_START_SEC_VAR_ZERO_INIT_8
#endif

#ifdef SOAD_STOP_SEC_VAR_ZERO_INIT_8
#undef SOAD_STOP_SEC_VAR_ZERO_INIT_8
#endif

/* DoIP server (DoIP) */
#ifdef DOIP_START_SEC_CODE
#undef DOIP_START_SEC_CODE
#endif

#ifdef DOIP_STOP_SEC_CODE
#undef DOIP_STOP_SEC_CODE
#endif

#ifdef DOIP_START_SEC_VAR_ZERO_INIT_8
#undef DOIP_START_SEC_VAR_ZERO_INIT_8
#endif

#ifdef DOIP_STOP_SEC_VAR_ZERO_INIT_8
#undef DOIP_STOP_SEC_VAR_ZERO_INIT_8
#endif

/* Diagnostic manager (Dcm) */

/* Executable code */
#ifdef DCM_START_SEC_CODE
#undef DCM_START_SEC_CODE
#endif

#ifdef DCM_STOP_SEC_CODE
#undef DCM_STOP_SEC_CODE
#endif


/* Diagnostic event manager (Dem) */

/* Executable code */
#ifdef DEM_START_SEC_CODE
#undef DEM_START_SEC_CODE
#endif

#ifdef DEM_STOP_SEC_CODE
#undef DEM_STOP_SEC_CODE
#endif

#ifdef FLS_START_SEC_CODE
#undef FLS_START_SEC_CODE
#endif

#ifdef FLS_STOP_SEC_CODE
#undef FLS_STOP_SEC_CODE
#endif

#ifdef FEE_START_SEC_CODE
#undef FEE_START_SEC_CODE
#endif

#ifdef FEE_STOP_SEC_CODE
#undef FEE_STOP_SEC_CODE
#endif

#ifdef NVM_START_SEC_CODE
#undef NVM_START_SEC_CODE
#endif

#ifdef NVM_STOP_SEC_CODE
#undef NVM_STOP_SEC_CODE
#endif

#ifdef CRYPTO_START_SEC_CODE
#undef CRYPTO_START_SEC_CODE
#endif

#ifdef CRYPTO_STOP_SEC_CODE
#undef CRYPTO_STOP_SEC_CODE
#endif

#ifdef SECOC_START_SEC_CODE
#undef SECOC_START_SEC_CODE
#endif

#ifdef SECOC_STOP_SEC_CODE
#undef SECOC_STOP_SEC_CODE
#endif

#ifdef IDSM_START_SEC_CODE
#undef IDSM_START_SEC_CODE
#endif

#ifdef FBL_START_SEC_CODE
#undef FBL_START_SEC_CODE
#endif


#ifdef FBL_PROG_START_SEC_CODE
#undef FBL_PROG_START_SEC_CODE
#endif

#ifdef SEC_CERT_START_SEC_CODE
#undef SEC_CERT_START_SEC_CODE
#endif

#ifdef IDSM_STOP_SEC_CODE
#undef IDSM_STOP_SEC_CODE
#endif

#ifdef FBL_STOP_SEC_CODE
#undef FBL_STOP_SEC_CODE
#endif


#ifdef FBL_PROG_STOP_SEC_CODE
#undef FBL_PROG_STOP_SEC_CODE
#endif


#ifdef SEC_CERT_STOP_SEC_CODE
#undef SEC_CERT_STOP_SEC_CODE
#endif

/* ECU-internal link to the SoC (Bridge) */

/* Executable code */
#ifdef BRIDGE_START_SEC_CODE
#undef BRIDGE_START_SEC_CODE
#endif

#ifdef BRIDGE_STOP_SEC_CODE
#undef BRIDGE_STOP_SEC_CODE
#endif

/* Routing table of the sample configuration */
#ifdef BRIDGE_START_SEC_CONST_UNSPECIFIED
#undef BRIDGE_START_SEC_CONST_UNSPECIFIED
#endif

#ifdef BRIDGE_STOP_SEC_CONST_UNSPECIFIED
#undef BRIDGE_STOP_SEC_CONST_UNSPECIFIED
#endif

/* Time-triggered scheduling (Os) */

/* Executable code */
#ifdef OS_START_SEC_CODE
#undef OS_START_SEC_CODE
#endif

#ifdef OS_STOP_SEC_CODE
#undef OS_STOP_SEC_CODE
#endif

/* Tasks and schedule tables of the configuration */
#ifdef OS_START_SEC_CONST_UNSPECIFIED
#undef OS_START_SEC_CONST_UNSPECIFIED
#endif

#ifdef OS_STOP_SEC_CONST_UNSPECIFIED
#undef OS_STOP_SEC_CONST_UNSPECIFIED
#endif

#ifdef COM_START_SEC_CODE
#undef COM_START_SEC_CODE
#endif

#ifdef COM_STOP_SEC_CODE
#undef COM_STOP_SEC_CODE
#endif

#ifdef STBM_START_SEC_CODE
#undef STBM_START_SEC_CODE
#endif

#ifdef STBM_STOP_SEC_CODE
#undef STBM_STOP_SEC_CODE
#endif

#ifdef CANNM_START_SEC_CODE
#undef CANNM_START_SEC_CODE
#endif

#ifdef CANNM_STOP_SEC_CODE
#undef CANNM_STOP_SEC_CODE
#endif

#ifdef WDGM_START_SEC_CODE
#undef WDGM_START_SEC_CODE
#endif

#ifdef WDGM_STOP_SEC_CODE
#undef WDGM_STOP_SEC_CODE
#endif

#ifdef FIM_START_SEC_CODE
#undef FIM_START_SEC_CODE
#endif

#ifdef FIM_STOP_SEC_CODE
#undef FIM_STOP_SEC_CODE
#endif

#ifdef ETHTSYN_START_SEC_CODE
#undef ETHTSYN_START_SEC_CODE
#endif

#ifdef ETHTSYN_STOP_SEC_CODE
#undef ETHTSYN_STOP_SEC_CODE
#endif
