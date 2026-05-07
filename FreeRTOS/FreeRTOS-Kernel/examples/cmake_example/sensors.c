#include "sensors.h"

#include <stdlib.h>

static int prvGetRandomValueInRange( int iMin,
                                     int iMax )
{
    int iSpan;

    iSpan = ( iMax - iMin ) + 1;

    return iMin + ( rand() % iSpan );
}

int getTemperature( void )
{
    return prvGetRandomValueInRange( 10, 90 );
}

int getPressure( void )
{
    return prvGetRandomValueInRange( 2, 10 );
}

int getHeight( void )
{
    return prvGetRandomValueInRange( 100, 1000 );
}
