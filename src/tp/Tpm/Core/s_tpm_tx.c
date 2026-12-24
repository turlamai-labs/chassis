/**
 * @file s_tpm_tx.c
 * @module Tpm
 * @brief collect data to fill in TPM tx frame and FC handout *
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
 * Function:    s_tpm__tx_sf_tx_collect 
 * 
 * Description:  
 *     collect data to tpm frame buffer for sf 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     using which channel to transmit the sf 
 * Return: 
 *     0x00: failure  
 *     0x01: success 
 *  
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_sf_tx_collect( s_tpm_running_state_handle channel_state_ptr 
)
{
    s_uint8 para;
    s_uint8 ret;

    /* check whether the data field of SF have collecting data */
    if (0x01u != channel_state_ptr->run_frm_buf_index)
    {
        para = S_TPM_STATUS_TX_SUBSEQUENT_CALL; /* left SF data bytes */
    }
    else
    {
        para = S_TPM_STATUS_TX_FIRST_CALL; /* new SF */
    } 
    
    ret = s_tpm__collect_frame( channel_state_ptr, S_TPM_TX_SF_SENDING, para );

    return(ret);
}

/******************************************************************************
 * Function:    s_tpm__tx_mf_tx_ff_collect 
 * 
 * Description:  
 *     collect data to fill in FF frame 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state  
 * Retrun:
 *   0x01:success
 *   0x00:failure
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_mf_tx_ff_collect( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 para;

    /* check whether the data field of SF have collecting data */
    if (0x02u != channel_state_ptr->run_frm_buf_index)
    {
        para = S_TPM_STATUS_TX_SUBSEQUENT_CALL; /* left data bytes of FF */
    }
    else
    {
        para = S_TPM_STATUS_TX_FIRST_CALL; /* new FF */
    } 
    
    return(s_tpm__collect_frame( channel_state_ptr,  S_TPM_TX_FF_SENDING, para));    
}

/******************************************************************************
 * Function:    s_tpm__tx_mf_tx_cf_collect 
 * 
 * Description:  
 *     collect data to fill in CF frame 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Retrun:
 *   0x01:success
 *   0x00:failure
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_mf_tx_cf_collect( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 ret;
    s_uint16 frm_len;
    s_uint16 actual_frm_len;    
    s_uint8 para;

    /* check if there is PCI data in frame buffer */
    if (0x00u == channel_state_ptr->run_frm_buf_index)
    {
        s_tpm__pdu_write_cf_pci( channel_state_ptr );
    }
    frm_len = (s_uint16)s_tpm__get_frame_len( channel_state_ptr );
    actual_frm_len = ((s_uint16)channel_state_ptr->run_frm_buf_index 
                                 + channel_state_ptr->run_msg_rem_len); 
    
    /* check whether the current frame is the last frame of message */
    if (actual_frm_len <= frm_len)
    {
        para = S_TPM_TX_CF_MSG_SENDING;
    }
    else
    {
        /* check whether the current frame is the last frame of block */
        if ((0x01u == channel_state_ptr->run_BS_counter) 
                        && (0x00u != channel_state_ptr->run_BS))
        {
            para = S_TPM_TX_CF_BLOCK_SENDING; /* last frame of block */
        }
        else
        {
            para = S_TPM_TX_CF_SENDING;
        }
    }
    
    ret = s_tpm__collect_frame( channel_state_ptr, para, 
                                S_TPM_STATUS_TX_SUBSEQUENT_CALL );

    /* if CF is collected, block size decrease */
    if (0x01u == ret) 
    {
        channel_state_ptr->run_BS_counter--;
    }

    return (ret);

}

