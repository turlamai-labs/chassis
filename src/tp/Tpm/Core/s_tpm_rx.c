/**
 * @file s_tpm_rx.c
 * @module Tpm
 * @brief handout TPM rx frame and send FC *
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
 * Function:    s_tpm__rx_sf_rx_handout 
 * 
 * Description:  
 *     handout SF frame received from sending side 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer
 * Return
 *   return result of frame process
 *     0x00:failure
 *     0x01:success
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_sf_rx_handout( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 para;
    s_uint8 ret;
    if (0x01u == channel_state_ptr->run_frm_buf_index)
    {
        para = S_TPM_STATUS_RX_SINGLE_FRAME;
    }
    else
    {
        para = S_TPM_STATUS_RX_CONSECUTIVE_FRAME;
    } 
    
    ret = s_tpm__handout_frame( channel_state_ptr, S_TPM_RX_IDLE, 
                                S_TPM_RX_IDLE, para );
    
    return (ret);       
} 

/******************************************************************************
 * Function:    s_tpm__rx_mf_rx_ff_handout 
 * 
 * Description:  
 *     handout FF frame of MF received from sending frame 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer
 * Return
 *   return result of frame process
 *     0x00:failure
 *     0x01:success
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_mf_rx_ff_handout( s_tpm_running_state_handle channel_state_ptr)
{
    s_uint8 bs_mode, para;
    s_uint8 handout_ret; 
    if (0x02u != channel_state_ptr->run_frm_buf_index)
    {
        para = S_TPM_STATUS_RX_CONSECUTIVE_FRAME;
    }
    else
    {
        para = S_TPM_STATUS_RX_FIRST_FRAME;
    }
    channel_state_ptr->run_tx_min 
           = channel_state_ptr->channel->chnl_para_ptr->para_tx_min_separation;
    s_tpm__frm_init( channel_state_ptr );
    handout_ret = s_tpm__handout_frame( channel_state_ptr, 
                                        S_TPM_RX_TX_FC, 
                                        S_TPM_RX_FF_COLLECT,
                                        para);

    /* check whether frame receive successfully. if succuessfully, 
       send FC with flow status = CTS */
    if ((0x01u == handout_ret) && 
        (S_TPM_RX_TX_FC == channel_state_ptr->run_tpm_state))
    {
        channel_state_ptr->run_CF_SN_counter = 0x01u;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
        bs_mode = para_dt[para_index].padt_tpm_mode;
#else
        bs_mode = channel_state_ptr->channel->chnl_para_ptr->para_tpm_mode;
#endif
        if ((S_TPM_MODE_SEGMENTED_ISO == bs_mode) 
                      || (S_TPM_MODE_SEGMENTED_UFR_DBS == bs_mode))
        {
            bs_mode = 1;  /* dynamic block size */
        }
        else
        {
            bs_mode = 0; /* static block size */
        }
        s_tpm__send_cts( channel_state_ptr, bs_mode);
    }
       
    return(handout_ret);
}

/******************************************************************************
 * Function:    s_tpm__rx_mf_rx_cf_wait 
 * 
 * Description:  
 *     wait for CF frame, set state of state machine according to frame type 
 *     received
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return
 *   return result of frame process
 *     0x00:failure
 *     0x01:success
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_mf_rx_cf_wait( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 pci[3];
    volatile s_uint8 current_sequence_counter;
    s_uint8 ret,frm_type;
    if ((channel_state_ptr->run_rx_state == S_TPM_F_RX_WAIT_PROCESS)
     /* Filtering functional FC frame when communicating with physical addressing */
      &&(channel_state_ptr->channel->chnl_in_frm_entry[channel_state_ptr->run_current_in_frm].frm_mode != 0x08u))
    {
        frm_type = s_tpm__pdu_read_pci( channel_state_ptr, pci );
        if ((0x10u == frm_type) || (0x00u == frm_type))/* SF & FF in */
        {
            channel_state_ptr->run_tpm_state = S_TPM_RX_IDLE;
            ret = 0x01u;
        }        
        else if (0x20u == frm_type)/* CF in */
        {
            current_sequence_counter = channel_state_ptr->run_CF_SN_counter;

            /* check frame order */
            if (current_sequence_counter != (pci[0] & 0x0Fu)) 
            {
                (void)s_tpm__sm_indication( channel_state_ptr,
                                            S_TPM_STATUS_RX_FAILED_WRONG_SN );
                ret = 0x00u;
            }
            else
            {
                channel_state_ptr->run_frm_buf_index = 0x01u;
                channel_state_ptr->run_BS_counter--;
                channel_state_ptr->run_CF_SN_counter = (s_uint8)((pci[0] + 0x01u) & 0x0Fu);
                channel_state_ptr->run_tpm_state = S_TPM_RX_CF_RECEIVING;
                channel_state_ptr->run_rx_state = S_TPM_F_RX_PROCESSING; 
                ret = 0x01u;               
            }
        }
        else    /* other like FC in, ignore receiving frame */
        {
            channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
            ret = 0x00u;
        }
    } 
    else
    {
        ret = 0x00u;
    }
    
    return(ret);

}

