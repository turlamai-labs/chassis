/**
 * @file s_tpm_para.h
 * @module Tpm
 * @brief channel parameter modification module *
 * @description
 *   Part of the transport layer. Ported from the VENES transport layer
 *   (original version v1.00.07) and now maintained in the chassis stack.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 porting in progress. Deviations are being removed.
 */
#ifndef __S_TPM_PARA_H__
#define __S_TPM_PARA_H__

#include "Tpm_Types.h"
#include "Tpm_Cfg.h"

#define S_TPM_OFF (0x00u)
#define S_TPM_ON  (0x01u)

#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
typedef struct
{
    s_uint8    padt_STMin_min;  /* STmin */
    s_uint8    padt_tx_min_separation; /* CAN frame min tx separation */
    s_uint8    padt_WFT_max; /* maximum number of FC.WAIT transmission */ 
    s_uint16   padt_N_As; /* time for transmission of the CAN frame 
                             on the sender side */
    s_uint16   padt_N_Ar; /* time for transmission of the CAN frame 
                             on the receiver side */
    s_uint16   padt_N_Bs; /* time until reception of the next 
                             FlowControl PDU */
    s_uint16   padt_N_Br; /* time until transmission of the next 
                             FlowControl PDU */
    s_uint16   padt_N_Cs; /* time until transmission of the next 
                             ConsecutiveFrame PDU */
    s_uint16   padt_N_Cr; /* time until reception of the next 
                             ConsecutiveFrame PDU */
    s_uint8    padt_tpm_mode; /* unexpected frame reception and 
                                 block size type */
    s_uint8    padt_static_BS; /* static block size */
} para_data, * S_TPM_ROM_PTR para_data_handle;

extern volatile s_bool tpm_internal_state;
extern s_uint8   para_index;
extern para_data para_dt[S_TPM_CHANNEL_NUM];
#endif

#define  S_TPM_PARAMETER_STMIN              (0x00u)
#define  S_TPM_PARAMETER_TX_MIN_SEPARATION  (0x01u)
#define  S_TPM_PARAMETER_WFT_MAX            (0x02u)
#define  S_TPM_PARAMETER_MODE               (0x03u)
#define  S_TPM_PARAMETER_N_As_TIMEOUT       (0x10u)
#define  S_TPM_PARAMETER_N_Ar_TIMEOUT       (0x11u)
#define  S_TPM_PARAMETER_N_Bs_TIMEOUT       (0x12u)
#define  S_TPM_PARAMETER_N_Br_TIMEOUT       (0x13u)
#define  S_TPM_PARAMETER_N_Cs_TIMEOUT       (0x14u)
#define  S_TPM_PARAMETER_N_Cr_TIMEOUT       (0x15u)
#define  S_TPM_PARAMETER_STATIC_BS          (0x16u)

#define  S_TPM_PARAMETER_CHECK_OK   (0x00u)
#define  S_TPM_Br_TIMING_ERROR      (0x01u)
#define  S_TPM_Cs_TIMING_ERROR      (0x02u)
#define  S_TPM_Cr_TIMING_ERROR      (0x03u)
#define  S_TPM_MODE_ERROR           (0x04u)

/******************************************************************************
 * Function:    s_tpm_para_check 
 * 
 * Description:  
 *     check paramters whether there is a error 
 * 
 * Parameter:
 *   none
 * Return: 
 *   S_TPM_PARAMETER_CHECK_OK: parameters are ok
 *   S_TPM_Br_TIMING_ERROR: N_Br < tx_min_separation
 *   S_TPM_Cs_TIMING_ERROR: N_Cs < tx_min_separation
 *   S_TPM_Cr_TIMING_ERROR: STmin > N_cr
 *   S_TPM_MODE_ERROR: TPM mode is error
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF s_tpm_para_check(void);

/******************************************************************************
 * Function:    s_tpm_para_read 
 * 
 * Description:  
 *     get the tpm channel parameter 
 * 
 * Parameter: 
 *   channel_no[IN]: 
 *     channel index ot the tpm 
 *   parameter[IN]: 
 *     parater type 
 * Return: 
 *   the value of the parameter 
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_uint16 S_FUNC_SUF 
s_tpm_para_read( s_uint8 channel_no, s_uint8 parameter );

/******************************************************************************
 * Function:    s_tpm_para_write 
 * 
 * Description:  
 *     write tpm channel parameter 
 * 
 * Parameter: 
 *   channel_no[IN]: 
 *     channel index 
 *   parameter[IN]: 
 *     parameter type 
 *   value[IN]: 
 *     the value to set the parameter 
 * Return: 
 *   S_TRUE: success
 *   S_FALSE: failure
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_para_write( s_uint8 channel_no, s_uint8 parameter, s_uint16 value );

/******************************************************************************
* Function:    s_tpm_start 
* 
* Description:  
*     when channel parameter modified, start the tpm before using tpm function  
* 
* Parameter: 
*     none
* Return: 
*   S_TRUE: success
*   S_FALSE: failure
* 
******************************************************************************/
extern S_FUNC_PRE s_bool S_FUNC_SUF s_tpm_start(void);

/******************************************************************************
 * Function:    s_tpm_stop 
 * 
 * Description:  
 *     when application needs to modify channel parameters, tpm must be stop. 
 * 
 * Parameter: 
 *     none
 * Return: 
 *   S_TRUE: success
 *   S_FALSE: failure
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_bool S_FUNC_SUF s_tpm_stop(void);

#endif