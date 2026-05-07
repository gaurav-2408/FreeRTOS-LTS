#include "ccedf_adt.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

#define CCEDF_EPSILON    0.000001
#define CCEDF_INFINITY   1000000000000.0

#ifndef CCEDF_MAX_POWER_WATTS
    #define CCEDF_MAX_POWER_WATTS     1.0
#endif

#ifndef CCEDF_IDLE_POWER_WATTS
    #define CCEDF_IDLE_POWER_WATTS    0.0
#endif

typedef struct CcedfJob
{
    unsigned int task_index;
    unsigned int job_id;
    double arrival_ms;
    double abs_deadline_ms;
    double remaining_work_ms;
    double actual_work_ms;
    struct CcedfJob * next;
} CcedfJob_t;

typedef struct CcedfReadyQueue
{
    CcedfJob_t * head;
} CcedfReadyQueue_t;

typedef struct CcedfRuntimeTask
{
    double next_release_ms;
    double utilization;
    unsigned int next_job_id;
} CcedfRuntimeTask_t;

static void prvReadyQueueInsert( CcedfReadyQueue_t * queue,
                                 CcedfJob_t * job );
static CcedfJob_t * prvReadyQueuePop( CcedfReadyQueue_t * queue );
static void prvReadyQueueFree( CcedfReadyQueue_t * queue );
static int prvJobIsEarlier( const CcedfJob_t * left,
                            const CcedfJob_t * right );
static double prvSelectFrequency( const CcedfSystem_t * system,
                                  const CcedfRuntimeTask_t * runtime,
                                  CcedfRunResult_t * result,
                                  double now_ms,
                                  const char * reason,
                                  unsigned int task_id,
                                  unsigned int job_id );
static int prvReleaseJobsAtTime( const CcedfSystem_t * system,
                                 CcedfRuntimeTask_t * runtime,
                                 CcedfReadyQueue_t * queue,
                                 CcedfRunResult_t * result,
                                 double now_ms,
                                 double release_horizon_ms,
                                 double * current_frequency );
static double prvFindNextRelease( const CcedfSystem_t * system,
                                  const CcedfRuntimeTask_t * runtime,
                                  double release_horizon_ms );
static void prvAppendExecutionLog( CcedfRunResult_t * result,
                                   double start_ms,
                                   double end_ms,
                                   unsigned int task_id,
                                   unsigned int job_id,
                                   double frequency );
static double prvActualExecutionForJob( const CcedfTask_t * task,
                                        unsigned int job_id );
static long long prvGcd( long long a,
                         long long b );
static long long prvLcm( long long a,
                         long long b );

void CcedfSystem_Init( CcedfSystem_t * system )
{
    if( system == NULL )
    {
        return;
    }

    memset( system, 0, sizeof( *system ) );

    system->frequencies[ 0 ] = 0.50;
    system->frequencies[ 1 ] = 0.75;
    system->frequencies[ 2 ] = 1.00;
    system->frequency_count = 3;
}

int CcedfSystem_LoadTasks( CcedfSystem_t * system,
                           const char * task_file )
{
    FILE * fp;
    unsigned int count;
    unsigned int index;

    if( ( system == NULL ) || ( task_file == NULL ) )
    {
        return 0;
    }

    fp = fopen( task_file, "r" );

    if( fp == NULL )
    {
        return 0;
    }

    if( ( fscanf( fp, "%u", &count ) != 1 ) || ( count > CCEDF_MAX_TASKS ) )
    {
        fclose( fp );
        return 0;
    }

    system->task_count = count;

    for( index = 0; index < count; index++ )
    {
        CcedfTask_t * task = &( system->tasks[ index ] );

        if( fscanf( fp,
                    "%lf %lf %lf %lf",
                    &( task->phase_ms ),
                    &( task->period_ms ),
                    &( task->wcet_ms ),
                    &( task->deadline_ms ) ) != 4 )
        {
            fclose( fp );
            return 0;
        }

        task->actual_count = 0;
    }

    fclose( fp );

    return 1;
}