/******************************************************************************
 * Function:    s_tpm__tx_wait_for_flow_control 
 * 
 * Description:  
 *     wait for FC frame from receiving side, set parameter according to BS and
 *     STmin in FC frame 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Return:
 *   0x01:success, receive FC with fs = CTS 
 *   0x00:failure, receive FC with fs = wait / overflow / invalid value 
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_wait_for_flow_control( s_tpm_running_state_handle channel_state_ptr )
{    
    s_uint8 pci[3];
    s_uint8 tx_min_value;
    s_uint8 ret = 0x00u;
    s_uint8 bs_mode;
    
    /* check whether there is a new coming frame */
    if ((S_TPM_F_RX_WAIT_PROCESS == channel_state_ptr->run_rx_state)
        /* Filtering functional FC frame when communicating with physical addressing */
        &&(channel_state_ptr->channel->chnl_in_frm_entry[channel_state_ptr->run_current_in_frm].frm_mode != 0x08u))
    {   
        channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
        
        /* check whether the receiving frame type is FC */
        if (0x30u == s_tpm__pdu_read_pci(channel_state_ptr, pci)) /* FC */
        {
           switch (pci[0] & 0x0Fu)
            {
                case 0x00u: /* FC with flow state = CTS */
                {
					/* ufr progress, lihx modify */
                    /* receive first FC */
                    if ((S_TPM_TX_WAIT_FC == channel_state_ptr->run_tpm_state) 
				     || (S_TPM_TX_WAIT_FC_CTS == channel_state_ptr->run_tpm_state))
                    {
                        channel_state_ptr->run_CF_SN_counter = 0x01u;
                        channel_state_ptr->run_BS = pci[1];

#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
                        tx_min_value = 
                                     para_dt[para_index].padt_tx_min_separation;
#else
                        tx_min_value = 
              channel_state_ptr->channel->chnl_para_ptr->para_tx_min_separation;
#endif
                        /* check ST_min parameter */
                        if (((pci[2] >= 0x80u) && (pci[2] <= 0xF0u)) 
                                                        || (pci[2] >= 0xFAu))
                        {
                            pci[2] = 0x7Fu;
                        }

                        if (pci[2] <= 0x7Fu) /* ST_min = 0-127ms */
                        {
                            channel_state_ptr->run_tx_min 
                                = (s_uint8)((pci[2] + (tpm_cfg.tpm_pp - 1u)) 
                                             / tpm_cfg.tpm_pp );
                        }
                        else /* STmin = F1-F7 */
                        {
                            channel_state_ptr->run_tx_min =  1;
                        }
                        
                        if (channel_state_ptr->run_tx_min < tx_min_value)
                        {
                            channel_state_ptr->run_tx_min = tx_min_value;
                        }                   
                    }
                    else /* receive FC following CF */
                    {
                        /* check block size type*/
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
                        bs_mode = para_dt[para_index].padt_tpm_mode;
#else
                        bs_mode = 
                       channel_state_ptr->channel->chnl_para_ptr->para_tpm_mode;
#endif
                        /* dynamic block size */
                        if ((S_TPM_MODE_SEGMENTED_ISO == bs_mode) 
                                || (S_TPM_MODE_SEGMENTED_UFR_DBS == bs_mode))
                        {
                            channel_state_ptr->run_BS = pci[1]; 
                        }
                    }
                    /* modify block size */
                    channel_state_ptr->run_BS_counter 
                                       = channel_state_ptr->run_BS;

                    /* state machine transfer to CF collect */
                    channel_state_ptr->run_tpm_state = S_TPM_TX_CF_COLLECT;
                    s_tpm__pdu_write_cf_pci( channel_state_ptr );
                    ret = 0x01u;
                    break;
                }
                case 0x01u: /* FC with flow state = WAIT, refresh timer */
                {
					/* ufr progress, lihx modify */
					channel_state_ptr->run_tpm_state = S_TPM_TX_WAIT_FC_CTS;
                    s_tpm__sm_refresh_timeout(  channel_state_ptr );
                    break;
                }
                case 0x02u: /* FC with flow state = OVERFLOW */
                {
                    /* inform application about error */
                    (void)s_tpm__sm_confirm( channel_state_ptr, 
                                             S_TPM_STATUS_TX_FAILED_OVERFLOW );
                    break;
                }
                default: /* invalid value of flow state */
                {
#if 0
                    (void)s_tpm__sm_confirm( channel_state_ptr, 
                                        S_TPM_STATUS_TX_FAILED_INVALID_FS );
#endif
                    break;
                }
            }           
        }
    }
    return(ret);
} 

