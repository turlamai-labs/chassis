/**
 * @file s_tpm_pdu.c
 * @module Tpm
 * @brief PDU process module *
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
 * Function:    s_tpm__get_frame_len 
 * 
 * Description:  
 *     get length of frame according to channel address mode, including PCI 
 *     and data bytes 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return:
 *     length of tramsmitted frame
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__get_frame_len( const s_tpm_running_state* channel_state_ptr )
{
    s_uint8 ret;

    /* check channel addresss mode */
    if (0x00u == channel_state_ptr->channel->chnl_address_mode) /* normal */
    {
        ret = 0x08u;
    }
    else /* mixed or extended address mode */
    {
        ret = 0x07u;
    }

    return(ret);
}
/******************************************************************************
 * Function:    s_tpm__read_frm_buffer 
 * 
 * Description:  
 *     read data from TPM frame buffer 
 * 
 * Parameter: 
 *   src[IN]: 
 *     TPM buffer address 
 *   des[OUT]: 
 *     data stored address 
 *   len[IN]: 
 *     data length read 
 *   offset[IN]: 
 *     start byte 
 * Return:
 *  void
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__read_frm_buffer( const s_uint8  *  src,  volatile s_uint8 * desc,       
                        s_uint8 len, s_uint8 offset )
{
    s_uint8 i;

    for ( i = 0; i < len; i++)
    {
        desc[i] = src[offset +  i];
    }  
    
    return;
}

/******************************************************************************
 * Function:    s_tpm__write_frm_buffer 
 * 
 * Description:  
 *     write data to TPM frame buffer 
 * 
 * Parameter: 
 *   d_buf_ptr[IN]: 
 *     TPM buffer 
 *   len[IN]: 
 *     data buffer 
 *   offset[IN]: 
 *     data length 
 *   s_buf_ptr[IN]: 
 *     data start byte 
 * Return:
 *  void
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__write_frm_buffer( s_uint8 * desc, const volatile s_uint8 * src,
                         s_uint8 len, s_uint8 offset )
{
    s_uint8 i;

    for ( i = 0; i < len; i++)
    {
        desc[offset + i] = src[i];
    }     

    return;
}

/******************************************************************************
 * Function:    s_tpm__pdu_read_pci 
 * 
 * Description:  
 *     get PCI type of PDU(TPM frame). PCI = 00(SF)/10(FF)/20(CF)/30(FC) 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state pointer 
 *   pci_data[IN]: 
 *     PCI of PDU 
 * Return:
 *     return PCI type
 *
 ******************************************************************************/
S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__pdu_read_pci( const s_tpm_running_state *channel_state_ptr,
                     s_uint8 *pci_data )
{
    s_uint8 *frame_buffer;
    s_uint8 start_byte;

    frame_buffer = channel_state_ptr->channel
    ->chnl_in_frm_entry[channel_state_ptr->run_current_in_frm].frm_buf_ptr;

    /* check channel addresss mode */
    if (0x00u == channel_state_ptr->channel->chnl_address_mode) /* normal */
    {
        start_byte = 0x00u;
    }
    else /* mixed or extended address mode */
    {
        start_byte = 0x01u; 
    }
    /* copy frame pci data into frame buffer */
    s_tpm__read_frm_buffer( frame_buffer, pci_data, 0x03u, start_byte );

    return( (s_uint8)(pci_data[0] & 0xF0u) );
}


 /******************************************************************************
 * Function:    s_tpm__pdu_check_bypass 
 * 
 * Description:  
 *     check a sf if it is a bypass frame 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel state machine 
 *   in_frame_nb[IN]: 
 *     frame index of the in frames 
 * Return: 
 *   S_TRUE--bypass  S_FALSE --not bypass 
 * 
 ******************************************************************************/
