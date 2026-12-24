/**
 * @file s_tpm.h
 * @module Tpm
 * @brief data struct and API used by application *
 * @description
 *   Part of the transport layer. Ported from the VENES transport layer
 *   (original version v1.00.08) and now maintained in the chassis stack.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 porting in progress. Deviations are being removed.
 */
#ifndef  __S_TPM__H__
#define  __S_TPM__H__

/**********************head file**********************************/
#include "Tpm_Types.h"
#include "Tpm_Cfg.h"

/**********************typedef ***********************************/
/* application message buffer data structure */
typedef volatile struct s_tpm_buffer_struct
{
    s_uint16    buf_len;    /* application buffer length */
    s_uint16    buf_index;  /* buffer data index */
    volatile s_uint8 *buf_data_entry;  /* application buffer address */
} s_tpm_buffer, * s_tpm_buffer_handle;

/* tpm channel running state data structure */
typedef volatile struct s_tpm_running_state_struct 
{
    s_uint8                           run_tpm_state; /* core state machine*/
    s_uint8                           run_rx_state; /* rx framestate */
    s_uint8                           run_tx_state; /* tx framestate */
    s_uint8                           run_current_in_frm; /* in frame index */
    s_uint8                           run_current_out_frm; /* out frame index */
    s_uint8                           run_tx_out_counter; /* tx frame time */
    s_uint16                          run_timeout_counter; /* tx timer */
    s_uint8                           run_tx_min; /* tx min separation */
    s_uint8                           run_WFT_counter;  /* N_WFTmax counter */
    s_uint8                           run_BS; /* block size */
    s_uint8                           run_BS_counter; /* block size counter */
    s_uint8                           run_CF_SN_counter;/* CF sequence number */
    s_uint8                           run_frm_buf_index; /* frame data index */
    s_uint16                          run_msg_rem_len; /* left message length */
    s_tpm_buffer                      run_buffer; /* application buffer */
    S_TPM_ROM struct s_tpm_channel_struct * S_TPM_ROM_PTR channel; /* channel pointer */
    s_uint8                           run_in_frm_ext; /* in extended id */
    s_uint8                           run_out_frm_ext; /* out extended id */
} s_tpm_running_state, * s_tpm_running_state_handle;

/* channel parameter data structure */
typedef struct s_tpm_channel_parameters_struct
{
    s_uint8      para_STmin; /* minimum separation time */ 
    s_uint8      para_tx_min_separation; /* CAN tx separation time */
    s_uint8      para_WFT_max; /* maximum number of FC.Wait frame */
    s_uint16     para_N_As; /* time for transmission of the CAN frame 
                               on the sender side */
    s_uint16     para_N_Ar; /* time for transmission of the CAN frame 
                               on the receiver side */
    s_uint16     para_N_Bs; /* time until reception of the next 
                               FlowControl PDU */
    s_uint16     para_N_Br; /* time until transmission of the next 
                               FlowControl PDU */
    s_uint16     para_N_Cs; /* time until transmission of the next 
                               ConsecutiveFrame PDU */
    s_uint16     para_N_Cr; /* time until reception of the next 
                               ConsecutiveFrame PDU */
    s_uint8      para_tpm_mode; /* unexpected frame reception and 
                                   block size type */
    s_uint8      para_static_BS; /* static block size */
} s_tpm_channel_parameters, * S_TPM_ROM_PTR s_tpm_channel_parameters_handle;

/* <para_tpm_mode> seting below */
#define S_TPM_MODE_SEGMENTED_DBS        (0x00u)
#define S_TPM_MODE_SEGMENTED_UFR_DBS    (0x01u)
#define S_TPM_MODE_SEGMENTED_UFR        (0x02u)
#define S_TPM_MODE_SEGMENTED            (0x03u)
#define S_TPM_MODE_SEGMENTED_ISO        S_TPM_MODE_SEGMENTED_DBS

/* frame data structure */
typedef struct s_tpm_frame_struct
{
    s_uint32 frm_id; /* frame CAN id */
    s_uint8  frm_mode; /* physical/functional(in) , USDT/UUDT(out) */ 
    s_uint8  *frm_buf_ptr; /* frame buffer pointer */
} s_tpm_frame, * S_TPM_ROM_PTR  s_tpm_frame_handle;

