#include "edf_scheduler.h"

#include "edf_app_config.h"

typedef enum EdfEventType
{
    EDF_EVENT_RELEASED = 0,
    EDF_EVENT_COMPLETED
} EdfEventType_t;

typedef struct EdfEvent
{
    EdfEventType_t xType;
    UBaseType_t uxTaskIndex;
    TickType_t xTimestamp;
} EdfEvent_t;

typedef struct EdfRuntimeState
{
    BaseType_t xReady;
    TickType_t xAbsoluteDeadline;
} EdfRuntimeState_t;

static EdfTaskDefinition_t * pxTrackedTasks = NULL;
static UBaseType_t uxTrackedTaskCount = 0;
static QueueHandle_t xEventQueue = NULL;
static StaticQueue_t xEventQueueStorage;
static uint8_t ucEventQueueStorage[ EDF_EVENT_QUEUE_LENGTH * sizeof( EdfEvent_t ) ];
static EdfRuntimeState_t xRuntimeState[ EDF_SENSOR_TASK_COUNT ];

static void prvResetBasePriorities( void );
static void prvHandleEvent( const EdfEvent_t * pxEvent );
static UBaseType_t prvFindEarliestDeadlineTask( const BaseType_t * pxSelected );

BaseType_t xEDFInit( EdfTaskDefinition_t * pxTaskTable,
                     UBaseType_t uxTaskCount )
{
    UBaseType_t uxIndex;

    configASSERT( pxTaskTable != NULL );
    configASSERT( uxTaskCount <= EDF_SENSOR_TASK_COUNT );

    pxTrackedTasks = pxTaskTable;
    uxTrackedTaskCount = uxTaskCount;
    xEventQueue = xQueueCreateStatic( EDF_EVENT_QUEUE_LENGTH,
                                      sizeof( EdfEvent_t ),
                                      ucEventQueueStorage,
                                      &xEventQueueStorage );

    if( xEventQueue == NULL )
    {
        return pdFAIL;
    }

    for( uxIndex = 0; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        xRuntimeState[ uxIndex ].xReady = pdFALSE;
        xRuntimeState[ uxIndex ].xAbsoluteDeadline = 0;
    }

    return pdPASS;
}

void vEDFTaskReleased( UBaseType_t uxTaskIndex )
{
    EdfEvent_t xEvent;
    BaseType_t xResult;

    xEvent.xType = EDF_EVENT_RELEASED;
    xEvent.uxTaskIndex = uxTaskIndex;
    xEvent.xTimestamp = xTaskGetTickCount();

    configASSERT( xEventQueue != NULL );
    xResult = xQueueSend( xEventQueue, &xEvent, 0U );
    configASSERT( xResult == pdPASS );
}

void vEDFTaskCompleted( UBaseType_t uxTaskIndex )
{
    EdfEvent_t xEvent;
    BaseType_t xResult;

    xEvent.xType = EDF_EVENT_COMPLETED;
    xEvent.uxTaskIndex = uxTaskIndex;
    xEvent.xTimestamp = xTaskGetTickCount();

    configASSERT( xEventQueue != NULL );
    xResult = xQueueSend( xEventQueue, &xEvent, 0U );
    configASSERT( xResult == pdPASS );
}

TickType_t xEDFGetTaskDeadline( UBaseType_t uxTaskIndex )
{
    configASSERT( uxTaskIndex < uxTrackedTaskCount );

    return xRuntimeState[ uxTaskIndex ].xAbsoluteDeadline;
}

void vScheduleEDF( void )
{
    BaseType_t xSelected[ EDF_SENSOR_TASK_COUNT ];
    UBaseType_t uxDynamicPriority;
    UBaseType_t uxIndex;
    UBaseType_t uxSelectedTask;

    for( uxIndex = 0; uxIndex < EDF_SENSOR_TASK_COUNT; uxIndex++ )
    {
        xSelected[ uxIndex ] = pdFALSE;
    }

    prvResetBasePriorities();

    uxDynamicPriority = EDF_HIGHEST_DYNAMIC_PRIORITY;

    for( uxIndex = 0; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        uxSelectedTask = prvFindEarliestDeadlineTask( xSelected );

        if( uxSelectedTask >= uxTrackedTaskCount )
        {
            break;
        }

        vTaskPrioritySet( pxTrackedTasks[ uxSelectedTask ].xTaskHandle,
                          uxDynamicPriority );
        xSelected[ uxSelectedTask ] = pdTRUE;

        if( uxDynamicPriority > 1U )
        {
            uxDynamicPriority--;
        }
    }
}

void vEDFSchedulerTask( void * pvParameters )
{
    EdfEvent_t xEvent;

    ( void ) pvParameters;

    for( ; ; )
    {
        if( xQueueReceive( xEventQueue, &xEvent, portMAX_DELAY ) == pdPASS )
        {
            prvHandleEvent( &xEvent );
            vScheduleEDF();
        }
    }
}

static void prvResetBasePriorities( void )
{
    UBaseType_t uxIndex;

    for( uxIndex = 0; uxIndex < uxTrackedTaskCount; uxIndex++ )
    {
        vTaskPrioritySet( pxTrackedTasks[ uxIndex ].xTaskHandle,
                          pxTrackedTasks[ uxIndex ].uxBasePriority );
    }
}

static void prvHandleEvent( const EdfEvent_t * pxEvent )
{
    TickType_t xPeriodTicks;

    configASSERT( pxEvent != NULL );
    configASSERT( pxEvent->uxTaskIndex < uxTrackedTaskCount );

    xPeriodTicks = pdMS_TO_TICKS( pxTrackedTasks[ pxEvent->uxTaskIndex ].ulPeriodMs );

    if( pxEvent->xType == EDF_EVENT_RELEASED )
    {
        xRuntimeState[ pxEvent->uxTaskIndex ].xReady = pdTRUE;
        xRuntimeState[ pxEvent->uxTaskIndex ].xAbsoluteDeadline = pxEvent->xTimestamp + xPeriodTicks;
    }
    else
    {
        xRuntimeState[ pxEvent->uxTaskIndex ].xReady = pdFALSE;
    }
}

static UBaseType_t prvFindEarliestDeadlineTask( const BaseType_t * pxSelected )
{
    UBaseType_t uxBestTask;
    UBaseType_t uxIndex;
    BaseType_t xFound;

    uxBestTask = uxTrackedTaskCount;
    xFound = pdFALSE;

    for( uxIndex = 0; uxIndex < uxTrackedTaskCount; uxIndex++ )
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
