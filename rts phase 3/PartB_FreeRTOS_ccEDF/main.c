#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ccedf_scheduler.h"

typedef struct CcedfWorkerContext
{
    CcedfTaskDefinition_t * pxTaskDefinition;
    UBaseType_t uxInvocation;
} CcedfWorkerContext_t;

static void prvWorkerTask( void * pvParameters );
static void prvReleaseManagerTask( void * pvParameters );
static void prvCreateWorkerTask( CcedfWorkerContext_t * pxContext,
                                 StaticTask_t * pxTaskBuffer,
                                 StackType_t * pxStackBuffer );
static BaseType_t prvLoadTaskSet( CcedfTaskDefinition_t * pxTasks,
                                  UBaseType_t * puxTaskCount );
static BaseType_t prvLoadActualExecutions( CcedfTaskDefinition_t * pxTasks,
                                           UBaseType_t uxTaskCount );
static void prvLoadPdfExampleDefaults( CcedfTaskDefinition_t * pxTasks,
                                       UBaseType_t * puxTaskCount );
static uint32_t prvActualForInvocation( const CcedfTaskDefinition_t * pxTask,
                                        UBaseType_t uxInvocation );
static void prvExecuteCyclesAtSelectedFrequency( uint32_t ulActualMsAtMaxFrequency );
static void prvFrequencyChanged( const CcedfFrequencyDecision_t * pxDecision );
static void prvPrintTaskSet( const CcedfTaskDefinition_t * pxTasks,
                             UBaseType_t uxTaskCount );
static FILE * prvOpenFirstExistingFile( const char * const * ppcPaths,
                                        const char ** ppcOpenedPath );
static uint32_t prvRoundedMs( double xValue );
static const char * prvFrequencyReasonText( CcedfFrequencyReason_t xReason );
static void prvLockPrint( void );
static void prvUnlockPrint( void );

static CcedfTaskDefinition_t xTaskDefinitions[ CCEDF_MAX_TASKS ];
static CcedfWorkerContext_t xWorkerContexts[ CCEDF_MAX_TASKS ];
static StaticTask_t xWorkerTaskBuffers[ CCEDF_MAX_TASKS ];
static StackType_t xWorkerTaskStacks[ CCEDF_MAX_TASKS ][ CCEDF_WORKER_TASK_STACK_SIZE ];
static StaticTask_t xSchedulerTaskBuffer;
static StackType_t xSchedulerTaskStack[ CCEDF_SCHEDULER_TASK_STACK_SIZE ];
static StaticTask_t xReleaseTaskBuffer;
static StackType_t xReleaseTaskStack[ CCEDF_RELEASE_TASK_STACK_SIZE ];
static StaticSemaphore_t xPrintMutexBuffer;
static SemaphoreHandle_t xPrintMutex = NULL;
static UBaseType_t uxLoadedTaskCount = 0U;

