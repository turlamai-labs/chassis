/**
 * @file s_tpm_sm.c
 * @module Tpm
 * @brief tpm state machine module *
 * @description
 *   Part of the transport layer. Ported from the VENES transport layer
 *   (original version v1.00.07) and now maintained in the chassis stack.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 porting in progress. Deviations are being removed.
 */
#include "s_tpm_core.h"

static s_uint8 state_timeouts[22] = { 0xFFu,0xFFu,0xFFu,0x00u,0xFFu,
                                      0x00u,0x02u,0x04u,0x00u,0x00u,
                                      0x00u,0x02u,0xFFu,0x03u,0x01u,
                                      0x01u,0x05u,0x03u,0x01u,0x01u,
                                      0x01u,0xFFu };

static s_uint8 state_next_state[22] = { 0x15u,0x15u,0x15u,0x01u,0x15u,
                                        0xC6u,0x15u,0x15u,0x87u,0x8Bu,
                                        0x01u,0x15u,0x15u,0x15u,0x4Du,
                                        0x50u,0x15u,0x15u,0x50u,0x51u,
                                        0x01u,0x15u };

/******************************************************************************
 * Function:    s_tpm_sm_set_configuration 
 * 
 * Description:  
 *     set running parameter of all channels 
 * 
 * Parameter: 
 *   none
 * Return: 
 *   void
 * 
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF s_tpm_sm_set_configuration( void )
{
    s_uint8 i;
    const s_tpm_channel *all_current_channel;
        
    for (i = 0; i < tpm_cfg.channel_num; i++)
    {    
        all_current_channel = &(s_tpm_channel_list[i]);   
        all_current_channel->chnl_running_state_ptr->channel = all_current_channel;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
        all_current_channel->chnl_running_state_ptr->run_tx_min = 
                    para_dt[para_index].padt_tx_min_separation;
#else
        all_current_channel->chnl_running_state_ptr->run_tx_min = 
                         all_current_channel->chnl_para_ptr->para_tx_min_separation;
#endif
        all_current_channel->chnl_running_state_ptr->run_current_in_frm = 0x00u;
        all_current_channel->chnl_running_state_ptr->run_current_out_frm = 0x00u;
        all_current_channel->chnl_running_state_ptr->run_tpm_state = 0x01u;
        all_current_channel->chnl_running_state_ptr->run_rx_state = 0x00u;
        s_tpm__frm_init(all_current_channel->chnl_running_state_ptr);  
    }       

    return;
}

/******************************************************************************
 * Function:    s_tpm__sm_tick 
 * 
 * Description:  
 *     state machine run including timer, tx frame and rx frame  
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Return: 
 *   0x00u: no error occur
 *   0x01u: new frame in state machine occur error
 *   0x02u: tpm core state machine occur error,state 
 *   0x03u: tpm core state machine in error mode
 *   0x04u: frame out state machine occur error
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__sm_tick( s_tpm_running_state_handle channel_state_ptr )
{
    static S_FUNC_SUF s_uint8 (* const state_table[22])
                              (s_tpm_running_state_handle channel_state_ptr) =             
                                   { 
                                    /* 00 */ &s_tpm__state_error, 
                                    /* 01 */ &s_tpm__state_idle,
                                    /* 02 */ &s_tpm__tx_sf_tx_collect,
                                    /* 03 */ &s_tpm__state_wait_for_tx,
                                    /* 04 */ &s_tpm__tx_mf_tx_ff_collect,
                                    /* 05 */ &s_tpm__state_wait_for_tx,
                                    /* 06 */ &s_tpm__tx_wait_for_flow_control,
                                    /* 07 */ &s_tpm__tx_mf_tx_cf_collect,
                                    /* 08 */ &s_tpm__state_wait_for_tx,
                                    /* 09 */ &s_tpm__state_wait_for_tx,
                                    /* 0A */ &s_tpm__state_wait_for_tx,
                                    /* 0B */ &s_tpm__tx_wait_for_flow_control,
                                    /* 0C */ &s_tpm__rx_sf_rx_handout,
                                    /* 0D */ &s_tpm__rx_mf_rx_ff_handout,
                                    /* 0E */ &s_tpm__state_wait_for_tx,
                                    /* 0F */ &s_tpm__state_wait_for_tx,
                                    /* 10 */ &s_tpm__rx_mf_rx_cf_wait,
                                    /* 11 */ &s_tpm__rx_mf_rx_cf_handout,
                                    /* 12 */ &s_tpm__state_wait_for_tx,
                                    /* 13 */ &s_tpm__state_wait_for_tx,
                                    /* 14 */ &s_tpm__state_wait_for_tx,
                                    /* 15 */ &s_tpm__state_error
                                   };
    static s_uint8 timeout_to_status[6] = {0x29u,0x29u,0x2Au,0x80u,0x2Bu,0x2Bu};
    s_uint8 current_state;
    s_uint8 current_tpm_state, next_tpm_state;
    s_uint8 ret = 0x00u;
    s_uint8 state_table_rtn_val, run_rx_state_1;
    s_uint8 current_run_tpm_state;

    /* timerout counter decrease */
    if (0x00u != channel_state_ptr->run_timeout_counter)
    {
        channel_state_ptr->run_timeout_counter--;
    }

    /* frame tx distance counter decrease */
    if (0x00u != channel_state_ptr->run_tx_out_counter)
    {
        channel_state_ptr->run_tx_out_counter--;
    }

    /* check if a new frame comes in,when error occues return 0x0001u */
    if (0x01u == s_tpm__read_new_frame(channel_state_ptr))
    {
        ret = 0x01u;
    }
    else
    { 
        /* frame task function,complete a frame's transmission */
        s_tpm__frm_task( channel_state_ptr );

        /* tpm core state machine functions */
        do
        {
            current_tpm_state = channel_state_ptr->run_tpm_state;
            current_state = (s_uint8)(current_tpm_state & 0x3Fu);

            /* check if the core state machine is error */
            if (current_state < 0x16u)      
            {
                state_table_rtn_val 
                           = state_table[current_state](channel_state_ptr);
                next_tpm_state = channel_state_ptr->run_tpm_state;

                /* if state changes, refresh timeout timer */
                if (next_tpm_state != current_tpm_state)
                {
                    s_tpm__sm_refresh_timeout( channel_state_ptr );
                    
                    if (S_TPM_C_ERROR 
                             != state_next_state[next_tpm_state & 0x3Fu]) 
                    {
                        s_tpm__frm_request( channel_state_ptr );
                    }                    
                }
            }
            else
            {
                /* tpm core state machine occur error */
                channel_state_ptr->run_tpm_state = S_TPM_C_ERROR;
                ret = 0x02u;
                break;
            }                       
        } while (0x01u == state_table_rtn_val);

        /* no error occur */
        if (0x00u == ret)
        {   
            current_run_tpm_state = channel_state_ptr->run_tpm_state;

            /* check if tpm core state machine occurs error */
            if (S_TPM_C_ERROR == current_run_tpm_state)
            {
                ret = 0x03u;
            }
            else
            {    
                /* check if timeout occur */
                if ((0xFFu != state_timeouts[current_run_tpm_state & 0x3Fu]) 
                         && (0x00u == channel_state_ptr->run_timeout_counter))
                {
                     if (0x80u != timeout_to_status[state_timeouts[
                                               current_run_tpm_state & 0x3Fu]])
                    {
                        (void)s_tpm__call_out( channel_state_ptr, 
                               timeout_to_status[state_timeouts[
                                     current_run_tpm_state & 0x3Fu]]);
                    }
                }
                
                /* check if rx frame state machine occurs error */
                run_rx_state_1 = channel_state_ptr->run_rx_state;
                if (S_TPM_F_RX_WAIT_PROCESS == run_rx_state_1)
                {
                    channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
                }
                else 
                {
                    if ((S_TPM_F_RX_IDLE != run_rx_state_1) && 
                        (S_TPM_F_RX_PROCESSING != run_rx_state_1))
                    {
                        channel_state_ptr->run_tpm_state = S_TPM_C_ERROR;
                        ret = 0x04u;
                    }
                } 
            }
        }
    }
    
    return(ret);
}

