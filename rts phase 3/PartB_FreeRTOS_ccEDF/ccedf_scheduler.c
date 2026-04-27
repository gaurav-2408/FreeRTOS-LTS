#include "ccedf_scheduler.h"

#include "queue.h"

typedef enum CcedfEventType
{
    CCEDF_EVENT_RELEASED = 0,
    CCEDF_EVENT_COMPLETED
} CcedfEventType_t;

typedef struct CcedfEvent
{
    CcedfEventType_t xType;
    UBaseType_t uxTaskIndex;
    TickType_t xTimestamp;
    uint32_t ulActualExecutionMs;
} CcedfEvent_t;

typedef struct CcedfRuntimeState
{
    BaseType_t xReady;
    TickType_t xAbsoluteDeadline;
    uint32_t ulUtilizationPpm;
    uint32_t ulJobNumber;
} CcedfRuntimeState_t;

static CcedfTaskDefinition_t * pxTrackedTasks = NULL;
static UBaseType_t uxTrackedTaskCount = 0U;
static QueueHandle_t xEventQueue = NULL;
static StaticQueue_t xEventQueueStorage;
static uint8_t ucEventQueueStorage[ CCEDF_EVENT_QUEUE_LENGTH * sizeof( CcedfEvent_t ) ];
static CcedfRuntimeState_t xRuntimeState[ CCEDF_MAX_TASKS ];
static uint32_t ulCurrentFrequencyPpm = CCEDF_FREQ_50_PERCENT_PPM;
static CcedfFrequencyHook_t pxDecisionHook = NULL;

static void prvResetBasePriorities( void );
static void prvHandleEvent( const CcedfEvent_t * pxEvent );
static UBaseType_t prvFindEarliestDeadlineTask( const BaseType_t * pxSelected );
static uint32_t prvUtilizationPpm( uint32_t ulExecutionMs,
                                   uint32_t ulPeriodMs );
static uint32_t prvSelectFrequency( CcedfFrequencyReason_t xReason,
                                    UBaseType_t uxTaskIndex );
static void prvSendEvent( CcedfEventType_t xType,
                          UBaseType_t uxTaskIndex,
                          uint32_t ulActualExecutionMs );

BaseType_t xCCEDFInit( CcedfTaskDefinition_t * pxTaskTable,
                       UBaseType_t uxTaskCount,
                       CcedfFrequencyHook_t pxFrequencyHook )
{
    UBaseType_t uxIndex;

    configASSERT( pxTaskTable != NULL );
    configASSERT( uxTaskCount <= CCEDF_MAX_TASKS );

    pxTrackedTasks = pxTaskTable;
    uxTrackedTaskCount = uxTaskCount;
    pxDecisionHook = pxFrequencyHook;
    xEventQueue = xQueueCreateStatic( CCEDF_EVENT_QUEUE_LENGTH,
                                      sizeof( CcedfEvent_t ),
                                      ucEventQueueStorage,
                                      &xEventQueueStorage );

    if( xEventQueue == NULL )
    {
        return pdFAIL;
    }

    for( uxIndex = 0U; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        xRuntimeState[ uxIndex ].xReady = pdFALSE;
        xRuntimeState[ uxIndex ].xAbsoluteDeadline = 0U;
        xRuntimeState[ uxIndex ].ulUtilizationPpm = 0U;
        xRuntimeState[ uxIndex ].ulJobNumber = 0U;
    }

    ( void ) prvSelectFrequency( CCEDF_FREQUENCY_INITIAL, 0U );

    return pdPASS;
}

void vCCEDFTaskReleased( UBaseType_t uxTaskIndex )
{
    prvSendEvent( CCEDF_EVENT_RELEASED, uxTaskIndex, 0U );
}

void vCCEDFTaskCompleted( UBaseType_t uxTaskIndex,
                          uint32_t ulActualExecutionMs )
{
    prvSendEvent( CCEDF_EVENT_COMPLETED, uxTaskIndex, ulActualExecutionMs );
}

