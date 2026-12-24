/**
 * @file s_tpm.c
 * @module Tpm
 * @brief state machine control module *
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
 * Function:    s_tpm_init 
 * 
 * Description:  
 *     initialize the tpm state machine and parameters of all the channels.
 * 
 * Parameter: 
 *   none
 * Return: 
 *   void 
 * 
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF s_tpm_init( void )
{
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE 
    s_uint8 i;
    s_tpm_channel_parameters * S_TPM_ROM_PTR parameter_ptr; 
    const s_tpm_channel* channel_ptr;
    para_data * para_ptr;

    /* set parameters of each channel */
    for (i = 0; i < tpm_cfg.channel_num; i++)
    {
        channel_ptr = &(s_tpm_channel_list[i]);
        parameter_ptr = channel_ptr->chnl_para_ptr;
        para_ptr = &para_dt[i];
        para_ptr->padt_N_Ar = parameter_ptr->para_N_Ar;
        para_ptr->padt_N_As = parameter_ptr->para_N_As;
        para_ptr->padt_N_Br = parameter_ptr->para_N_Br;
        para_ptr->padt_N_Bs = parameter_ptr->para_N_Bs;
        para_ptr->padt_N_Cr = parameter_ptr->para_N_Cr;
        para_ptr->padt_N_Cs = parameter_ptr->para_N_Cs;
        para_ptr->padt_static_BS = parameter_ptr->para_static_BS;
        para_ptr->padt_STMin_min = parameter_ptr->para_STmin;
        para_ptr->padt_tpm_mode = parameter_ptr->para_tpm_mode;
        para_ptr->padt_tx_min_separation 
                                   = parameter_ptr->para_tx_min_separation;
        para_ptr->padt_WFT_max = parameter_ptr->para_WFT_max;
    }
#endif

    /* set state machine of all channels */ 
    s_tpm_sm_set_configuration();
       
    return;
}

/******************************************************************************
* Function:    s_tpm_task 
* 
* Description:  
*     the tpm task function, each channel independently works. 
* 
* Parameter:
*     none
* Return: 
 *   0x00u: no error occur
 *   0x01u: new frame in state machine occur error
 *   0x02u: tpm core state machine occur error,state 
 *   0x03u: tpm core state machine in error mode
 *   0x04u: frame out state machine occur error
* 
******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF s_tpm_task( void )
{
    s_uint8 i;
    s_uint8 ret_val = S_TPM_PROCESSING_OK; 

#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
    if (S_TPM_ON == tpm_internal_state)
    {
#endif
        /* call state machine running function of each channel */
        for (i = 0; i < tpm_cfg.channel_num; i++)
        {

#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
            para_index = i;
#endif
            ret_val = s_tpm__sm_tick(s_tpm_channel_list[i].chnl_running_state_ptr);
            if (0x00u != ret_val)
            {
#if 0
                ret = S_TPM_PROCESSING_FAILED;
#endif
                break;
            }
        }
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
    }
    else
    {
        ret = S_TPM_PROCESSING_FAILED;
    }   
#endif    

    return(ret_val);
}

