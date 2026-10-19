
#pragma once

#include <Arduino.h>
#include <FastLED.h>


enum ResultadoComandoBluetooth
{
    CONTINUAR_LOOP,
    FINALIZAR_LOOP
};

ResultadoComandoBluetooth procesarComandoBluetooth(
    const String& comando,
    int& modoActual,
    bool& colorManual,
    uint8_t& brilloMaster,
    CRGB& colorGuardado,
    int& volumenActual,
    bool& musicaReproduciendo);
