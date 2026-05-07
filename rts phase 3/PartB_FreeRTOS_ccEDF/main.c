#include "FreeRTOS.h"
#include "task.h"

#include <stdio.h>
#include <stdlib.h>

#include "ccedf_adt.h"

#ifndef CCEDF_SIM_HORIZON_MS
    #define CCEDF_SIM_HORIZON_MS    0
#endif

#define CCEDF_SIM_TASK_STACK_SIZE    ( configMINIMAL_STACK_SIZE * 4U )
#define CCEDF_SIM_TASK_PRIORITY      ( configMAX_PRIORITIES - 1U )

static void prvCcedfSimulationTask( void * pvParameters );
static const char * prvFindReadableFile( const char * const * ppcPaths );
static FILE * prvOpenReportFile( const char * pcReportPath );

static StaticTask_t xSimulationTaskBuffer;
static StackType_t xSimulationTaskStack[ CCEDF_SIM_TASK_STACK_SIZE ];

int main( void )
{
    configASSERT( xTaskCreateStatic( prvCcedfSimulationTask,
                                     "ccedf-sim",
                                     CCEDF_SIM_TASK_STACK_SIZE,
                                     NULL,
                                     CCEDF_SIM_TASK_PRIORITY,
                                     &( xSimulationTaskStack[ 0 ] ),
                                     &( xSimulationTaskBuffer ) ) != NULL );

    vTaskStartScheduler();

    for( ; ; )
    {
    }
}

static void prvCcedfSimulationTask( void * pvParameters )
{
    static const char * const pcTaskInputPaths[] =
    {
        "input.txt",
        "../input.txt",
        "../PartA_Normal_ADT_ccEDF/input.txt",
        NULL
    };
    static const char * const pcActualInputPaths[] =
    {
        "actual.txt",
        "../actual.txt",
        "../PartA_Normal_ADT_ccEDF/actual.txt",
        NULL
    };
    const char * pcTaskInput;
    const char * pcActualInput;
    CcedfSystem_t * pxSystem;
    CcedfRunResult_t * pxResult;
    FILE * pxReport;
    double dHorizonMs;

    ( void ) pvParameters;

    pcTaskInput = prvFindReadableFile( pcTaskInputPaths );
    pcActualInput = prvFindReadableFile( pcActualInputPaths );

    if( ( pcTaskInput == NULL ) || ( pcActualInput == NULL ) )
    {
        ( void ) fprintf( stderr, "Unable to find input.txt or actual.txt for ccEDF.\n" );
        exit( 1 );
    }

    pxSystem = ( CcedfSystem_t * ) calloc( 1U, sizeof( CcedfSystem_t ) );
    pxResult = ( CcedfRunResult_t * ) calloc( 1U, sizeof( CcedfRunResult_t ) );

    if( ( pxSystem == NULL ) || ( pxResult == NULL ) )
    {
        ( void ) fprintf( stderr, "Unable to allocate ccEDF simulation state.\n" );
        free( pxSystem );
        free( pxResult );
        exit( 1 );
    }

    CcedfSystem_Init( pxSystem );

    if( CcedfSystem_LoadTasks( pxSystem, pcTaskInput ) == 0 )
    {
        ( void ) fprintf( stderr, "Unable to load task input file: %s\n", pcTaskInput );
        free( pxSystem );
        free( pxResult );
        exit( 1 );
    }

    if( CcedfSystem_LoadActualExecutions( pxSystem, pcActualInput ) == 0 )
    {
        ( void ) fprintf( stderr, "Unable to load actual execution file: %s\n", pcActualInput );
        free( pxSystem );
        free( pxResult );
        exit( 1 );
    }

    if( CCEDF_SIM_HORIZON_MS > 0 )
    {
        dHorizonMs = ( double ) CCEDF_SIM_HORIZON_MS;
    }
    else
    {
        dHorizonMs = CcedfSystem_HyperperiodMs( pxSystem );
    }

    if( Ccedf_Run( pxSystem, dHorizonMs, pxResult ) == 0 )
    {
        ( void ) fprintf( stderr, "ccEDF simulation failed.\n" );
        free( pxSystem );
        free( pxResult );
        exit( 1 );
    }

    pxReport = prvOpenReportFile( "ccedf_report.txt" );

    if( pxReport == NULL )
    {
        ( void ) fprintf( stderr, "Unable to open report file: ccedf_report.txt\n" );
        free( pxSystem );
        free( pxResult );
        exit( 1 );
    }

    Ccedf_WriteReport( pxSystem, pxResult, pxReport );
    fclose( pxReport );

    ( void ) printf( "ccEDF report written to ccedf_report.txt\n" );
    ( void ) fflush( stdout );

    free( pxSystem );
    free( pxResult );
    exit( 0 );
}

static const char * prvFindReadableFile( const char * const * ppcPaths )
{
    size_t xIndex = 0U;

    while( ppcPaths[ xIndex ] != NULL )
    {
        FILE * pxFile = fopen( ppcPaths[ xIndex ], "r" );

        if( pxFile != NULL )
        {
            fclose( pxFile );
            return ppcPaths[ xIndex ];
        }

        xIndex++;
    }

    return NULL;
}

static FILE * prvOpenReportFile( const char * pcReportPath )
{
    int iAttempt;

    for( iAttempt = 0; iAttempt < 5; iAttempt++ )
    {
        FILE * pxReport;

        pxReport = fopen( pcReportPath, "w" );

        if( pxReport != NULL )
        {
            return pxReport;
        }

        ( void ) remove( pcReportPath );
        vTaskDelay( pdMS_TO_TICKS( 1U ) );
    }

    return NULL;
}

#if ( configCHECK_FOR_STACK_OVERFLOW > 0 )

void vApplicationStackOverflowHook( TaskHandle_t xTask,
                                    char * pcTaskName )
{
    ( void ) xTask;
    ( void ) fprintf( stderr, "Stack overflow detected in task: %s\n", pcTaskName );
    exit( 1 );
}

#endif /* if ( configCHECK_FOR_STACK_OVERFLOW > 0 ) */
