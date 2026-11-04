
#include "CommandHandler.h"

#include <stdio.h>
#include <stdlib.h>

#include "BluetoothManager.h"
#include "../battery/BatteryManager.h"
#include "../config/config.h"
#include "../led/LEDController.h"
#include "../scenes/Scenes.h"
#include "../settings/Settings.h"
#include "../colors/colors.h"
#include "../audio/AudioManager.h"

// ---- COMANDOS DEL PROTOCOLO ----
static const String CMD_BRIGHTNESS = "BRILLO|";
static const String CMD_BATTERY = "BATTERY";
static const String CMD_NAME = "NAME|";
static const String CMD_RESTART = "RESTART";
static const String CMD_VOLUME = "VOLUMEN|";
static const String CMD_PLAY = "PLAY";
static const String CMD_PAUSE = "PAUSE";
static const String CMD_SONG = "SONG|";
static const String CMD_SCENE = "ESCENA|";

static const String MSG_INFO = "INFO|";

ResultadoComandoBluetooth procesarComandoBluetooth(
    const String &comando,
    int &modoActual,
    bool &colorManual,
    uint8_t &brilloMaster,
    CRGB &colorGuardado,
    int &volumenActual,
    bool &musicaReproduciendo)
{
    // ---- MODOS PREDEFINIDOS ----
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
        enviarBluetooth(MSG_INFO + "Modo Lava");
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
    else if (comando == "8")
    {
        modoActual = 8;
        colorManual = false;
    }

    // ---- BRILLO ----
    else if (comando.startsWith(CMD_BRIGHTNESS))
    {
        brilloMaster = atoi(
            comando.substring(CMD_BRIGHTNESS.length()).c_str());
    }

    // ---- BATERÍA ----
    else if (comando == CMD_BATTERY)
    {
        FastLED.setBrightness(0);
        FastLED.show();

        delay(15);

        long suma = 0;

        for (int i = 0; i < 15; i++)
        {
            suma += analogRead(BATTERY_PIN);
        }

        FastLED.setBrightness(obtenerBrilloReal(brilloMaster));
        FastLED.show();

        int bateriaRaw = suma / 15;
        float voltajeBateria = bateriaRaw * (3.909 / 2167.0);
        int porcentaje = obtenerPorcentajeBateria(voltajeBateria);

        enviarBluetooth("BATTERY|" + String(porcentaje));
        enviarBluetooth(
            "BATINFO|" + String(bateriaRaw) + "|" +
            String(voltajeBateria, 3));

        return FINALIZAR_LOOP;
    }

    // ---- CAMBIAR NOMBRE ----
    else if (comando.startsWith(CMD_NAME))
    {
        Serial.println("Recibido: " + comando);

        String nuevoNombre = comando.substring(CMD_NAME.length());
        guardarNombreDino(nuevoNombre);

        delay(500);
        ESP.restart();
    }

    // ---- REINICIAR ----
    else if (comando == CMD_RESTART)
    {
        ESP.restart();
    }

    // ---- ESTADO MUSICAL ----
    else if (comando.startsWith(CMD_VOLUME))
    {
        int vol = comando.substring(CMD_VOLUME.length()).toInt();
        establecerVolumenAudio(vol);
        volumenActual = vol; // mantener por compatibilidad

        Serial.print("Volumen: ");
        Serial.println(volumenActual);
    }
    else if (comando == CMD_PLAY)
    {
        musicaReproduciendo = true;
        actualizarEstadoReproduccion(true); // ← NUEVO
        Serial.println("PLAY");
    }
    else if (comando == CMD_PAUSE)
    {
        musicaReproduciendo = false;
        actualizarEstadoReproduccion(false); // ← NUEVO
        Serial.println("PAUSE");
    }
    else if (comando.startsWith(CMD_SONG))
    {
        notificarSongRecibido(comando); // parsea y guarda en infoPista

        InfoPista p = obtenerInfoPista();
        Serial.printf("Pista: %s - %s [%s/%s] (%s)\n",
                      p.titulo.c_str(), p.artista.c_str(),
                      p.tiempoActual.c_str(), p.duracion.c_str(),
                      p.fuente.c_str());
    }

    // ---- ESCENAS PERSONALIZADAS ----
    else if (comando.startsWith(CMD_SCENE))
    {
        procesarComandoEscena(comando, modoActual, colorManual);
        guardarEstadoEscena();

        guardarEstadoLuz(
            modoActual,
            brilloMaster,
            colorManual,
            colorGuardado);
    }

    // ---- COLOR MANUAL ----
    else
    {
        int r = -1, g = -1, b = -1;

        if (sscanf(comando.c_str(), "%d,%d,%d", &r, &g, &b) == 3 ||
            sscanf(comando.c_str(), "%d %d %d", &r, &g, &b) == 3)
        {
            colorGuardado = CRGB(r, g, b);
            colorManual = true;
            modoActual = 7;
        }
    }

    if (comando == "0" || comando == "1" ||
        comando == "2" || comando == "3" ||
        comando == "4" || comando == "5" ||
        comando == "6" || comando == "7" ||
        comando == "8" ||
        comando.startsWith(CMD_BRIGHTNESS) ||
        comando.startsWith(CMD_SCENE) ||
        colorManual)
    {
        guardarEstadoLuz(
            modoActual,
            brilloMaster,
            colorManual,
            colorGuardado);
    }
    return CONTINUAR_LOOP;
}
