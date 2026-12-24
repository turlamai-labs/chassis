/**
 * @file s_tpm_txsm.c
 * @module Tpm
 * @brief immediate frame transmitting state machine *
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
 * Function:    s_tpm__frm_task 
 * 
 * Description:  
 *     state machine for tranmitting frame runs. there are four states.
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state
 * Return:
 *   none
 * 
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_task(s_tpm_running_state_handle channel_state_ptr )
{
    switch (channel_state_ptr->run_tx_state)
    {
        case S_TPM_F_TX_IDLE: 
        {
            break;
        }
        case S_TPM_F_TX_WAIT_SEND:
        {
            s_tpm__state_wait_txout( channel_state_ptr );
            break;
        }
        case S_TPM_F_TX_SENDING:
        {
            s_tpm__state_wait( channel_state_ptr );
            break;
        }
        case S_TPM_F_TX_ERROR:
        {
            break;
        }
        default:
        {
            s_tpm__kill_channel( channel_state_ptr );
            break; 
        }
    }
    return;
}

/******************************************************************************
 * Function:    s_tpm__frm_init 
 * 
 * Description:  
 *     initialize tranmit state machine, set state to be idle. 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Return:
 *   none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_init( s_tpm_running_state_handle channel_state_ptr )
{
    channel_state_ptr->run_tx_state = S_TPM_F_TX_IDLE;
    channel_state_ptr->run_tx_out_counter = channel_state_ptr->run_tx_min;
    
    return;
}

/******************************************************************************
 * Function:    s_tpm__frm_request 
 * 
 * Description:  
 *     request transmitting a frame. if state is not idle, abort frame 
 *     tranmitting in channel. 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Return:
 *   none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_request( s_tpm_running_state_handle channel_state_ptr)
{ 
    const s_tpm_channel *channel_ptr = channel_state_ptr->channel;
    s_uint8 frm_index = channel_state_ptr->run_current_out_frm;
    s_uint8 frm_tx_state;
    /* check whether tx state machine is idle */
    if (S_TPM_F_TX_IDLE == channel_state_ptr->run_tx_state)
    {
        frm_tx_state = s_tpm_frm_check_tx_state( channel_ptr
                                     ->chnl_out_frm_entry[frm_index].frm_id );
        /* query result of frame transmit */
        if (0x00u == frm_tx_state)
        {
            channel_state_ptr->run_tx_state = S_TPM_F_TX_WAIT_SEND;
            channel_state_ptr->run_timeout_counter 
                                      += channel_state_ptr->run_tx_out_counter;
			/* cf frame do not send here, lhx modify */
			if (S_TPM_TX_CF_SENDING != channel_state_ptr->run_tpm_state) 
			{
            	s_tpm__frm_task(channel_state_ptr);
			}
        }
        else /* transmit error occurs*/
        {
            channel_state_ptr->run_tx_state = S_TPM_F_TX_ERROR;
        }   
    }
    else /* abort frame transmitting */
    {
        s_tpm__kill_channel( channel_state_ptr );
    }
    
    return;

}

/******************************************************************************
 * Function:    s_tpm__frm_tx_abort 
 * 
 * Description:  
 *     request aborting frame transmitting. tx state is set to be idle. 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Return:
 *   none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_tx_abort( s_tpm_running_state_handle channel_state_ptr )
{
    /* abort frame transmitting, tx state machine transfer to idle */
    channel_state_ptr->run_tx_out_counter = channel_state_ptr->run_tx_min;
    channel_state_ptr->run_tx_state = S_TPM_F_TX_IDLE;
    return;
}

/******************************************************************************
 * Function:    s_tpm__state_wait_txout 
 * 
 * Description:  
 *     wait for the time of frame can be transmitted. if timeout, transmit frame
 *     and check transmitting state
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Return:
 *   none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__state_wait_txout( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 ret;
    const s_tpm_channel *channel_ptr = channel_state_ptr->channel;
    s_uint8 frame_index;

    /* check whether frame can be transmitted */
    if (0x00u == channel_state_ptr->run_tx_out_counter)
    {
        /* transmit frame */
        frame_index = channel_state_ptr->run_current_out_frm;
        
        s_tpm_frm_tx( channel_ptr->chnl_out_frm_entry[frame_index].frm_buf_ptr, 
                      channel_ptr->chnl_out_frm_entry[frame_index].frm_id ); 

        /* check result of transmitting frame */
        ret = s_tpm_frm_check_tx_state( channel_ptr
                                    ->chnl_out_frm_entry[frame_index].frm_id );

        /* frame is successfully transmitted, tx state transfer to idle */
        if (S_FRM_NOT_IN_QUEUE == ret)
        {
            channel_state_ptr->run_tx_state = S_TPM_F_TX_IDLE;/*0x00u*/
            channel_state_ptr->run_tx_out_counter 
                              = channel_state_ptr->run_tx_min;
        }
        else if (S_FRM_IN_QUEUE == ret) /* frame is transmitting */
        {
            channel_state_ptr->run_tx_state = S_TPM_F_TX_SENDING;/*0x02u*/
        }
        else /* there is an error in transmitting, transfer to error state */
        {
            channel_state_ptr->run_tx_state = S_TPM_F_TX_ERROR;/*0x03u*/
        }
    }
  
    return;
}

/******************************************************************************
 * Function:    s_tpm__state_wait 
 * 
 * Description:  
 *     wait for frame transmitted completely. set tx state machine according to
 *     frame transmitted state.
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Return:
 *   none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__state_wait( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 imf_state;
    const s_tpm_channel *channel_ptr = channel_state_ptr->channel;
    s_uint8 frm_index = channel_state_ptr->run_current_out_frm;
    /* check result of frame transmitting */
    imf_state = s_tpm_frm_check_tx_state( channel_ptr
                                      ->chnl_out_frm_entry[frm_index].frm_id );
    
    
    if (S_FRM_NOT_IN_QUEUE == imf_state) /* transmit completely */
    {
        channel_state_ptr->run_tx_state = S_TPM_F_TX_IDLE;
        channel_state_ptr->run_tx_out_counter = channel_state_ptr->run_tx_min;
    }
    else 
    {
        if (S_FRM_IN_QUEUE != imf_state) /* transmit error occurs */
        {
            channel_state_ptr->run_tx_state = S_TPM_F_TX_ERROR;
        }
    }

    return;   
}

/******************************************************************************
 * Function:    s_tpm__kill_channel 
 * 
 * Description:  
 *     abort transmitting frame if unexpected error ocurrs and inform core state
 *     machine about error.
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state 
 * Retrun:
 *   none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__kill_channel( s_tpm_running_state_handle channel_state_ptr )
{
    /* abort frame transmitting, core state machine transfer to error state */
    s_tpm__frm_tx_abort( channel_state_ptr );
    channel_state_ptr->run_tpm_state = S_TPM_TX_ERROR;
    return;
}