int CcedfSystem_LoadActualExecutions( CcedfSystem_t * system,
                                      const char * actual_file )
{
    FILE * fp;
    char line[ 8192 ];
    size_t task_index;

    if( ( system == NULL ) || ( actual_file == NULL ) )
    {
        return 0;
    }

    fp = fopen( actual_file, "r" );

    if( fp == NULL )
    {
        return 0;
    }

    for( task_index = 0; task_index < system->task_count; task_index++ )
    {
        char * cursor;
        char * end;
        CcedfTask_t * task = &( system->tasks[ task_index ] );

        task->actual_count = 0;

        if( fgets( line, sizeof( line ), fp ) == NULL )
        {
            break;
        }

        cursor = line;

        while( task->actual_count < CCEDF_MAX_JOBS_PER_TASK )
        {
            double value = strtod( cursor, &end );

            if( cursor == end )
            {
                break;
            }

            task->actual_ms[ task->actual_count ] = value;
            task->actual_count++;
            cursor = end;
        }
    }

    fclose( fp );

    return 1;
}

int CcedfSystem_LoadFrequencies( CcedfSystem_t * system,
                                 const char * frequency_file )
{
    FILE * fp;
    char line[ 1024 ];
    char * cursor;
    char * end;
    double parsed[ CCEDF_MAX_FREQUENCIES ];
    size_t count = 0U;
    size_t index;

    if( ( system == NULL ) || ( frequency_file == NULL ) )
    {
        return 0;
    }

    fp = fopen( frequency_file, "r" );

    if( fp == NULL )
    {
        return 0;
    }

    line[ 0 ] = '\0';

    while( ( count < CCEDF_MAX_FREQUENCIES ) &&
           ( fgets( line + strlen( line ),
                    ( int ) ( sizeof( line ) - strlen( line ) ),
                    fp ) != NULL ) )
    {
        if( strchr( line, '\n' ) != NULL )
        {
            break;
        }
    }

    fclose( fp );

    cursor = line;

    while( count < CCEDF_MAX_FREQUENCIES )
    {
        double value = strtod( cursor, &end );

        if( cursor == end )
        {
            break;
        }

        if( value <= 0.0 )
        {
            return 0;
        }

        parsed[ count ] = value;
        count++;
        cursor = end;
    }

    if( count == 0U )
    {
        return 0;
    }

    for( index = 1U; index < count; index++ )
    {
        double value = parsed[ index ];
        size_t insert = index;

        while( ( insert > 0U ) &&
               ( parsed[ insert - 1U ] > value ) )
        {
            parsed[ insert ] = parsed[ insert - 1U ];
            insert--;
        }

        parsed[ insert ] = value;
    }

    for( index = 1U; index < count; index++ )
    {
        if( ( parsed[ index ] - parsed[ index - 1U ] ) < CCEDF_EPSILON )
        {
            return 0;
        }
    }

    for( index = 0U; index < count; index++ )
    {
        system->frequencies[ index ] = parsed[ index ];
    }

    system->frequency_count = count;
    return 1;
}

double CcedfSystem_HyperperiodMs( const CcedfSystem_t * system )
{
    long long hp;
    size_t index;

    if( ( system == NULL ) || ( system->task_count == 0U ) )
    {
        return 0.0;
    }

    hp = ( long long ) ( system->tasks[ 0 ].period_ms + 0.5 );

    for( index = 1; index < system->task_count; index++ )
    {
        long long period = ( long long ) ( system->tasks[ index ].period_ms + 0.5 );

        hp = prvLcm( hp, period );
    }

    return ( double ) hp;
}

