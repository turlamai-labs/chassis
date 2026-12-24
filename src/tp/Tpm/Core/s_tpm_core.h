/**
 * @file s_tpm_core.h
 * @module Tpm
 * @brief internal interface and macros *
 * @description
 *   Part of the transport layer. Ported from the VENES transport layer
 *   (original version v1.00.07) and now maintained in the chassis stack.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 porting in progress. Deviations are being removed.
 */
#ifndef  __S_TPM_CORE_H__
#define  __S_TPM_CORE_H__

#include "s_tpm.h"

/*TPM version*/
#define S_TPM_CFG_VERSION  (0x1000u)  

/* CPU and IDE information */
#define S_TPM_CPU_COMPILER (0x1009u)
/* #define SINGNAL_TPM_CHANNEL_ENABLE */
/* PARAMENTER CHANGE ENABLE MARCO */
/* #define S_TPM_ENABLE_PARAMETER_CHANGE */

/* core state machine */
#define  S_TPM_C_NO_INITIALIZED        (0x00u)
#define  S_TPM_C_IDLE                  (0x01u)
#define  S_TPM_C_ERROR                 (0x15u)
/* transmission phrase state */
#define  S_TPM_C_TX_SF_COLLECT         (0x02u)
#define  S_TPM_C_TX_SF_SENDING         (0x03u)
#define  S_TPM_C_TX_FF_COLLECT         (0x04u)
#define  S_TPM_C_TX_FF_SENDING         (0x05u)
#define  S_TPM_C_TX_WAIT_FC            (0x06u)
#define  S_TPM_C_TX_CF_COLLECT         (0x07u)
#define  S_TPM_C_TX_CF_SENDING         (0x08u)
#define  S_TPM_C_TX_CF_BLOCK_SENDING   (0x09u)
#define  S_TPM_C_TX_CF_MSG_SENDING     (0x0Au)
#define  S_TPM_C_TX_WAIT_NEXT_FC       (0x0Bu)
/* reception phrase state */
#define  S_TPM_C_RX_SF_COLLECT         (0x0Cu)
#define  S_TPM_C_RX_FF_RECEIVING       (0x0Du)
#define  S_TPM_C_RX_FF_COLLECT         (0x0Eu)
#define  S_TPM_C_RX_TX_FC              (0x0Fu)
#define  S_TPM_C_RX_WAIT_CF            (0x10u)
#define  S_TPM_C_RX_CF_RECEIVING       (0x11u)
#define  S_TPM_C_RX_TX_FC_CTS          (0x12u)
#define  S_TPM_C_RX_TX_FC_WAIT         (0x13u)
#define  S_TPM_C_RX_TX_OVERFLOW        (0x14u)

/* rx state of state machine */
#define  S_TPM_RX_IDLE             (0x01u)
#define  S_TPM_RX_SF_COLLECT       (0x4Cu)
#define  S_TPM_RX_FF_RECEIVING     (0x4Du)
#define  S_TPM_RX_FF_COLLECT       (0x4Eu)
#define  S_TPM_RX_TX_FC            (0x4Fu)
#define  S_TPM_RX_WAIT_CF          (0x50u)
#define  S_TPM_RX_CF_RECEIVING     (0x51u)
#define  S_TPM_RX_TX_FC_CTS        (0x52u)
#define  S_TPM_RX_TX_FC_WAIT       (0x53u)
#define  S_TPM_RX_TX_OVERFLOW      (0x54u)
#define  S_TPM_RX_ERROR            (0x15u)

