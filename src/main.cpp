#include <Arduino.h>
#include <FastLED.h>
#include "BluetoothSerial.h"
#include <Preferences.h>
#define BATTERY_PIN 34

Preferences prefs;

BluetoothSerial SerialBT;
String dinoName = "Dino";

#define LED_PIN 23
#define NUM_LEDS 60
#define LED_TYPE WS2812B
#define COLOR_ORDER GRB

CRGB leds[NUM_LEDS];

#define TOUCH_ISLA_PIN 14

int modoActual = 0;
uint8_t paletaIndex = 0;

bool botonEstadoAnterior = LOW;
unsigned long ultimoToque = 0;

bool colorManual = false;
CRGB colorGuardado = CRGB(255, 50, 110);

uint8_t brilloMaster = 100;

CRGBPalette16 paletaLava = LavaColors_p;
CRGBPalette16 paletaOceano = OceanColors_p;
CRGBPalette16 paletaforest = ForestColors_p;
CRGBPalette16 paletafiesta = PartyColors_p;

// --- VARIABLES PARA EL MOTOR DE ESCENAS ---
int escenaMovimiento = 0;     // 0: Estático, 1: Pulso/Respirar, 2: Transición, 3: Parpadeo
uint8_t escenaVelocidad = 50; // Rango 1 a 100 desde la App
CRGB coloresEscena[5] = {CRGB(255, 50, 110)};
uint8_t totalColoresEscena = 1;

// Variables de tiempo inmutables para Parpadeo
bool parpadeoEncendido = true;
uint8_t parpadeoColorIdx = 0;
unsigned long ultimoMillisParpadeo = 0;
unsigned long ultimoMillisMezcla = 0;
unsigned long ultimoFrame = 0; // Control de refresco visual constante

const String CMD_BRIGHTNESS = "BRILLO|";
const String CMD_SCENE = "ESCENA|";
const String CMD_BATTERY = "BATTERY";
const String CMD_NAME = "NAME|";
const String MSG_INFO = "INFO|";
const String MSG_ACK = "ACK|";

CRGBPalette16 paletaDinamica;
int volumenActual = 0;
bool musicaReproduciendo = false;

// Mapeo de brillo bajo calibrado
uint8_t obtenerBrilloReal(uint8_t brilloPorcentaje)
{
    if (brilloPorcentaje == 0)
        return 0;
    return map(brilloPorcentaje, 1, 100, 1, 110);
}
int obtenerPorcentajeBateria(float voltaje)
{
    if (voltaje >= 4.15)
        return 100;
    if (voltaje >= 4.05)
        return 90;
    if (voltaje >= 3.95)
        return 80;
    if (voltaje >= 3.85)
        return 70;
    if (voltaje >= 3.78)
        return 60;
    if (voltaje >= 3.70)
        return 50;
    if (voltaje >= 3.65)
        return 40;
    if (voltaje >= 3.58)
        return 30;
    if (voltaje >= 3.50)
        return 20;
    if (voltaje >= 3.40)
        return 10;
    if (voltaje >= 3.30)
        return 5;
    return 0;
}

void setup()
{
    Serial.begin(115200);
    analogReadResolution(12);
    analogSetPinAttenuation(BATTERY_PIN, ADC_11db);
    prefs.begin("dino", false);

    dinoName = prefs.getString(
        "name",
        "Dino");

    SerialBT.begin(dinoName);
    SerialBT.println("HELLO|" + dinoName);
    Serial.println("¡Bluetooth activado! Esperando conexión...");

    FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS)
        .setCorrection(TypicalLEDStrip);

    // Límite de seguridad de corriente (900mA)
    FastLED.setMaxPowerInVoltsAndMilliamps(5, 900);

    FastLED.clear();
    FastLED.show();
}

