
#include "TouchManager.h"

#include <Arduino.h>

#include "../config/config.h"
#include "../led/LEDController.h"

static bool botonEstadoAnterior = LOW;
static unsigned long ultimoToque = 0;
static bool panzaEstadoAnterior = LOW;
static unsigned long ultimoToquePanza = 0;

void iniciarTouch()
{
    pinMode(TOUCH_ISLA_PIN, INPUT);
    pinMode(TOUCH_PANZA_PIN, INPUT);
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

        if (modoActual >= NUM_MODOS)
            modoActual = 0;

        colorManual = false;

        limpiarLEDs();

        Serial.println("Touch detectado");
        Serial.println(modoActual);
    }

    botonEstadoAnterior = botonEstadoActual;
}

void actualizarTouchPanza(bool& panzaEstado)
{
    bool estadoActual = digitalRead(TOUCH_PANZA_PIN);

    if (estadoActual == HIGH &&
        panzaEstadoAnterior == LOW &&
        millis() - ultimoToquePanza > 300)
    {
        ultimoToquePanza = millis();
        panzaEstado = !panzaEstado;

        Serial.println(panzaEstado ? "PE|1" : "PE|0");
    }

    panzaEstadoAnterior = estadoActual;
}