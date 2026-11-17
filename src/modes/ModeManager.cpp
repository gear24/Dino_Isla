
#include "ModeManager.h"

#include "../config/config.h"
#include "../colors/colors.h"
#include "../led/LEDController.h"
#include "../scenes/Scenes.h"
#include "../audio/AudioManager.h"
#include "../audio/BeatDetector.h"

void renderizarModo(
    int modoActual,
    uint8_t &paletaIndex,
    uint8_t brilloMaster,
    const CRGB &colorGuardado)
{
    // ---- RENDERIZADO DE MODOS ----
    switch (modoActual)
    {
    case 0: // APAGADO
        fill_solid(leds, NUM_LEDS, CRGB::Black);
        break;

    case 1: // RESPIRACIÓN ROSA
    {
        CRGB colorBaseRosa = CRGB(255, 60, 115);

        uint8_t minOnda = (brilloMaster < 17) ? 0 : 60;
        uint8_t ondaRaw = beatsin8(6, minOnda, 255);
        uint8_t brilloMax = obtenerBrilloReal(brilloMaster);

        uint8_t nivelEfectivo = scale8(ondaRaw, brilloMax);

        if (brilloMaster < 17 && nivelEfectivo < 6)
        {
            fill_solid(leds, NUM_LEDS, CRGB::Black);
        }
        else
        {
            CRGB colorRenderizado = colorBaseRosa;
            colorRenderizado.nscale8(nivelEfectivo);
            fill_solid(leds, NUM_LEDS, colorRenderizado);
        }

        FastLED.setBrightness(255);
        break;
    }

    case 2: // PALETA OCÉANO
        fill_palette(
            leds, NUM_LEDS, paletaIndex, 8,
            OceanColors_p, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 3: // PALETA LAVA
        fill_palette(
            leds, NUM_LEDS, paletaIndex, 8,
            paletaLava, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 4: // ARCOÍRIS
        fill_rainbow(leds, NUM_LEDS, paletaIndex, 20);
        paletaIndex++;
        break;

    case 5: // PALETA FOREST
        fill_palette(
            leds, NUM_LEDS, paletaIndex, 8,
            paletaforest, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 6: // PALETA FIESTA
        fill_palette(
            leds, NUM_LEDS, paletaIndex, 8,
            paletafiesta, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 7: // COLOR MANUAL
        fill_solid(leds, NUM_LEDS, colorGuardado);
        break;
    case 8: // VISUALIZADOR DE AUDIO (12 bandas)
    {
        if (actualizarBandasAudio())
        {
            const float *bandas = obtenerBandasAudio();
            int ledsPerBand = NUM_LEDS / NUM_BANDS_AUDIO;
            fill_solid(leds, NUM_LEDS, CRGB::Black);

            for (int b = 0; b < NUM_BANDS_AUDIO; b++)
            {
                int numActive = round(bandas[b] * ledsPerBand);
                if (numActive > ledsPerBand)
                    numActive = ledsPerBand;
                int startIdx = b * ledsPerBand;
                for (int j = 0; j < numActive; j++)
                {
                    leds[startIdx + j] = CHSV(b * (255 / NUM_BANDS_AUDIO), 255, 255);
                }
            }
        }
        break;
    }
    case 9: // MODO FIESTA
    {
        if (actualizarBandasAudio())
            actualizarBeatDetector(obtenerBandasAudio(), NUM_BANDS_AUDIO);

        BeatInfo beat = obtenerBeatInfo();
        const float *bandas = obtenerBandasAudio();

        if (beat.beatDetectado)
        {
            FastLED.setBrightness(255); // boost temporal
        }
        else if (beat.msDesdeUltimoBeat < 150)
        {
            uint8_t fade = map(beat.msDesdeUltimoBeat, 0, 150,
                               255, obtenerBrilloReal(brilloMaster));
            FastLED.setBrightness(fade);
        }
        else
        {
            // Patrón base: bandas con saturación alta
            fill_solid(leds, NUM_LEDS, CRGB::Black);
            int ledsPorBanda = NUM_LEDS / NUM_BANDS_AUDIO;
            for (int b = 0; b < NUM_BANDS_AUDIO; b++)
            {
                int numActive = round(bandas[b] * ledsPorBanda);
                if (numActive > ledsPorBanda)
                    numActive = ledsPorBanda;
                int startIdx = b * ledsPorBanda;
                for (int j = 0; j < numActive; j++)
                    leds[startIdx + j] = CHSV(b * (255 / NUM_BANDS_AUDIO), 255, 255);
            }
        }
        break;
    }

    case 99: // ESCENA PERSONALIZADA
        renderizarEscena(brilloMaster, paletaIndex);
        break;
    }

    // ---- CONTROL CENTRALIZADO DE BRILLO ----
    if (modoActual == 0)
    {
        FastLED.setBrightness(0);
        fill_solid(leds, NUM_LEDS, CRGB::Black);
    }
    else if (
        modoActual != 1 &&
        !(modoActual == 99 && escenaControlaBrillo()))
    {
        FastLED.setBrightness(obtenerBrilloReal(brilloMaster));
    }

    FastLED.show();
}
