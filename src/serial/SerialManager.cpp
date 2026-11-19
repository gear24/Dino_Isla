#include "SerialManager.h"
#include <Arduino.h>

static String bufferSerial = "";

bool serialDisponible()
{
    while (Serial.available())
    {
        char c = Serial.read();
        if (c == '\n')
        {
            return true; // Comando completo listo en bufferSerial
        }
        else if (c != '\r') // Ignorar retorno de carro
        {
            if (bufferSerial.length() < 256)
                bufferSerial += c;
        }
    }
    return false;
}

String leerComandoSerial()
{
    String comando = bufferSerial;
    bufferSerial = "";
    comando.trim();
    return comando;
}