int main( void )
{
    UBaseType_t uxIndex;

    xPrintMutex = xSemaphoreCreateMutexStatic( &xPrintMutexBuffer );
    configASSERT( xPrintMutex != NULL );

    if( prvLoadTaskSet( &( xTaskDefinitions[ 0 ] ), &uxLoadedTaskCount ) == pdFALSE )
    {
        prvLoadPdfExampleDefaults( &( xTaskDefinitions[ 0 ] ), &uxLoadedTaskCount );
    }
    else
    {
        ( void ) prvLoadActualExecutions( &( xTaskDefinitions[ 0 ] ),
                                          uxLoadedTaskCount );
    }

    prvPrintTaskSet( &( xTaskDefinitions[ 0 ] ), uxLoadedTaskCount );

    configASSERT( xCCEDFInit( &( xTaskDefinitions[ 0 ] ),
                              uxLoadedTaskCount,
                              prvFrequencyChanged ) == pdPASS );

    for( uxIndex = 0U; uxIndex < uxLoadedTaskCount; uxIndex++ )
    {
        xWorkerContexts[ uxIndex ].pxTaskDefinition = &( xTaskDefinitions[ uxIndex ] );
        xWorkerContexts[ uxIndex ].uxInvocation = 0U;
        prvCreateWorkerTask( &( xWorkerContexts[ uxIndex ] ),
                             &( xWorkerTaskBuffers[ uxIndex ] ),
                             &( xWorkerTaskStacks[ uxIndex ][ 0 ] ) );
    }

    configASSERT( xTaskCreateStatic( vCCEDFSchedulerTask,
                                     "ccedf-sched",
                                     CCEDF_SCHEDULER_TASK_STACK_SIZE,
                                     NULL,
                                     CCEDF_SCHEDULER_TASK_PRIORITY,
                                     &( xSchedulerTaskStack[ 0 ] ),
                                     &( xSchedulerTaskBuffer ) ) != NULL );

    configASSERT( xTaskCreateStatic( prvReleaseManagerTask,
                                     "ccedf-rel",
                                     CCEDF_RELEASE_TASK_STACK_SIZE,
                                     NULL,
                                     CCEDF_RELEASE_TASK_PRIORITY,
                                     &( xReleaseTaskStack[ 0 ] ),
                                     &( xReleaseTaskBuffer ) ) != NULL );

    vTaskStartScheduler();

#if ( CCEDF_DEMO_MAX_RELEASES > 0 )
    return 0;
#endif

    for( ; ; )
    {
    }
}

static void prvWorkerTask( void * pvParameters )
{
    CcedfWorkerContext_t * pxContext = ( CcedfWorkerContext_t * ) pvParameters;
    CcedfTaskDefinition_t * pxTask;

    configASSERT( pxContext != NULL );
    pxTask = pxContext->pxTaskDefinition;
    configASSERT( pxTask != NULL );

    for( ; ; )
    {
        uint32_t ulActualMs;
        TickType_t xDeadline;
        TickType_t xFinishedAt;

        ( void ) ulTaskNotifyTake( pdFALSE, portMAX_DELAY );

        pxContext->uxInvocation++;
        ulActualMs = prvActualForInvocation( pxTask, pxContext->uxInvocation );
        xDeadline = xCCEDFGetTaskDeadline( pxTask->uxTaskIndex );

        prvLockPrint();
        ( void ) printf( "[tick=%8llu] T%lu J%lu start actual=%lu ms deadline=%llu f=%.2f\r\n",
                         ( unsigned long long ) xTaskGetTickCount(),
                         ( unsigned long ) pxTask->uxTaskIndex + 1UL,
                         ( unsigned long ) pxContext->uxInvocation,
                         ( unsigned long ) ulActualMs,
                         ( unsigned long long ) xDeadline,
                         ( double ) ulCCEDFGetCurrentFrequencyPpm() / 1000000.0 );
        ( void ) fflush( stdout );
        prvUnlockPrint();

        prvExecuteCyclesAtSelectedFrequency( ulActualMs );

        vCCEDFTaskCompleted( pxTask->uxTaskIndex, ulActualMs );
        taskYIELD();

        xFinishedAt = xTaskGetTickCount();

        prvLockPrint();
        ( void ) printf( "[tick=%8llu] T%lu J%lu done  %s\r\n",
                         ( unsigned long long ) xFinishedAt,
                         ( unsigned long ) pxTask->uxTaskIndex + 1UL,
                         ( unsigned long ) pxContext->uxInvocation,
                         ( xFinishedAt > xDeadline ) ? "deadline-miss" : "deadline-ok" );
        ( void ) fflush( stdout );
        prvUnlockPrint();
    }
}