/* tx state of state machine */
#define  S_TPM_TX_IDLE               (0x01u)
#define  S_TPM_TX_SF_COLLECT         (0xC2u)
#define  S_TPM_TX_SF_SENDING         (0xC3u)
#define  S_TPM_TX_FF_COLLECT         (0xC4u)
#define  S_TPM_TX_FF_SENDING         (0xC5u)
#define  S_TPM_TX_WAIT_FC            (0xC6u)
#define  S_TPM_TX_WAIT_FC_CTS        (0x86u)
#define  S_TPM_TX_CF_COLLECT         (0x87u)
#define  S_TPM_TX_CF_SENDING         (0x88u)
#define  S_TPM_TX_CF_BLOCK_SENDING   (0x89u)
#define  S_TPM_TX_CF_MSG_SENDING     (0x8Au)
#define  S_TPM_TX_WAIT_NEXT_FC       (0x8Bu)
#define  S_TPM_TX_ERROR              (0x15u)

/* frame rx state machine */
#define S_TPM_F_RX_IDLE          (0x00u)
#define S_TPM_F_RX_WAIT_PROCESS  (0x01u)
#define S_TPM_F_RX_PROCESSING    (0x02u)

/* frame tx state machine */
#define  S_TPM_F_TX_IDLE        (0x00u)
#define  S_TPM_F_TX_WAIT_SEND   (0x01u)
#define  S_TPM_F_TX_SENDING     (0x02u)
#define  S_TPM_F_TX_ERROR       (0x03u)


/* channel struct direct ptr */

/* state machine valibal */



/* s_tpm_sm.c API */
/******************************************************************************
 * Function:    s_tpm_sm_set_configuration 
 * 
 * Description:  
 *     set running parameter of all channels 
 * 
 * Parameter: 
 *    none
 * Return: 
 *   void
 * 
 ******************************************************************************/
extern S_FUNC_PRE void S_FUNC_SUF s_tpm_sm_set_configuration( void );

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
 *   0x02u: tpm core state machine occur error 
 *   0x03u: tpm core state machine in error mode
 *   0x04u: frame out state machine occur error
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__sm_tick( s_tpm_running_state_handle channel_state_ptr );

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
 *   S_TPM_RX_BUFFER_MODE_SINGLE: application provides single frame buffer 
 *   S_TPM_RX_BUFFER_MODE_MANY: application provides multiple frame buffer 
 *   S_TPM_RX_BUFFER_MODE_OVERFLOW: application cannot provide buffer
 *   S_TPM_RX_BUFFER_MODE_CANCEL: application aborts reception
 *   S_TPM_TX_BUFFER_MODE_SINGLE: application provides single data frame buffer         
 *   S_TPM_TX_BUFFER_MODE_MANY: application provides multiple data frame buffer
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__call_out( s_tpm_running_state_handle channel_state_ptr,
                 s_uint8 status );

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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__state_wait_for_tx( s_tpm_running_state_handle channel_state_ptr );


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
 *   S_TPM_TX_BUFFER_MODE_SINGLE: application provides single data frame buffer         
 *   S_TPM_TX_BUFFER_MODE_MANY: application provides multiple data frame buffer
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__sm_confirm( s_tpm_running_state_handle channel_state_ptr,
                   s_uint8 status);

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
*   S_TPM_RX_BUFFER_MODE_SINGLE: application provides single frame buffer 
*   S_TPM_RX_BUFFER_MODE_MANY: application provides multiple frame buffer 
*   S_TPM_RX_BUFFER_MODE_OVERFLOW: application cannot provide buffer
*   S_TPM_RX_BUFFER_MODE_CANCEL: application aborts reception
* 
******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__sm_indication ( s_tpm_running_state_handle channel_state_ptr, 
                       s_uint8 status );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__sm_refresh_timeout( s_tpm_running_state_handle channel_state_ptr );

/******************************************************************************
 * Function:    s_tpm__read_new_frame 
 * 
 * Description:  
 *     check whether there is a new coming frame and handout the receiving frame 
 *      
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return: 
 *   0x00u: no error occur
 *   0x01u: error occur
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__read_new_frame( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__initiate_reception( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__state_idle( s_tpm_running_state_handle channel_state_ptr );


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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__state_error( s_tpm_running_state_handle channel_state_ptr );

/* s_tpm_pdu.c API */