int Ccedf_Run( const CcedfSystem_t * system,
               double release_horizon_ms,
               CcedfRunResult_t * result )
{
    CcedfRuntimeTask_t runtime[ CCEDF_MAX_TASKS ];
    CcedfReadyQueue_t ready_queue;
    double now_ms = 0.0;
    double current_frequency;
    size_t index;

    if( ( system == NULL ) ||
        ( result == NULL ) ||
        ( system->task_count == 0U ) ||
        ( system->frequency_count == 0U ) )
    {
        return 0;
    }

    memset( result, 0, sizeof( *result ) );
    memset( runtime, 0, sizeof( runtime ) );
    memset( &ready_queue, 0, sizeof( ready_queue ) );

    for( index = 0; index < system->task_count; index++ )
    {
        runtime[ index ].next_release_ms = system->tasks[ index ].phase_ms;
        runtime[ index ].utilization = 0.0;
        runtime[ index ].next_job_id = 0U;
    }

    current_frequency = prvSelectFrequency( system,
                                            runtime,
                                            result,
                                            now_ms,
                                            "initial",
                                            0U,
                                            0U );

    while( ( now_ms < ( release_horizon_ms - CCEDF_EPSILON ) ) ||
           ( ready_queue.head != NULL ) )
    {
        CcedfJob_t * current_job;

        ( void ) prvReleaseJobsAtTime( system,
                                       runtime,
                                       &ready_queue,
                                       result,
                                       now_ms,
                                       release_horizon_ms,
                                       &current_frequency );

        if( ready_queue.head == NULL )
        {
            double next_release_ms = prvFindNextRelease( system,
                                                         runtime,
                                                         release_horizon_ms );

            if( next_release_ms >= CCEDF_INFINITY )
            {
                if( now_ms < ( release_horizon_ms - CCEDF_EPSILON ) )
                {
                    prvAppendExecutionLog( result,
                                           now_ms,
                                           release_horizon_ms,
                                           0U,
                                           0U,
                                           0.0 );
                    result->idle_time_ms += ( release_horizon_ms - now_ms );
                    now_ms = release_horizon_ms;
                }

                break;
            }

            prvAppendExecutionLog( result,
                                   now_ms,
                                   next_release_ms,
                                   0U,
                                   0U,
                                   0.0 );
            result->idle_time_ms += ( next_release_ms - now_ms );
            now_ms = next_release_ms;
            continue;
        }

        current_job = prvReadyQueuePop( &ready_queue );

        while( current_job != NULL )
        {
            CcedfTask_t const * task = &( system->tasks[ current_job->task_index ] );
            CcedfJobStat_t * stat =
                &( result->job_stats[ current_job->task_index ][ current_job->job_id - 1U ] );
            double start_ms = now_ms;
            double completion_ms;
            double next_release_ms;

            if( stat->first_start_ms < 0.0 )
            {
                stat->first_start_ms = now_ms;
            }

            if( current_job->remaining_work_ms <= CCEDF_EPSILON )
            {
                completion_ms = now_ms;
            }
            else
            {
                completion_ms = now_ms + ( current_job->remaining_work_ms / current_frequency );
            }

            next_release_ms = prvFindNextRelease( system,
                                                  runtime,
                                                  release_horizon_ms );

            if( next_release_ms < ( completion_ms - CCEDF_EPSILON ) )
            {
                CcedfJob_t * selected_job;
                double elapsed_ms = next_release_ms - now_ms;
                double completed_work_ms = elapsed_ms * current_frequency;

                current_job->remaining_work_ms -= completed_work_ms;

                if( current_job->remaining_work_ms < 0.0 )
                {
                    current_job->remaining_work_ms = 0.0;
                }

                stat->execution_wall_ms += elapsed_ms;
                result->busy_time_ms += elapsed_ms;
                prvAppendExecutionLog( result,
                                       start_ms,
                                       next_release_ms,
                                       current_job->task_index + 1U,
                                       current_job->job_id,
                                       current_frequency );

                now_ms = next_release_ms;

                ( void ) prvReleaseJobsAtTime( system,
                                               runtime,
                                               &ready_queue,
                                               result,
                                               now_ms,
                                               release_horizon_ms,
                                               &current_frequency );

                prvReadyQueueInsert( &ready_queue, current_job );
                selected_job = prvReadyQueuePop( &ready_queue );

                if( selected_job != current_job )
                {
                    result->involuntary_context_switches++;
                    result->preemptions++;
                }

                current_job = selected_job;
                continue;
            }

            {
                double elapsed_ms = completion_ms - now_ms;

                if( elapsed_ms > CCEDF_EPSILON )
                {
                    stat->execution_wall_ms += elapsed_ms;
                    result->busy_time_ms += elapsed_ms;
                    prvAppendExecutionLog( result,
                                           start_ms,
                                           completion_ms,
                                           current_job->task_index + 1U,
                                           current_job->job_id,
                                           current_frequency );
                }

                now_ms = completion_ms;
                stat->finish_ms = now_ms;
                stat->completed = 1;

                if( now_ms > ( current_job->abs_deadline_ms + CCEDF_EPSILON ) )
                {
                    result->deadline_misses++;
                }

                runtime[ current_job->task_index ].utilization =
                    current_job->actual_work_ms / task->period_ms;

                current_frequency = prvSelectFrequency( system,
                                                        runtime,
                                                        result,
                                                        now_ms,
                                                        "completion",
                                                        current_job->task_index + 1U,
                                                        current_job->job_id );

                free( current_job );

                if( ready_queue.head != NULL )
                {
                    result->voluntary_context_switches++;
                }

                current_job = NULL;
            }
        }
    }

    result->simulated_until_ms = now_ms;
    prvReadyQueueFree( &ready_queue );

    return 1;
}