static void prvReleaseManagerTask( void * pvParameters )
{
    TickType_t xNextRelease[ CCEDF_MAX_TASKS ];
    UBaseType_t uxIndex;
#if ( CCEDF_DEMO_MAX_RELEASES > 0 )
    UBaseType_t uxTotalReleases = 0U;
#endif

    ( void ) pvParameters;

    for( uxIndex = 0U; uxIndex < uxLoadedTaskCount; uxIndex++ )
    {
        xNextRelease[ uxIndex ] =
            pdMS_TO_TICKS( xTaskDefinitions[ uxIndex ].ulPhaseMs );
    }

    for( ; ; )
    {
        BaseType_t xReleased[ CCEDF_MAX_TASKS ];
        TickType_t xNow = xTaskGetTickCount();
        TickType_t xNextWake = portMAX_DELAY;

        for( uxIndex = 0U; uxIndex < uxLoadedTaskCount; uxIndex++ )
        {
            xReleased[ uxIndex ] = pdFALSE;
        }

        for( uxIndex = 0U; uxIndex < uxLoadedTaskCount; uxIndex++ )
        {
            if( xNow >= xNextRelease[ uxIndex ] )
            {
                TickType_t xPeriodTicks =
                    pdMS_TO_TICKS( xTaskDefinitions[ uxIndex ].ulPeriodMs );

                if( xPeriodTicks == 0U )
                {
                    xPeriodTicks = 1U;
                }

                vCCEDFTaskReleased( uxIndex );
                xReleased[ uxIndex ] = pdTRUE;
                xNextRelease[ uxIndex ] += xPeriodTicks;

#if ( CCEDF_DEMO_MAX_RELEASES > 0 )
                uxTotalReleases++;
#endif
            }
        }

        for( uxIndex = 0U; uxIndex < uxLoadedTaskCount; uxIndex++ )
        {
            if( xReleased[ uxIndex ] == pdTRUE )
            {
                xTaskNotifyGive( xTaskDefinitions[ uxIndex ].xTaskHandle );
            }

            if( xNextRelease[ uxIndex ] < xNextWake )
            {
                xNextWake = xNextRelease[ uxIndex ];
            }
        }

#if ( CCEDF_DEMO_MAX_RELEASES > 0 )
        if( uxTotalReleases >= ( UBaseType_t ) CCEDF_DEMO_MAX_RELEASES )
        {
            vTaskDelay( pdMS_TO_TICKS( 25U ) );
            prvLockPrint();
            ( void ) printf( "ccEDF demo reached %lu releases; ending scheduler.\r\n",
                             ( unsigned long ) uxTotalReleases );
            ( void ) fflush( stdout );
            prvUnlockPrint();
            exit( 0 );
        }
#endif

        xNow = xTaskGetTickCount();

        if( xNextWake > xNow )
        {
            vTaskDelay( xNextWake - xNow );
        }
        else
        {
            taskYIELD();
        }
    }
}

static void prvCreateWorkerTask( CcedfWorkerContext_t * pxContext,
                                 StaticTask_t * pxTaskBuffer,
                                 StackType_t * pxStackBuffer )
{
    configASSERT( pxContext != NULL );
    configASSERT( pxTaskBuffer != NULL );
    configASSERT( pxStackBuffer != NULL );

    pxContext->pxTaskDefinition->xTaskHandle =
        xTaskCreateStatic( prvWorkerTask,
                           pxContext->pxTaskDefinition->pcTaskName,
                           CCEDF_WORKER_TASK_STACK_SIZE,
                           pxContext,
                           pxContext->pxTaskDefinition->uxBasePriority,
                           pxStackBuffer,
                           pxTaskBuffer );

    configASSERT( pxContext->pxTaskDefinition->xTaskHandle != NULL );
}

