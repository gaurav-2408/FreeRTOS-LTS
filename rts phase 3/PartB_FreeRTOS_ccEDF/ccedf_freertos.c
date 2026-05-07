#include "ccedf_freertos.h"

#include "task.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CCEDF_SIM_TASK_STACK_SIZE    ( configMINIMAL_STACK_SIZE * 4U )
#define CCEDF_SIM_TASK_PRIORITY      ( configMAX_PRIORITIES - 1U )

typedef struct CcedfRuntimeConfig
{
    CcedfFreeRTOSRunConfig_t xRunConfig;
} CcedfRuntimeConfig_t;

static CcedfRuntimeConfig_t xRuntimeConfig;
static StaticTask_t xSimulationTaskBuffer;
static StackType_t xSimulationTaskStack[ CCEDF_SIM_TASK_STACK_SIZE ];

static void prvCcedfSimulationTask( void * pvParameters );
static FILE * prvOpenReportFile( const char * pcReportPath );

BaseType_t xCcedfFreeRTOSStart( const CcedfFreeRTOSRunConfig_t * pxConfig )
{
    if( ( pxConfig == NULL ) ||
        ( pxConfig->pxSystem == NULL ) ||
        ( pxConfig->pxResult == NULL ) ||
        ( pxConfig->pcReportPath == NULL ) ||
        ( pxConfig->dReleaseHorizonMs <= 0.0 ) )
    {
        return pdFAIL;
    }

    memset( &xRuntimeConfig, 0, sizeof( xRuntimeConfig ) );
    xRuntimeConfig.xRunConfig = *pxConfig;

    if( xTaskCreateStatic( prvCcedfSimulationTask,
                           "ccedf-sim",
                           CCEDF_SIM_TASK_STACK_SIZE,
                           &xRuntimeConfig,
                           CCEDF_SIM_TASK_PRIORITY,
                           &( xSimulationTaskStack[ 0 ] ),
                           &( xSimulationTaskBuffer ) ) == NULL )
    {
        return pdFAIL;
    }

    return pdPASS;
}

static void prvCcedfSimulationTask( void * pvParameters )
{
    const CcedfRuntimeConfig_t * pxRuntime = ( const CcedfRuntimeConfig_t * ) pvParameters;
    const CcedfFreeRTOSRunConfig_t * pxRunConfig;
    FILE * pxReport;

    configASSERT( pxRuntime != NULL );
    pxRunConfig = &( pxRuntime->xRunConfig );

    if( Ccedf_Run( pxRunConfig->pxSystem,
                   pxRunConfig->dReleaseHorizonMs,
                   pxRunConfig->pxResult ) == 0 )
    {
        ( void ) fprintf( stderr, "ccEDF simulation failed.\n" );
        exit( 1 );
    }

    pxReport = prvOpenReportFile( pxRunConfig->pcReportPath );

    if( pxReport == NULL )
    {
        ( void ) fprintf( stderr, "Unable to open report file: %s\n", pxRunConfig->pcReportPath );
        exit( 1 );
    }

    Ccedf_WriteReport( pxRunConfig->pxSystem, pxRunConfig->pxResult, pxReport );
    fclose( pxReport );

    ( void ) printf( "ccEDF report written to %s\n", pxRunConfig->pcReportPath );
    ( void ) fflush( stdout );
    exit( 0 );
}

static FILE * prvOpenReportFile( const char * pcReportPath )
{
    int iAttempt;

    for( iAttempt = 0; iAttempt < 5; iAttempt++ )
    {
        FILE * pxReport = fopen( pcReportPath, "w" );

        if( pxReport != NULL )
        {
            return pxReport;
        }

        ( void ) remove( pcReportPath );
        vTaskDelay( pdMS_TO_TICKS( 1U ) );
    }

    return NULL;
}