void loop()
{

    // ---- BOTÓN TOUCH ----
    bool botonEstadoActual = digitalRead(TOUCH_ISLA_PIN);
    if (botonEstadoActual == HIGH && botonEstadoAnterior == LOW && millis() - ultimoToque > 300)
    {
        ultimoToque = millis();
        modoActual++;
        if (modoActual > 7)
            modoActual = 0;

        colorManual = false;
        FastLED.clear();
        FastLED.show();
    }
    botonEstadoAnterior = botonEstadoActual;

    // ---- MONITOR SERIE (CABLE) ----
    if (Serial.available() > 0)
    {
        char entrada = Serial.read();
        if (entrada >= '0' && entrada <= '7')
        {
            modoActual = entrada - '0';
            colorManual = false;
        }
    }

    // ---- BLUETOOTH (CELULAR) 📱 ----
    if (SerialBT.available())
    {
        String comando = SerialBT.readStringUntil('\n');
        comando.trim();

        if (comando.length() > 0)
        {
            Serial.print("BT: ");
            Serial.println(comando);
            int bateriaRaw = analogRead(BATTERY_PIN);
            float voltajeBateria = bateriaRaw * (3.909 / 2167.0);

            Serial.print("RAW: ");
            Serial.print(bateriaRaw);
            Serial.print(" | BAT: ");
            Serial.print(voltajeBateria, 3);
            Serial.print("V | %: ");
            Serial.println(obtenerPorcentajeBateria(voltajeBateria));

            if (comando == "0")
            {
                modoActual = 0;
                colorManual = false;
            }
            else if (comando == "1")
            {
                modoActual = 1;
                colorManual = false;
            }
            else if (comando == "2")
            {
                modoActual = 2;
                colorManual = false;
            }
            else if (comando == "3")
            {
                modoActual = 3;
                colorManual = false;
                SerialBT.println(MSG_INFO + "Modo Lava");
            }
            else if (comando == "4")
            {
                modoActual = 4;
                colorManual = false;
            }
            else if (comando == "5")
            {
                modoActual = 5;
                colorManual = false;
            }
            else if (comando == "6")
            {
                modoActual = 6;
                colorManual = false;
            }
            else if (comando == "7")
            {
                modoActual = 7;
                colorManual = true;
            }

            // 🌟 Brillo
            else if (comando.startsWith(CMD_BRIGHTNESS))
            {
                brilloMaster = atoi(comando.substring(CMD_BRIGHTNESS.length()).c_str());
            }

            else if (comando == CMD_BATTERY)
            {
                // 1. Apagar temporalmente la tira
                FastLED.setBrightness(0);
                FastLED.show();

                // 2. Pausa para rebote de voltaje en reposo (15ms exactos)
                delay(15);

                // 3. Tomar 15 muestras continuas SIN delay interno (tarda ~0.2ms)
                long suma = 0;
                for (int i = 0; i < 15; i++)
                {
                    suma += analogRead(BATTERY_PIN);
                }

                // 4. Restaurar el brillo original inmediatamente
                FastLED.setBrightness(obtenerBrilloReal(brilloMaster));
                FastLED.show();

                // 5. Cálculos y respuesta
                int bateriaRaw = suma / 15;
                float voltajeBateria = bateriaRaw * (3.909 / 2167.0);
                int porcentaje = obtenerPorcentajeBateria(voltajeBateria);

                SerialBT.println("BATTERY|" + String(porcentaje));
                SerialBT.println("BATINFO|" + String(bateriaRaw) + "|" + String(voltajeBateria, 3));

                return;
            }

            else if (comando.startsWith(CMD_NAME))
            {
                Serial.println("Recibido: " + comando);

                dinoName = comando.substring(CMD_NAME.length());

                prefs.putString("name", dinoName);

                delay(500);

                ESP.restart();

                SerialBT.println(MSG_INFO + "Nombre cambiado: " + dinoName);
                Serial.println("Nuevo nombre: " + dinoName);
            }
            else if (comando == "RESTART")
            {
                ESP.restart();
            }
            else if (comando.startsWith("VOLUMEN|"))
            {

                volumenActual = comando.substring(8).toInt();

                Serial.print("Volumen: ");
                Serial.println(volumenActual);
            }
            else if (comando == "PLAY")
            {
                musicaReproduciendo = true;

                Serial.println("PLAY");
            }

            else if (comando == "PAUSE")
            {
                musicaReproduciendo = false;
                Serial.println("PAUSE");
            }
            else if (comando.startsWith("SONG|"))
            {
                String datos = comando.substring(5);

                Serial.println("Cancion recibida: " + datos);
            }

            // 🌟 Escena dinámica
            else if (comando.startsWith(CMD_SCENE))
            {
                char buf[256];
                strncpy(buf, comando.c_str(), sizeof(buf));

                char *token = strtok(buf, "|"); // "ESCENA"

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
                {
                    totalColoresEscena = constrain(atoi(token), 1, 5);
                }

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

                // Generar Paleta para Mezcla / Transición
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

            // 🌟 Parser de Color Manual
            else
            {
                int r = -1, g = -1, b = -1;
                if (sscanf(comando.c_str(), "%d,%d,%d", &r, &g, &b) == 3 || sscanf(comando.c_str(), "%d %d %d", &r, &g, &b) == 3)
                {
                    colorGuardado = CRGB(r, g, b);
                    colorManual = true;
                    modoActual = 7;
                }
            }
            SerialBT.println(MSG_ACK + comando);
            Serial.println("Nombre cargado: " + dinoName);
        }
    }

    // ---- LIMITADOR DE FRAMERATE EN PANTALLA (~60 FPS fijo) ----
    // Esto impide que el spam de mensajes de brillo acelere el refresco visual
    if (millis() - ultimoFrame < 16)
    {
        return;
    }
    ultimoFrame = millis();

    // ---- LÓGICA DE MODOS ----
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
    }
    break;

    case 2: // Paleta OCÉANO
        fill_palette(leds, NUM_LEDS, paletaIndex, 8, OceanColors_p, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 3: // PALETA DE LAVA
        fill_palette(leds, NUM_LEDS, paletaIndex, 8, paletaLava, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 4: // ARCOÍRIS
        fill_rainbow(leds, NUM_LEDS, paletaIndex, 20);
        paletaIndex++;
        break;

    case 5: // Paleta forest
        fill_palette(leds, NUM_LEDS, paletaIndex, 8, paletaforest, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 6: // Paleta fiesta
        fill_palette(leds, NUM_LEDS, paletaIndex, 8, paletafiesta, 255, LINEARBLEND);
        paletaIndex++;
        break;

    case 7: // COLOR FIJO MANUAL
        fill_solid(leds, NUM_LEDS, colorGuardado);
        break;

    case 99: // 🦖 MOTOR DE ESCENAS PERSONALIZADAS DESDE LA APP
    {
        if (totalColoresEscena < 1)
            totalColoresEscena = 1;

        switch (escenaMovimiento)
        {
        case 0: // ESTÁTICO
            for (int i = 0; i < NUM_LEDS; i++)
            {
                leds[i] = coloresEscena[i % totalColoresEscena];
            }
            break;

        case 1: // RESPIRAR / PULSO
        {
            for (int i = 0; i < NUM_LEDS; i++)
            {
                leds[i] = coloresEscena[i % totalColoresEscena];
            }
            uint8_t bpm = map(escenaVelocidad, 1, 100, 4, 40);

            uint8_t minOnda = (brilloMaster < 17) ? 0 : 60;
            uint8_t ondaRaw = beatsin8(bpm, minOnda, 255);

            uint8_t brilloMax = obtenerBrilloReal(brilloMaster);
            uint8_t brilloCalc = scale8(ondaRaw, brilloMax);

            if (brilloMaster < 17 && brilloCalc < 6)
            {
                FastLED.setBrightness(0);
            }
            else
            {
                FastLED.setBrightness(brilloCalc);
            }
        }
        break;

        case 2: // TRANSICIÓN / MEZCLA
        {
            fill_palette(leds, NUM_LEDS, paletaIndex, 8, paletaDinamica, 255, LINEARBLEND);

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
                {
                    parpadeoColorIdx = (parpadeoColorIdx + 1) % totalColoresEscena;
                }
            }

            if (parpadeoEncendido)
            {
                fill_solid(leds, NUM_LEDS, coloresEscena[parpadeoColorIdx]);
            }
            else
            {
                fill_solid(leds, NUM_LEDS, CRGB::Black);
            }
            break;
        }
        } // Cierre switch escenaMovimiento
        break;
    } // Cierre case 99
    } // Cierre switch modoActual

    // ---- CONTROL CENTRALIZADO DE BRILLO GLOBAL ---- //
    if (modoActual == 0)
    {
        FastLED.setBrightness(0);
        fill_solid(leds, NUM_LEDS, CRGB::Black);
    }
    else
    {
        if (modoActual != 1 && !(modoActual == 99 && escenaMovimiento == 1))
        {
            FastLED.setBrightness(obtenerBrilloReal(brilloMaster));
        }
    }

    FastLED.show();
}