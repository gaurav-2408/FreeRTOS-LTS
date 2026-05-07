#ifndef CCEDF_FREERTOS_H
#define CCEDF_FREERTOS_H

#include "FreeRTOS.h"

#include "ccedf_adt.h"

typedef struct CcedfFreeRTOSRunConfig
{
    const CcedfSystem_t * pxSystem;
    CcedfRunResult_t * pxResult;
    double dReleaseHorizonMs;
    const char * pcReportPath;
} CcedfFreeRTOSRunConfig_t;

BaseType_t xCcedfFreeRTOSStart( const CcedfFreeRTOSRunConfig_t * pxConfig );

#endif /* CCEDF_FREERTOS_H */