void Ccedf_WriteReport( const CcedfSystem_t * system,
                        const CcedfRunResult_t * result,
                        FILE * out )
{
    size_t index;
    double active_energy_j = 0.0;
    double idle_energy_j = 0.0;
    double total_energy_j;

    if( ( system == NULL ) || ( result == NULL ) || ( out == NULL ) )
    {
        return;
    }

    for( index = 0; index < result->execution_log_count; index++ )
    {
        const CcedfExecutionLog_t * log = &( result->execution_logs[ index ] );
        double duration_ms = log->end_ms - log->start_ms;

        if( duration_ms <= CCEDF_EPSILON )
        {
            continue;
        }

        if( log->task_id == 0U )
        {
            idle_energy_j += ( duration_ms / 1000.0 ) * CCEDF_IDLE_POWER_WATTS;
        }
        else
        {
            double frequency = log->frequency;

            active_energy_j += ( duration_ms / 1000.0 ) *
                               CCEDF_MAX_POWER_WATTS *
                               frequency *
                               frequency *
                               frequency;
        }
    }

    total_energy_j = active_energy_j + idle_energy_j;

    fprintf( out, "Cycle-conserving EDF (ccEDF) simulation\n" );
    fprintf( out, "Rule used from Pillai and Shin RT-DVS paper:\n" );
    fprintf( out, "  release(Ti): Ui = Ci/Pi, then choose the lowest frequency covering sum(Ui)\n" );
    fprintf( out, "  completion(Ti): Ui = actual_cycles_i/Pi, then choose the lowest frequency covering sum(Ui)\n\n" );

    fprintf( out, "Task set:\n" );

    for( index = 0; index < system->task_count; index++ )
    {
        fprintf( out,
                 "  T%u: phase=%.3f period=%.3f wcet=%.3f deadline=%.3f\n",
                 ( unsigned int ) index + 1U,
                 system->tasks[ index ].phase_ms,
                 system->tasks[ index ].period_ms,
                 system->tasks[ index ].wcet_ms,
                 system->tasks[ index ].deadline_ms );
    }

    fprintf( out, "\nAvailable normalized frequencies:" );

    for( index = 0; index < system->frequency_count; index++ )
    {
        fprintf( out, " %.2f", system->frequencies[ index ] );
    }

    fprintf( out, "\n\nSummary:\n" );
    fprintf( out, "  Simulated until: %.3f ms\n", result->simulated_until_ms );
    fprintf( out, "  Busy time: %.3f ms\n", result->busy_time_ms );
    fprintf( out, "  Idle time: %.3f ms\n", result->idle_time_ms );

    if( result->simulated_until_ms > CCEDF_EPSILON )
    {
        fprintf( out,
                 "  CPU utilization over simulated interval: %.3f\n",
                 result->busy_time_ms / result->simulated_until_ms );
    }

    fprintf( out,
             "  Context switches: %u (voluntary=%u involuntary=%u)\n",
             result->voluntary_context_switches + result->involuntary_context_switches,
             result->voluntary_context_switches,
             result->involuntary_context_switches );
    fprintf( out, "  Preemptions: %u\n", result->preemptions );
    fprintf( out, "  Deadline misses: %u\n\n", result->deadline_misses );

    fprintf( out, "Energy estimate:\n" );
    fprintf( out,
             "  Model: Pactive = Pmax * f^3, Pmax=%.3f W, Pidle=%.3f W\n",
             CCEDF_MAX_POWER_WATTS,
             CCEDF_IDLE_POWER_WATTS );
    fprintf( out, "  Active energy: %.6f J\n", active_energy_j );
    fprintf( out, "  Idle energy: %.6f J\n", idle_energy_j );
    fprintf( out, "  Total energy: %.6f J\n\n", total_energy_j );

    fprintf( out, "Per-task timing:\n" );

    for( index = 0; index < system->task_count; index++ )
    {
        size_t job_index;
        size_t completed = 0U;
        double min_response = DBL_MAX;
        double max_response = 0.0;
        double sum_response = 0.0;
        double min_waiting = DBL_MAX;
        double max_waiting = 0.0;
        double sum_waiting = 0.0;
        double min_lateness = DBL_MAX;
        double max_lateness = -DBL_MAX;
        double sum_lateness = 0.0;

        for( job_index = 0; job_index < result->job_count[ index ]; job_index++ )
        {
            const CcedfJobStat_t * stat = &( result->job_stats[ index ][ job_index ] );
            double response;
            double waiting;
            double lateness;

            if( stat->completed == 0 )
            {
                continue;
            }

            response = stat->finish_ms - stat->arrival_ms;
            waiting = response - stat->execution_wall_ms;
            lateness = stat->finish_ms - stat->abs_deadline_ms;

            if( response < min_response )
            {
                min_response = response;
            }

            if( response > max_response )
            {
                max_response = response;
            }

            if( waiting < min_waiting )
            {
                min_waiting = waiting;
            }

            if( waiting > max_waiting )
            {
                max_waiting = waiting;
            }

            if( lateness < min_lateness )
            {
                min_lateness = lateness;
            }

            if( lateness > max_lateness )
            {
                max_lateness = lateness;
            }

            sum_response += response;
            sum_waiting += waiting;
            sum_lateness += lateness;
            completed++;
        }

        fprintf( out, "  T%u jobs=%u completed=%u\n",
                 ( unsigned int ) index + 1U,
                 ( unsigned int ) result->job_count[ index ],
                 ( unsigned int ) completed );

        if( completed > 0U )
        {
            fprintf( out,
                     "    Response min/avg/max: %.3f %.3f %.3f\n",
                     min_response,
                     sum_response / ( double ) completed,
                     max_response );
            fprintf( out,
                     "    Waiting min/avg/max: %.3f %.3f %.3f\n",
                     min_waiting,
                     sum_waiting / ( double ) completed,
                     max_waiting );
            fprintf( out,
                     "    Lateness min/avg/max: %.3f %.3f %.3f\n",
                     min_lateness,
                     sum_lateness / ( double ) completed,
                     max_lateness );
        }
    }

    fprintf( out, "\nFrequency recalculations:\n" );

    for( index = 0; index < result->frequency_log_count; index++ )
    {
        const CcedfFrequencyLog_t * log = &( result->frequency_logs[ index ] );

        if( log->task_id == 0U )
        {
            fprintf( out,
                     "  t=%8.3f %-10s sumU=%.3f -> f=%.2f\n",
                     log->time_ms,
                     log->reason,
                     log->utilization_sum,
                     log->frequency );
        }
        else
        {
            fprintf( out,
                     "  t=%8.3f %-10s T%u J%u sumU=%.3f -> f=%.2f\n",
                     log->time_ms,
                     log->reason,
                     log->task_id,
                     log->job_id,
                     log->utilization_sum,
                     log->frequency );
        }
    }

    fprintf( out, "\nSchedule:\n" );

    for( index = 0; index < result->execution_log_count; index++ )
    {
        const CcedfExecutionLog_t * log = &( result->execution_logs[ index ] );

        if( log->task_id == 0U )
        {
            fprintf( out,
                     "  Idle: %.3f - %.3f\n",
                     log->start_ms,
                     log->end_ms );
        }
        else
        {
            fprintf( out,
                     "  T%u J%u @ f=%.2f: %.3f - %.3f\n",
                     log->task_id,
                     log->job_id,
                     log->frequency,
                     log->start_ms,
                     log->end_ms );
        }
    }
}