/******************************************************************************
 * Function:    s_tpm__rx_mf_rx_cf_handout 
 * 
 * Description:  
 *     handout CF frame received from sending side 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return
 *   return result of frame process
 *     0x00:failure
 *     0x01:success
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_mf_rx_cf_handout( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 rx_next_state,rx_next_second_state;
    s_uint8 ret;
    s_uint8 bs_mode;
    s_uint16 actual_frm_len;
    s_uint8 frm_len;

    frm_len = s_tpm__get_frame_len(channel_state_ptr);

    actual_frm_len = (s_uint16)(channel_state_ptr->run_frm_buf_index 
                             + channel_state_ptr->run_msg_rem_len);
    /* last frame of message */
    if (actual_frm_len <= (s_uint16)frm_len)      
    {
        rx_next_state = S_TPM_RX_IDLE;
        rx_next_second_state = S_TPM_RX_IDLE;
    }
    else
    {
        /* last frame of block */
        if ((0x00u == channel_state_ptr->run_BS_counter) 
               && (0x00u != channel_state_ptr->run_BS))
        {
            rx_next_state = S_TPM_RX_TX_FC_CTS;
            rx_next_second_state = S_TPM_RX_TX_FC_WAIT;
        }
        else /* there are other CF following */
        {
            rx_next_state = S_TPM_RX_WAIT_CF;
            rx_next_second_state = S_TPM_RX_IDLE;        
        }
    }
    ret = s_tpm__handout_frame( channel_state_ptr, rx_next_state, 
                                rx_next_second_state, 
                                S_TPM_STATUS_RX_CONSECUTIVE_FRAME );
    if ((0x01u == ret)
            &&(channel_state_ptr->run_tpm_state == S_TPM_RX_TX_FC_CTS))
    {
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
        bs_mode = para_dt[para_index].padt_tpm_mode;
#else
        bs_mode = channel_state_ptr->channel->chnl_para_ptr->para_tpm_mode;
#endif
        if ((S_TPM_MODE_SEGMENTED_ISO == bs_mode) 
                  || (S_TPM_MODE_SEGMENTED_UFR_DBS == bs_mode))
        {
            bs_mode = 1; /* dynamic block size */
        }
        else
        {
            bs_mode = 0; /* static block size */
        }
        s_tpm__send_cts( channel_state_ptr, bs_mode);
    }

    return(ret);    
} 
    
/******************************************************************************
 * Function:    s_tpm__send_cts 
 * 
 * Description:  
 *     send FC frame with flow state CTS, set block size according to block type 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 *   block_type[IN]: 
 *     dynamic or static block size
 * Return:
 *   none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__send_cts( s_tpm_running_state_handle channel_state_ptr, 
                 s_uint8 block_type )
{
    if (0x00u != block_type) /* dynamic block size */
    {
        channel_state_ptr->run_BS 
                  = s_tpm__compute_block_size( channel_state_ptr );
    }
    else /* static block size */
    {
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
        channel_state_ptr->run_BS = para_dt[para_index].padt_static_BS;
#else
        channel_state_ptr->run_BS = 
                      channel_state_ptr->channel->chnl_para_ptr->para_static_BS;
#endif
    }
    channel_state_ptr->run_BS_counter = channel_state_ptr->run_BS;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
    channel_state_ptr->run_WFT_counter = para_dt[para_index].padt_WFT_max;
#else
    channel_state_ptr->run_WFT_counter = 
                        channel_state_ptr->channel->chnl_para_ptr->para_WFT_max;
#endif
    s_tpm__pdu_send_fc( channel_state_ptr, 0x00u, channel_state_ptr->run_BS );
    
    return;
}