/******************************************************************************
 * Function:    s_tpm_request 
 * 
 * Description:  
 *     the interface for  DSM,application  to request  sf or mf. 
 * 
 * Parameter: 
 *   buffer[IN]: 
 *     the upper data address 
 *   buffer_length[IN]: 
 *     the upper data length 
 *   channel[IN]: 
 *     using which channel to request 
 *   msg_length[IN]: 
 *     the message's length 
 * Return: 
 *     S_TPM_REQUEST_OK : success
 *     S_TPM_REQUEST_NULL_CHANNEL:  channel is null
 *     S_TPM_REQUEST_INVALID_LENGTH: message length is invalid 
 *     S_TPM_REQUEST_NULL_BUFFER: buffer is null
 *     S_TPM_REQUEST_NOT_IDLE : tpm is busy
 *     S_TPM_REQUEST_FAILED :  state machine is wrong
 *     S_TPM_REQUEST_NOT_INITIALIZED: tpm is not initialized
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_request( const s_tpm_channel *channel, s_uint16 msg_length,
               s_uint16 buffer_length, volatile s_uint8 *buffer )
{
    s_uint8 tpm_core_state,tpm_core_temp_state;
    s_uint16 frm_len;
    s_tpm_running_state_handle channel_state_ptr;
    s_uint8 ret;
    

    if (S_NULL == channel)
    {
        ret = S_TPM_REQUEST_NULL_CHANNEL;  
    }
    else if ((0x0000u == msg_length) || (msg_length > 4095u))
    {
        ret = S_TPM_REQUEST_INVALID_LENGTH;
    }
    else if ((0x0000u == buffer_length) && (S_NULL != buffer))
    {
        ret = S_TPM_REQUEST_NULL_BUFFER;
    }
    else if ((0x0000u != buffer_length) && (S_NULL == buffer))
    {
        ret = S_TPM_REQUEST_NULL_BUFFER;
    }
    else
    {   
        /*get the frame address mode*/
        frm_len = 
        (s_uint16)s_tpm__get_frame_len(channel->chnl_running_state_ptr);

        channel_state_ptr = channel->chnl_running_state_ptr;
        tpm_core_state = channel_state_ptr->run_tpm_state;

        /*the tpm core state machine is idle*/
        if (S_TPM_C_IDLE == tpm_core_state)
        {
            if (msg_length < frm_len)
            {
                tpm_core_temp_state = S_TPM_TX_SF_COLLECT;
            }
            else
            {
                tpm_core_temp_state = S_TPM_TX_FF_COLLECT;
            }
            channel_state_ptr->run_msg_rem_len = msg_length;
            channel_state_ptr->run_buffer.buf_len = buffer_length;
            channel_state_ptr->run_buffer.buf_index = 0x0000u;
            channel_state_ptr->run_buffer.buf_data_entry = buffer;
            s_tpm__pdu_write_first_pdu(channel_state_ptr,msg_length);
            channel_state_ptr->run_tpm_state = tpm_core_temp_state;
            ret = S_TPM_REQUEST_OK;
        }
        else /*the tpm core state machine is not idle*/
        {        
            /*the tpm core state machine is not initialzed*/
            if (S_TPM_C_NO_INITIALIZED == tpm_core_state)
            {
                channel_state_ptr->run_tpm_state = S_TPM_C_ERROR;
                ret = S_TPM_REQUEST_NOT_INITIALIZED;    
            }
            /*the tpm core state machine is busy*/
            else if (S_TPM_C_ERROR != tpm_core_state)
            {
                if ((tpm_core_state & 0x3Fu) < 0x16u)
                {
                    ret = S_TPM_REQUEST_NOT_IDLE;
                }
                else
                {
                    channel_state_ptr->run_tpm_state = S_TPM_C_ERROR;
                    ret = S_TPM_REQUEST_FAILED;
                }                
            }
            else
            {
                ret = S_TPM_REQUEST_FAILED;
            }
        }
    }

    return(ret);
}

/******************************************************************************
 * Function:    s_tpm_request_extended 
 * 
 * Description:  
 *     the interface for  DSM,application  to request  sf or mf in mixed or 
 *     extended mode 
 *
 * Parameter: 
 *   buffer[IN]: 
 *     the upper data address 
 *   buffer_length[IN]: 
 *     the upper data length 
 *   channel[IN]: 
 *     using which channel to request 
 *   msg_length[IN]: 
 *     the message's length 
 *   extended_addr[IN]: 
 *     extenede address
 * Return: 
 *     S_TPM_REQUEST_OK : success
 *     S_TPM_REQUEST_NULL_CHANNEL:  channel is null
 *     S_TPM_REQUEST_INVALID_LENGTH: message length is invalid 
 *     S_TPM_REQUEST_NULL_BUFFER: buffer is null
 *     S_TPM_REQUEST_NOT_IDLE : tpm is busy
 *     S_TPM_REQUEST_FAILED :  state machine is wrong
 *     S_TPM_REQUEST_NOT_INITIALIZED: tpm is not initialized
 *
******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_request_extended( const s_tpm_channel *channel, s_uint16 msg_length,
                        s_uint16 buffer_length, volatile s_uint8 *buffer, 
                        s_uint8 extended_addr )
{
    s_uint8 ret = S_TPM_REQUEST_NORMAL_MODE;
    if (0x00u != channel->chnl_address_mode)
    {
        channel->chnl_running_state_ptr->run_out_frm_ext = extended_addr;
        ret = s_tpm_request( channel, msg_length, buffer_length, buffer );
    }
    return(ret);
}                       

/******************************************************************************
 * Function:    s_tpm_uudt_request 
 * 
 * Description:  
 *     the interface to transmit a uudt frame 
 * 
 * Parameter: 
 *   buffer[IN]: 
 *     the upper data 's address 
 *   channel[IN]: 
 *     using which channel to transmit the uudt 
 *   msg_length[IN]: 
 *     the upper data's length 
 *   outframe[IN]: 
 *     using which frame to transmit 
 * Return: 
 *     S_TPM_REQUEST_OK : success
 *     S_TPM_REQUEST_NULL_CHANNEL:  channel is null
 *     S_TPM_REQUEST_INVALID_LENGTH: message length is invalid 
 *     S_TPM_REQUEST_NULL_BUFFER: buffer is null
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF
s_tpm_uudt_request( const s_tpm_channel* channel, s_uint8 outframe, 
                    s_uint16 msg_length, const volatile s_uint8 *buffer )
{
    s_uint8 ret;
    s_uint8 uudt_len;
    s_uint8 *frame_buffer;
    s_uint8 frm_index;
         

    if (S_NULL == channel)
    {
        ret = S_TPM_REQUEST_NULL_CHANNEL;
    }
    else if (0x00u == msg_length) 
    {    
        ret = S_TPM_REQUEST_INVALID_LENGTH;
    }
    else if (S_NULL == buffer)
    {
        ret = S_TPM_REQUEST_NULL_BUFFER;
    }
    else
    {
        /*get the frame address mode*/
        uudt_len = s_tpm__get_frame_len(channel->chnl_running_state_ptr);
     
        if ((s_uint8)msg_length <= uudt_len)
        {
            frm_index = channel->chnl_running_state_ptr->run_current_out_frm;
            channel->chnl_running_state_ptr->run_current_out_frm = outframe;
                         
            frame_buffer = channel->chnl_out_frm_entry[outframe].frm_buf_ptr; 
            
            /* write frame data field */
            if (0x00u == channel->chnl_address_mode) 
            {              
                s_tpm__write_frm_buffer( frame_buffer, buffer, 
                                         (s_uint8)msg_length, 0 );  
            } 
            else
            {
                *frame_buffer 
                      = channel->chnl_running_state_ptr->run_out_frm_ext;
                s_tpm__write_frm_buffer( frame_buffer, buffer, 
                                         (s_uint8)msg_length, 1 ); 
            }
                                                       
            /*data padding*/
            if ( uudt_len > msg_length )
            {
                s_tpm__pdu_fill_padding_data( channel->chnl_running_state_ptr,
                                              outframe,
                                              (s_uint8)msg_length);
            }                                                   

            /*transmit this frame*/
            (void)s_tpm_frm_tx( frame_buffer, 
                                channel->chnl_out_frm_entry[outframe].frm_id );   

            channel->chnl_running_state_ptr->run_current_out_frm = frm_index;

            ret = S_TPM_REQUEST_OK;

        }
        else
        {
            ret = S_TPM_REQUEST_INVALID_LENGTH;
        }  
   
    }
    
    return(ret);
}

