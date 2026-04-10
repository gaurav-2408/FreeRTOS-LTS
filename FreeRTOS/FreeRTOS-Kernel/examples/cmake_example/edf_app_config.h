#ifndef EDF_APP_CONFIG_H
#define EDF_APP_CONFIG_H

#include "FreeRTOS.h"

#define EDF_SENSOR_TASK_COUNT                  3U
#define EDF_SCHEDULER_TASK_PRIORITY            ( configMAX_PRIORITIES - 2U )
#define EDF_HIGHEST_DYNAMIC_PRIORITY           ( configMAX_PRIORITIES - 3U )
#define EDF_EVENT_QUEUE_LENGTH                 12U
#define EDF_SENSOR_TASK_STACK_SIZE             ( configMINIMAL_STACK_SIZE * 2U )
#define EDF_SCHEDULER_TASK_STACK_SIZE          ( configMINIMAL_STACK_SIZE * 2U )

#define EDF_TEMPERATURE_PERIOD_MS              1000UL
#define EDF_TEMPERATURE_BASE_PRIORITY          1U

#define EDF_PRESSURE_PERIOD_MS                 1500UL
#define EDF_PRESSURE_BASE_PRIORITY             1U

#define EDF_HEIGHT_PERIOD_MS                   2500UL
#define EDF_HEIGHT_BASE_PRIORITY               1U

#endif /* EDF_APP_CONFIG_H */