/******************************************************************************
 * Function:    s_tpm__handout_frame 
 * 
 * Description:  
 *     handout TPM frame received from sending side and control state machine  
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 *   next_status[IN]: 
 *     next state of state machine 
 *   next_second_state[IN]: 
 *     next state of pevious parameter 
 *   indication_status[IN]: 
 *     rx state 
 * Return
 *   return result of frame process
 *     0x00:failure
 *     0x01:success
 *
 ******************************************************************************/
 S_FUNC_PRE s_uint8 S_FUNC_SUF 
 s_tpm__handout_frame( s_tpm_running_state_handle channel_state_ptr,
                       s_uint8 next_status, 
                       s_uint8 next_second_state, 
                       s_uint8 indication_status )
 {
    s_uint8 indication_state;
    s_uint16 buf_rest;
    s_uint8 rx_status;
    s_uint8 current_length, message_length;
    s_uint8 ret = 0x01u;
    s_uint8 *frame_buffer;
    s_uint8 frm_len;
    s_uint8 start_byte;           
    indication_state = 0x01u;
    frm_len = s_tpm__get_frame_len(channel_state_ptr);
     
    message_length = (s_uint8)(frm_len - channel_state_ptr->run_frm_buf_index);
    if (message_length > channel_state_ptr->run_msg_rem_len)
    {
        message_length = (s_uint8)channel_state_ptr->run_msg_rem_len;
    }

     /* execute until copy the whole data field in frame to 
        application buffer */
     while ((0x01u == indication_state) && (0x00u != message_length))
     {
         current_length = message_length;
         buf_rest = channel_state_ptr->run_buffer.buf_len 
                             - channel_state_ptr->run_buffer.buf_index;

         /* check whether application buffer is empty. if empty, request
            application to provide data buffer to store receiving data */
         if (0x0000u == buf_rest)
         {
             channel_state_ptr->run_buffer.buf_index = 0x0000u;
             indication_state = s_tpm__sm_indication( channel_state_ptr, 
                                                      indication_status );
             
             if (0x40u != (channel_state_ptr->run_tpm_state & 0xC0u))

             {
                 ret = 0x00u;
             }
             else
             {    
                 /* check buffer application provided */
                 rx_status = S_TPM_STATUS_RX_OK;

                 /* check return value of indicaton API, 
                    process error return value */
                 if ((S_TPM_RX_BUFFER_MODE_MANY != indication_state) 
                          && (S_TPM_RX_BUFFER_MODE_SINGLE != indication_state))
                 {
                     /* if the frame received is FF and applicaton cannot 
                        provide enough buffer, 
                        send FC with flow state = overflow */
                     if ((S_TPM_RX_BUFFER_MODE_OVERFLOW == indication_state) 
                        && (S_TPM_STATUS_RX_FIRST_FRAME == indication_status))
                     {
                         channel_state_ptr->run_tpm_state 
                                         = S_TPM_RX_TX_OVERFLOW;
                         s_tpm__pdu_send_fc( channel_state_ptr, 0x02u, 0x00u );
                         ret = 0x00u;
                     }
                     else if ((S_TPM_RX_BUFFER_MODE_CANCEL == indication_state) 
                          && (S_TPM_STATUS_RX_FIRST_FRAME == indication_status))
                     {
                         channel_state_ptr->run_tpm_state 
                                         = S_TPM_RX_TX_OVERFLOW;
                         ret = 0x00u;                        
                     }
                     else
                     {
                         rx_status = S_TPM_STATUS_RX_FAILED;
                     }
                 }

                 if (0x00u != ret)
                 {
                     /* check application buffer, if there are any error, 
                        inform application */
                     if ((0x0000u != channel_state_ptr->run_buffer.buf_len)
                               && (S_NULL == channel_state_ptr
                                            ->run_buffer.buf_data_entry))
                     {
                         rx_status = S_TPM_STATUS_RX_FAILED_BUFFER_NULL;
                     }
 
                     if (S_TPM_STATUS_RX_OK != rx_status)
                     {
                         (void)s_tpm__sm_indication( channel_state_ptr,
                                                     rx_status );
                         ret = 0x00u;
                     }
                     else
                     {
                         /* check buffer length */    
                         if (channel_state_ptr->run_buffer.buf_len 
                                      > channel_state_ptr->run_msg_rem_len)
                         {
                             channel_state_ptr->run_buffer.buf_len 
                                        = channel_state_ptr->run_msg_rem_len;
                         }
 
                         buf_rest = channel_state_ptr->run_buffer.buf_len;

                         /* check whether receiving is completed */
                         if (0x00u != current_length)
                         {
                             indication_status 
                                       = S_TPM_STATUS_RX_CONSECUTIVE_FRAME;
                         }
                     }
                 }
             }

             /* if there are any error, break while */
             if (0x00u == ret)
             {
                 break;
             }            
         }
         
         if (current_length > buf_rest)
         {
             current_length =(s_uint8)buf_rest;            
         }

         /* copy frame data to application buffer, change buffer parameters 
            and message left bytes */  
         frame_buffer = &(channel_state_ptr->channel
                ->chnl_in_frm_entry[channel_state_ptr
                ->run_current_in_frm].frm_buf_ptr[channel_state_ptr
                ->run_frm_buf_index]);

         if (0x00u == channel_state_ptr->channel->chnl_address_mode)
         {
             start_byte = 0x00u;
         }
         else
         {
             start_byte = 0x01u; 
         }

         s_tpm__read_frm_buffer( frame_buffer,
               &(channel_state_ptr->run_buffer.buf_data_entry[channel_state_ptr
                  ->run_buffer.buf_index]), current_length, start_byte);
         
         channel_state_ptr->run_frm_buf_index += current_length;
         channel_state_ptr->run_buffer.buf_index += current_length;
         channel_state_ptr->run_msg_rem_len -= current_length;
         message_length -= current_length;                      
     }
 
     if (0x00u != ret)
     {    
         /* check whether the current frame is successfully received, 
            if finished, state machine transfers to idle */
         if (0x00u == message_length)
         {
             channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
         }

         /* check whether the whole message  is successfully received
            if finished, inform application */
         if (0x0000u == channel_state_ptr->run_msg_rem_len)
         {
             (void)s_tpm__sm_indication(channel_state_ptr, S_TPM_STATUS_RX_OK);
         }
         else
         {
             if (0x00u == message_length)
             {
                 channel_state_ptr->run_tpm_state = next_status;
             }
             else
             {
                 /* check whether timeout counter is zero */
                 if ((0x0001u == next_second_state) 
                       || (0x00u != channel_state_ptr->run_timeout_counter))
                 {
                     ret = 0x00u;
                 }
                 else 
                 {
                     /* check whether WFTmax = 0, if 0, inform application */
                     if (0x00u == channel_state_ptr->run_WFT_counter)
                     {
                         (void)s_tpm__sm_indication(channel_state_ptr,
                                 S_TPM_STATUS_RX_FAILED_WFT_OVRN);
                     }
                     else /* WFTmax != 0, send FC with fs = wait */
                     {
                         channel_state_ptr->run_WFT_counter--;
                         channel_state_ptr->run_tpm_state = next_second_state; 
                         s_tpm__pdu_send_fc( channel_state_ptr, 0x01u, 0x00u );
                     }
                 }
             }
         }
     }
 
     return(ret);     
 }