/******************************************************************************
 * Function:    s_tpm__sm_confirm 
 * 
 * Description:  
 *     inform application about transmitting state 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 *   status[IN]: 
 *     transmitting state 
 * Return: 
 *   S_TPM_TX_BUFFER_MODE_SINGLE: the user gives a single frame buffer length         
 *   S_TPM_TX_BUFFER_MODE_MANY: the user gives a many frame buffer length
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__sm_confirm( s_tpm_running_state_handle channel_state_ptr,
                   s_uint8 status )
{

    /* check if msg tx if have error,0x00 error occur */
    if (0x00u == (status & 0x40u))   
    {
        channel_state_ptr->run_tpm_state = S_TPM_TX_IDLE;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
        channel_state_ptr->run_tx_min = 
                                     para_dt[para_index].padt_tx_min_separation;
#else
        channel_state_ptr->run_tx_min = 
              channel_state_ptr->channel->chnl_para_ptr->para_tx_min_separation;
#endif
        channel_state_ptr->run_current_out_frm = 0x00;
        }
  
    /* callback to user when tpm core state machine in tx phase */
    return s_tpm_co_confirm( channel_state_ptr->channel, 
                             status, 
                             channel_state_ptr->run_msg_rem_len,
                             &(channel_state_ptr->run_buffer.buf_data_entry), 
                             &(channel_state_ptr->run_buffer.buf_len) ); 
}

 /******************************************************************************
 * Function:    s_tpm__sm_indication 
 * 
 * Description:  
 *     inform application about receiving state 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 *   status[IN]: 
 *     receving state 
 * Return: 
 *   S_TPM_RX_BUFFER_MODE_SINGLE: application provide single frame buffer 
 *   S_TPM_RX_BUFFER_MODE_MANY: application provide multiple frame buffer 
 *   S_TPM_RX_BUFFER_MODE_OVERFLOW: application cannot provide buffer
 *   S_TPM_RX_BUFFER_MODE_CANCEL: application aborts reception
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__sm_indication ( s_tpm_running_state_handle channel_state_ptr,
                       s_uint8 status )
{
    /* check if msg rx if have error,0x00 error occur */
    if (0x00u == (status & 0x40u))
    {
        channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
        channel_state_ptr->run_tpm_state = S_TPM_RX_IDLE;
    }
    
    /* callback to user when tpm core state machine in rx phase */
    return s_tpm_co_indication( channel_state_ptr->channel, 
                                status, 
                                channel_state_ptr->run_msg_rem_len,
                                &(channel_state_ptr->run_buffer.buf_data_entry),
                                &(channel_state_ptr->run_buffer.buf_len)); 
}

