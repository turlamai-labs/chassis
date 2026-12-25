/**
 * @file StbM.c
 * @module StbM
 * @brief Synchronized time base manager: pure, local and global time bases over the counters of the project.
 * @description
 *   Every time base keeps the time at a known count of its counter and
 *   converts the ticks since then into nanoseconds with the configured
 *   increment. A local time base adds an offset. A global time base is
 *   synchronised by StbM_BusSetGlobalTime: a difference within the
 *   configured deviation becomes a rate correction of the counter that
 *   would cancel the difference over the time since the previous
 *   synchronisation, clamped to the configured limit; a larger difference,
 *   or the first synchronisation, rebinds the time to the current count
 *   and resets the rate correction. StbM_MainFunction counts the
 *   synchronisation timeouts.
 * @srs SRS_StbM_00001 SRS_StbM_00002 SRS_StbM_00003 SRS_StbM_00004 SRS_StbM_00005 SRS_StbM_00006 SRS_StbM_00007 SRS_StbM_00008 SRS_StbM_00009 SRS_StbM_00010
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */

#define STBM_START_SEC_CODE
#include "MemMap.h"

#include "Std_Types.h"
#include "Det.h"
#include "StbM.h"
#include "StbM_Types.h"

/* Service identifiers of the development errors. */
#define STBM_SID_INIT                  (0x01U)
#define STBM_SID_GET_CURRENT_TIME      (0x02U)
#define STBM_SID_GET_CURRENT_TIME_RAW  (0x03U)
#define STBM_SID_GET_CURRENT_TIME_DIFF (0x04U)
#define STBM_SID_BUS_SET_GLOBAL_TIME   (0x05U)
#define STBM_SID_SET_OFFSET            (0x06U)
#define STBM_SID_GET_OFFSET            (0x07U)
#define STBM_SID_GET_TIME_BASE_RATING  (0x08U)
#define STBM_SID_GET_TIME_BASE_STATUS  (0x09U)
#define STBM_SID_MAIN_FUNCTION         (0x0AU)

/** Parts per million of a rate correction of one hundred percent. */
#define STBM_PPM_ONE                   (1000000L)

/** Largest rating of a time base. */
#define STBM_RATING_MAX                (15U)

/** State of one time base. */
typedef struct
{
    StbM_TimeType BaseTime;             /* Time at BaseCount. */
    uint64 BaseCount;                   /* Count at which BaseTime was valid. */
    StbM_TimeType Offset;               /* Local: offset added to the counted time. */
    StbM_SyncStateType SyncState;       /* Global: synchronisation state, otherwise STBM_NEVER_SYNC. */
    uint16 TimeoutTimer;                /* Global: ticks until the timeout, 0 when not running. */
    StbM_UserDataTypeType UserData;     /* User data of the last synchronisation. */
    uint64 LastSyncCount;               /* Global: count of the last synchronisation. */
} StbM_TimeBaseStateType;

/** The configuration of the last StbM_Init; NULL_PTR before it. */
static const StbM_ConfigType * StbM_ConfigPtr;

static StbM_TimeBaseStateType StbM_TimeBases[STBM_TIME_BASE_MAX];

/**
 * @brief Report a development error.
 * @param[in] apiId Service identifier.
 * @param[in] errorId Error identifier.
 */
static void StbM_ReportError(uint8 apiId, uint8 errorId)
{
#if (STBM_DEV_ERROR_DETECT == STD_ON)
    (void)Det_ReportError((uint16)STBM_MODULE_ID, (uint8)STBM_INSTANCE_ID, apiId, errorId);
#else
    (void)apiId;
    (void)errorId;
#endif
}

/**
 * @brief Convert a time value into nanoseconds since its epoch.
 * @param[in] time Time value.
 * @return Nanoseconds.
 */