static void prvReadyQueueInsert( CcedfReadyQueue_t * queue,
                                 CcedfJob_t * job )
{
    CcedfJob_t * current;
    CcedfJob_t * previous;

    if( ( queue == NULL ) || ( job == NULL ) )
    {
        return;
    }

    previous = NULL;
    current = queue->head;

    while( current != NULL )
    {
        if( prvJobIsEarlier( job, current ) != 0 )
        {
            break;
        }

        previous = current;
        current = current->next;
    }

    if( previous == NULL )
    {
        job->next = queue->head;
        queue->head = job;
    }
    else
    {
        previous->next = job;
        job->next = current;
    }
}

static CcedfJob_t * prvReadyQueuePop( CcedfReadyQueue_t * queue )
{
    CcedfJob_t * job;

    if( ( queue == NULL ) || ( queue->head == NULL ) )
    {
        return NULL;
    }

    job = queue->head;
    queue->head = job->next;
    job->next = NULL;

    return job;
}

static void prvReadyQueueFree( CcedfReadyQueue_t * queue )
{
    CcedfJob_t * current;

    if( queue == NULL )
    {
        return;
    }

    current = queue->head;

    while( current != NULL )
    {
        CcedfJob_t * next = current->next;

        free( current );
        current = next;
    }

    queue->head = NULL;
}

