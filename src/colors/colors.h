
#pragma once

#include <Arduino.h>
#include <FastLED.h>

extern CRGBPalette16 paletaLava;
extern CRGBPalette16 paletaOceano;
extern CRGBPalette16 paletaforest;
extern CRGBPalette16 paletafiesta;

uint8_t obtenerBrilloReal(uint8_t brilloPorcentaje);