TickType_t xCCEDFGetTaskDeadline( UBaseType_t uxTaskIndex )
{
    configASSERT( uxTaskIndex < uxTrackedTaskCount );

    return xRuntimeState[ uxTaskIndex ].xAbsoluteDeadline;
}

uint32_t ulCCEDFGetCurrentFrequencyPpm( void )
{
    return ulCurrentFrequencyPpm;
}

void vCCEDFSchedule( void )
{
    BaseType_t xSelected[ CCEDF_MAX_TASKS ];
    UBaseType_t uxDynamicPriority;
    UBaseType_t uxIndex;
    UBaseType_t uxSelectedTask;

    for( uxIndex = 0U; uxIndex < CCEDF_MAX_TASKS; uxIndex++ )
    {
        xSelected[ uxIndex ] = pdFALSE;
    }

    prvResetBasePriorities();
    uxDynamicPriority = CCEDF_HIGHEST_DYNAMIC_PRIORITY;

    for( uxIndex = 0U; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        uxSelectedTask = prvFindEarliestDeadlineTask( xSelected );

        if( uxSelectedTask >= uxTrackedTaskCount )
        {
            break;
        }

        vTaskPrioritySet( pxTrackedTasks[ uxSelectedTask ].xTaskHandle,
                          uxDynamicPriority );
        xSelected[ uxSelectedTask ] = pdTRUE;

        if( uxDynamicPriority > ( CCEDF_WORKER_BASE_PRIORITY + 1U ) )
        {
            uxDynamicPriority--;
        }
    }
}

void vCCEDFSchedulerTask( void * pvParameters )
{
    CcedfEvent_t xEvent;

    ( void ) pvParameters;

    for( ; ; )
    {
        if( xQueueReceive( xEventQueue, &xEvent, portMAX_DELAY ) == pdPASS )
        {
            prvHandleEvent( &xEvent );

            while( xQueueReceive( xEventQueue, &xEvent, 0U ) == pdPASS )
            {
                prvHandleEvent( &xEvent );
            }

            vCCEDFSchedule();
        }
    }
}

static void prvResetBasePriorities( void )
{
    UBaseType_t uxIndex;

    for( uxIndex = 0U; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        if( pxTrackedTasks[ uxIndex ].xTaskHandle != NULL )
        {
            vTaskPrioritySet( pxTrackedTasks[ uxIndex ].xTaskHandle,
                              pxTrackedTasks[ uxIndex ].uxBasePriority );
        }
    }
}

static void prvHandleEvent( const CcedfEvent_t * pxEvent )
{
    CcedfRuntimeState_t * pxState;
    const CcedfTaskDefinition_t * pxTask;

    configASSERT( pxEvent != NULL );
    configASSERT( pxEvent->uxTaskIndex < uxTrackedTaskCount );

    pxState = &( xRuntimeState[ pxEvent->uxTaskIndex ] );
    pxTask = &( pxTrackedTasks[ pxEvent->uxTaskIndex ] );

    if( pxEvent->xType == CCEDF_EVENT_RELEASED )
    {
        pxState->xReady = pdTRUE;
        pxState->xAbsoluteDeadline =
            pxEvent->xTimestamp + pdMS_TO_TICKS( pxTask->ulRelativeDeadlineMs );
        pxState->ulUtilizationPpm =
            prvUtilizationPpm( pxTask->ulWcetMs, pxTask->ulPeriodMs );
        pxState->ulJobNumber++;

        ( void ) prvSelectFrequency( CCEDF_FREQUENCY_RELEASE,
                                     pxEvent->uxTaskIndex );
    }
    else
    {
        pxState->xReady = pdFALSE;
        pxState->ulUtilizationPpm =
            prvUtilizationPpm( pxEvent->ulActualExecutionMs,
                               pxTask->ulPeriodMs );

        ( void ) prvSelectFrequency( CCEDF_FREQUENCY_COMPLETION,
                                     pxEvent->uxTaskIndex );
    }
}