S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm__pdu_check_bypass(s_tpm_running_state *channel_state_ptr,
                                   s_uint8 in_frame_nb )
{
    s_uint8 i;
    s_uint8 frame_for_checkbypass[8];
    s_bool ret = S_TRUE;
    s_uint8 *frame_buffer;
    const s_tpm_channel *channel_ptr = channel_state_ptr->channel;
    s_uint8 frm_len;
    s_uint8 start_byte;
    volatile s_uint8 ext_addr[1];


    /* check bypass frame length */
    if (0x00u != channel_ptr->chnl_bypass_len)
    {     
        frame_buffer = channel_state_ptr->channel
                             ->chnl_in_frm_entry[in_frame_nb].frm_buf_ptr;    
        /* check frame address mode */
        if (0x00u == channel_state_ptr->channel->chnl_address_mode)
        {
            frm_len = 0x08u;
            start_byte = 0x00u;
        }
        else /* mixed or extended address mode */
        {
            frm_len = 0x07u;
            start_byte = 0x01u;
            s_tpm__read_frm_buffer( frame_buffer, ext_addr, 0x01u, 0x00u );
            channel_state_ptr->run_in_frm_ext = ext_addr[0];
        }
        /* get frame buffer data */

        s_tpm__read_frm_buffer( frame_buffer, frame_for_checkbypass,
                                frm_len, start_byte );
       
        if (frame_for_checkbypass[0] != channel_ptr->chnl_bypass_len)
        {
            ret = S_FALSE;
        }
        else
        {
            /* compare frame data with bypass pattern byte by byte */
            for (i = 0; i < channel_ptr->chnl_bypass_len; i++)
            {
                if (frame_for_checkbypass[i+1u] 
                               != channel_ptr->chnl_bypass_string_ptr[i])
                {
                    ret = S_FALSE;
                    break;
                }
            }            
        }
    }
    else
    {
        ret = S_FALSE;
    }
    
    return(ret);
}

/******************************************************************************
 * Function:    s_tpm__pdu_write_first_pdu 
 * 
 * Description:  
 *     write PCI data of SF or PCI of FF frame  
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state pointer 
 *   msg_length[IN]: 
 *     message length 
 * Return:
 *     none
 * 
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_write_first_pdu(s_tpm_running_state_handle channel_state_ptr,
                                     s_uint16 msg_length )
{
    s_uint8 FF_data[3];
    s_uint16 frm_len;

    frm_len = (s_uint16)s_tpm__get_frame_len( channel_state_ptr );

    /* PCI data of SF frame */
    if (msg_length < frm_len)
    {
        channel_state_ptr->run_frm_buf_index = 0x01u;
        FF_data[0] = (s_uint8)(((s_uint8)msg_length) & 0x0Fu);
    }
    else /* PCI data of FF frame for MF */
    {
        channel_state_ptr->run_frm_buf_index = 0x02u; 
        FF_data[0] = (s_uint8)((((s_uint8)(msg_length >> 8u)) & 0x0Fu) | 0x10u); 
        FF_data[1] = (s_uint8)(msg_length & 0x00FFu);
    }

    /* write PCI data to frame buffer */
    s_tpm__pdu_write_pci( channel_state_ptr, FF_data );
    
    return;        
}

