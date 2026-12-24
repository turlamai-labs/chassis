/**
 * @file s_tpm_para.c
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
#include "s_tpm_core.h"

#ifdef S_TPM_ENABLE_PARAMETER_CHANGE

para_data para_dt[S_TPM_CHANNEL_NUM];
s_uint8   para_index = 0;
volatile s_bool tpm_internal_state = S_TPM_ON;

/******************************************************************************
* Function:    s_tpm_start 
* 
* Description:  
*     when channel parameter modified, start the tpm before using tpm function  
* 
* Parameter: 
*    none
* Return: 
*   the result of the function 
* 
******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF s_tpm_start(void)
{
    s_bool ret = S_FALSE;

    /* check tpm state, if current state is off, turn on */
    if (S_TPM_OFF == tpm_internal_state) 
    {
        tpm_internal_state = S_TPM_ON;  
        if (S_TPM_PARAMETER_CHECK_OK == s_tpm_para_check())
        {             
            s_tpm_sm_set_configuration();
            ret = S_TRUE;
        }     
    }
    return(ret);
}

/******************************************************************************
 * Function:    s_tpm_stop 
 * 
 * Description:  
 *     when application needs to modify channel parameters, tpm must be stop. 
 * 
 * Parameter: 
 * Return: 
 *   the result of the stop function 
 * 
 ******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF s_tpm_stop(void)
{
    s_uint8 i;
    s_bool ret = S_FALSE;

    /* check tpm state, if not OFF, turn off */
    if (S_TPM_OFF != tpm_internal_state)
    {
        for (i = 0; i < tpm_cfg.channel_num; i++)
        {
            s_tpm_abort( &s_tpm_channel_list[i] );
        }
        tpm_internal_state = S_TPM_OFF;
        ret = S_TRUE;
    }

    return(ret);
}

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
S_FUNC_PRE s_uint16 S_FUNC_SUF 
s_tpm_para_read( s_uint8 channel_no, s_uint8 parameter )
{
    para_data *para_ptr;
    s_uint16 ret = 0xFFFFu;
    
    if (channel_no < tpm_cfg.channel_num)
    {
        para_ptr = &para_dt[channel_no];

        /* read parameter */
        switch (parameter)
        {
            case S_TPM_PARAMETER_STMIN:  /* STmin */
            {
                ret = para_ptr->padt_STMin_min;
                break;
            }
            case S_TPM_PARAMETER_TX_MIN_SEPARATION: /* tx min separation*/
            {
                ret = (para_ptr->padt_tx_min_separation) * tpm_cfg.tpm_pp;
                break;
            }
            case S_TPM_PARAMETER_WFT_MAX: /* WFTmax */
            {
                ret = para_ptr->padt_WFT_max;
                break;
            }
            case S_TPM_PARAMETER_MODE: /* tpm mode */
            {
                ret = para_ptr->padt_tpm_mode;
                break;
            }
            case S_TPM_PARAMETER_N_As_TIMEOUT: /* N_As */
            {
                ret = (para_ptr->padt_N_As) * tpm_cfg.tpm_pp; 
                break;
            }
            case S_TPM_PARAMETER_N_Ar_TIMEOUT: /* N_Ar */
            {
                ret = (para_ptr->padt_N_Ar) * tpm_cfg.tpm_pp;
                break;
            }
            case S_TPM_PARAMETER_N_Bs_TIMEOUT: /* N_Bs */
            {
                ret = (para_ptr->padt_N_Bs) * tpm_cfg.tpm_pp;
                break;
            }
            case S_TPM_PARAMETER_N_Br_TIMEOUT: /* N_Br */
            {
                ret = (para_ptr->padt_N_Br) * tpm_cfg.tpm_pp;
                break;
            }
            case S_TPM_PARAMETER_N_Cs_TIMEOUT: /* N_Cs */
            {
                ret = (para_ptr->padt_N_Cs) * tpm_cfg.tpm_pp;
                break;
            }
            case S_TPM_PARAMETER_N_Cr_TIMEOUT: /* N_Cr */
            {
                ret = (para_ptr->padt_N_Cr)*tpm_cfg.tpm_pp; 
                break;
            }
            case S_TPM_PARAMETER_STATIC_BS: /* static block size */
            {
                ret = para_ptr->padt_static_BS;
                break;
            }
            default:
            {
                break;
            }
        }
    }
    
    return(ret);
}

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
 *   the result ot the parameter write 
 * 
 ******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_para_write( s_uint8 channel_no, s_uint8 parameter, s_uint16 value )
{
    para_data *para_ptr;
    s_bool ret = S_FALSE;

    if (S_TPM_OFF == tpm_internal_state)
    {
        if (channel_no < tpm_cfg.channel_num)
        {
            para_ptr = &para_dt[channel_no];

            switch (parameter)
            {
                case S_TPM_PARAMETER_STMIN:
                {
                    if (value <= 0xFFu)
                    {
                        if (((value >= 0x0080u) && (value <= 0x00F0u)) 
                                       || (value >= 0x00FAu))
                        {
                            value = 0x007Fu;
                        }
                        para_ptr->padt_STMin_min = (s_uint8)(value);
                        ret = S_TRUE;
                    }
                    break;
                }
                case S_TPM_PARAMETER_TX_MIN_SEPARATION:
                {
                    if (value <= 0xFFu)
                    {
                        value = value + (tpm_cfg.tpm_pp - 1);
                        if (value > 0xFFu)
                        {
                            value = 0xFFu;
                        }
                        para_ptr->padt_tx_min_separation 
                                    = (s_uint8)(value / tpm_cfg.tpm_pp);
                        if (0x00u == para_ptr->padt_tx_min_separation) 
                        {
                            para_ptr->padt_tx_min_separation = 0x01u;
                        }
                        ret = S_TRUE;
                    }
                    break;
                }
                case S_TPM_PARAMETER_WFT_MAX:
                {
                    if (value <= 0xFFu)
                    {
                        para_ptr->padt_WFT_max = (s_uint8)(value);
                        ret = S_TRUE;
                    }
                    break;
                }
                case S_TPM_PARAMETER_MODE:
                {
                    if (value < 0x04u)
                    {
                        para_ptr->padt_tpm_mode = (s_uint8)(value);
                        ret = S_TRUE;
                    }
                    break;
                }
                case S_TPM_PARAMETER_N_As_TIMEOUT:
                {
                    if (value <= 500u)
                    {
                        value = value + (tpm_cfg.tpm_pp - 1);
                        if (value > 500u)
                        {
                            value = 500u;
                        }
                        para_ptr->padt_N_As = value / tpm_cfg.tpm_pp;
                        if (0x00u == para_ptr->padt_N_As)
                        {
                            para_ptr->padt_N_As = 0x01u;
                        }
                        ret = S_TRUE;
                    }
                    break;
                }
                case S_TPM_PARAMETER_N_Ar_TIMEOUT: 
                {
                    if (value <= 500u)
                    {
                        value = value + (tpm_cfg.tpm_pp - 1);
                        if (value > 500u)
                        {
                            value = 500u;
                        }
                        para_ptr->padt_N_Ar = value/tpm_cfg.tpm_pp;
                        if (0x00u == para_ptr->padt_N_Ar)
                        {
                            para_ptr->padt_N_Ar = 0x01u;
                        }
                        ret = S_TRUE;
                    }
                    break;
                }
                case S_TPM_PARAMETER_N_Bs_TIMEOUT:
                {
                    if (value <= 1000u)
                    {
                        value = value + (tpm_cfg.tpm_pp - 1);
                        if (value > 1000u)
                        {
                            value = 1000u;
                        }
                        para_ptr->padt_N_Bs = value/tpm_cfg.tpm_pp;
                        if (0x00u == para_ptr->padt_N_Bs)
                        {
                            para_ptr->padt_N_Bs = 0x01u;
                        }
                        ret = S_TRUE;
                    }
                    break;
                }
                case S_TPM_PARAMETER_N_Br_TIMEOUT: 
                {
                    if (value <= (65535u - (tpm_cfg.tpm_pp - 1)))
                    {
                        value = value + (tpm_cfg.tpm_pp - 1);
                    }
                    para_ptr->padt_N_Br = value/tpm_cfg.tpm_pp;
                    if (0x00u == para_ptr->padt_N_Br)
                    {
                        para_ptr->padt_N_Br = 0x01u;
                    }
                    ret = S_TRUE;
                    break;
                }
                case S_TPM_PARAMETER_N_Cs_TIMEOUT: 
                {
                    if (value <= (65535u - (tpm_cfg.tpm_pp - 1)))
                    {
                        value = value + (tpm_cfg.tpm_pp - 1);
                    }
                    para_ptr->padt_N_Br = value/tpm_cfg.tpm_pp;
                    if (0x00u == para_ptr->padt_N_Br)
                    {
                        para_ptr->padt_N_Br = 0x01u;
                    }
                    ret = S_TRUE;
                    break;
                }                
                case S_TPM_PARAMETER_N_Cr_TIMEOUT:
                {
                    if (value <= 1000u)
                    {
                        value = value + (tpm_cfg.tpm_pp - 1);
                        if (value > 1000u)
                        {
                            value = 1000u;
                        }
                        para_ptr->padt_N_Cr = value/tpm_cfg.tpm_pp;
                        if (0x00u == para_ptr->padt_N_Cr)
                        {
                            para_ptr->padt_N_Cr = 0x01u;
                        }
                        ret = S_TRUE;
                    }
                    break;
                }                
                case S_TPM_PARAMETER_STATIC_BS:
                {
                    if (value <= 0xff)
                    {
                        para_ptr->padt_static_BS = (s_uint8)value;
                        ret = S_TRUE;
                    }
                    break;
                }
                default:
                {
                    break;
                }
            }        
        }
    }
    
    return(ret);
}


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
S_FUNC_PRE s_uint8 S_FUNC_SUF s_tpm_para_check(void)
{
    s_uint8 i;
    para_data *para_ptr;
    s_uint8  ret = S_TPM_PARAMETER_CHECK_OK;
    for (i = 0; i < tpm_cfg.channel_num; i++)
    {
       para_ptr = &para_dt[i];
        
        if (para_ptr->padt_tx_min_separation > para_ptr->padt_N_Br)
        {
            ret = S_TPM_Br_TIMING_ERROR;
        }
        else if (para_ptr->padt_tx_min_separation > para_ptr->padt_N_Cs)
        {
            ret = S_TPM_Cs_TIMING_ERROR;
        }
        else if (para_ptr->padt_STMin_min
                                > ((para_ptr->padt_N_Cr) * tpm_cfg.tpm_pp)) 
        {
            ret = S_TPM_Cr_TIMING_ERROR; 
        }
        else if (para_ptr->padt_tpm_mode > 0x03u)
        {
            ret = S_TPM_MODE_ERROR;
        }
        else
        {
            ret = S_TPM_PARAMETER_CHECK_OK;
        }
        
        if (S_TPM_PARAMETER_CHECK_OK != ret)
        {
            break;
        }      
    }

    return(ret);
}

#endif