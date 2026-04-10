#include <FreeRTOS.h>
#include <queue.h>
#include <semphr.h>
#include <task.h>

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "edf_app_config.h"
#include "edf_scheduler.h"
#include "sensors.h"

typedef int ( * SensorReadFunction_t )( void );

typedef struct SensorTaskContext
{
    EdfTaskDefinition_t * pxTaskDefinition;
    SensorReadFunction_t xReadFunction;
} SensorTaskContext_t;

static void prvSensorTask( void * pvParameters );
static void prvCreateSensorTask( SensorTaskContext_t * pxTaskContext,
                                 StaticTask_t * pxTaskBuffer,
                                 StackType_t * pxTaskStackBuffer );
static void prvSeedRandomGenerator( void );
static void prvPrintBanner( void );

static StaticTask_t xSchedulerTaskBuffer;
static StackType_t xSchedulerTaskStack[ EDF_SCHEDULER_TASK_STACK_SIZE ];
static StaticSemaphore_t xPrintMutexBuffer;
static SemaphoreHandle_t xPrintMutex = NULL;

static EdfTaskDefinition_t xTaskDefinitions[ EDF_SENSOR_TASK_COUNT ] =
{
    { "temp", "Temperature", "degC", EDF_TEMPERATURE_PERIOD_MS, EDF_TEMPERATURE_BASE_PRIORITY, NULL, 0U },
    { "press", "Pressure", "bar", EDF_PRESSURE_PERIOD_MS, EDF_PRESSURE_BASE_PRIORITY, NULL, 1U },
    { "height", "Height", "cm", EDF_HEIGHT_PERIOD_MS, EDF_HEIGHT_BASE_PRIORITY, NULL, 2U }
};

static SensorTaskContext_t xSensorTasks[ EDF_SENSOR_TASK_COUNT ] =
{
    {
        &( xTaskDefinitions[ 0 ] ),
        getTemperature
    },
    {
        &( xTaskDefinitions[ 1 ] ),
        getPressure
    },
    {
        &( xTaskDefinitions[ 2 ] ),
        getHeight
    }
};

static StaticTask_t xSensorTaskBuffers[ EDF_SENSOR_TASK_COUNT ];
static StackType_t xSensorTaskStacks[ EDF_SENSOR_TASK_COUNT ][ EDF_SENSOR_TASK_STACK_SIZE ];

static void prvSensorTask( void * pvParameters )
{
    SensorTaskContext_t * pxTaskContext;
    TickType_t xLastWakeTime;
    TickType_t xNow;
    TickType_t xDeadline;
    int iReading;

    pxTaskContext = ( SensorTaskContext_t * ) pvParameters;
    configASSERT( pxTaskContext != NULL );

    xLastWakeTime = xTaskGetTickCount();

    for( ; ; )
    {
        vEDFTaskReleased( pxTaskContext->pxTaskDefinition->uxTaskIndex );
        taskYIELD();

        iReading = pxTaskContext->xReadFunction();
        xNow = xTaskGetTickCount();
        xDeadline = xEDFGetTaskDeadline( pxTaskContext->pxTaskDefinition->uxTaskIndex );

        ( void ) xSemaphoreTake( xPrintMutex, portMAX_DELAY );
        ( void ) printf( "[tick=%10llu] %-11s value=%4d %-4s deadline=%10llu priority=%lu\r\n",
                         ( unsigned long long ) xNow,
                         pxTaskContext->pxTaskDefinition->pcReadingLabel,
                         iReading,
                         pxTaskContext->pxTaskDefinition->pcUnit,
                         ( unsigned long long ) xDeadline,
                         ( unsigned long ) uxTaskPriorityGet( NULL ) );
        ( void ) fflush( stdout );
        ( void ) xSemaphoreGive( xPrintMutex );

        vEDFTaskCompleted( pxTaskContext->pxTaskDefinition->uxTaskIndex );
        vTaskDelayUntil( &xLastWakeTime,
                         pdMS_TO_TICKS( pxTaskContext->pxTaskDefinition->ulPeriodMs ) );
    }
}

static void prvCreateSensorTask( SensorTaskContext_t * pxTaskContext,
                                 StaticTask_t * pxTaskBuffer,
                                 StackType_t * pxTaskStackBuffer )
{
    configASSERT( pxTaskContext != NULL );
    configASSERT( pxTaskBuffer != NULL );
    configASSERT( pxTaskStackBuffer != NULL );

    pxTaskContext->pxTaskDefinition->xTaskHandle =
        xTaskCreateStatic( prvSensorTask,
                           pxTaskContext->pxTaskDefinition->pcTaskName,
                           EDF_SENSOR_TASK_STACK_SIZE,
                           pxTaskContext,
                           pxTaskContext->pxTaskDefinition->uxBasePriority,
                           pxTaskStackBuffer,
                           pxTaskBuffer );

    configASSERT( pxTaskContext->pxTaskDefinition->xTaskHandle != NULL );
}

static void prvSeedRandomGenerator( void )
{
    unsigned int uiSeed;

    uiSeed = ( unsigned int ) time( NULL );

    if( uiSeed == 0U )
    {
        uiSeed = 12345U;
    }

    srand( uiSeed );
}

static void prvPrintBanner( void )
{
    ( void ) printf( "FreeRTOS EDF demo starting...\r\n" );
    ( void ) printf( "Configured periods: Temperature=%lu ms, Pressure=%lu ms, Height=%lu ms\r\n",
                     ( unsigned long ) EDF_TEMPERATURE_PERIOD_MS,
                     ( unsigned long ) EDF_PRESSURE_PERIOD_MS,
                     ( unsigned long ) EDF_HEIGHT_PERIOD_MS );
    ( void ) fflush( stdout );
}

void main( void )
{
    UBaseType_t uxIndex;

    prvSeedRandomGenerator();
    prvPrintBanner();

    xPrintMutex = xSemaphoreCreateMutexStatic( &xPrintMutexBuffer );
    configASSERT( xPrintMutex != NULL );

    configASSERT( xEDFInit( &( xTaskDefinitions[ 0 ] ),
                            EDF_SENSOR_TASK_COUNT ) == pdPASS );

    for( uxIndex = 0; uxIndex < EDF_SENSOR_TASK_COUNT; uxIndex++ )
    {
        prvCreateSensorTask( &( xSensorTasks[ uxIndex ] ),
                             &( xSensorTaskBuffers[ uxIndex ] ),
                             &( xSensorTaskStacks[ uxIndex ][ 0 ] ) );
    }

    configASSERT( xTaskCreateStatic( vEDFSchedulerTask,
                                     "edf",
                                     EDF_SCHEDULER_TASK_STACK_SIZE,
                                     NULL,
                                     EDF_SCHEDULER_TASK_PRIORITY,
                                     &( xSchedulerTaskStack[ 0 ] ),
                                     &( xSchedulerTaskBuffer ) ) != NULL );

    vTaskStartScheduler();

    for( ; ; )
    {
    }
}

#if ( configCHECK_FOR_STACK_OVERFLOW > 0 )

void vApplicationStackOverflowHook( TaskHandle_t xTask,
                                    char * pcTaskName )
{
    ( void ) xTask;
    ( void ) pcTaskName;
    ( void ) printf( "Stack overflow detected in task: %s\r\n", pcTaskName );

    taskDISABLE_INTERRUPTS();

    for( ; ; )
    {
    }
}

#endif /* if ( configCHECK_FOR_STACK_OVERFLOW > 0 ) */