/* tpm channel data structure, including in/out frame, parameter, 
   running state and bypass frame */
typedef struct s_tpm_channel_struct
{
    S_TPM_ROM s_tpm_frame*          chnl_in_frm_entry; /* in frame address */ 
    s_uint8                         chnl_in_frm_num; /* number of in frame */
    S_TPM_ROM s_tpm_frame*          chnl_out_frm_entry; /* out frame address */
    s_uint8                         chnl_out_frm_num; /* number of out frame */
    S_TPM_ROM s_tpm_channel_parameters* chnl_para_ptr; /* parameter pointer */
    s_tpm_running_state*            chnl_running_state_ptr; /* state pointer*/
    S_TPM_ROM s_uint8 * S_TPM_ROM_PTR   chnl_bypass_string_ptr; /* bypass frame */
    s_uint8                         chnl_bypass_len; /* bypass frame length */
    s_uint8                         chnl_address_mode;/* channel address mode -- 
                                                        normal/mixed/extended */
} s_tpm_channel, * S_TPM_ROM_PTR s_tpm_channel_handle;

/* tpm configuration parameter struct */
typedef struct s_tpm_config_struct
{
    s_uint8              tpm_pp;           /* tpm processing period */
    S_TPM_ROM s_tpm_channel* channel_entry;/* channel entry parameter*/
    s_uint8              channel_num;      /* channel number */
    s_uint8              padding_data;     /* frame byted padding data */
    s_uint16             cfg_version;      /* configuration version */
    s_uint16             compiler_version; /* complier version */
} s_tpm_config, * S_TPM_ROM_PTR s_tpm_config_handle;

/******************* API ************************************/
/******************* s_tpm_callback.c ***********************/
/* confirm function returns macro */
#define S_TPM_TX_BUFFER_MODE_SINGLE  (0x00u)
#define S_TPM_TX_BUFFER_MODE_MANY    (0x01u)

/* confirm function parameters:tx status macro */
#define S_TPM_STATUS_TX_OK                       (0x80u)
#define S_TPM_STATUS_TX_FIRST_CALL               (0x41u)
#define S_TPM_STATUS_TX_SUBSEQUENT_CALL          (0x43u)
#define S_TPM_STATUS_TX_FAILED                   (0x24u)
#define S_TPM_STATUS_TX_FAILED_ABORTED           (0x25u)
#define S_TPM_STATUS_TX_FAILED_BUFFER_NULL       (0x26u)
#define S_TPM_STATUS_TX_FAILED_OVERFLOW          (0x27u)
#define S_TPM_STATUS_TX_FAILED_REINIT            (0x28u)
#define S_TPM_STATUS_TX_FAILED_TIMEOUT_As        (0x29u)
#define S_TPM_STATUS_TX_FAILED_TIMEOUT_Bs        (0x2Au)
#define S_TPM_STATUS_TX_FAILED_TIMEOUT_Cs        (0x2Bu)
#define S_TPM_STATUS_TX_FAILED_INVALID_FS        (0x2Cu)
#define S_TPM_STATUS_TX_FAILED_UNEXPECTED_FRAME  (0x2Du)
/******************************************************************************
 * Function:    s_tpm_co_confirm 
 * 
 * Description:  
 *      when the tpm transmits data and there is no buffer, this function will  
 *      be called.
 *      when the tpm transmits data and some errors occue, this function will be 
 *      called.
 *
 * Parameter: 
 *      channel: tpm channel handle
 *      status: the tpm tx status
 *      rem_length: the left message's length
 *      buffer: buffer address of the application
 *      buffer_length: buffer length's address of the application 
 *
 * Return:
 *   S_TPM_TX_BUFFER_MODE_SINGLE:
 *     The buffer length application provided is less than the TPM 
 *     needed to complete a PDU. 
 *   S_TPM_TX_BUFFER_MODE_MANY:
 *     The buffer length application provided is enough for more than
 *     one PDU.
 *         
******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_co_confirm( const s_tpm_channel *channel,
                  s_uint8 status,
                  s_uint16 rem_length,
                  volatile s_uint8 * volatile * const buffer, 
                  volatile s_uint16 * const buffer_length );

/* indication function returns macro */
#define S_TPM_RX_BUFFER_MODE_SINGLE      (0x00u)
#define S_TPM_RX_BUFFER_MODE_MANY        (0x01u)
#define S_TPM_RX_BUFFER_MODE_OVERFLOW    (0x02u)
#define S_TPM_RX_BUFFER_MODE_CANCEL      (0x03u)

