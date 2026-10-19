
#include "Scenes.h"
#include "config/config.h"
#include "colors/colors.h"
#include "led/LEDController.h"
#include <string.h>
#include <stdlib.h>
#include "settings/Settings.h"
#include <Preferences.h>

/*
 * TODO: Hacer configurable el límite máximo de colores por escena.
 * - Definir MAX_COLORES_ESCENA en Config.h.
 * - Sustituir los límites fijos en el almacenamiento y el parser.
 * - Adaptar la generación de paletaDinamica para cualquier cantidad permitida.
 * - Revisar los límites de colores que acepta la app.
 */

 /*
 
TODO (APP): Revisar el límite de colores por animación.
- Verificar cuántos colores permite seleccionar cada tipo de animación.
- Sincronizar el máximo con MAX_COLORES_ESCENA del firmware.
- Comprobar que el protocolo ESCENA| envíe correctamente todos los colores.

*/

// --- VARIABLES PARA EL MOTOR DE ESCENAS ---

static int escenaMovimiento = 0; // 0: Estático, 1: Pulso/Respirar, 2: Transición, 3: Parpadeo
static uint8_t escenaVelocidad = 50; // Rango 1 a 100 desde la App
static CRGB coloresEscena[5] = {CRGB(255, 50, 110)};
static uint8_t totalColoresEscena = 1;


// Variables de tiempo inmutables para Parpadeo
static bool parpadeoEncendido = true;
static uint8_t parpadeoColorIdx = 0;
static unsigned long ultimoMillisParpadeo = 0;
static unsigned long ultimoMillisMezcla = 0;

static CRGBPalette16 paletaDinamica;

bool escenaControlaBrillo()
{
    return escenaMovimiento == 1;
}

