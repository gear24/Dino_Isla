#include <Arduino.h>
#include <FastLED.h>

#include "./colors/colors.h"
#include "./config/config.h"
#include "./battery/BatteryManager.h"
#include "./settings/Settings.h"
#include "./led/LEDController.h"
#include "./scenes/Scenes.h"
#include "./bluetooth/BluetoothManager.h"
#include "./bluetooth/CommandHandler.h"


int modoActual = 0;
uint8_t paletaIndex = 0;

bool botonEstadoAnterior = LOW;
unsigned long ultimoToque = 0;

bool colorManual = false;
CRGB colorGuardado = CRGB(255, 50, 110);

uint8_t brilloMaster = 100;

unsigned long ultimoFrame = 0; // Control de refresco visual constante

const String MSG_ACK = "ACK|";

int volumenActual = 0;
bool musicaReproduciendo = false;

void setup()
{
    Serial.begin(115200);
    iniciarBateria();

    iniciarConfiguracion();

    iniciarBluetooth(obtenerNombreDino());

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
 
if (bluetoothDisponible())
{
    String comando = leerComandoBluetooth();

    if (comando.length() > 0)
    {
        Serial.print("BT: ");
        Serial.println(comando);

        int bateriaRaw = analogRead(BATTERY_PIN);
        float voltajeBateria = bateriaRaw * (3.909 / 2167.0);

        Serial.print("RAW: ");
        Serial.print(bateriaRaw);
        Serial.print(" | Voltaje: ");
        Serial.print(voltajeBateria, 3);
        Serial.print(" | Porcentaje: ");
        Serial.println(obtenerPorcentajeBateria(voltajeBateria));

        ResultadoComandoBluetooth resultado =
            procesarComandoBluetooth(
                comando,
                modoActual,
                colorManual,
                brilloMaster,
                colorGuardado,
                volumenActual,
                musicaReproduciendo);

        if (resultado == FINALIZAR_LOOP)
        {
            return;
        }

        enviarBluetooth(MSG_ACK + comando);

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