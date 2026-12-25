/**
 * @file CanNm.h
 * @module CanNm
 * @brief CAN network management: coordinated wake-up and sleep of a CAN bus.
 * @description
 *   Every node of a CAN bus announces itself with cyclic NM PDUs while
 *   it needs the bus and listens to the NM PDUs of the others. A node that
 *   is woken up (CanNm_NetworkRequest or CanNm_PassiveStartUp) enters the
 *   repeat message state, announces itself with the repeat message request
 *   bit set and then stays in the network message state as long as NM PDUs
 *   are exchanged. A node that releases the bus stops announcing itself and
 *   waits until the NM PDUs of the others cease (NM timeout); when they
 *   do, or when its own NM PDUs are no longer confirmed, it waits one more
 *   wait bus sleep time and then reports the bus as asleep. Timers count
 *   calls of CanNm_MainFunction. NM PDUs travel over the PDU router
 *   (PduR_CanNmTransmit, PduR_CanIfRxIndication, PduR_CanIfTxConfirmation).
 * @srs SRS_CanNm_00001 SRS_CanNm_00002 SRS_CanNm_00003 SRS_CanNm_00004 SRS_CanNm_00005 SRS_CanNm_00006 SRS_CanNm_00007 SRS_CanNm_00008 SRS_CanNm_00009 SRS_CanNm_00010
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef CANNM_H
#define CANNM_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "CanNm_Types.h"

/** Service identifiers of the development error reports. */
#define CANNM_SID_INIT                     (0x00U)
#define CANNM_SID_PASSIVE_START_UP         (0x01U)
#define CANNM_SID_NETWORK_REQUEST          (0x02U)
#define CANNM_SID_NETWORK_RELEASE          (0x03U)
#define CANNM_SID_SET_USER_DATA            (0x04U)
#define CANNM_SID_GET_USER_DATA            (0x05U)
#define CANNM_SID_GET_NODE_IDENTIFIER      (0x06U)
#define CANNM_SID_GET_LOCAL_NODE_IDENTIFIER (0x07U)
#define CANNM_SID_REPEAT_MESSAGE_REQUEST   (0x08U)
#define CANNM_SID_GET_PDU_DATA             (0x0AU)
#define CANNM_SID_GET_STATE                (0x0BU)
#define CANNM_SID_TX_CONFIRMATION          (0x0FU)
#define CANNM_SID_RX_INDICATION            (0x10U)
#define CANNM_SID_MAIN_FUNCTION            (0x13U)
#define CANNM_SID_TRANSMIT                 (0x14U)

/** Error identifiers of the development error reports. */
#define CANNM_E_UNINIT                     (0x01U) /* Service called before CanNm_Init. */
#define CANNM_E_PARAM_CHANNEL              (0x02U) /* Channel identifier outside the configuration. */
#define CANNM_E_PARAM_POINTER              (0x03U) /* Null pointer passed to a service. */
#define CANNM_E_NET_START_IND              (0x04U) /* NM PDU received while the bus was asleep. */
#define CANNM_E_INIT_FAILED                (0x05U) /* CanNm_Init rejected the configuration. */
#define CANNM_E_NETWORK_TIMEOUT            (0x06U) /* NM timeout expired; the bus fell silent. */
#define CANNM_E_INVALID_PDU                (0x07U) /* Received NM PDU shorter than configured. */

/** Control bit vector of the NM PDU: repeat message request. */
#define CANNM_CBV_REPEAT_MESSAGE_REQUEST  (0x01U)

/**
 * @brief Initialize the channels into the bus sleep state.
 * @details Checks the configuration: identifiers equal to the index, a non-zero user data length no longer than CANNM_USER_DATA_MAX, every timer non-zero, the immediate NM cycle time non-zero when there are immediate transmissions. A failed check reports CANNM_E_INIT_FAILED and leaves the module uninitialized.
 * @param[in] ConfigPtr Configuration. Must not be NULL_PTR.
 * @return void
 * @reentrant Not reentrant: writes the state of every channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x00
 * @srs SRS_CanNm_00002
 */
void CanNm_Init(const CanNm_ConfigType * ConfigPtr);

/**
 * @brief Wake up passively: listen to the bus and announce the node, like a node that joins a running network.
 * @param[in] channelId Identifier of the channel.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_CanNm_00003
 */
Std_ReturnType CanNm_PassiveStartUp(uint8 channelId);

/**
 * @brief Wake up the bus: announce the node immediately with the immediate NM PDUs.
 * @param[in] channelId Identifier of the channel.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_CanNm_00003
 */
