#include "ccedf_adt.h"

#include <stdio.h>
#include <stdlib.h>

int main( int argc,
          char ** argv )
{
    const char * task_file = "input.txt";
    const char * actual_file = "actual.txt";
    const char * output_file = "ccedf_report.txt";
    double release_horizon_ms;
    CcedfSystem_t * system;
    CcedfRunResult_t * result;
    FILE * out;

    if( argc > 1 )
    {
        task_file = argv[ 1 ];
    }

    if( argc > 2 )
    {
        actual_file = argv[ 2 ];
    }

    if( argc > 3 )
    {
        output_file = argv[ 3 ];
    }

    system = ( CcedfSystem_t * ) calloc( 1U, sizeof( CcedfSystem_t ) );
    result = ( CcedfRunResult_t * ) calloc( 1U, sizeof( CcedfRunResult_t ) );

    if( ( system == NULL ) || ( result == NULL ) )
    {
        fprintf( stderr, "Unable to allocate ccEDF simulator state.\n" );
        free( system );
        free( result );
        return 1;
    }

    CcedfSystem_Init( system );

    if( CcedfSystem_LoadTasks( system, task_file ) == 0 )
    {
        fprintf( stderr, "Unable to load task input file: %s\n", task_file );
        free( system );
        free( result );
        return 1;
    }

    if( CcedfSystem_LoadActualExecutions( system, actual_file ) == 0 )
    {
        fprintf( stderr, "Unable to load actual execution file: %s\n", actual_file );
        free( system );
        free( result );
        return 1;
    }

    release_horizon_ms = CcedfSystem_HyperperiodMs( system );

    if( argc > 4 )
    {
        double requested_horizon_ms = atof( argv[ 4 ] );

        if( requested_horizon_ms > 0.0 )
        {
            release_horizon_ms = requested_horizon_ms;
        }
    }

    if( release_horizon_ms <= 0.0 )
    {
        fprintf( stderr, "Invalid release horizon.\n" );
        free( system );
        free( result );
        return 1;
    }

    if( Ccedf_Run( system, release_horizon_ms, result ) == 0 )
    {
        fprintf( stderr, "ccEDF simulation failed.\n" );
        free( system );
        free( result );
        return 1;
    }

    out = fopen( output_file, "w" );

    if( out == NULL )
    {
        ( void ) remove( output_file );
        out = fopen( output_file, "w" );
    }

    if( out == NULL )
    {
        fprintf( stderr, "Unable to open report file: %s\n", output_file );
        free( system );
        free( result );
        return 1;
    }

    Ccedf_WriteReport( system, result, out );
    fclose( out );

    printf( "ccEDF report written to %s\n", output_file );

    free( system );
    free( result );

    return 0;
}