/******************************************************************************
 * Function:    s_tpm__sm_refresh_timeout 
 * 
 * Description:  
 *     fresh time out parameter according to the current state of state machine  
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return: 
 *   void 
 * 
 ******************************************************************************/
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__sm_refresh_timeout( s_tpm_running_state_handle channel_state_ptr )
{   
    s_uint8 current_tpm_state = channel_state_ptr->run_tpm_state;

    /* get tpm core state,then update the timeout timer */
    if (0xFFu != state_timeouts[(current_tpm_state & 0x3Fu)])
    {
        switch (state_timeouts[(current_tpm_state & 0x3Fu)])
        {
            case 0x00u:/* N_As */
            {
                channel_state_ptr->run_timeout_counter = 
                    para_dt[para_index].padt_N_As;
                break;
            }
            case 0x01u:/* N_Ar */
            {
                channel_state_ptr->run_timeout_counter = 
                    para_dt[para_index].padt_N_Ar;
                break;
            }
            case 0x02u:/* N_Bs */
            {
                channel_state_ptr->run_timeout_counter = 
                    para_dt[para_index].padt_N_Bs;
                break;
            }
            case 0x03u:/* N_Br */
            {
                channel_state_ptr->run_timeout_counter = 
                    para_dt[para_index].padt_N_Br;
                break;
            }
            case 0x04u:/* N_Cs */
            {
                channel_state_ptr->run_timeout_counter = 
                    para_dt[para_index].padt_N_Cs;
                break;
            }
            case 0x05u:/* N_Cr */
            {
                channel_state_ptr->run_timeout_counter = 
                    para_dt[para_index].padt_N_Cr;
                break;
            }
            default:
            {
                break;
            }
        }        
    }         
    return;
}
#else
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__sm_refresh_timeout( s_tpm_running_state_handle channel_state_ptr )
{  
    s_uint8 current_tpm_state = channel_state_ptr->run_tpm_state;
    const s_tpm_channel_parameters* para_handle = 
                                      channel_state_ptr->channel->chnl_para_ptr;
    
    /* get tpm core state,then update the timeout timer */
    if (0xFFu != state_timeouts[(current_tpm_state & 0x3Fu)])
    {
        switch (state_timeouts[(current_tpm_state & 0x3Fu)])
        {
            case 0x00u:/* N_As */
            {
                channel_state_ptr->run_timeout_counter = para_handle->para_N_As;
                break;
            }
            case 0x01u:/* N_Ar */
            {
                channel_state_ptr->run_timeout_counter = para_handle->para_N_Ar;
                break;
            }
            case 0x02u:/* N_Bs */
            {
                channel_state_ptr->run_timeout_counter = para_handle->para_N_Bs;
                break;
            }
            case 0x03u:/* N_Br */
            {
                channel_state_ptr->run_timeout_counter = para_handle->para_N_Br;
                break;
            }
            case 0x04u:/* N_Cs */
            {
                channel_state_ptr->run_timeout_counter = para_handle->para_N_Cs;
                break;
            }
            case 0x05u:/* N_Cr */
            {
                channel_state_ptr->run_timeout_counter = para_handle->para_N_Cr;
                break;
            }
            default:
            {
                break;
            }
        }        
    }         
    return;
}
#endif
/******************************************************************************
 * Function:    s_tpm__read_new_frame 
 * 
 * Description:  
 *     check whether there is a new coming frame and handout the receiving frame       
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return:
 *   0x00u: no error occur
 *   0x01u: error occur
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__read_new_frame( s_tpm_running_state_handle channel_state_ptr )
{
    const s_tpm_channel *channel_ptr = channel_state_ptr->channel;
    s_uint8 frame_no;
    s_uint8 incoming_fr;
    s_uint8 tpm_state,frm_type;
    s_uint8 status;
    s_uint8 frm_data[3];
    s_uint8 ret = 0x00u;
    s_uint8  ufr_mode;
    s_bool rx_frm;
 
    frame_no = 0x00u;
    while (frame_no < channel_ptr->chnl_in_frm_num)
    {
        /* check if a new frame is comes in */             
        rx_frm = s_tpm_frm_rx(channel_ptr
                                     ->chnl_in_frm_entry[frame_no].frm_buf_ptr, 
                              channel_ptr->chnl_in_frm_entry[frame_no].frm_id);
        if (S_FALSE != rx_frm) 
        {                     
            /* check the come in frame if bypass frame */
            if (S_FALSE != s_tpm__pdu_check_bypass(channel_state_ptr, frame_no))
            {
                /* inform application receiving bypass frame */
                incoming_fr = channel_state_ptr->run_current_in_frm;
                channel_state_ptr->run_current_in_frm = frame_no;
                s_tpm_co_bypass_indication( channel_ptr );
                channel_state_ptr->run_current_in_frm = incoming_fr;    
            }
            else
            { 
                status = channel_state_ptr->run_rx_state;

                /* check if this frame is idle or have any frame is 
                   processing */
                if (S_TPM_F_RX_IDLE == status)
                {
                    channel_state_ptr->run_current_in_frm = frame_no;
                    frm_type = s_tpm__pdu_read_pci(channel_state_ptr,frm_data);                    
                    channel_state_ptr->run_rx_state = S_TPM_F_RX_WAIT_PROCESS;

                    /* check frame type */
                    switch (frm_type)
                    {
                        case 0x00u: /* SF PDU */
                        case 0x10u: /* FF PDU */
                        {
                            tpm_state = channel_state_ptr->run_tpm_state;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
                            ufr_mode = para_dt[para_index].padt_tpm_mode;     
#else
                            ufr_mode = 
                                      channel_ptr->chnl_para_ptr->para_tpm_mode;
#endif
                            /* if message receive is in progress, inform 
                               application aborting previous message and 
                               processing new incoming message */
                            if (0x40u == (tpm_state & 0xC0u))
                            {
                                (void)s_tpm__sm_indication( channel_state_ptr, 
                                       S_TPM_STATUS_RX_FAILED_UNEXPECTED_FRAME);
                                s_tpm__frm_tx_abort( channel_state_ptr );
                                channel_state_ptr->run_rx_state 
                                                     = S_TPM_F_RX_WAIT_PROCESS;
                            }
                            #if 1 /* 20130401:Ignore the unexpected arrival of N_PDU */
                            /* ufr on and tx is busy */
                            if (((S_TPM_MODE_SEGMENTED_UFR_DBS == ufr_mode) 
                                   || (S_TPM_MODE_SEGMENTED_UFR == ufr_mode)) 
                                   && ((tpm_state & 0xC0u) == 0xC0u))
                            {

                                s_tpm__frm_tx_abort( channel_state_ptr );
                                (void)s_tpm__sm_confirm( channel_state_ptr, 
                                       S_TPM_STATUS_TX_FAILED_UNEXPECTED_FRAME);
                               
                            }
						    #endif
                            break;
                        }
                        case 0x20u: /* CF PDU */
                        case 0x30u: /* FC PDU */
                        {
                            break;
                        }
                        default: /* unkown PDU */
                        {
                            channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
                            break;
                        }
                    }
                }          
                /* there have any frame is processing */
                else if (S_TPM_F_RX_PROCESSING == status)
                {
                    /* tpm core state machine in rx phase */
                    if (0x40u == (channel_state_ptr->run_tpm_state & 0xC0u))
                    {
                        (void)s_tpm__sm_indication(channel_state_ptr,
                                            S_TPM_STATUS_RX_FAILED_DATA_OVRN);
                    }
                    else /* tpm core state machine in tx phase */
                    {
                        channel_state_ptr->run_rx_state 
                                         = S_TPM_F_RX_WAIT_PROCESS;
                        (void)s_tpm__sm_confirm(channel_state_ptr,
                                                S_TPM_STATUS_TX_FAILED);
                    }                    
                }
                else
                {
                    if (channel_state_ptr->run_rx_state != S_TPM_F_RX_WAIT_PROCESS) 
                    {
                        channel_state_ptr->run_tpm_state = S_TPM_C_ERROR;
                        ret = 0x01u;
                    }

                    break;
                }
            }
        }
        frame_no++;   
    }  
    return(ret);    
}

