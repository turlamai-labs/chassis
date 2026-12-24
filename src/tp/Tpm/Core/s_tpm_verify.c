/**
 * @file s_tpm_verify.c
 * @module Tpm
 * @brief verify configuration parameter of channel *
 * @description
 *   Part of the transport layer. Ported from the VENES transport layer
 *   (original version v1.00.07) and now maintained in the chassis stack.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 porting in progress. Deviations are being removed.
 */
#include "s_tpm_core.h"


/******************************************************************************
 * Function:    s_tpm_cfg_check 
 * 
 * Description:  
 *     this function check the configurations if there is any errors 
 * 
 * Parameter:
 *    none
 * Return: 
 *    S_TPM_CHECK_OK: configuration is OK
 *    S_TPM_CHECK_NULL_TPMPP: tpmpp = 0
 *    S_TPM_CHECK_ZERO_CHANNEL_SIZE: channel number = 0
 *    S_TPM_CHECK_NULL_CHANNEL: channel = null
 *    S_TPM_CHECK_NULL_PARAMETERS: channel parameter = null
 *    S_TPM_CHECK_FRAME_NULL: frame buffer = NULL
 *    S_TPM_CHECK_FRAME_STATE_NULL: frame buffer state pointer = null
 *    S_TPM_CHECK_VERSION_ERROR: configuration tool vesion is not identical to 
 *                               firmware software
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF s_tpm_cfg_check( void )
{
    s_uint8 i,j;       
    const s_tpm_frame*   frm_ptr;
    const s_tpm_channel *channel_ptr;
    s_uint8 ret;   

    if(0x00u == tpm_cfg.tpm_pp)
    {
        ret = S_TPM_CHECK_NULL_TPMPP;
    }
    else if(0x00u == tpm_cfg.channel_num)
    {
        ret = S_TPM_CHECK_ZERO_CHANNEL_SIZE;
    }
    else if(S_NULL == tpm_cfg.channel_entry)
    {
        ret = S_TPM_CHECK_NULL_CHANNEL;
    }
    else if((tpm_cfg.cfg_version != S_TPM_CFG_VERSION) 
               || (tpm_cfg.compiler_version!= S_TPM_CPU_COMPILER))
    {
        ret = S_TPM_CHECK_VERSION_ERROR;
    }
    else
    {
        ret = S_TPM_CHECK_OK;
    }
        
    if(S_TPM_CHECK_OK == ret)
    {
        for (i = 0; i < tpm_cfg.channel_num; i++)
        {
            channel_ptr = &s_tpm_channel_list[i];
            if (S_NULL == channel_ptr->chnl_para_ptr)
            {               
                ret = S_TPM_CHECK_NULL_PARAMETERS;
            }
            else
            {
                for (j = 0; j < channel_ptr->chnl_in_frm_num; j++)
                {
                    frm_ptr = &(channel_ptr->chnl_in_frm_entry[j]);
                    if(S_NULL == frm_ptr->frm_buf_ptr)
                    {
                        ret = S_TPM_CHECK_FRAME_NULL;
                        break;
                    }
                }
                for (j = 0; j < channel_ptr->chnl_out_frm_num; j++)
                {
                    frm_ptr = &(channel_ptr->chnl_out_frm_entry[j]);
                    if (S_NULL == frm_ptr->frm_buf_ptr)
                    {
                        ret = S_TPM_CHECK_FRAME_NULL;
                        break;
                    }
                }
                if(S_TPM_CHECK_OK != ret)
                {
                    break;
                }
            }
        }
    }
    return(ret);
}