/******************************************************************************
 * Function:    s_tpm__get_frame_len 
 * 
 * Description:  
 *     get length of frame transmitted, including PCI and data bytes 
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel running state pointer 
 * Return:
 *     length of tramsmitted frame
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__get_frame_len( const s_tpm_running_state* channel_state_ptr);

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
 *   void
 *
 ******************************************************************************/
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__read_frm_buffer( const s_uint8 * src, volatile s_uint8 * desc,       
                        s_uint8 len, s_uint8 offset );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__write_frm_buffer( s_uint8 * desc, const volatile s_uint8 * src,
                         s_uint8 len, s_uint8 offset );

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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__pdu_read_pci( const s_tpm_running_state *channel_state_ptr, 
                     s_uint8 *pci_data );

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
*   S_TRUE: bypass  
*   S_FALSE: not bypass 
* 
******************************************************************************/
extern S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm__pdu_check_bypass( s_tpm_running_state *channel_state_ptr, 
                         s_uint8 in_frame_nb );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_write_first_pdu( s_tpm_running_state_handle channel_state_ptr, 
                            s_uint16 msg_length );

/******************************************************************************
 * Function:    s_tpm__pdu_write_cf_pci 
 * 
 * Description:  
 *     write PCI data of CF frame for MF
 * 
 * Parameter: 
 *   channel_state_ptr[IN]: 
 *     channel run state pointer 
 * Return:
 *     none
 *
 ******************************************************************************/
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_write_cf_pci( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_send_fc( const s_tpm_running_state * channel_state_ptr,
                    s_uint8 flow_status, s_uint8 block_size );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_write_pci( const s_tpm_running_state * channel_state_ptr,
                      const s_uint8 *pci_data );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__pdu_fill_padding_data( const s_tpm_running_state *channel_state_ptr,
                              s_uint8 frm_nb, s_uint8 length );

/* s_tpm_txsm.c function */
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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_task( s_tpm_running_state_handle channel_state_ptr );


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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_init( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_request( s_tpm_running_state_handle channel_state_ptr );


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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__frm_tx_abort( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__state_wait_txout( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__state_wait( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__kill_channel( s_tpm_running_state_handle channel_state_ptr );

/* s_tpm_tx.c function */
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_sf_tx_collect( s_tpm_running_state_handle channel_state_ptr );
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_mf_tx_ff_collect( s_tpm_running_state_handle channel_state_ptr );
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_mf_tx_cf_collect( s_tpm_running_state_handle channel_state_ptr );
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__tx_wait_for_flow_control( s_tpm_running_state_handle channel_state_ptr );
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
 * Return: 
 *   the result of the collectting.
 *     0x00: failure  
 *     0x01: success 
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__collect_frame( s_tpm_running_state_handle channel_state_ptr,
                      s_uint8 next_core_state,
                      s_uint8 confirm_status );

/* s_tpm_rx.c function */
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
 *     0x00: failure
 *     0x01: success
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_sf_rx_handout( s_tpm_running_state_handle channel_state_ptr );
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
 *     0x00: failure
 *     0x01: success
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_mf_rx_ff_handout( s_tpm_running_state_handle channel_state_ptr );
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
 *     0x00: failure
 *     0x01: success
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_mf_rx_cf_wait( s_tpm_running_state_handle channel_state_ptr );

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
 *     0x00: failure
 *     0x01: success
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__rx_mf_rx_cf_handout( s_tpm_running_state_handle channel_state_ptr );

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
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm__send_cts( s_tpm_running_state_handle channel_state_ptr,
                 s_uint8 block_type );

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
 *     0x00: failure
 *     0x01: success
 *
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__handout_frame( s_tpm_running_state_handle channel_state_ptr,
                      s_uint8 next_status,
                      s_uint8 next_second_state,
                      s_uint8 indication_status );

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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm__compute_block_size(const s_tpm_running_state* channel_state_ptr);


#ifdef S_TPM_ENABLE_PARAMETER_CHANGE
#include "s_tpm_para.h"
#endif

#endif /* __S_TPM_CORE_H__*/