static BaseType_t prvLoadTaskSet( CcedfTaskDefinition_t * pxTasks,
                                  UBaseType_t * puxTaskCount )
{
    static const char * const pcInputPaths[] =
    {
        "input.txt",
        "../input.txt",
        "../PartA_Normal_ADT_ccEDF/input.txt",
        "../../PartA_Normal_ADT_ccEDF/input.txt",
        NULL
    };
    const char * pcOpenedPath = NULL;
    FILE * fp = prvOpenFirstExistingFile( pcInputPaths, &pcOpenedPath );
    unsigned int uiTaskCount;
    unsigned int uiIndex;

    ( void ) pcOpenedPath;

    if( fp == NULL )
    {
        return pdFALSE;
    }

    if( ( fscanf( fp, "%u", &uiTaskCount ) != 1 ) ||
        ( uiTaskCount == 0U ) ||
        ( uiTaskCount > CCEDF_MAX_TASKS ) )
    {
        fclose( fp );
        return pdFALSE;
    }

    *puxTaskCount = ( UBaseType_t ) uiTaskCount;

    for( uiIndex = 0U; uiIndex < uiTaskCount; uiIndex++ )
    {
        double dPhase;
        double dPeriod;
        double dWcet;
        double dDeadline;
        CcedfTaskDefinition_t * pxTask = &( pxTasks[ uiIndex ] );

        if( fscanf( fp,
                    "%lf %lf %lf %lf",
                    &dPhase,
                    &dPeriod,
                    &dWcet,
                    &dDeadline ) != 4 )
        {
            fclose( fp );
            return pdFALSE;
        }

        ( void ) snprintf( pxTask->pcTaskName,
                           sizeof( pxTask->pcTaskName ),
                           "T%u",
                           uiIndex + 1U );
        pxTask->ulPhaseMs = prvRoundedMs( dPhase );
        pxTask->ulPeriodMs = prvRoundedMs( dPeriod );
        pxTask->ulWcetMs = prvRoundedMs( dWcet );
        pxTask->ulRelativeDeadlineMs = prvRoundedMs( dDeadline );
        pxTask->uxActualCount = 0U;
        pxTask->uxBasePriority = CCEDF_WORKER_BASE_PRIORITY;
        pxTask->uxTaskIndex = ( UBaseType_t ) uiIndex;
        pxTask->xTaskHandle = NULL;
    }

    fclose( fp );

    return pdTRUE;
}

static BaseType_t prvLoadActualExecutions( CcedfTaskDefinition_t * pxTasks,
                                           UBaseType_t uxTaskCount )
{
    static const char * const pcActualPaths[] =
    {
        "actual.txt",
        "../actual.txt",
        "../PartA_Normal_ADT_ccEDF/actual.txt",
        "../../PartA_Normal_ADT_ccEDF/actual.txt",
        NULL
    };
    const char * pcOpenedPath = NULL;
    FILE * fp = prvOpenFirstExistingFile( pcActualPaths, &pcOpenedPath );
    char cLine[ 1024 ];
    UBaseType_t uxIndex;

    ( void ) pcOpenedPath;

    if( fp == NULL )
    {
        return pdFALSE;
    }

    for( uxIndex = 0U; uxIndex < uxTaskCount; uxIndex++ )
    {
        char * pcCursor;
        char * pcEnd;

        pxTasks[ uxIndex ].uxActualCount = 0U;

        if( fgets( cLine, sizeof( cLine ), fp ) == NULL )
        {
            break;
        }

        pcCursor = cLine;

        while( pxTasks[ uxIndex ].uxActualCount < CCEDF_MAX_JOBS_PER_TASK )
        {
            double dActual = strtod( pcCursor, &pcEnd );

            if( pcCursor == pcEnd )
            {
                break;
            }

            pxTasks[ uxIndex ].ulActualMs[ pxTasks[ uxIndex ].uxActualCount ] =
                prvRoundedMs( dActual );
            pxTasks[ uxIndex ].uxActualCount++;
            pcCursor = pcEnd;
        }
    }

    fclose( fp );

    return pdTRUE;
}