/* indication function parameters:rx status macro */
#define S_TPM_STATUS_RX_OK                       (0x80u)
#define S_TPM_STATUS_RX_SINGLE_FRAME             (0x41u)
#define S_TPM_STATUS_RX_FIRST_FRAME              (0x42u)
#define S_TPM_STATUS_RX_CONSECUTIVE_FRAME        (0x43u)
#define S_TPM_STATUS_RX_FAILED                   (0x24u)
#define S_TPM_STATUS_RX_FAILED_ABORTED           (0x25u)
#define S_TPM_STATUS_RX_FAILED_BUFFER_NULL       (0x26u)
#define S_TPM_STATUS_RX_FAILED_OVERFLOW          (0x27u)
#define S_TPM_STATUS_RX_FAILED_REINIT            (0x28u)
#define S_TPM_STATUS_RX_FAILED_TIMEOUT_Ar        (0x29u)
#define S_TPM_STATUS_RX_FAILED_TIMEOUT_Cr        (0x2Bu)
#define S_TPM_STATUS_RX_FAILED_UNEXPECTED_FRAME  (0x2Du)
#define S_TPM_STATUS_RX_FAILED_WFT_OVRN          (0x2Eu)
#define S_TPM_STATUS_RX_FAILED_WRONG_SN          (0x2Fu)
#define S_TPM_STATUS_RX_FAILED_DATA_OVRN         (0x30u)

/******************************************************************************
 * Function:    s_tpm_co_indication 
 * 
 * Description:  
 *      when the tpm receives data and there is no buffer, this function will be 
 *      called.
 *      when the tpm receings data and some errors occue, this function will be 
 *      called.
 *
 * Parameter: 
 *      channel: tpm channel handle
 *      status: the tpm rx status
 *      rem_length: the left message's length
 *      buffer: buffer address of the application
 *      buffer_length: buffer length's address of the application 
 *
 * Return:
*   S_TPM_RX_BUFFER_MODE_SINGLE:
*     The buffer length application provided is less than the TPM 
*     needed to complete a PDU. 
*   S_TPM_RX_BUFFER_MODE_MANY:
*     The buffer length application provided is enough for more than
*     one PDU.
*   S_TPM_RX_BUFFER_MODE_OVERFLOW:
*     This value is only allowed to be returned when the callout 
*     is invoked with status S_TPM_STATUS_RX_FIRST_FRAME. In this
*     case it signifies that the application cannot handle messages
*     of the size specified by the msg_length parameter. 
*   S_TPM_RX_BUFFER_MODE_CANCEL:
*     If the user wants to abort this message, it can return this
*     value.
*
******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF
s_tpm_co_indication( const s_tpm_channel *channel, 
                     s_uint8 status, 
                     s_uint16 rem_length,  
                     volatile s_uint8 * volatile * const buffer, 
                     volatile s_uint16 * const buffer_length );

/******************************************************************************
 * Function:    s_tpm_co_bypass_indication 
 * 
 * Description:  
 *      when the tpm receives a bypass frame,this function will be called.
 *
 * Parameter: 
 *      channel: tpm channel handle
 *
 * Return:
 *      none
******************************************************************************/
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm_co_bypass_indication( const s_tpm_channel *channel );

/******************************************************************************
 * Function:    s_tpm_frm_tx 
 * 
 * Description:  
 *      The TPM transmits a frame.Before transmition user must copy data  
 *      from TPM buffer to CAN bus buffer.user must implements the frame  
 *      transmition function.
 *
 * Parameter: 
 *      buffer: frame buffer
 *      can_id: CAN ID to transmit
 *
 * Return:
 *      void
******************************************************************************/
extern S_FUNC_PRE void S_FUNC_SUF 
s_tpm_frm_tx( s_uint8 *data,
              s_uint32 can_id );