static uint64 StbM_ToNanoseconds(StbM_TimeType time)
{
    return (((uint64)time.seconds * (uint64)STBM_NANOSECONDS_PER_SECOND) + (uint64)time.nanoseconds);
}

/**
 * @brief Convert nanoseconds since an epoch into a time value.
 * @param[in] nanoseconds Nanoseconds.
 * @param[out] time Resulting time value; the seconds wrap at 2^32.
 */
static void StbM_FromNanoseconds(uint64 nanoseconds, StbM_TimeType * time)
{
    time->seconds = (uint32)(nanoseconds / (uint64)STBM_NANOSECONDS_PER_SECOND);
    time->nanoseconds = (uint32)(nanoseconds % (uint64)STBM_NANOSECONDS_PER_SECOND);
}

/**
 * @brief Read the count of the counter of a time base.
 * @param[in] config Configuration of the time base.
 * @param[out] count Current count; 0 when the counter cannot be read.
 * @return E_OK when the counter answered, E_NOT_OK otherwise.
 */
static Std_ReturnType StbM_ReadCount(const StbM_TimeBaseConfigType * config, uint64 * count)
{
    Std_ReturnType result = StbM_CountGet(config->StbMCountId, count);

    if (result != E_OK)
    {
        *count = 0UL;
    }
    return result;
}

/**
 * @brief Compute the counted time of a time base without the local offset.
 * @param[in] config Configuration of the time base.
 * @param[in] state State of the time base.
 * @param[out] time Counted time.
 * @return void
 */
static void StbM_CountedTime(const StbM_TimeBaseConfigType * config, const StbM_TimeBaseStateType * state,
                             StbM_TimeType * time)
{
    uint64 count = 0UL;
    uint64 elapsed;
    uint64 nanoseconds;

    (void)StbM_ReadCount(config, &count);
    elapsed = count - state->BaseCount;
    nanoseconds = elapsed * (uint64)config->StbMNominalIncrementInNs;
    StbM_FromNanoseconds(StbM_ToNanoseconds(state->BaseTime) + nanoseconds, time);
}

/**
 * @brief Add a time value to another one.
 * @param[in] base First summand.
 * @param[in] addend Second summand.
 * @return Sum.
 */
static StbM_TimeType StbM_AddTimes(StbM_TimeType base, StbM_TimeType addend)
{
    StbM_TimeType sum;

    StbM_FromNanoseconds(StbM_ToNanoseconds(base) + StbM_ToNanoseconds(addend), &sum);
    return sum;
}

/**
 * @brief Call the notification of a time base when it has one.
 * @param[in] config Configuration of the time base.
 * @param[in] syncState State to report.
 */
static void StbM_Notify(const StbM_TimeBaseConfigType * config, StbM_SyncStateType syncState)
{
    if (config->StbMNotification != NULL_PTR)
    {
        config->StbMNotification(config->StbMTimeBaseId, syncState);
    }
}

/**
 * @brief Check one time base of the configuration.
 * @param[in] index Index of the time base in the table.
 * @param[in] config Configuration of the time base.
 * @return TRUE when the time base is well formed.
 */
static boolean StbM_CheckTimeBase(uint8 index, const StbM_TimeBaseConfigType * config)
{
    boolean result;

    if ((config->StbMTimeBaseId != (StbM_TimeBaseTypeType)index) || (config->StbMNominalIncrementInNs == 0U) ||
        (config->StbMInitTime.nanoseconds >= STBM_NANOSECONDS_PER_SECOND) ||
        (config->StbMTimeBaseRating > STBM_RATING_MAX))
    {
        result = STD_FALSE;
    }
    else if ((config->StbMTimeBaseType == STBM_GLOBAL_TIME_BASE) && (config->StbMRateCorrectionMax <= 0))
    {
        result = STD_FALSE;
    }
    else
    {
        result = STD_TRUE;
    }
    return result;
}

/* ------------------------------------------------------------ Services */

