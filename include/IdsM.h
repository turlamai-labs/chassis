/**
 * @file IdsM.h
 * @module IdsM
 * @brief Interface of the intrusion detection system manager.
 * @description
 *   IdsM counts incidents the stack reports: bus-off of a controller
 *   (IdsM_BusOffNotification, from CanIf), a frame without a receive
 *   PDU (IdsM_UnexpectedFrame, from CanIf), every frame of a receive PDU
 *   (IdsM_RxIndication, from CanIf), a rejected key (IdsM_SecurityAccess,
 *   from Dcm) and a rejected secured I-PDU (IdsM_SecOCResult, from
 *   SecOC). Every rule of the configuration allows a number of incidents
 *   per window; the window is counted in calls of IdsM_MainFunction. A
 *   rule that is exceeded raises one event: the project reaction is called
 *   and the event is kept for IdsM_GetLastEvent. The sensors are silently
 *   ignored before IdsM_Init, so a project without rules links the
 *   manager without a configuration.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef IDSM_H
#define IDSM_H

#include "Std_Types.h"
#include "ComStack_Types.h"
#include "Can_Types.h"
#include "IdsM_Types.h"

#define IDSM_E_UNINIT                   (0x01U)  /* Service called before IdsM_Init. */
#define IDSM_E_PARAM_POINTER            (0x02U)  /* Required pointer is NULL_PTR. */
#define IDSM_E_INIT_FAILED              (0x03U)  /* A table has a duplicate rule or an impossible value. */

/**
 * @brief Bind the configuration and clear every counter.
 * @param[in] ConfigPtr Configuration of the manager; the reaction may be NULL_PTR.
 * @srs SRS_IdsM_00001
 */
void IdsM_Init(const IdsM_ConfigType * ConfigPtr);

/**
 * @brief Release the configuration; the sensors are ignored until the next IdsM_Init.
 * @srs SRS_IdsM_00001
 */
void IdsM_DeInit(void);

/**
 * @brief Count the bus-off of a controller for the rules of that controller.
 * @param[in] ControllerId Controller that went bus-off.
 * @srs SRS_IdsM_00002
 */
void IdsM_BusOffNotification(CanControllerIdType ControllerId);

/**
 * @brief Count a frame that no receive PDU expected.
 * @param[in] ControllerId Controller the frame arrived on.
 * @param[in] CanId Identifier of the frame.
 * @srs SRS_IdsM_00002
 */
void IdsM_UnexpectedFrame(CanControllerIdType ControllerId, Can_IdType CanId);

/**
 * @brief Count a frame of a receive PDU; the rate rules of the PDU are checked.
 * @param[in] CanIfRxPduId Identifier of the receive PDU in the CAN interface.
 * @srs SRS_IdsM_00003
 */
void IdsM_RxIndication(PduIdType CanIfRxPduId);

/**
 * @brief Count the check of a key of a security level.
 * @param[in] SecurityLevel Level the key was sent for.
 * @param[in] Accepted TRUE when the key opened the level, FALSE when it was rejected.
 * @srs SRS_IdsM_00004
 */
void IdsM_SecurityAccess(uint8 SecurityLevel, boolean Accepted);

/**
 * @brief Count the result of the verification of a secured I-PDU.
 * @param[in] SecOCRxPduId Identifier the PDU router uses for the secured I-PDU.
 * @param[in] Result SecOC_VerificationStatusType of the verification.
 * @srs SRS_IdsM_00005
 */
void IdsM_SecOCResult(PduIdType SecOCRxPduId, uint8 Result);

/**
 * @brief Close every window that elapsed and clear the counters of that window.
 * @srs SRS_IdsM_00006
 */
void IdsM_MainFunction(void);

/**
 * @brief Read the event raised last.
 * @param[out] Event The event.
 * @return E_OK when an event was raised since IdsM_Init, E_NOT_OK otherwise.
 * @srs SRS_IdsM_00007
 */
Std_ReturnType IdsM_GetLastEvent(IdsM_EventType * Event);

#endif /* IDSM_H */
