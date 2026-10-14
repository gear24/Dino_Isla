#include <Arduino.h>
#include <FastLED.h>
#include "BluetoothSerial.h"
#include <Preferences.h>

#include "./colors/colors.h"
#include "./config/config.h"
#include "./battery/BatteryManager.h"
#include "./settings/Settings.h"
#include "./led/LEDController.h"
#include "./scenes/Scenes.h"

BluetoothSerial SerialBT;

int modoActual = 0;
uint8_t paletaIndex = 0;

bool botonEstadoAnterior = LOW;
unsigned long ultimoToque = 0;

bool colorManual = false;
CRGB colorGuardado = CRGB(255, 50, 110);

uint8_t brilloMaster = 100;

unsigned long ultimoFrame = 0; // Control de refresco visual constante

const String CMD_BRIGHTNESS = "BRILLO|";
const String CMD_SCENE = "ESCENA|";
const String CMD_BATTERY = "BATTERY";
const String CMD_NAME = "NAME|";
const String MSG_INFO = "INFO|";
const String MSG_ACK = "ACK|";

int volumenActual = 0;
bool musicaReproduciendo = false;

void setup()
{
    Serial.begin(115200);
    iniciarBateria();

    iniciarConfiguracion();

    SerialBT.begin(obtenerNombreDino());
    SerialBT.println("HELLO|" + obtenerNombreDino());

    Serial.println("¡Bluetooth activado! Esperando conexión...");

    iniciarLEDs();
}

void loop()
{
    // ---- MONITOR DE RECURSOS EN TIEMPO REAL ----
    static unsigned long ultimoCheck = 0;
    if (millis() - ultimoCheck > 20000)
    { // Cada 20 segundos
        ultimoCheck = millis();
        Serial.printf("RAM Libre: %d KB | Min Heap histórico: %d KB\n",
                      ESP.getFreeHeap() / 1024,
                      ESP.getMinFreeHeap() / 1024);
    }

    // ---- BOTÓN TOUCH ----
    bool botonEstadoActual = digitalRead(TOUCH_ISLA_PIN);
    if (botonEstadoActual == HIGH && botonEstadoAnterior == LOW && millis() - ultimoToque > 300)
    {

        ultimoToque = millis();
        modoActual++;
        if (modoActual > 7)
            modoActual = 0;

        colorManual = false;
        limpiarLEDs();
        Serial.println("Touch detectado");
        Serial.println(modoActual);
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

                String nuevoNombre = comando.substring(CMD_NAME.length());
                guardarNombreDino(nuevoNombre);
                delay(500);

                ESP.restart();

                Serial.println(MSG_INFO + "Nombre cargado: " + obtenerNombreDino());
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
                procesarComandoEscena(comando, modoActual, colorManual);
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
            Serial.println("Nombre cargado: " + obtenerNombreDino());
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
            renderizarEscena(brilloMaster, paletaIndex);
        break;
    }
    } // Cierre switch modoActual

    // ---- CONTROL CENTRALIZADO DE BRILLO GLOBAL ---- //
    if (modoActual == 0)
    {
        FastLED.setBrightness(0);
        fill_solid(leds, NUM_LEDS, CRGB::Black);
    }
    else
    {
        if (modoActual != 1 && !(modoActual == 99 && escenaControlaBrillo()))
        {
            FastLED.setBrightness(obtenerBrilloReal(brilloMaster));
        }
    }

    FastLED.show();
}