static UBaseType_t prvFindEarliestDeadlineTask( const BaseType_t * pxSelected )
{
    UBaseType_t uxBestTask = uxTrackedTaskCount;
    UBaseType_t uxIndex;
    BaseType_t xFound = pdFALSE;

    for( uxIndex = 0U; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        if( ( xRuntimeState[ uxIndex ].xReady == pdTRUE ) &&
            ( pxSelected[ uxIndex ] == pdFALSE ) )
        {
            if( ( xFound == pdFALSE ) ||
                ( xRuntimeState[ uxIndex ].xAbsoluteDeadline <
                  xRuntimeState[ uxBestTask ].xAbsoluteDeadline ) )
            {
                uxBestTask = uxIndex;
                xFound = pdTRUE;
            }
        }
    }

    return uxBestTask;
}

static uint32_t prvUtilizationPpm( uint32_t ulExecutionMs,
                                   uint32_t ulPeriodMs )
{
    uint64_t ullUtilization;

    if( ulPeriodMs == 0U )
    {
        return 0U;
    }

    ullUtilization = ( ( uint64_t ) ulExecutionMs * 1000000ULL ) / ulPeriodMs;

    if( ullUtilization > 1000000ULL )
    {
        ullUtilization = 1000000ULL;
    }

    return ( uint32_t ) ullUtilization;
}

static uint32_t prvSelectFrequency( CcedfFrequencyReason_t xReason,
                                    UBaseType_t uxTaskIndex )
{
    static const uint32_t ulFrequenciesPpm[] =
    {
        CCEDF_FREQ_50_PERCENT_PPM,
        CCEDF_FREQ_75_PERCENT_PPM,
        CCEDF_FREQ_100_PERCENT_PPM
    };
    uint64_t ullUtilizationSum = 0ULL;
    uint32_t ulSelectedFrequency = CCEDF_FREQ_100_PERCENT_PPM;
    UBaseType_t uxIndex;

    for( uxIndex = 0U; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        ullUtilizationSum += xRuntimeState[ uxIndex ].ulUtilizationPpm;
    }

    for( uxIndex = 0U;
         uxIndex < ( sizeof( ulFrequenciesPpm ) / sizeof( ulFrequenciesPpm[ 0 ] ) );
         uxIndex++ )
    {
        if( ullUtilizationSum <= ( uint64_t ) ulFrequenciesPpm[ uxIndex ] )
        {
            ulSelectedFrequency = ulFrequenciesPpm[ uxIndex ];
            break;
        }
    }

    ulCurrentFrequencyPpm = ulSelectedFrequency;

    if( pxDecisionHook != NULL )
    {
        CcedfFrequencyDecision_t xDecision;

        xDecision.xTick = xTaskGetTickCount();
        xDecision.ulUtilizationPpm = ( uint32_t ) ullUtilizationSum;
        xDecision.ulFrequencyPpm = ulSelectedFrequency;
        xDecision.uxTaskIndex = uxTaskIndex;
        xDecision.ulJobNumber = xRuntimeState[ uxTaskIndex ].ulJobNumber;
        xDecision.xReason = xReason;

        pxDecisionHook( &xDecision );
    }

    return ulSelectedFrequency;
}

static void prvSendEvent( CcedfEventType_t xType,
                          UBaseType_t uxTaskIndex,
                          uint32_t ulActualExecutionMs )
{
    CcedfEvent_t xEvent;
    BaseType_t xResult;

    configASSERT( xEventQueue != NULL );
    configASSERT( uxTaskIndex < uxTrackedTaskCount );

    xEvent.xType = xType;
    xEvent.uxTaskIndex = uxTaskIndex;
    xEvent.xTimestamp = xTaskGetTickCount();
    xEvent.ulActualExecutionMs = ulActualExecutionMs;

    xResult = xQueueSend( xEventQueue, &xEvent, 0U );
    configASSERT( xResult == pdPASS );
}