static void prvLoadPdfExampleDefaults( CcedfTaskDefinition_t * pxTasks,
                                       UBaseType_t * puxTaskCount )
{
    static const uint32_t ulTaskRows[ 3 ][ 4 ] =
    {
        { 0U, 8U, 3U, 8U },
        { 0U, 10U, 3U, 10U },
        { 0U, 14U, 1U, 14U }
    };
    static const uint32_t ulActualRows[ 3 ][ 2 ] =
    {
        { 2U, 1U },
        { 1U, 1U },
        { 1U, 1U }
    };
    UBaseType_t uxIndex;
    UBaseType_t uxActualIndex;

    *puxTaskCount = 3U;

    for( uxIndex = 0U; uxIndex < *puxTaskCount; uxIndex++ )
    {
        CcedfTaskDefinition_t * pxTask = &( pxTasks[ uxIndex ] );

        ( void ) snprintf( pxTask->pcTaskName,
                           sizeof( pxTask->pcTaskName ),
                           "T%lu",
                           ( unsigned long ) uxIndex + 1UL );
        pxTask->ulPhaseMs = ulTaskRows[ uxIndex ][ 0 ];
        pxTask->ulPeriodMs = ulTaskRows[ uxIndex ][ 1 ];
        pxTask->ulWcetMs = ulTaskRows[ uxIndex ][ 2 ];
        pxTask->ulRelativeDeadlineMs = ulTaskRows[ uxIndex ][ 3 ];
        pxTask->uxActualCount = 2U;
        pxTask->uxBasePriority = CCEDF_WORKER_BASE_PRIORITY;
        pxTask->uxTaskIndex = uxIndex;
        pxTask->xTaskHandle = NULL;

        for( uxActualIndex = 0U; uxActualIndex < 2U; uxActualIndex++ )
        {
            pxTask->ulActualMs[ uxActualIndex ] =
                ulActualRows[ uxIndex ][ uxActualIndex ];
        }
    }
}

static uint32_t prvActualForInvocation( const CcedfTaskDefinition_t * pxTask,
                                        UBaseType_t uxInvocation )
{
    UBaseType_t uxActualIndex;

    if( uxInvocation == 0U )
    {
        return pxTask->ulWcetMs;
    }

    uxActualIndex = uxInvocation - 1U;

    if( uxActualIndex < pxTask->uxActualCount )
    {
        return pxTask->ulActualMs[ uxActualIndex ];
    }

    return pxTask->ulWcetMs;
}

static void prvExecuteCyclesAtSelectedFrequency( uint32_t ulActualMsAtMaxFrequency )
{
    uint64_t ullRemainingWork;
    TickType_t xLastTick;

    if( ulActualMsAtMaxFrequency == 0U )
    {
        return;
    }

    ullRemainingWork = ( uint64_t ) ulActualMsAtMaxFrequency * 1000000ULL;
    xLastTick = xTaskGetTickCount();

    while( ullRemainingWork > 0ULL )
    {
        TickType_t xNow = xTaskGetTickCount();

        if( xNow != xLastTick )
        {
            TickType_t xElapsedTicks = xNow - xLastTick;
            uint64_t ullCompletedWork =
                ( ( uint64_t ) ulCCEDFGetCurrentFrequencyPpm() *
                  ( uint64_t ) xElapsedTicks *
                  1000ULL ) / ( uint64_t ) configTICK_RATE_HZ;

            if( ullCompletedWork >= ullRemainingWork )
            {
                break;
            }

            ullRemainingWork -= ullCompletedWork;
            xLastTick = xNow;
        }
        else
        {
            taskYIELD();
        }
    }
}