/******************************************************************************
 * Function:    s_tpm_frm_rx 
 * 
 * Description:  
 *      Check if CAN bus receives a new frame. When a new frame comes, copy 
 *      data from CAN bus to TPM buffer.user must implements the new frame 
 *      comes check function.
 * 
 * Parameter: 
 *      buffer: frame buffer
 *      can_id: CAN ID want to receive
 *
 * Return:
 *      S_TRUE:   immediate frame received.
 *      S_FALSE:  not received.
******************************************************************************/
extern S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_frm_rx( s_uint8 *buffer,
              s_uint32 can_id );

/* frame state */
#define  S_FRM_NOT_OWNED               (0x00u)
#define  S_FRM_NOT_IN_QUEUE            (0x00u)
#define  S_FRM_IN_QUEUE                (0x01u)
#define  S_FRM_NOT_IN_MODE             (0x02u)
#define  S_FRM_MODE_CHANGE             (0x03u)
#define  S_FRM_ERROR                   (0x04u)
/******************************************************************************
 * Function:    s_tpm_frm_check_tx_state 
 * 
 * Description:  
 *      The tpm check a frame if transmit succeed.user must implements the 
 *      function.
 *
 * Parameter: 
 *      can_id: CAN frame ID
 *
 * Return:
 *      S_FRM_NOT_OWNED(0x00u): frame can not used
 *      S_FRM_NOT_IN_QUEUE(0x00u): frame not in queue
 *      S_FRM_IN_QUEUE(0x01u): frame in queue
 *      S_FRM_NOT_IN_MODE(0x02u): not in current mode
 *      S_FRM_MODE_CHANGE(0x03u): a frame mode change is currently going *on
 *      S_FRM_ERROR(0x04u): other error
******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF
s_tpm_frm_check_tx_state(s_uint32 can_id);

/******************* s_tpm.c ***********************/
/* init function returns macro*/
/******************************************************************************
 * Function:    s_tpm_init 
 * 
 * Description:  
 *     initialize the tpm state machine and parameters of all the channels.
 * 
 * Parameter: 
 *     none
 * Return: 
 *     none
 * 
 ******************************************************************************/
extern S_FUNC_PRE void S_FUNC_SUF
s_tpm_init( void );

/* tpm task function macro define */
#define  S_TPM_PROCESSING_OK                     (0x00u)
#define  S_TPM_PROCESSING_NEW_FRAME_ERROR        (0x01u)
#define  S_TPM_PROCESSING_CORE_STATE_OCCUR_ERROR (0x02u)
#define  S_TPM_PROCESSING_CORE_STATE_IN_ERROR    (0x03u)
#define  S_TPM_PROCESSING_FRAME_OUT_ERROR        (0x04u)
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF
s_tpm_task( void );

/* tpm request to send a msg return macro */
#define S_TPM_REQUEST_OK                  (0x00u)
#define S_TPM_REQUEST_NULL_CHANNEL        (0x01u)
#define S_TPM_REQUEST_INVALID_LENGTH      (0x02u)
#define S_TPM_REQUEST_NULL_BUFFER         (0x03u)
#define S_TPM_REQUEST_NOT_IDLE            (0x04u)
#define S_TPM_REQUEST_FAILED              (0x05u)
#define S_TPM_REQUEST_NOT_INITIALIZED     (0x06u)
#define S_TPM_REQUEST_NORMAL_MODE         (0x07u)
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_request( const s_tpm_channel *channel,
               s_uint16 msg_length,
               s_uint16 buffer_length,
               volatile s_uint8 *buffer );
