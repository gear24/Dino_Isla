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
#include "./touch/TouchManager.h"
#include "./modes/ModeManager.h"
#include "./serial/SerialManager.h"
#include "./audio/AudioManager.h"

int modoActual = 0;
uint8_t paletaIndex = 0;

bool colorManual = false;
CRGB colorGuardado = CRGB(255, 50, 110);

uint8_t brilloMaster = 100;

unsigned long ultimoFrame = 0; // Control de refresco visual constante

const String MSG_ACK = "ACK|";

int volumenActual = 0;
bool musicaReproduciendo = false;

//Luz Panza
bool panzaEstado = false;

void setup()
{
    Serial.begin(115200);
    iniciarBateria();
    iniciarConfiguracion();
    cargarEstadoEscena();

    cargarEstadoLuz(
        modoActual,
        brilloMaster,
        colorManual,
        colorGuardado);
    iniciarBluetooth(obtenerNombreDino());
    Serial.println("Iniciando A2DP...");
    iniciarAudio(obtenerNombreDino().c_str());
    iniciarLEDs();
    iniciarTouch();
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
    actualizarTouch(modoActual, colorManual);
    actualizarTouchPanza(panzaEstado);

    // ---- MONITOR SERIE (CABLE) ----
    actualizarMonitorSerie(modoActual, colorManual);

    // ---- BLUETOOTH (CELULAR) 📱 ----
    actualizarEstadoBluetooth(); 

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
    renderizarModo(
        modoActual,
        paletaIndex,
        brilloMaster,
        colorGuardado);
}