Std_ReturnType CanNm_NetworkRequest(uint8 channelId);

/**
 * @brief Release the bus: the node stops announcing itself and waits for the others to fall silent.
 * @param[in] channelId Identifier of the channel.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_CanNm_00004
 */
Std_ReturnType CanNm_NetworkRelease(uint8 channelId);

/**
 * @brief Set the user data the next NM PDUs carry.
 * @param[in] channelId Identifier of the channel.
 * @param[in] userDataPtr User data, CanNmUserDataLength bytes. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_CanNm_00009
 */
Std_ReturnType CanNm_SetUserData(uint8 channelId, const uint8 * userDataPtr);

/**
 * @brief Read the user data of the last received NM PDU.
 * @param[in] channelId Identifier of the channel.
 * @param[out] userDataPtr User data, CanNmUserDataLength bytes. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_CanNm_00009
 */
Std_ReturnType CanNm_GetUserData(uint8 channelId, uint8 * userDataPtr);

/**
 * @brief Read the node identifier of the last received NM PDU.
 * @param[in] channelId Identifier of the channel.
 * @param[out] nodeIdPtr Node identifier. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_CanNm_00009
 */
Std_ReturnType CanNm_GetNodeIdentifier(uint8 channelId, uint8 * nodeIdPtr);

/**
 * @brief Read the node identifier this node sends.
 * @param[in] channelId Identifier of the channel.
 * @param[out] nodeIdPtr Node identifier. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_CanNm_00009
 */
Std_ReturnType CanNm_GetLocalNodeIdentifier(uint8 channelId, uint8 * nodeIdPtr);

/**
 * @brief Enter the repeat message state: announce the node again with the repeat message request bit set.
 * @param[in] channelId Identifier of the channel.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_CanNm_00005
 */
Std_ReturnType CanNm_RepeatMessageRequest(uint8 channelId);

/**
 * @brief Copy the NM PDU the channel would send next.
 * @param[in] channelId Identifier of the channel.
 * @param[out] pduDataPtr Buffer of 2 + CanNmUserDataLength bytes. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x0A
 * @srs SRS_CanNm_00010
 */
Std_ReturnType CanNm_GetPduData(uint8 channelId, uint8 * pduDataPtr);

/**
 * @brief Read the state and the communication mode of a channel.
 * @param[in] channelId Identifier of the channel.
 * @param[out] statePtr State of the channel. Must not be NULL_PTR.
 * @param[out] modePtr Communication mode of the channel. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x0B
 * @srs SRS_CanNm_00008
 */
Std_ReturnType CanNm_GetState(uint8 channelId, CanNm_StateType * statePtr, CanNm_ModeType * modePtr);

/**
 * @brief Confirm the transmission of an NM PDU; the NM timeout starts again.
 * @param[in] txPduId Identifier of the transmit NM PDU.
 * @return void
 * @reentrant Not reentrant: writes the state of the channel.
 * @isr Callable from interrupt context.
 * @serviceId 0x0F
 * @srs SRS_CanNm_00006
 */
void CanNm_TxConfirmation(PduIdType txPduId);

/**
 * @brief Hand a received NM PDU to the channel; the NM timeout starts again.
 * @param[in] rxPduId Identifier the NM PDU arrived with.
 * @param[in] pduInfoPtr Received PDU. Must not be NULL_PTR.
 * @return void
 * @reentrant Not reentrant: writes the state of the channel.
 * @isr Callable from interrupt context.
 * @serviceId 0x10
 * @srs SRS_CanNm_00007
 */
void CanNm_RxIndication(PduIdType rxPduId, const PduInfoType * pduInfoPtr);

/**
 * @brief Copy the current NM PDU into the buffer of the router (triggered transmit).
 * @param[in] txPduId Identifier of the transmit NM PDU.
 * @param[in] pduInfoPtr Buffer the PDU is copied into; its length is set to the configured length. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x14
 * @srs SRS_CanNm_00010
 */
Std_ReturnType CanNm_Transmit(PduIdType txPduId, const PduInfoType * pduInfoPtr);

/**
 * @brief Count the timers of the channels, transmit due NM PDUs and change the states.
 * @return void
 * @reentrant Not reentrant: writes the state of every channel.
 * @isr Not callable from interrupt context.
 * @serviceId 0x13
 * @srs SRS_CanNm_00005 SRS_CanNm_00006
 */
void CanNm_MainFunction(void);

#endif /* CANNM_H */