/******************************************************************************
 * Function:    s_tpm_request_extended 
 * 
 * Description:  
 *     the interface for  DSM,application  to request  sf or mf in mixed or 
 *     extended mode. 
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_request_extended( const s_tpm_channel *channel,
                        s_uint16 msg_length,
                        s_uint16 buffer_length,
                        volatile s_uint8 *buffer, 
                        s_uint8 extended_addr );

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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_uudt_request( const s_tpm_channel* channel, 
                    s_uint8 outframe, 
                    s_uint16 msg_length, 
                    const volatile s_uint8 *buffer );

/******************************************************************************
 * Function:    s_tpm_uudt_request_extended 
 * 
 * Description:  
 *     the interface to transmit a uudt frame in mixed or extended mode.
 * 
 * Parameter: 
 *   buffer[IN]: 
 *     the upper data's address 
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_uudt_request_extended( const s_tpm_channel* channel, 
                             s_uint8 outframe, 
                             s_uint16 msg_length, 
                             const volatile s_uint8 *buffer,
                             s_uint8 extended_addr );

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
 *     S_TPM_REQUEST_NULL_BUFFER: buffer is null
 *     S_TPM_REQUEST_NOT_IDLE : tpm is busy
 *     S_TPM_REQUEST_FAILED :  state machine is wrong
 *     S_TPM_REQUEST_NOT_INITIALIZED: tpm is not initialized
 * 
 ******************************************************************************/
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_request_segmented( const s_tpm_channel *channel,
                         s_uint16 msg_length );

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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF 
s_tpm_request_complete( const s_tpm_channel *channel,
                        s_uint16 msg_length,
                        volatile s_uint8 *buffer );

/******************************************************************************
 * Function:    s_tpm_is_functional 
 * 
 * Description:  
 *     get current received frame address mode( physical or functional 
 *     address ).  
 * 
 * Parameter: 
 *   channel[IN]: 
 *     channel running state pointer 
 * Return:
 *   S_TRUE: funtional;
 *   S_FALSE: physical;
 *   
 ******************************************************************************/
extern S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_is_functional( const s_tpm_channel *channel );

/******************************************************************************
 * Function:    s_tpm_set_outgoing_frame_number 
 * 
 * Description:  
 *     select a frame form tx frame list to send uudt.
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
extern S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_set_outgoing_frame_number( const s_tpm_channel* channel, 
                                 s_uint8 frame_num );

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
 *   none 
 * 
 ******************************************************************************/
extern S_FUNC_PRE void S_FUNC_SUF
s_tpm_abort( const s_tpm_channel *channel );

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
extern S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_set_outframe_ext_address( const s_tpm_channel* channel,
                                s_uint8 ext_address );

/******************************************************************************
 * Function:    s_tpm_get_inframe_ext_address 
 * 
 * Description:  
 *     get the extend or mixed address for the intput frame. 
 * 
 * Parameter: 
 *   channel[IN]: 
 *     channel pointer
 *   ext_address[OUT]: 
 *     the ext address buffer address
 * Return: 
 *   S_TRUE :get ext address success
 *   S_FALSE :the channel is in normal mode
 *
 ******************************************************************************/
extern S_FUNC_PRE s_bool S_FUNC_SUF 
s_tpm_get_inframe_ext_address( const s_tpm_channel *channel,
                               s_uint8 *ext_address_ptr );
                                            
/******************* s_tpm_verify.c ***********************/
/* configuration function return macro */
#define S_TPM_CHECK_OK                   (0x00u)
#define S_TPM_CHECK_NULL_TPMPP           (0x01u)
#define S_TPM_CHECK_ZERO_CHANNEL_SIZE    (0x02u)
#define S_TPM_CHECK_NULL_CHANNEL         (0x03u)
#define S_TPM_CHECK_NULL_PARAMETERS      (0x04u)
#define S_TPM_CHECK_FRAME_NULL           (0x05u)
#define S_TPM_CHECK_VERSION_ERROR        (0x06u)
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
extern S_FUNC_PRE s_uint8 S_FUNC_SUF s_tpm_cfg_check( void );

extern S_TPM_ROM s_tpm_channel s_tpm_channel_list[];

extern S_TPM_ROM s_tpm_config tpm_cfg;

extern S_TPM_ROM s_tpm_channel_handle s_tpm_chl_dsm_used[];

#endif/*__S_TPM__H__*/