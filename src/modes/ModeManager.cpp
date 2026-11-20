#include "ModeManager.h"

#include "../config/config.h"
#include "../colors/colors.h"
#include "../led/LEDController.h"
#include "../scenes/Scenes.h"
#include "../audio/AudioManager.h"
#include "../audio/BeatDetector.h"
#include "../settings/Settings.h"

// Estado para el estilo "olas"
static uint32_t ultimoDesplazamientoOlas = 0;
static int offsetOlas = 0;

void renderizarModo(
    int modoActual,
    uint8_t &paletaIndex,
    uint8_t brilloMaster,
    const CRGB &colorGuardado)
{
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

    case 8: // MODO MÚSICA (con estilos internos)
    {

        // Actualizar FFT y beat detector (una sola vez por frame)
        if (!actualizarBandasAudio())
        {
            // Sin datos de audio → LEDs negros (evita mostrar valores residuales)
            fill_solid(leds, NUM_LEDS, CRGB::Black);
            break;
        }

        actualizarBeatDetector(obtenerBandasAudio(), NUM_BANDS_AUDIO);

        const float *bandas = obtenerBandasAudio();
        BeatInfo beat = obtenerBeatInfo();
        uint8_t estilo = obtenerFiestaStyle();

        // ---- DIBUJAR BANDAS BASE (común a todos los estilos) ----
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

        // ---- APLICAR ESTILO ESPECÍFICO ----
        switch (estilo)
        {
        case 0: // VUMETRO: bandas puras (ya dibujadas)
            break;

        case 1: // BEAT FLASH: flash de color en cada beat
        {
            if (beat.beatDetectado)
            {
                // Encontrar banda dominante para el color del flash
                int bandaDom = 0;
                for (int i = 1; i < NUM_BANDS_AUDIO; i++)
                    if (bandas[i] > bandas[bandaDom])
                        bandaDom = i;

                fill_solid(leds, NUM_LEDS,
                           CHSV(bandaDom * (255 / NUM_BANDS_AUDIO), 200, 255));
            }
            else if (beat.msDesdeUltimoBeat < 80)
            {
                // Decaimiento del flash
                uint8_t fade = map(beat.msDesdeUltimoBeat, 0, 80, 255, 0);
                int bandaDom = 0;
                for (int i = 1; i < NUM_BANDS_AUDIO; i++)
                    if (bandas[i] > bandas[bandaDom])
                        bandaDom = i;

                fill_solid(leds, NUM_LEDS,
                           CHSV(bandaDom * (255 / NUM_BANDS_AUDIO), 200, fade));
            }
            break;
        }

        case 2: // OLAS: patrón desplazándose + boost en beats
        {
            // Desplazamiento circular cada 50ms
            if (millis() - ultimoDesplazamientoOlas > 50)
            {
                ultimoDesplazamientoOlas = millis();
                offsetOlas = (offsetOlas + 1) % NUM_LEDS;
            }

            // Rotar el patrón
            CRGB temp[NUM_LEDS];
            for (int i = 0; i < NUM_LEDS; i++)
                temp[(i + offsetOlas) % NUM_LEDS] = leds[i];
            for (int i = 0; i < NUM_LEDS; i++)
                leds[i] = temp[i];

            // Boost en beats
            if (beat.beatDetectado || beat.msDesdeUltimoBeat < 100)
            {
                for (int i = 0; i < NUM_LEDS; i++)
                    leds[i] += CRGB(40, 40, 40);
            }
            break;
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