/******************************************************************************
 * Function:    s_tpm__collect_frame 
 * 
 * Description:  
 *     collect data from application data buffer to fill in tpm frame buffer. if
 *     there is no data buffer, request application to provide the data buffer
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     using which channel to collect data 
 *   next_core_state[IN]:
 *     next state of core state machine
 *   confirm_status[IN]:
 *     confirm parameter
 * Return: 
 *   the result of the collectting.
 *     0x00: failure  
 *     0x01: success 
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__collect_frame( s_tpm_running_state_handle channel_state_ptr,
                      s_uint8 next_core_state, s_uint8 confirm_status )
{
    s_uint16 buffer_left, buffer_mode_tx;
    s_uint8 tx_status_callout;
    s_uint8 current_data_remain, data_remain;
    s_uint8 ret = 0x01u;
    s_uint8 *frame_buffer;
   
    s_uint8 frm_len;
    buffer_mode_tx = S_TPM_TX_BUFFER_MODE_MANY;
    frm_len = s_tpm__get_frame_len(channel_state_ptr);
    data_remain = (s_uint8)(frm_len - channel_state_ptr->run_frm_buf_index);

    /* check whether the unused bytes of current frame 
       is enough for left bytes in message */
    if (data_remain > channel_state_ptr->run_msg_rem_len)
    {
        data_remain = (s_uint8)(channel_state_ptr->run_msg_rem_len);
    }
    /* execute until fill in the whole data field of frame */
    while ((S_TPM_TX_BUFFER_MODE_MANY == buffer_mode_tx) 
                    && (0x00u != data_remain))
    {
        current_data_remain = data_remain;
        buffer_left = channel_state_ptr->run_buffer.buf_len 
                            - channel_state_ptr->run_buffer.buf_index;

        /* if application data buffer is empty, request application 
           to provide new data buffer */
        if (0x0000u == buffer_left)
        {
            channel_state_ptr->run_buffer.buf_data_entry = S_NULL;
            channel_state_ptr->run_buffer.buf_len = 0x0000u;
            channel_state_ptr->run_buffer.buf_index = 0x0000u;
            buffer_mode_tx = s_tpm__sm_confirm( channel_state_ptr, 
                                                confirm_status );  

            /* check the state of current core state machine */                                                                  
            if (0x00u == (channel_state_ptr->run_tpm_state & 0x80u))
            {
                ret = 0x00u; /* state machine is not in tx phase, error occur */
            }
            else
            {
                /* check return value of confirm */
                tx_status_callout = S_TPM_STATUS_TX_OK;
                switch (buffer_mode_tx)
                {   
                    case S_TPM_TX_BUFFER_MODE_SINGLE:
                    case S_TPM_TX_BUFFER_MODE_MANY:
                    {
                        break;
                    }
                    default:
                    {
                        tx_status_callout = S_TPM_STATUS_TX_FAILED;
                        break;
                    }
                }
                
                /* check data buffer provided by application */
                if ((0x0000u != channel_state_ptr->run_buffer.buf_len) 
                    && (S_NULL == channel_state_ptr->run_buffer.buf_data_entry)) 
                {
                    tx_status_callout = S_TPM_STATUS_TX_FAILED_BUFFER_NULL;
                }
                
                /* if there are any error about data buffer provided by 
                   appliction, inform application the error type, 
                   else buffer_left = buffer_length */
                if (S_TPM_STATUS_TX_OK != tx_status_callout) 
                {
                    (void)s_tpm__sm_confirm( channel_state_ptr,
                                             tx_status_callout );
                    ret = 0x00u;
                }
                else /* application data buffer is available */
                {
                    buffer_left = channel_state_ptr->run_buffer.buf_len;
                }
            }

            if (0x00u == ret)
            {
                break;
            }
        }   

        /* compare frame needed data bytes with data buffer bytes */
        if (current_data_remain > buffer_left) 
        {
            current_data_remain = (s_uint8)buffer_left;                            
        }

        if (0x00u != current_data_remain)
        {
            confirm_status = S_TPM_STATUS_TX_SUBSEQUENT_CALL;
        }

        /* copy data in appliction buffer to current tx frame buffer */
        if (0x00u == channel_state_ptr->channel->chnl_address_mode)
        {
            frame_buffer = channel_state_ptr->channel
                            ->chnl_out_frm_entry[channel_state_ptr
                            ->run_current_out_frm].frm_buf_ptr;
        }
        else
        {
            frame_buffer = &(channel_state_ptr->channel
                                    ->chnl_out_frm_entry[channel_state_ptr
                                    ->run_current_out_frm].frm_buf_ptr[1]);                            
        }

        s_tpm__write_frm_buffer( frame_buffer, 
                &(channel_state_ptr->run_buffer.buf_data_entry[channel_state_ptr
                              ->run_buffer.buf_index]), 
                current_data_remain, 
                channel_state_ptr->run_frm_buf_index );

        /* modify buffer parameter and left message length */ 
        channel_state_ptr->run_frm_buf_index += current_data_remain;
        channel_state_ptr->run_buffer.buf_index += current_data_remain;
        channel_state_ptr->run_msg_rem_len -= current_data_remain;
        data_remain -= current_data_remain;            
    }
    
    /* no error occurs, check data field of frame is filled comepletely */               
    if (0x00u != ret) 
    {   
        /* the whole data field is not filled in */
        if (0x00u != data_remain) 
        {
            ret = 0x00u;
        }
        else  /* fill in unused data bytes with padding data */
        {   
            s_tpm__pdu_fill_padding_data(channel_state_ptr, 
                                         channel_state_ptr->run_current_out_frm, 
                                         channel_state_ptr->run_frm_buf_index);
            channel_state_ptr->run_frm_buf_index = 0x00u;
            channel_state_ptr->run_tpm_state = next_core_state;
        } 
    }  
    return(ret);
}
