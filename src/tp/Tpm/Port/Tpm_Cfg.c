/**
 * @file Tpm_Cfg.c
 * @module Tpm
 * @brief Configuration data of the transport layer.
 * @description
 *   Configuration of the transport layer for one ECU: channel parameters,
 *   frame buffers, input and output frames, the channel states and the
 *   channel list. This file is written by the configuration tool (blueprint)
 *   and is the only part of the module an integration changes by hand while
 *   no tool is available.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). All rights reserved.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define TPM_START_SEC_CONFIG_DATA
#include "MemMap.h"

#include "Tpm_Cfg.h"
#include "s_tpm.h"

S_TPM_ROM s_tpm_channel_parameters s_tpm_parameter_list[1] = 
{
    /* DefaultParameter */
    {
        20,   /* STmin = 20 ms */
        1,    /* CAN FRAME separation = 5 ms */
        0,    /* N_WFTmax = 0 */
        14,   /* N_As = 70 ms */
        14,   /* N_Ar = 70 ms */
        30,   /* N_Bs = 150 ms */
        14,   /* N_Br = 70 ms */
        14,   /* N_Cs = 70 ms */
        30,   /* N_Cr = 150 ms */
        S_TPM_MODE_SEGMENTED,   /* UFR OFF, Static BS */
        8     /* static BS size = 8 */
    }
};

/* input frame buffer */
/* DefaultChannel: DiagPhysAddrReq */
s_uint8 S_TPM_RAM frm_channel_0_phys_0[8] = {0,0,0,0,0,0,0,0};
/* DefaultChannel: DiagFuncAddrReq */
s_uint8 S_TPM_RAM frm_channel_0_func_1[8] = {0,0,0,0,0,0,0,0};

/* input frame */
S_TPM_ROM s_tpm_frame s_frm_in_channel_0[2] = 
{
    {
    	BCM_RX_ID,             /* CANID */
        0x00u,                 /* physical */
        frm_channel_0_phys_0   /* frame buffer address */
    },
    {
    	BCM_FUN_RX_ID,         /* CANID */
        0x08u,                 /* functional */
        frm_channel_0_func_1   /* frame buffer address */
    }
};

/* output frame buffer */
/* DefaultChannel: DiagPhysAddrResp */
s_uint8 S_TPM_RAM frm_channel_0_usdt_0[8] = {0,0,0,0,0,0,0,0};

/* output frame */
S_TPM_ROM s_tpm_frame s_frm_out_channel_0[1] = 
{
    {
    	BCM_TX_ID,           /* CANID */
        0x00u,               /* usdt */
        frm_channel_0_usdt_0 /* frame buffer address */
    }
};

/* TPM core state machine */
S_TPM_RAM s_tpm_running_state s_tpm_chl_state_array[1];

/* bypass frame in DefaultChannel */
S_TPM_ROM s_uint8 bypass_frm_channel_0[2] = {0x3Eu,0x80u};
S_TPM_ROM s_tpm_channel s_tpm_channel_list[1] = 
{
    {
        s_frm_in_channel_0,   /* input frame entry */
        2,   /* input frame number */
        s_frm_out_channel_0,   /* output frame entry */
        1,   /* output frame number */
        &s_tpm_parameter_list[0],  /* parameter handle */
        &s_tpm_chl_state_array[0],  /* TPM core state handle */
        bypass_frm_channel_0,   /* bypass frame handle */
        2,    /* bypass frame length */
        0x00u    /* normal address mode */
    }
};

S_TPM_ROM s_tpm_channel_handle s_tpm_chl_dsm_used[] =
{
    (s_tpm_channel_handle)(&s_tpm_channel_list[0]),
    S_NULL
};

S_TPM_ROM s_tpm_config tpm_cfg = 
{
    5,                      /* TPM Process Period */
    &s_tpm_channel_list[0], /* TPM channel entry */
    1,                      /* TPM channel number */
    0x00u,                  /* frame padding data */
    0x1000u,                /* configuration version */
    0x1009u                 /* compiler version */
};

#define TPM_STOP_SEC_CONFIG_DATA
#include "MemMap.h"