/******************************************************************************
 * Function:    s_tpm_uudt_request_extended 
 * 
 * Description:  
 *     the interface to transmit a uudt frame in mixed or extended mode
 * 
 * Parameter: 
 *   buffer[IN]: 
 *     the upper data 's address 
 *   channel[IN]: 
 *     using which channel to transmit the uudt 
 *   msg_length[IN]: 
 *     the upper data's length 
 *   outframe[IN]: 
 *     using which frame to transmit
 *   extended_addr[IN]: 
 *     extenede address
 * Return: 
 *     S_TPM_REQUEST_OK : success
 *     S_TPM_REQUEST_NULL_CHANNEL:  channel is null
 *     S_TPM_REQUEST_INVALID_LENGTH: message length is invalid 
 *     S_TPM_REQUEST_NULL_BUFFER: buffer is null
 * 
******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_uudt_request_extended( const s_tpm_channel* channel, s_uint8 outframe, 
                             s_uint16 msg_length, 
                             const volatile s_uint8 *buffer,
                             s_uint8 extended_addr )
{
    s_uint8 ret = S_TPM_REQUEST_NORMAL_MODE;
    if (0x00u != channel->chnl_address_mode)
    {
        channel->chnl_running_state_ptr->run_out_frm_ext = extended_addr;
        ret = s_tpm_uudt_request( channel, outframe, msg_length, buffer );
    }
    return(ret);
}                           

/******************************************************************************
 * Function:    s_tpm_request_complete 
 * 
 * Description:  
 *     if buffer size provided is enough for the whole message,  
 *     application can call this function to transmit the message.  
 * 
 * Parameter: 
 *   buffer[IN]: 
 *     message data pointer
 *   channel[IN]: 
 *     transmitting channel 
 *   msg_length[in]: 
 *     message length 
 * Return: 
 *     S_TPM_REQUEST_OK : success
 *     S_TPM_REQUEST_NULL_CHANNEL:  channel is null
 *     S_TPM_REQUEST_INVALID_LENGTH: message length is invalid 
 *     S_TPM_REQUEST_NULL_BUFFER: buffer is null
 *     S_TPM_REQUEST_NOT_IDLE : tpm is busy
 *     S_TPM_REQUEST_FAILED :  state machine is wrong
 *     S_TPM_REQUEST_NOT_INITIALIZED: tpm is not initialized 
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_request_complete( const s_tpm_channel *channel, s_uint16 msg_length,
                        volatile s_uint8 *buffer )
{
    return(s_tpm_request( channel, msg_length, msg_length, buffer ));
}

/******************************************************************************
 * Function:    s_tpm_request_segmented 
 * 
 * Description:  
 *     if buffer size provided is not enough for the whole message,  
 *     application can call this function to transmit the message.  
 * 
 * Parameter: 
 *   buffer[IN]: 
 *     message data pointer
 *   channel[IN]: 
 *     transmitting channel 
 *   msg_length[in]: 
 *     message length 
 * Return: 
 *     S_TPM_REQUEST_OK : success
 *     S_TPM_REQUEST_NULL_CHANNEL:  channel is null
 *     S_TPM_REQUEST_INVALID_LENGTH: message length is invalid 
 *     S_TPM_REQUEST_NOT_IDLE : tpm is busy
 *     S_TPM_REQUEST_FAILED :  state machine is wrong
 *     S_TPM_REQUEST_NOT_INITIALIZED: tpm is not initialized
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF
s_tpm_request_segmented( const s_tpm_channel *channel, s_uint16 msg_length )
{
    return(s_tpm_request(channel, msg_length, 0x0000u, S_NULL));
}

/******************************************************************************
 * Function:    s_tpm_is_functional 
 * 
 * Description:  
 *     get current received frame address mode( physical or functional 
 *     address )  
 * 
 * Parameter: 
 *   channel[IN]: 
 *     channel running state pointer 
 * Return:
 *   S_TRUE: funtional;
 *   S_FALSE: physical;
 *   
 ******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF s_tpm_is_functional(const s_tpm_channel *channel)
{
    s_bool ret = S_FALSE;
    if (0x00u != ((channel->chnl_in_frm_entry[
        channel->chnl_running_state_ptr->run_current_in_frm].frm_mode) & 0x08u))
    {
        ret = S_TRUE;
    }
    
    return(ret);
}

/******************************************************************************
 * Function:    s_tpm_set_outgoing_frame_number 
 * 
 * Description:  
 *     select a frame form tx frame list to send uudt 
 * 
 * Parameter: 
 *   channel[IN]: 
 *     channed pointer  
 *   frame_num[IN]: 
 *     frame index
 * Return: 
 *   S_TRUE set the outframe succeed 
 *   S_FALSE parameter error 
 *
 ******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_set_outgoing_frame_number( const s_tpm_channel* channel, 
                                 s_uint8 frame_num )
{
    s_bool ret = S_FALSE;

    /*when the parameter availability,set the out frame number*/
    if ((S_NULL != channel) && (frame_num < channel->chnl_out_frm_num))
    {
        channel->chnl_running_state_ptr->run_current_out_frm = frame_num;
        ret = S_TRUE;
    }

    return(ret);
}


