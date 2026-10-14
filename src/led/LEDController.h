
#pragma once
#include "config/config.h"


#include <Arduino.h>
#include <FastLED.h>

extern CRGB leds[NUM_LEDS];

void iniciarLEDs();
void limpiarLEDs();
