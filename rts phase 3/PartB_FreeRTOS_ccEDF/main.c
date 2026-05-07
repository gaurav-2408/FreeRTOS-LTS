#include "FreeRTOS.h"
#include "task.h"

#include <stdio.h>
#include <stdlib.h>

#include "ccedf_adt.h"
#include "ccedf_freertos.h"

#ifndef CCEDF_SIM_HORIZON_MS
    #define CCEDF_SIM_HORIZON_MS    0
#endif

static const char * prvFindReadableFile( const char * const * ppcPaths );

int main( int argc,
          char ** argv )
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
    static const char * const pcFrequencyPaths[] =
    {
        "frequencies.txt",
        "../frequencies.txt",
        "../PartA_Normal_ADT_ccEDF/frequencies.txt",
        NULL
    };
    const char * pcTaskInput;
    const char * pcActualInput;
    const char * pcFrequencies;
    const char * pcReportPath = "ccedf_report.txt";
    CcedfSystem_t * pxSystem;
    CcedfRunResult_t * pxResult;
    CcedfFreeRTOSRunConfig_t xRunConfig;
    double dHorizonMs;

    pcTaskInput = prvFindReadableFile( pcTaskInputPaths );
    pcActualInput = prvFindReadableFile( pcActualInputPaths );
    pcFrequencies = prvFindReadableFile( pcFrequencyPaths );

    if( ( pcTaskInput == NULL ) || ( pcActualInput == NULL ) )
    {
        ( void ) fprintf( stderr, "Unable to find input.txt or actual.txt for ccEDF.\n" );
        return 1;
    }

    pxSystem = ( CcedfSystem_t * ) calloc( 1U, sizeof( CcedfSystem_t ) );
    pxResult = ( CcedfRunResult_t * ) calloc( 1U, sizeof( CcedfRunResult_t ) );

    if( ( pxSystem == NULL ) || ( pxResult == NULL ) )
    {
        ( void ) fprintf( stderr, "Unable to allocate ccEDF runtime state.\n" );
        free( pxSystem );
        free( pxResult );
        return 1;
    }

    CcedfSystem_Init( pxSystem );

    if( CcedfSystem_LoadTasks( pxSystem, pcTaskInput ) == 0 )
    {
        ( void ) fprintf( stderr, "Unable to load task input file: %s\n", pcTaskInput );
        free( pxSystem );
        free( pxResult );
        return 1;
    }

    if( CcedfSystem_LoadActualExecutions( pxSystem, pcActualInput ) == 0 )
    {
        ( void ) fprintf( stderr, "Unable to load actual execution file: %s\n", pcActualInput );
        free( pxSystem );
        free( pxResult );
        return 1;
    }

    if( pcFrequencies != NULL )
    {
        if( CcedfSystem_LoadFrequencies( pxSystem, pcFrequencies ) == 0 )
        {
            ( void ) fprintf( stderr, "Unable to load frequency file: %s\n", pcFrequencies );
            free( pxSystem );
            free( pxResult );
            return 1;
        }
    }

    dHorizonMs = CcedfSystem_HyperperiodMs( pxSystem );

    if( argc > 1 )
    {
        double dRequestedHorizonMs = atof( argv[ 1 ] );

        if( dRequestedHorizonMs > 0.0 )
        {
            dHorizonMs = dRequestedHorizonMs;
        }
    }
    else if( CCEDF_SIM_HORIZON_MS > 0 )
    {
        dHorizonMs = ( double ) CCEDF_SIM_HORIZON_MS;
    }

    if( argc > 2 )
    {
        pcReportPath = argv[ 2 ];
    }

    if( dHorizonMs <= 0.0 )
    {
        ( void ) fprintf( stderr, "Invalid ccEDF release horizon.\n" );
        free( pxSystem );
        free( pxResult );
        return 1;
    }

    xRunConfig.pxSystem = pxSystem;
    xRunConfig.pxResult = pxResult;
    xRunConfig.dReleaseHorizonMs = dHorizonMs;
    xRunConfig.pcReportPath = pcReportPath;

    if( xCcedfFreeRTOSStart( &xRunConfig ) != pdPASS )
    {
        ( void ) fprintf( stderr, "Unable to start FreeRTOS ccEDF runtime.\n" );
        free( pxSystem );
        free( pxResult );
        return 1;
    }

    vTaskStartScheduler();

    ( void ) fprintf( stderr, "FreeRTOS scheduler exited unexpectedly.\n" );
    free( pxSystem );
    free( pxResult );
    return 1;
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

#if ( configCHECK_FOR_STACK_OVERFLOW > 0 )

void vApplicationStackOverflowHook( TaskHandle_t xTask,
                                    char * pcTaskName )
{
    ( void ) xTask;
    ( void ) fprintf( stderr, "Stack overflow detected in task: %s\n", pcTaskName );
    exit( 1 );
}

#endif /* if ( configCHECK_FOR_STACK_OVERFLOW > 0 ) */
