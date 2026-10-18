
#pragma once

#include <Arduino.h>
#include <FastLED.h>

void renderizarModo(
    int modoActual,
    uint8_t& paletaIndex,
    uint8_t brilloMaster,
    const CRGB& colorGuardado);
