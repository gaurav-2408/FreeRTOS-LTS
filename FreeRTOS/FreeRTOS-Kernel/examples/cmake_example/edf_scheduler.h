#ifndef EDF_SCHEDULER_H
#define EDF_SCHEDULER_H

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

typedef struct EdfTaskDefinition
{
    const char * pcTaskName;
    const char * pcReadingLabel;
    const char * pcUnit;
    uint32_t ulPeriodMs;
    UBaseType_t uxBasePriority;
    TaskHandle_t xTaskHandle;
    UBaseType_t uxTaskIndex;
} EdfTaskDefinition_t;

BaseType_t xEDFInit( EdfTaskDefinition_t * pxTaskTable,
                     UBaseType_t uxTaskCount );
void vEDFSchedulerTask( void * pvParameters );
void vEDFTaskReleased( UBaseType_t uxTaskIndex );
void vEDFTaskCompleted( UBaseType_t uxTaskIndex );
void vScheduleEDF( void );
TickType_t xEDFGetTaskDeadline( UBaseType_t uxTaskIndex );

#endif /* EDF_SCHEDULER_H */
