
#include "LEDController.h"
#include "config/config.h"



CRGB leds[NUM_LEDS];

void iniciarLEDs()
{
    FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS)
        .setCorrection(TypicalLEDStrip);

    FastLED.setMaxPowerInVoltsAndMilliamps(5, 900);

    FastLED.clear();
    FastLED.show();
}

void limpiarLEDs()
{
    FastLED.clear();
    FastLED.show();
}