/******************************************************************************
 * Function:    s_tpm_abort 
 * 
 * Description:  
 *     abort message reception or transmission and inform application. 
 * 
 * Parameter: 
 *   channel[IN]: 
 *     channel pointer
 * Return: 
 *   void 
 * 
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF s_tpm_abort( const s_tpm_channel *channel)
{
    if (S_NULL != channel)
    {
        s_tpm__frm_tx_abort( channel->chnl_running_state_ptr); 
        (void)s_tpm__call_out( channel->chnl_running_state_ptr,
                               S_TPM_STATUS_TX_FAILED_ABORTED );
    }

    return;
}

/******************************************************************************
 * Function:    s_tpm_set_outframe_ext_address 
 * 
 * Description:  
 *     set the extend or mixed address for the output frame
 * 
 * Parameter: 
 *   channel[IN]: 
 *     channel pointer
 *   ext_address[IN]: 
 *     the ext address
 * Return: 
 *   S_TRUE :set ext address success
 *   S_FALSE :the channel is in normal mode
 *
 ******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_set_outframe_ext_address( const s_tpm_channel* channel,
                                s_uint8 ext_address )
{
    s_bool ret = S_FALSE;
    if (0x00u != channel->chnl_address_mode)
    {
        channel->chnl_running_state_ptr->run_out_frm_ext = ext_address;
        ret = S_TRUE;
    }
    return(ret);
}

/******************************************************************************
 * Function:    s_tpm_get_inframe_ext_address 
 * 
 * Description:  
 *     get the extend or mixed address for the intput frame 
 * 
 * Parameter: 
 *   channel[IN]: 
 *     channel pointer
 *   ext_address[OUT]: 
 *     the ext address buffer address
 * Return: 
 *   S_TRUE: get extended address success
 *   S_FALSE: the channel is in normal mode
 *
 ******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_get_inframe_ext_address( const s_tpm_channel *channel,
                               s_uint8 *ext_address_ptr )
{
    s_bool ret = S_FALSE;
    if (0x00u != channel->chnl_address_mode)
    {
        *ext_address_ptr = channel->chnl_running_state_ptr->run_in_frm_ext;
        ret = S_TRUE;
    }
    return(ret);
}