/******************************************************************************
 * Function:    initiate_reception 
 * 
 * Description:  
 *     receive new tpm frame and handout 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return: 
 *   0x00u: dap cycle of tpm core state machine tick
 *   0x01u: still in cycle of tpm core state machine tick
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__initiate_reception( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 pci[3];
    s_uint16 msg_length;
    s_uint8 frm_type;
    s_uint8 ret;
    s_uint8 temp;
    s_uint16 frm_len;
    const s_tpm_channel *channel_ptr;
    
    /* get the frame's type */
    frm_type = s_tpm__pdu_read_pci( channel_state_ptr, pci);

    /* check frame type, if not sf or ff, return error */
    if ((0x10u != frm_type) && (0x00u != frm_type))
    {
        channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
        ret = 0x00u;
    }
    else /* sf or ff */
    {    
        frm_len = s_tpm__get_frame_len(channel_state_ptr);

        /* the single frame comes in */
        if (0x00u == frm_type)
        {
            msg_length = (s_uint16)(((s_uint16)pci[0]) & 0x000Fu);

            /* check the msg length if valid */
            if ((0x0000u == msg_length) || (msg_length >= frm_len))
            {
                channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
                ret = 0x00u;            
            }
            else
            {
                /* sf comes in,set the parameter and the tpm core state 
                   machine */
                channel_state_ptr->run_frm_buf_index = 0x01u;
                channel_state_ptr->run_msg_rem_len = msg_length;
                channel_state_ptr->run_buffer.buf_index = 0x0000u;
                channel_state_ptr->run_buffer.buf_len = 0x0000u;
                channel_state_ptr->run_buffer.buf_data_entry = S_NULL;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
                channel_state_ptr->run_WFT_counter = 
                                         para_dt[para_index].padt_WFT_max;
#else
                channel_state_ptr->run_WFT_counter = 
                        channel_state_ptr->channel->chnl_para_ptr->para_WFT_max;
#endif
                channel_state_ptr->run_rx_state = S_TPM_F_RX_PROCESSING;
                channel_state_ptr->run_tpm_state = S_TPM_RX_SF_COLLECT;
                channel_state_ptr->run_tx_out_counter = channel_state_ptr
                    ->channel->chnl_para_ptr->para_tx_min_separation;

                ret = 0x01u;
            }
        }    
        else /* the first frame comes in */
        {   
            msg_length = ((s_uint16)(((s_uint16)(((s_uint16)pci[0])&0x000Fu))<<8u)) | (s_uint16)pci[1];
            /* check the msg length if availability */
            if ((msg_length > 4095u) || (msg_length < frm_len))
            {
                channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
                ret = 0x00u;   
            }
            else
            {
                channel_ptr = channel_state_ptr->channel;   
                temp = channel_ptr->chnl_in_frm_entry[channel_state_ptr
                                                ->run_current_in_frm].frm_mode;  

                /* check the frame's type,physical or functional */
                if (0x00u == (temp & 0x08u))/* physical */
                {
                    /* ff comes in,set the parameter and the tpm core 
                      state machine */ 
                    channel_state_ptr->run_frm_buf_index = 0x02u; 
                    channel_state_ptr->run_msg_rem_len = msg_length;
                    channel_state_ptr->run_buffer.buf_index = 0x0000u;
                    channel_state_ptr->run_buffer.buf_len = 0x0000u;
                    channel_state_ptr->run_buffer.buf_data_entry = S_NULL;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
                    channel_state_ptr->run_WFT_counter = 
                                         para_dt[para_index].padt_WFT_max;
#else
                    channel_state_ptr->run_WFT_counter = 
                        channel_state_ptr->channel->chnl_para_ptr->para_WFT_max;
#endif
                    channel_state_ptr->run_rx_state = S_TPM_F_RX_PROCESSING;
                    channel_state_ptr->run_tpm_state = S_TPM_RX_FF_RECEIVING;   
                    
                    channel_state_ptr->run_tx_out_counter = channel_state_ptr
                        ->channel->chnl_para_ptr->para_tx_min_separation;
                    ret = 0x01u;
                }
                else/* functional */
                {
                    channel_state_ptr->run_rx_state = S_TPM_F_RX_IDLE;
                    ret = 0x00u;   
                }
            }
        }
    }
    
    return(ret);    
}

