
#include "SerialManager.h"

#include <Arduino.h>

void actualizarMonitorSerie(int& modoActual, bool& colorManual)
{
    if (Serial.available() > 0)
    {
        char entrada = Serial.read();

        if (entrada >= '0' && entrada <= '8')
        {
            modoActual = entrada - '0';
            colorManual = false;
        }
    }
}