static int prvJobIsEarlier( const CcedfJob_t * left,
                            const CcedfJob_t * right )
{
    if( left->abs_deadline_ms < ( right->abs_deadline_ms - CCEDF_EPSILON ) )
    {
        return 1;
    }

    if( right->abs_deadline_ms < ( left->abs_deadline_ms - CCEDF_EPSILON ) )
    {
        return 0;
    }

    if( left->arrival_ms < ( right->arrival_ms - CCEDF_EPSILON ) )
    {
        return 1;
    }

    if( right->arrival_ms < ( left->arrival_ms - CCEDF_EPSILON ) )
    {
        return 0;
    }

    return left->task_index < right->task_index;
}

static double prvSelectFrequency( const CcedfSystem_t * system,
                                  const CcedfRuntimeTask_t * runtime,
                                  CcedfRunResult_t * result,
                                  double now_ms,
                                  const char * reason,
                                  unsigned int task_id,
                                  unsigned int job_id )
{
    double utilization_sum = 0.0;
    double max_frequency;
    double selected_frequency;
    size_t index;

    for( index = 0; index < system->task_count; index++ )
    {
        utilization_sum += runtime[ index ].utilization;
    }

    max_frequency = system->frequencies[ system->frequency_count - 1U ];
    selected_frequency = max_frequency;

    for( index = 0; index < system->frequency_count; index++ )
    {
        double normalized_capacity = system->frequencies[ index ] / max_frequency;

        if( utilization_sum <= ( normalized_capacity + CCEDF_EPSILON ) )
        {
            selected_frequency = normalized_capacity;
            break;
        }
    }

    if( result->frequency_log_count < CCEDF_MAX_FREQUENCY_LOGS )
    {
        CcedfFrequencyLog_t * log =
            &( result->frequency_logs[ result->frequency_log_count ] );

        log->time_ms = now_ms;
        log->utilization_sum = utilization_sum;
        log->frequency = selected_frequency;
        log->task_id = task_id;
        log->job_id = job_id;
        log->reason = reason;
        result->frequency_log_count++;
    }

    return selected_frequency;
}

