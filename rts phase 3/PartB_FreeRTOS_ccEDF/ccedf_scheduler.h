#ifndef CCEDF_SCHEDULER_H
#define CCEDF_SCHEDULER_H

#include "FreeRTOS.h"
#include "task.h"

#include <stdint.h>

#include "ccedf_app_config.h"

typedef enum CcedfFrequencyReason
{
    CCEDF_FREQUENCY_INITIAL = 0,
    CCEDF_FREQUENCY_RELEASE,
    CCEDF_FREQUENCY_COMPLETION
} CcedfFrequencyReason_t;

typedef struct CcedfFrequencyDecision
{
    TickType_t xTick;
    uint32_t ulUtilizationPpm;
    uint32_t ulFrequencyPpm;
    UBaseType_t uxTaskIndex;
    uint32_t ulJobNumber;
    CcedfFrequencyReason_t xReason;
} CcedfFrequencyDecision_t;

typedef void ( * CcedfFrequencyHook_t )( const CcedfFrequencyDecision_t * pxDecision );

typedef struct CcedfTaskDefinition
{
    char pcTaskName[ configMAX_TASK_NAME_LEN ];
    uint32_t ulPhaseMs;
    uint32_t ulPeriodMs;
    uint32_t ulWcetMs;
    uint32_t ulRelativeDeadlineMs;
    uint32_t ulActualMs[ CCEDF_MAX_JOBS_PER_TASK ];
    UBaseType_t uxActualCount;
    UBaseType_t uxBasePriority;
    UBaseType_t uxTaskIndex;
    TaskHandle_t xTaskHandle;
} CcedfTaskDefinition_t;

BaseType_t xCCEDFInit( CcedfTaskDefinition_t * pxTaskTable,
                       UBaseType_t uxTaskCount,
                       CcedfFrequencyHook_t pxFrequencyHook );
void vCCEDFSchedulerTask( void * pvParameters );
void vCCEDFTaskReleased( UBaseType_t uxTaskIndex );
void vCCEDFTaskCompleted( UBaseType_t uxTaskIndex,
                          uint32_t ulActualExecutionMs );
void vCCEDFSchedule( void );
TickType_t xCCEDFGetTaskDeadline( UBaseType_t uxTaskIndex );
uint32_t ulCCEDFGetCurrentFrequencyPpm( void );

#endif /* CCEDF_SCHEDULER_H */