void procesarComandoEscena(const String& comando, int& modoActual, bool& colorManual)
{
    char buf[256];
    strncpy(buf, comando.c_str(), sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char* token = strtok(buf, "|");

    int nuevoMovimiento = escenaMovimiento;
    token = strtok(NULL, "|");
    if (token)
        nuevoMovimiento = atoi(token);

    uint8_t nuevaVelocidad = escenaVelocidad;
    token = strtok(NULL, "|");
    if (token)
        nuevaVelocidad = constrain(atoi(token), 1, 100);

    if (nuevoMovimiento != escenaMovimiento || nuevaVelocidad != escenaVelocidad)
    {
        parpadeoEncendido = true;
        parpadeoColorIdx = 0;
        ultimoMillisParpadeo = millis();
    }

    escenaMovimiento = nuevoMovimiento;
    escenaVelocidad = nuevaVelocidad;

    token = strtok(NULL, "|");
    if (token)
        totalColoresEscena = constrain(atoi(token), 1, 5);

    for (int i = 0; i < totalColoresEscena; i++)
    {
        int redVal = 0, greenVal = 0, blueVal = 0;

        token = strtok(NULL, "|");
        if (token)
            redVal = atoi(token);

        token = strtok(NULL, "|");
        if (token)
            greenVal = atoi(token);

        token = strtok(NULL, "|");
        if (token)
            blueVal = atoi(token);

        coloresEscena[i] = CRGB(redVal, greenVal, blueVal);
    }

    // Generar paleta para mezcla / transición
    if (escenaMovimiento == 2)
    {
        if (totalColoresEscena == 1)
        {
            for (int i = 0; i < 16; i++)
                paletaDinamica.entries[i] = coloresEscena[0];
        }
        else if (totalColoresEscena == 2)
        {
            for (int i = 0; i < 16; i++)
                paletaDinamica.entries[i] = coloresEscena[i % 2];
        }
        else if (totalColoresEscena == 3)
        {
            for (int i = 0; i < 16; i++)
                paletaDinamica.entries[i] = coloresEscena[i % 3];

            paletaDinamica.entries[15] = coloresEscena[0];
        }
        else if (totalColoresEscena == 4)
        {
            for (int i = 0; i < 16; i++)
                paletaDinamica.entries[i] = coloresEscena[i % 4];
        }
        else if (totalColoresEscena == 5)
        {
            for (int i = 0; i < 15; i++)
                paletaDinamica.entries[i] = coloresEscena[i % 5];

            paletaDinamica.entries[15] = coloresEscena[0];
        }
    }

    modoActual = 99;
    colorManual = false;
}

void renderizarEscena(uint8_t brilloMaster, uint8_t& paletaIndex)
{
    if (totalColoresEscena < 1)
        totalColoresEscena = 1;

    switch (escenaMovimiento)
    {
    case 0: // ESTÁTICO
        for (int i = 0; i < NUM_LEDS; i++)
            leds[i] = coloresEscena[i % totalColoresEscena];
        break;

    case 1: // RESPIRAR / PULSO
    {
        for (int i = 0; i < NUM_LEDS; i++)
            leds[i] = coloresEscena[i % totalColoresEscena];

        uint8_t bpm = map(escenaVelocidad, 1, 100, 4, 40);
        uint8_t minOnda = (brilloMaster < 17) ? 0 : 60;
        uint8_t ondaRaw = beatsin8(bpm, minOnda, 255);
        uint8_t brilloMax = obtenerBrilloReal(brilloMaster);
        uint8_t brilloCalc = scale8(ondaRaw, brilloMax);

        if (brilloMaster < 17 && brilloCalc < 6)
            FastLED.setBrightness(0);
        else
            FastLED.setBrightness(brilloCalc);
    }
    break;

    case 2: // TRANSICIÓN / MEZCLA
    {
        fill_palette(leds, NUM_LEDS, paletaIndex, 8,
                     paletaDinamica, 255, LINEARBLEND);

        int msMezcla = map(escenaVelocidad, 1, 100, 100, 2);

        if (millis() - ultimoMillisMezcla >= msMezcla)
        {
            ultimoMillisMezcla = millis();
            paletaIndex++;
        }
    }
    break;

    case 3: // PARPADEO
    {
        int msParpadeo = map(escenaVelocidad, 1, 100, 800, 70);
        unsigned long ahora = millis();

        if (ahora - ultimoMillisParpadeo >= (unsigned long)msParpadeo)
        {
            ultimoMillisParpadeo = ahora;
            parpadeoEncendido = !parpadeoEncendido;

            if (parpadeoEncendido)
                parpadeoColorIdx = (parpadeoColorIdx + 1) % totalColoresEscena;
        }

        if (parpadeoEncendido)
            fill_solid(leds, NUM_LEDS, coloresEscena[parpadeoColorIdx]);
        else
            fill_solid(leds, NUM_LEDS, CRGB::Black);

        break;
    }
    }
    
}



void guardarEstadoEscena()
{
    Preferences prefs;
    prefs.begin("dino", false);

    prefs.putUChar("movEsc", escenaMovimiento);
    prefs.putUChar("velEsc", escenaVelocidad);
    prefs.putUChar("numEsc", totalColoresEscena);

    for (int i = 0; i < totalColoresEscena; i++)
    {
        char clave[12];

        snprintf(clave, sizeof(clave), "rEsc%d", i);
        prefs.putUChar(clave, coloresEscena[i].r);

        snprintf(clave, sizeof(clave), "gEsc%d", i);
        prefs.putUChar(clave, coloresEscena[i].g);

        snprintf(clave, sizeof(clave), "bEsc%d", i);
        prefs.putUChar(clave, coloresEscena[i].b);
    }

    prefs.end();
}

void cargarEstadoEscena()
{
    Preferences prefs;
    prefs.begin("dino", true);

    escenaMovimiento = prefs.getUChar("movEsc", 0);
    escenaVelocidad = prefs.getUChar("velEsc", 50);
    totalColoresEscena = constrain(
        prefs.getUChar("numEsc", 1), 1, 5);

    for (int i = 0; i < totalColoresEscena; i++)
    {
        char clave[12];

        snprintf(clave, sizeof(clave), "rEsc%d", i);
        uint8_t r = prefs.getUChar(clave, 255);

        snprintf(clave, sizeof(clave), "gEsc%d", i);
        uint8_t g = prefs.getUChar(clave, 50);

        snprintf(clave, sizeof(clave), "bEsc%d", i);
        uint8_t b = prefs.getUChar(clave, 110);

        coloresEscena[i] = CRGB(r, g, b);
    }

    prefs.end();

    // Reiniciar temporizadores de la escena
    parpadeoEncendido = true;
    parpadeoColorIdx = 0;
    ultimoMillisParpadeo = millis();
    ultimoMillisMezcla = millis();

    // Reconstruir la paleta si corresponde
    if (escenaMovimiento == 2)
    {
        for (int i = 0; i < 16; i++)
            paletaDinamica.entries[i] =
                coloresEscena[i % totalColoresEscena];

        if (totalColoresEscena == 3 ||
            totalColoresEscena == 5)
            paletaDinamica.entries[15] = coloresEscena[0];
    }
}