void StbM_Init(const StbM_ConfigType * ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_INIT, STBM_E_PARAM_POINTER);
    }
    else if ((ConfigPtr->StbMTimeBaseCount > STBM_TIME_BASE_MAX) ||
             ((ConfigPtr->StbMTimeBaseCount > 0U) && (ConfigPtr->StbMTimeBases == NULL_PTR)))
    {
        StbM_ReportError(STBM_SID_INIT, STBM_E_INIT_FAILED);
    }
    else
    {
        boolean valid = STD_TRUE;
        uint8 index;

        for (index = 0U; (index < ConfigPtr->StbMTimeBaseCount) && valid; index++)
        {
            valid = StbM_CheckTimeBase(index, &ConfigPtr->StbMTimeBases[index]);
        }

        if (!valid)
        {
            StbM_ReportError(STBM_SID_INIT, STBM_E_INIT_FAILED);
        }
        else
        {
            StbM_ConfigPtr = ConfigPtr;
            for (index = 0U; index < ConfigPtr->StbMTimeBaseCount; index++)
            {
                const StbM_TimeBaseConfigType * config = &ConfigPtr->StbMTimeBases[index];
                uint64 count = 0UL;

                (void)StbM_ReadCount(config, &count);
                StbM_TimeBases[index].BaseTime = config->StbMInitTime;
                StbM_TimeBases[index].BaseCount = count;
                StbM_TimeBases[index].Offset.seconds = 0U;
                StbM_TimeBases[index].Offset.nanoseconds = 0U;
                StbM_TimeBases[index].SyncState = STBM_NEVER_SYNC;
                StbM_TimeBases[index].TimeoutTimer = 0U;
                StbM_TimeBases[index].UserData = 0U;
                StbM_TimeBases[index].LastSyncCount = count;
                (void)StbM_CountSetRateCorrection(config->StbMCountId, 0);
            }
        }
    }
}