/******************************************************************************
 * Function:    s_tpm__compute_block_size 
 * 
 * Description:  
 *     calculate dynamic bolck size. if application buffer is enough for 
 *     left message , return 0. if application buffer is empty, return 1.
 *     if application is enough for 255 CF frame but not for left message, 
 *     retrun 255.
 *     block size = left application buffer size / data field size of frame.  
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return:
 *   block size
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__compute_block_size( const s_tpm_running_state* channel_state_ptr )
{
    s_uint16 rest_buffer;
    s_uint8 ret;
    s_uint8 frm_len;
    s_uint16 msg_len_max;
    rest_buffer = channel_state_ptr->run_buffer.buf_len 
                                 - channel_state_ptr->run_buffer.buf_index;
    frm_len = (s_uint8)(s_tpm__get_frame_len(channel_state_ptr) - 1u);
    
    if (0x06u == frm_len)
    {
        msg_len_max = 0x05FAu; /* 255*6 */
    }
    else
    {
        msg_len_max = 0x06F9u; /* 255*7 */
    }

    /* calculate how many frames application buffer can receive */
    if (0x0000u == rest_buffer)
    {
        ret = 0x01u;
    }
    /* application buffer can receiver all consective frames */
    else if (rest_buffer >= channel_state_ptr->run_msg_rem_len)
    {
        ret = 0x00u;
    }
    /* application buffer can receiver 255 frames */
    else if (rest_buffer > msg_len_max)
    {
        ret = 0xFFu;
    }
    else
    {
        ret =(s_uint8)(((s_uint8)rest_buffer + (frm_len - 1u)) / frm_len);
    }

    return(ret);    
}