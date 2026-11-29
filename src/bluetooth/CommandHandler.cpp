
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
#include "../time/TimeManager.h"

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
static const String CMD_BATTERY_FORCE = "BATTERY_FORCE";
static const String CMD_AUTOFIESTA = "AUTOFIESTA|";
static const String CMD_FIESTA_STYLE = "FIESTASTYLE|";
static const String CMD_TIME = "TIME|";

static const String MSG_INFO = "INFO|";

ResultadoComandoBluetooth procesarComandoBluetooth(
    const String &comando,
    int &modoActual,
    bool &colorManual,
    uint8_t &brilloMaster,
    CRGB &colorGuardado,
    bool &panzaEstado)

{
    // ---- PANZA ----
    if (comando == "PANZA|ON")
    {
        panzaEstado = true;
        return CONTINUAR_LOOP;
    }
    if (comando == "PANZA|OFF")
    {
        panzaEstado = false;
        return CONTINUAR_LOOP;
    }
    if (comando == "PANZA|TOGGLE")
    {
        panzaEstado = !panzaEstado;
        return CONTINUAR_LOOP;
    }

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
        // Lee del cache. NO hace dark read. Sin flash.
        // El cache se refresca cada 60s automáticamente.
        EstadoBateria bat = obtenerEstadoBateria();

        if (!bat.valida)
        {
            // Primera petición antes de t=60: forzar UNA vez
            // (solo si el cache está vacío)
            actualizarBateriaForzada();
            bat = obtenerEstadoBateria();
        }

        enviarBluetooth("BATTERY|" + String(bat.porcentaje));
        enviarBluetooth("BATINFO|" + String(bat.raw) + "|" +
                        String(bat.voltaje, 3));
        return FINALIZAR_LOOP;
    }
    // ---- BATERÍA FORZADA ----
    else if (comando == CMD_BATTERY_FORCE)
    {
        // Forzar lectura de batería y actualizar cache
        actualizarBateriaForzada();
        EstadoBateria bat = obtenerEstadoBateria();
        enviarBluetooth("BATTERY|" + String(bat.porcentaje));
        enviarBluetooth("BATINFO|" + String(bat.raw) + "|" +
                        String(bat.voltaje, 3));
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
        Serial.printf("Volumen: %d\n", vol);
    }
    else if (comando == CMD_PLAY)
    {
        actualizarEstadoReproduccion(true);
        Serial.println("PLAY");
    }
    else if (comando == CMD_PAUSE)
    {
        actualizarEstadoReproduccion(false);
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

    else if (comando.startsWith(CMD_AUTOFIESTA))
    {
        bool activo = comando.substring(CMD_AUTOFIESTA.length()).toInt() == 1;
        guardarAutoFiesta(activo);
        enviarBluetooth("AUTOFIESTA|" + String(activo ? 1 : 0));
        Serial.printf("Auto-fiesta: %s\n", activo ? "ON" : "OFF");
    }
    else if (comando.startsWith(CMD_FIESTA_STYLE))
    {
        uint8_t style = comando.substring(CMD_FIESTA_STYLE.length()).toInt();
        if (style <= 2)
        {
            guardarFiestaStyle(style);
            enviarBluetooth("FIESTASTYLE|" + String(style));
            Serial.printf("Fiesta style: %u\n", style);
        }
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
    // ----HORA ----
    else if (comando.startsWith(CMD_TIME))
    {
        uint32_t epoch = strtoul(
            comando.substring(CMD_TIME.length()).c_str(),
            nullptr, 10);

        // Sanity: rechaza cualquier cosa anterior a 2020-01-01
        if (epoch > 1577836800UL)
        {
            sincronizarTiempo(epoch);
            Serial.printf("Time synced: %u (%.2u:%.2u local)\n",
                          epoch,
                          (epoch % 86400) / 3600,
                          (epoch % 3600) / 60);
        }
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
