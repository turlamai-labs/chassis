/**
 * @file StbM.h
 * @module StbM
 * @brief Synchronized time base manager: pure, local and global time bases over the counters of the project.
 * @description
 *   The application reads the current time of a time base, a time sync
 *   module synchronises a global time base with StbM_BusSetGlobalTime and
 *   the module turns a small deviation into a rate correction of the
 *   counter and a large one into a jump of the time. The counter port at
 *   the end of this file is implemented by the project: the hardware
 *   counter behind it and its rate correction are the port layer's job,
 *   ports/host/StbM_Host.c is the reference for the host tests.
 * @srs SRS_StbM_00001 SRS_StbM_00002 SRS_StbM_00003 SRS_StbM_00004 SRS_StbM_00005 SRS_StbM_00006 SRS_StbM_00007 SRS_StbM_00008 SRS_StbM_00009 SRS_StbM_00010
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#ifndef STBM_H
#define STBM_H

#include "Std_Types.h"
#include "StbM_Types.h"

/**
 * @brief Initialize the time bases with their initial times.
 * @details Checks the configuration: identifiers equal to the index, non-zero increments, initial nanoseconds below one second, positive rate correction limits and timeouts of global time bases. A failed check reports STBM_E_INIT_FAILED and leaves the module uninitialized.
 * @param[in] ConfigPtr Configuration. Must not be NULL_PTR.
 * @return void
 * @reentrant Not reentrant: writes the state of every time base.
 * @isr Not callable from interrupt context.
 * @serviceId 0x01
 * @srs SRS_StbM_00002
 */
void StbM_Init(const StbM_ConfigType * ConfigPtr);

/**
 * @brief Read the current time of a time base and its user data.
 * @param[in] timeBaseId Identifier of the time base.
 * @param[out] timePtr Current time. Must not be NULL_PTR.
 * @param[out] userDataPtr User data of the last synchronisation, 0 when there was none; may be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x02
 * @srs SRS_StbM_00003
 */
Std_ReturnType StbM_GetCurrentTime(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType * timePtr,
                                   StbM_UserDataTypeType * userDataPtr);

/**
 * @brief Read the current time of a time base without the offset of a local time base.
 * @param[in] timeBaseId Identifier of the time base.
 * @param[out] timePtr Current raw time. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x03
 * @srs SRS_StbM_00003
 */
Std_ReturnType StbM_GetCurrentTimeRaw(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType * timePtr);

/**
 * @brief Difference between two time values of one time base.
 * @param[in] earlierTime The earlier time.
 * @param[in] nowTime The later time.
 * @param[out] diffTimePtr Difference in nanoseconds, negative when nowTime is before earlierTime. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK when a pointer is NULL_PTR.
 * @reentrant Reentrant: works on the arguments only.
 * @isr Callable from interrupt context.
 * @serviceId 0x04
 * @srs SRS_StbM_00004
 */
Std_ReturnType StbM_GetCurrentTimeDiff(StbM_TimeType earlierTime, StbM_TimeType nowTime,
                                        StbM_DiffTimeType * diffTimePtr);

/**
 * @brief Synchronise a global time base with the time of a time master.
 * @details The time difference between the master's time and the current time decides the action: a difference within the configured deviation becomes a rate correction of the counter so that the time converges within one synchronisation period; a larger difference, or the first synchronisation, jumps the time. The user data is stored for StbM_GetCurrentTime and the synchronisation timeout restarts. The notification callback of the time base is called when the synchronisation state changes or the time jumps.
 * @param[in] timeBaseId Identifier of a global time base.
 * @param[in] syncTime Time of the master.
 * @param[in] userData User data handed over to the application; 0 when the protocol has none.
 * @param[in] timeoutInTicks Calls of StbM_MainFunction until the synchronisation times out when no further one arrives; 0 disables the timeout.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the time base.
 * @isr Callable from interrupt context.
 * @serviceId 0x05
 * @srs SRS_StbM_00005 SRS_StbM_00006
 */
Std_ReturnType StbM_BusSetGlobalTime(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType syncTime,
                                     StbM_UserDataTypeType userData, uint16 timeoutInTicks);

