#ifndef CCEDF_ADT_H
#define CCEDF_ADT_H

#include <stddef.h>
#include <stdio.h>

#define CCEDF_MAX_TASKS              50
#define CCEDF_MAX_JOBS_PER_TASK      2000
#define CCEDF_MAX_FREQUENCIES        8
#define CCEDF_MAX_EXECUTION_LOGS     40000
#define CCEDF_MAX_FREQUENCY_LOGS     40000

typedef struct CcedfTask
{
    double phase_ms;
    double period_ms;
    double wcet_ms;
    double deadline_ms;
    double actual_ms[ CCEDF_MAX_JOBS_PER_TASK ];
    size_t actual_count;
} CcedfTask_t;

typedef struct CcedfSystem
{
    CcedfTask_t tasks[ CCEDF_MAX_TASKS ];
    size_t task_count;
    double frequencies[ CCEDF_MAX_FREQUENCIES ];
    size_t frequency_count;
} CcedfSystem_t;

typedef struct CcedfExecutionLog
{
    double start_ms;
    double end_ms;
    unsigned int task_id;
    unsigned int job_id;
    double frequency;
} CcedfExecutionLog_t;

typedef struct CcedfFrequencyLog
{
    double time_ms;
    double utilization_sum;
    double frequency;
    unsigned int task_id;
    unsigned int job_id;
    const char * reason;
} CcedfFrequencyLog_t;

typedef struct CcedfJobStat
{
    double arrival_ms;
    double first_start_ms;
    double finish_ms;
    double abs_deadline_ms;
    double execution_at_max_freq_ms;
    double execution_wall_ms;
    int completed;
} CcedfJobStat_t;

typedef struct CcedfRunResult
{
    CcedfExecutionLog_t execution_logs[ CCEDF_MAX_EXECUTION_LOGS ];
    size_t execution_log_count;
    CcedfFrequencyLog_t frequency_logs[ CCEDF_MAX_FREQUENCY_LOGS ];
    size_t frequency_log_count;
    CcedfJobStat_t job_stats[ CCEDF_MAX_TASKS ][ CCEDF_MAX_JOBS_PER_TASK ];
    size_t job_count[ CCEDF_MAX_TASKS ];
    unsigned int voluntary_context_switches;
    unsigned int involuntary_context_switches;
    unsigned int preemptions;
    unsigned int deadline_misses;
    double busy_time_ms;
    double idle_time_ms;
    double simulated_until_ms;
} CcedfRunResult_t;

void CcedfSystem_Init( CcedfSystem_t * system );
int CcedfSystem_LoadTasks( CcedfSystem_t * system,
                           const char * task_file );
int CcedfSystem_LoadActualExecutions( CcedfSystem_t * system,
                                      const char * actual_file );
int CcedfSystem_LoadFrequencies( CcedfSystem_t * system,
                                 const char * frequency_file );
double CcedfSystem_HyperperiodMs( const CcedfSystem_t * system );
int Ccedf_Run( const CcedfSystem_t * system,
               double release_horizon_ms,
               CcedfRunResult_t * result );
void Ccedf_WriteReport( const CcedfSystem_t * system,
                        const CcedfRunResult_t * result,
                        FILE * out );

#endif /* CCEDF_ADT_H */