static int prvReleaseJobsAtTime( const CcedfSystem_t * system,
                                 CcedfRuntimeTask_t * runtime,
                                 CcedfReadyQueue_t * queue,
                                 CcedfRunResult_t * result,
                                 double now_ms,
                                 double release_horizon_ms,
                                 double * current_frequency )
{
    int released_any = 0;
    size_t index;

    for( index = 0; index < system->task_count; index++ )
    {
        while( ( runtime[ index ].next_release_ms <= ( now_ms + CCEDF_EPSILON ) ) &&
               ( runtime[ index ].next_release_ms < ( release_horizon_ms - CCEDF_EPSILON ) ) )
        {
            const CcedfTask_t * task = &( system->tasks[ index ] );
            CcedfJob_t * job = ( CcedfJob_t * ) calloc( 1U, sizeof( CcedfJob_t ) );
            unsigned int job_id;
            double actual_ms;

            if( job == NULL )
            {
                return released_any;
            }

            runtime[ index ].next_job_id++;
            job_id = runtime[ index ].next_job_id;
            actual_ms = prvActualExecutionForJob( task, job_id );

            job->task_index = ( unsigned int ) index;
            job->job_id = job_id;
            job->arrival_ms = runtime[ index ].next_release_ms;
            job->abs_deadline_ms = job->arrival_ms + task->deadline_ms;
            job->remaining_work_ms = actual_ms;
            job->actual_work_ms = actual_ms;

            prvReadyQueueInsert( queue, job );

            runtime[ index ].utilization = task->wcet_ms / task->period_ms;

            if( job_id <= CCEDF_MAX_JOBS_PER_TASK )
            {
                CcedfJobStat_t * stat =
                    &( result->job_stats[ index ][ job_id - 1U ] );

                stat->arrival_ms = job->arrival_ms;
                stat->first_start_ms = -1.0;
                stat->finish_ms = 0.0;
                stat->abs_deadline_ms = job->abs_deadline_ms;
                stat->execution_at_max_freq_ms = actual_ms;
                stat->execution_wall_ms = 0.0;
                stat->completed = 0;
            }

            result->job_count[ index ]++;
            runtime[ index ].next_release_ms += task->period_ms;

            *current_frequency = prvSelectFrequency( system,
                                                     runtime,
                                                     result,
                                                     now_ms,
                                                     "release",
                                                     ( unsigned int ) index + 1U,
                                                     job_id );
            released_any = 1;
        }
    }

    return released_any;
}

static double prvFindNextRelease( const CcedfSystem_t * system,
                                  const CcedfRuntimeTask_t * runtime,
                                  double release_horizon_ms )
{
    double next_release_ms = CCEDF_INFINITY;
    size_t index;

    for( index = 0; index < system->task_count; index++ )
    {
        if( ( runtime[ index ].next_release_ms < ( release_horizon_ms - CCEDF_EPSILON ) ) &&
            ( runtime[ index ].next_release_ms < next_release_ms ) )
        {
            next_release_ms = runtime[ index ].next_release_ms;
        }
    }

    return next_release_ms;
}

static void prvAppendExecutionLog( CcedfRunResult_t * result,
                                   double start_ms,
                                   double end_ms,
                                   unsigned int task_id,
                                   unsigned int job_id,
                                   double frequency )
{
    CcedfExecutionLog_t * previous;
    CcedfExecutionLog_t * log;

    if( end_ms <= ( start_ms + CCEDF_EPSILON ) )
    {
        return;
    }

    if( result->execution_log_count > 0U )
    {
        previous = &( result->execution_logs[ result->execution_log_count - 1U ] );

        if( ( previous->task_id == task_id ) &&
            ( previous->job_id == job_id ) &&
            ( previous->frequency > ( frequency - CCEDF_EPSILON ) ) &&
            ( previous->frequency < ( frequency + CCEDF_EPSILON ) ) &&
            ( previous->end_ms > ( start_ms - CCEDF_EPSILON ) ) &&
            ( previous->end_ms < ( start_ms + CCEDF_EPSILON ) ) )
        {
            previous->end_ms = end_ms;
            return;
        }
    }

    if( result->execution_log_count >= CCEDF_MAX_EXECUTION_LOGS )
    {
        return;
    }

    log = &( result->execution_logs[ result->execution_log_count ] );
    log->start_ms = start_ms;
    log->end_ms = end_ms;
    log->task_id = task_id;
    log->job_id = job_id;
    log->frequency = frequency;
    result->execution_log_count++;
}

static double prvActualExecutionForJob( const CcedfTask_t * task,
                                        unsigned int job_id )
{
    size_t index = ( size_t ) ( job_id - 1U );

    if( index < task->actual_count )
    {
        return task->actual_ms[ index ];
    }

    return task->wcet_ms;
}

static long long prvGcd( long long a,
                         long long b )
{
    while( b != 0 )
    {
        long long tmp = a % b;

        a = b;
        b = tmp;
    }

    return a;
}

static long long prvLcm( long long a,
                         long long b )
{
    if( ( a == 0 ) || ( b == 0 ) )
    {
        return 0;
    }

    return ( a / prvGcd( a, b ) ) * b;
}
