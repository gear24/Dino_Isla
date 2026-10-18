
#include "TouchManager.h"

#include <Arduino.h>

#include "../config/config.h"
#include "../led/LEDController.h"

static bool botonEstadoAnterior = LOW;
static unsigned long ultimoToque = 0;

void iniciarTouch()
{
    pinMode(TOUCH_ISLA_PIN, INPUT);
}

void actualizarTouch(int& modoActual, bool& colorManual)
{
    bool botonEstadoActual = digitalRead(TOUCH_ISLA_PIN);

    if (botonEstadoActual == HIGH &&
        botonEstadoAnterior == LOW &&
        millis() - ultimoToque > 300)
    {
        ultimoToque = millis();

        modoActual++;

        if (modoActual > 7)
            modoActual = 0;

        colorManual = false;

        limpiarLEDs();

        Serial.println("Touch detectado");
        Serial.println(modoActual);
    }

    botonEstadoAnterior = botonEstadoActual;
}