/******************************************************************************
 * Function:    s_tpm__pdu_write_cf_pci 
 * 
 * Description:  
 *     write PCI data of CF frame for MF
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state pointer 
 * 
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_write_cf_pci( s_tpm_running_state_handle channel_state_ptr )
{
    s_uint8 CF_data[3];
    s_uint8 flow_status = channel_state_ptr->run_CF_SN_counter;

    CF_data[0] = (s_uint8)((flow_status & 0x0Fu) | 0x20u);
    s_tpm__pdu_write_pci( channel_state_ptr, CF_data );
    channel_state_ptr->run_CF_SN_counter = (s_uint8)((flow_status + 1u) & 0x0Fu);
    channel_state_ptr->run_frm_buf_index = 0x01u;
    
    return;    
}

/******************************************************************************
 * Function:    s_tpm__pdu_send_fc 
 * 
 * Description:  
 *     write FC frame, including PCI and unused byte filled with padding data. 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state pointer 
 *   flow_status[IN]: 
 *     flow state 
 *   run_BS[IN]: 
 *     block size 
 * Return:
 *     none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_send_fc( const s_tpm_running_state *channel_state_ptr, s_uint8 flow_status, s_uint8 block_size )
{
    s_uint8 FC_data[3];
    
    FC_data[0] = (s_uint8)((flow_status & 0x0Fu) | 0x30u);

    if (0x30u == FC_data[0]) /* flow state = CTS */
    {
        FC_data[1] = block_size;
#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
        FC_data[2] = para_dt[para_index].padt_STMin_min;
#else
        FC_data[2] = channel_state_ptr->channel->chnl_para_ptr->para_STmin;
#endif
    }
    else /* flow state = WAIT or OVERFLOW */
    {
        FC_data[1] = 0x00u;
        FC_data[2] = 0x00u;
    }
    
    s_tpm__pdu_write_pci( channel_state_ptr, FC_data );
    s_tpm__pdu_fill_padding_data( channel_state_ptr, channel_state_ptr->run_current_out_frm, 0x03u );
    
    return;    
}

/******************************************************************************
 * Function:    s_tpm__pdu_write_pci 
 * 
 * Description:  
 *     write PCI data to TPM frame buffer 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state pointer 
 *   pci_data[IN]: 
 *     PCI data filled in frame buffer 
 * Return:
 *     none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_write_pci( const s_tpm_running_state *channel_state_ptr, const s_uint8 *pci_data )
{
    static s_uint8 pci_size[4] = {0x01u, /* SF */
                                  0x02u, /* FF */
                                  0x01u, /* CF */
                                  0x03u  /* FC */
                                 };
    s_uint8 *frame_buffer;
    s_uint8 start_byte = 0x00u;
    
    frame_buffer = channel_state_ptr->channel
       ->chnl_out_frm_entry[channel_state_ptr->run_current_out_frm].frm_buf_ptr;

    /* check channel address mode */
    if (0x00u != channel_state_ptr->channel->chnl_address_mode) 
    {
        /* write extended address into frame buffer */
        s_tpm__write_frm_buffer( frame_buffer, 
                                 &(channel_state_ptr->run_out_frm_ext), 
                                 0x01u, 0x00u ); 
        start_byte = 0x01u;
    }
    s_tpm__write_frm_buffer( frame_buffer, pci_data, 
                            pci_size[((pci_data[0] & 0xF0u)>>4u)], start_byte );
    
    return;    
}

/******************************************************************************
 * Function:    s_tpm__pdu_fill_padding_data 
 * 
 * Description:  
 *     fill unused bytes of frame with padding data 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state pointer 
 *   frm_nb[IN]: 
 *     index of frame 
 *   length[IN]: 
 *     starting byte index in frame 
 * Return:
 *     none
 *
 ******************************************************************************/
S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_fill_padding_data(const s_tpm_running_state *channel_state_ptr, s_uint8 frm_nb, s_uint8 length )
{
    s_uint8 *frame_buffer;
    s_uint8 i;
    s_uint8 frm_len;
    const s_tpm_channel *channel_ptr;
    

    channel_ptr = channel_state_ptr->channel;

    /* check channel address mode */
    if (0x00u == channel_ptr->chnl_address_mode) /* normal */
    {
        frm_len = 0x08u;
        frame_buffer = channel_ptr
                              ->chnl_out_frm_entry[frm_nb].frm_buf_ptr;  
    }
    else /* mixed or extended address mode */
    {
        frm_len = 0x07u;
        frame_buffer = &(channel_state_ptr->channel
                                ->chnl_out_frm_entry[frm_nb].frm_buf_ptr[1]); 
    }

    for (i = 0; i < (frm_len - length); i++ )
    {
        frame_buffer[length + i] = tpm_cfg.padding_data;
    }
    return;
}