Std_ReturnType StbM_GetCurrentTime(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType * timePtr,
                                   StbM_UserDataTypeType * userDataPtr)
{
    Std_ReturnType result;

    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_CURRENT_TIME, STBM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (timeBaseId >= StbM_ConfigPtr->StbMTimeBaseCount)
    {
        StbM_ReportError(STBM_SID_GET_CURRENT_TIME, STBM_E_PARAM);
        result = E_NOT_OK;
    }
    else if (timePtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_CURRENT_TIME, STBM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        const StbM_TimeBaseConfigType * config = &StbM_ConfigPtr->StbMTimeBases[timeBaseId];

        StbM_CountedTime(config, &StbM_TimeBases[timeBaseId], timePtr);
        if (config->StbMTimeBaseType == STBM_LOCAL_TIME_BASE)
        {
            *timePtr = StbM_AddTimes(*timePtr, StbM_TimeBases[timeBaseId].Offset);
        }
        if (userDataPtr != NULL_PTR)
        {
            *userDataPtr = StbM_TimeBases[timeBaseId].UserData;
        }
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_GetCurrentTimeRaw(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType * timePtr)
{
    Std_ReturnType result;

    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_CURRENT_TIME_RAW, STBM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (timeBaseId >= StbM_ConfigPtr->StbMTimeBaseCount)
    {
        StbM_ReportError(STBM_SID_GET_CURRENT_TIME_RAW, STBM_E_PARAM);
        result = E_NOT_OK;
    }
    else if (timePtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_CURRENT_TIME_RAW, STBM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        StbM_CountedTime(&StbM_ConfigPtr->StbMTimeBases[timeBaseId], &StbM_TimeBases[timeBaseId], timePtr);
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_GetCurrentTimeDiff(StbM_TimeType earlierTime, StbM_TimeType nowTime,
                                        StbM_DiffTimeType * diffTimePtr)
{
    Std_ReturnType result;

    if (diffTimePtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_CURRENT_TIME_DIFF, STBM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *diffTimePtr = (StbM_DiffTimeType)((sint64)StbM_ToNanoseconds(nowTime) - (sint64)StbM_ToNanoseconds(earlierTime));
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_BusSetGlobalTime(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType syncTime,
                                     StbM_UserDataTypeType userData, uint16 timeoutInTicks)
{
    Std_ReturnType result;

    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_BUS_SET_GLOBAL_TIME, STBM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if ((timeBaseId >= StbM_ConfigPtr->StbMTimeBaseCount) ||
             (StbM_ConfigPtr->StbMTimeBases[timeBaseId].StbMTimeBaseType != STBM_GLOBAL_TIME_BASE))
    {
        StbM_ReportError(STBM_SID_BUS_SET_GLOBAL_TIME, STBM_E_PARAM);
        result = E_NOT_OK;
    }
    else
    {
        const StbM_TimeBaseConfigType * config = &StbM_ConfigPtr->StbMTimeBases[timeBaseId];
        StbM_TimeBaseStateType * state = &StbM_TimeBases[timeBaseId];
        uint64 count = 0UL;

        result = StbM_ReadCount(config, &count);
        if (result == E_OK)
        {
            StbM_TimeType now;
            sint64 difference;
            uint64 magnitude;
            boolean jump;

            StbM_CountedTime(config, state, &now);
            difference = (sint64)StbM_ToNanoseconds(syncTime) - (sint64)StbM_ToNanoseconds(now);
            magnitude = (difference < 0) ? ((uint64)(-(difference + 1)) + 1UL) : (uint64)difference;
            jump = (state->SyncState == STBM_NEVER_SYNC) ? STD_TRUE : STD_FALSE;
            if (!jump)
            {
                jump = (magnitude > (uint64)config->StbMSyncDeviationInNs) ? STD_TRUE : STD_FALSE;
            }

            if (jump)
            {
                /* Rebind the time to the current count; the counter runs at its nominal rate again. */
                state->BaseTime = syncTime;
                state->BaseCount = count;
                (void)StbM_CountSetRateCorrection(config->StbMCountId, 0);
                if (state->SyncState != STBM_SYNC)
                {
                    state->SyncState = STBM_SYNC;
                }
                StbM_Notify(config, STBM_SYNC);
            }
            else
            {
                /* Run the counter faster or slower so that the difference vanishes over one synchronisation period. */
                const uint64 elapsedNs = (count - state->LastSyncCount) * (uint64)config->StbMNominalIncrementInNs;
                sint64 rate = 0;

                if (elapsedNs > 0UL)
                {
                    rate = (difference * (sint64)STBM_PPM_ONE) / (sint64)elapsedNs;
                    if (rate > (sint64)config->StbMRateCorrectionMax)
                    {
                        rate = (sint64)config->StbMRateCorrectionMax;
                    }
                    else if (rate < (sint64)(-config->StbMRateCorrectionMax))
                    {
                        rate = (sint64)(-config->StbMRateCorrectionMax);
                    }
                }
                (void)StbM_CountSetRateCorrection(config->StbMCountId, (sint32)rate);
            }
            state->LastSyncCount = count;
            state->UserData = userData;
            state->TimeoutTimer = (timeoutInTicks != 0U) ? timeoutInTicks : config->StbMSyncTimeoutInTicks;
        }
    }
    return result;
}

Std_ReturnType StbM_SetOffset(StbM_TimeBaseTypeType timeBaseId, const StbM_TimeType * offsetPtr)
{
    Std_ReturnType result;

    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_SET_OFFSET, STBM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if ((timeBaseId >= StbM_ConfigPtr->StbMTimeBaseCount) ||
             (StbM_ConfigPtr->StbMTimeBases[timeBaseId].StbMTimeBaseType != STBM_LOCAL_TIME_BASE))
    {
        StbM_ReportError(STBM_SID_SET_OFFSET, STBM_E_PARAM);
        result = E_NOT_OK;
    }
    else if (offsetPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_SET_OFFSET, STBM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        StbM_TimeBases[timeBaseId].Offset = *offsetPtr;
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_GetOffset(StbM_TimeBaseTypeType timeBaseId, StbM_TimeType * offsetPtr)
{
    Std_ReturnType result;

    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_OFFSET, STBM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if ((timeBaseId >= StbM_ConfigPtr->StbMTimeBaseCount) ||
             (StbM_ConfigPtr->StbMTimeBases[timeBaseId].StbMTimeBaseType != STBM_LOCAL_TIME_BASE))
    {
        StbM_ReportError(STBM_SID_GET_OFFSET, STBM_E_PARAM);
        result = E_NOT_OK;
    }
    else if (offsetPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_OFFSET, STBM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *offsetPtr = StbM_TimeBases[timeBaseId].Offset;
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_GetTimeBaseRating(StbM_TimeBaseTypeType timeBaseId, uint8 * ratingPtr)
{
    Std_ReturnType result;

    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_TIME_BASE_RATING, STBM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (timeBaseId >= StbM_ConfigPtr->StbMTimeBaseCount)
    {
        StbM_ReportError(STBM_SID_GET_TIME_BASE_RATING, STBM_E_PARAM);
        result = E_NOT_OK;
    }
    else if (ratingPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_TIME_BASE_RATING, STBM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *ratingPtr = StbM_ConfigPtr->StbMTimeBases[timeBaseId].StbMTimeBaseRating;
        result = E_OK;
    }
    return result;
}

Std_ReturnType StbM_GetTimeBaseStatus(StbM_TimeBaseTypeType timeBaseId, StbM_SyncStateType * syncStatePtr,
                                      uint8 * ratingPtr)
{
    Std_ReturnType result;

    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_GET_TIME_BASE_STATUS, STBM_E_UNINIT);
        result = E_NOT_OK;
    }
    else if (timeBaseId >= StbM_ConfigPtr->StbMTimeBaseCount)
    {
        StbM_ReportError(STBM_SID_GET_TIME_BASE_STATUS, STBM_E_PARAM);
        result = E_NOT_OK;
    }
    else if ((syncStatePtr == NULL_PTR) || (ratingPtr == NULL_PTR))
    {
        StbM_ReportError(STBM_SID_GET_TIME_BASE_STATUS, STBM_E_PARAM_POINTER);
        result = E_NOT_OK;
    }
    else
    {
        *syncStatePtr = StbM_TimeBases[timeBaseId].SyncState;
        *ratingPtr = StbM_ConfigPtr->StbMTimeBases[timeBaseId].StbMTimeBaseRating;
        result = E_OK;
    }
    return result;
}

void StbM_MainFunction(void)
{
    if (StbM_ConfigPtr == NULL_PTR)
    {
        StbM_ReportError(STBM_SID_MAIN_FUNCTION, STBM_E_UNINIT);
    }
    else
    {
        uint8 index;

        for (index = 0U; index < StbM_ConfigPtr->StbMTimeBaseCount; index++)
        {
            StbM_TimeBaseStateType * state = &StbM_TimeBases[index];

            if ((state->TimeoutTimer > 0U) && (StbM_ConfigPtr->StbMTimeBases[index].StbMTimeBaseType == STBM_GLOBAL_TIME_BASE))
            {
                state->TimeoutTimer--;
                if (state->TimeoutTimer == 0U)
                {
                    state->SyncState = STBM_NEVER_SYNC;
                    (void)StbM_CountSetRateCorrection(StbM_ConfigPtr->StbMTimeBases[index].StbMCountId, 0);
                    StbM_Notify(&StbM_ConfigPtr->StbMTimeBases[index], STBM_NEVER_SYNC);
                }
            }
        }
    }
}

#define STBM_STOP_SEC_CODE
#include "MemMap.h"