static void prvFrequencyChanged( const CcedfFrequencyDecision_t * pxDecision )
{
    configASSERT( pxDecision != NULL );

    prvLockPrint();

    if( pxDecision->xReason == CCEDF_FREQUENCY_INITIAL )
    {
        ( void ) printf( "[tick=%8llu] %-10s sumU=%.3f -> f=%.2f\r\n",
                         ( unsigned long long ) pxDecision->xTick,
                         prvFrequencyReasonText( pxDecision->xReason ),
                         ( double ) pxDecision->ulUtilizationPpm / 1000000.0,
                         ( double ) pxDecision->ulFrequencyPpm / 1000000.0 );
    }
    else
    {
        ( void ) printf( "[tick=%8llu] %-10s T%lu J%lu sumU=%.3f -> f=%.2f\r\n",
                         ( unsigned long long ) pxDecision->xTick,
                         prvFrequencyReasonText( pxDecision->xReason ),
                         ( unsigned long ) pxDecision->uxTaskIndex + 1UL,
                         ( unsigned long ) pxDecision->ulJobNumber,
                         ( double ) pxDecision->ulUtilizationPpm / 1000000.0,
                         ( double ) pxDecision->ulFrequencyPpm / 1000000.0 );
    }

    ( void ) fflush( stdout );
    prvUnlockPrint();
}

static void prvPrintTaskSet( const CcedfTaskDefinition_t * pxTasks,
                             UBaseType_t uxTaskCount )
{
    UBaseType_t uxIndex;

    ( void ) printf( "FreeRTOS ccEDF demo starting\r\n" );
    ( void ) printf( "Input format matches phase 3 Part A: phase period wcet deadline\r\n" );

    for( uxIndex = 0U; uxIndex < uxTaskCount; uxIndex++ )
    {
        ( void ) printf( "T%lu: phase=%lu period=%lu wcet=%lu deadline=%lu\r\n",
                         ( unsigned long ) uxIndex + 1UL,
                         ( unsigned long ) pxTasks[ uxIndex ].ulPhaseMs,
                         ( unsigned long ) pxTasks[ uxIndex ].ulPeriodMs,
                         ( unsigned long ) pxTasks[ uxIndex ].ulWcetMs,
                         ( unsigned long ) pxTasks[ uxIndex ].ulRelativeDeadlineMs );
    }

    ( void ) fflush( stdout );
}

static FILE * prvOpenFirstExistingFile( const char * const * ppcPaths,
                                        const char ** ppcOpenedPath )
{
    UBaseType_t uxIndex = 0U;

    while( ppcPaths[ uxIndex ] != NULL )
    {
        FILE * fp = fopen( ppcPaths[ uxIndex ], "r" );

        if( fp != NULL )
        {
            if( ppcOpenedPath != NULL )
            {
                *ppcOpenedPath = ppcPaths[ uxIndex ];
            }

            return fp;
        }

        uxIndex++;
    }

    return NULL;
}

static uint32_t prvRoundedMs( double xValue )
{
    if( xValue <= 0.0 )
    {
        return 0U;
    }

    return ( uint32_t ) ( xValue + 0.5 );
}

static const char * prvFrequencyReasonText( CcedfFrequencyReason_t xReason )
{
    switch( xReason )
    {
        case CCEDF_FREQUENCY_RELEASE:
            return "release";

        case CCEDF_FREQUENCY_COMPLETION:
            return "completion";

        case CCEDF_FREQUENCY_INITIAL:
        default:
            return "initial";
    }
}

static void prvLockPrint( void )
{
    if( ( xPrintMutex != NULL ) &&
        ( xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED ) )
    {
        ( void ) xSemaphoreTake( xPrintMutex, portMAX_DELAY );
    }
}

static void prvUnlockPrint( void )
{
    if( ( xPrintMutex != NULL ) &&
        ( xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED ) )
    {
        ( void ) xSemaphoreGive( xPrintMutex );
    }
}

#if ( configCHECK_FOR_STACK_OVERFLOW > 0 )

void vApplicationStackOverflowHook( TaskHandle_t xTask,
                                    char * pcTaskName )
{
    ( void ) xTask;
    ( void ) printf( "Stack overflow detected in task: %s\r\n", pcTaskName );

    taskDISABLE_INTERRUPTS();

    for( ; ; )
    {
    }
}

#endif /* if ( configCHECK_FOR_STACK_OVERFLOW > 0 ) */