/******************************************************************************
 * Function:    s_tpm__call_out 
 * 
 * Description:  
 *     inform application about tpm state of state machine  
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 *   status[IN]: 
 *     tpm running state 
 * Return: 
 *   S_TPM_RX_BUFFER_MODE_SINGLE: application provide single frame buffer 
 *   S_TPM_RX_BUFFER_MODE_MANY: application provide multiple frame buffer 
 *   S_TPM_RX_BUFFER_MODE_OVERFLOW: application cannot provide buffer
 *   S_TPM_RX_BUFFER_MODE_CANCEL: application aborts reception
 *   S_TPM_TX_BUFFER_MODE_SINGLE: application gives a single frame buffer length         
 *   S_TPM_TX_BUFFER_MODE_MANY: application gives a many frame buffer length
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__call_out ( s_tpm_running_state_handle channel_state_ptr, s_uint8 status ) 
{
    s_uint8 master = channel_state_ptr->run_tpm_state;
    s_uint8 ret = 0x00u;

    /* tpm core state machine in  rx phase */
    if (0x40u == (master & 0xC0u))
    {
        ret = s_tpm__sm_indication(channel_state_ptr, status);
    }    

    /* tpm core state machine in  tx phase */
    if (0x00u != (master & 0x80u))
    {
        ret = s_tpm__sm_confirm(channel_state_ptr,status); 
    }   

    return(ret);    
} 