/**
 * @brief Set the offset of a local time base.
 * @param[in] timeBaseId Identifier of a local time base.
 * @param[in] offsetPtr Offset added to the counted time; negative values are not supported. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: writes the state of the time base.
 * @isr Callable from interrupt context.
 * @serviceId 0x06
 * @srs SRS_StbM_00007
 */
Std_ReturnType StbM_SetOffset(StbM_TimeBaseTypeType timeBaseId, const StbM_TimeType * offsetPtr);

/**
 * @brief Read the offset of a local time base.
 * @param[in] timeBaseId Identifier of a local time base.
 * @param[out] offsetPtr Offset of the time base. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the state of the time base.
 * @isr Callable from interrupt context.
 * @serviceId 0x07
 * @srs SRS_StbM_00007
 */
Std_ReturnType StbM_GetOffset(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType * offsetPtr);

/**
 * @brief Read the rating of a time base.
 * @param[in] timeBaseId Identifier of the time base.
 * @param[out] ratingPtr Rating of the configuration, 0 to 15. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Reentrant: reads the configuration only.
 * @isr Callable from interrupt context.
 * @serviceId 0x08
 * @srs SRS_StbM_00008
 */
Std_ReturnType StbM_GetTimeBaseRating(StbM_TimeBaseTypeType timeBaseId, uint8 * ratingPtr);

/**
 * @brief Read the synchronisation state and the rating of a time base.
 * @param[in] timeBaseId Identifier of the time base.
 * @param[out] syncStatePtr Synchronisation state; a pure or local time base is always STBM_NEVER_SYNC. Must not be NULL_PTR.
 * @param[out] ratingPtr Rating of the configuration. Must not be NULL_PTR.
 * @return E_OK, or E_NOT_OK after a development error.
 * @reentrant Not reentrant: reads the shared state.
 * @isr Callable from interrupt context.
 * @serviceId 0x09
 * @srs SRS_StbM_00008
 */
Std_ReturnType StbM_GetTimeBaseStatus(StbM_TimeBaseTypeType timeBaseId, StbM_SyncStateType * syncStatePtr,
                                      uint8 * ratingPtr);

/**
 * @brief Count the synchronisation timeouts of the global time bases.
 * @details Every global time base with a running timeout counts one tick; when the timeout expires the synchronisation state becomes STBM_NEVER_SYNC, the rate correction of the counter is reset and the notification callback is called.
 * @return void
 * @reentrant Not reentrant: writes the state of the time bases.
 * @isr Not callable from interrupt context.
 * @serviceId 0x0A
 * @srs SRS_StbM_00009
 */
void StbM_MainFunction(void);

/* ---------------------------------------------------------------- Counter port of the project */

/**
 * @brief Read the current count of a counter.
 * @param[in] countId Identifier of the counter.
 * @param[out] countPtr Count since the counter started; the rate correction is already applied by the counter. Must not be NULL_PTR.
 * @return E_OK when the counter exists, E_NOT_OK otherwise.
 * @srs SRS_StbM_00010
 */
Std_ReturnType StbM_CountGet(StbM_CountIdType countId, uint64 * countPtr);

/**
 * @brief Set the rate correction of a counter in parts per million.
 * @param[in] countId Identifier of the counter.
 * @param[in] rateCorrection Rate correction in ppm; positive makes the counter run faster, negative slower, 0 is the nominal rate.
 * @return E_OK when the counter applied the value, E_NOT_OK otherwise.
 * @srs SRS_StbM_00010
 */
Std_ReturnType StbM_CountSetRateCorrection(StbM_CountIdType countId, sint32 rateCorrection);

/**
 * @brief Read the rate correction a counter applies.
 * @param[in] countId Identifier of the counter.
 * @param[out] rateCorrectionPtr Rate correction in ppm. Must not be NULL_PTR.
 * @return E_OK when the counter exists, E_NOT_OK otherwise.
 * @srs SRS_StbM_00010
 */
Std_ReturnType StbM_CountGetRateCorrection(StbM_CountIdType countId, sint32 * rateCorrectionPtr);

#endif /* STBM_H */