/******************************************************************************
 * Function:    s_tpm__state_wait_for_tx 
 * 
 * Description:  
 *     wait frame to transmition,when transmition completed  change the tpm  
 *     core state machine 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     tpm core state machine pointer 
 * Return: 
 *   0x00u: dap cycle of tpm core state machine tick
 *   0x01u: still in cycle of tpm core state machine tick
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__state_wait_for_tx( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 next_state,current_master_state,current_tx_state; 
    s_uint8 status_callout;
    s_uint8 ret;
    current_tx_state = channel_state_ptr->run_tx_state;

    /* check if the frame state machine is idle */
    if (S_TPM_F_TX_IDLE == current_tx_state)
    {
        current_master_state = channel_state_ptr->run_tpm_state;
        next_state = state_next_state[current_master_state & 0x3Fu];
        status_callout = 0x80u;

        /* tx error occur */
        if (S_TPM_RX_TX_OVERFLOW == current_master_state)
        {
            status_callout = S_TPM_STATUS_TX_FAILED_OVERFLOW;
        }
        
        /* tx succeed */
        if (S_TPM_C_IDLE == next_state)
        {
            (void)s_tpm__call_out(channel_state_ptr,status_callout);            
        }
        /* change the tpm core state machine */
        else
        {
            channel_state_ptr->run_tpm_state = next_state;
        }

        ret = 0x01u;
    }    
    /* when error occurs,abort tx and callback to user */
    else if (S_TPM_F_TX_ERROR == current_tx_state)
    {
        s_tpm__frm_tx_abort( channel_state_ptr );
        (void)s_tpm__call_out( channel_state_ptr, S_TPM_STATUS_TX_FAILED );
        ret = 0x01u;
    }
    else
    {
        ret = 0x00u;
    }   

    return(ret);
}   

/******************************************************************************
 * Function:    s_tpm__state_idle 
 * 
 * Description:  
 *     tpm core state machine idle,when frame wait to process,initial recept 
 *     ion 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     tpm core state pointer 
 * Return: 
 *   0x00u: dap cycle of tpm core state machine tick
 *   0x01u: still in cycle of tpm core state machine tick
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__state_idle( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 ret;

    /* when there have any  frame wait to process,then initiate reception */
    if (S_TPM_F_RX_WAIT_PROCESS == channel_state_ptr->run_rx_state)
    {
        ret = s_tpm__initiate_reception( channel_state_ptr );
    }
    else
    {    
        ret = 0x00u;
    }
    
    return(ret);
}

/******************************************************************************
 * Function:    s_tpm__state_error 
 * 
 * Description:  
 *     tpm core state machine error mode function 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     tpm core state machine pointer 
 * Return: 
 *   0x00u: tpm occurs error 
 * 
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__state_error( s_tpm_running_state_handle channel_state_ptr )
{
    /* when error occurs,set the core state machine state */
    channel_state_ptr->run_tpm_state = S_TPM_C_ERROR;
    return(0x00u);
}
