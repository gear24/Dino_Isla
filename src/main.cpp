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
#include "./audio/BeatDetector.h"
#include "./tft/TFTManager.h"
#include "./time/TimeManager.h"
#include "./storage/StorageManager.h"
#include "./tft/WallpaperManager.h"

int modoActual = 0;
uint8_t paletaIndex = 0;

bool colorManual = false;
CRGB colorGuardado = CRGB(255, 50, 110);

uint8_t brilloMaster = 100;

unsigned long ultimoFrame = 0; // Control de refresco visual constante

const String MSG_ACK = "ACK|";
static int modoAnteriorFiesta = 0;
static uint32_t inicioPausaFiesta = 0;
static constexpr uint32_t PAUSA_FIESTA_MS = 5000;
// static uint32_t audioStartedEn = 0;
// static bool audioActivo = false;
// static bool audioYaEstabaFiesta = false;
static bool cambioAutomaticoPendiente = false;
static int modoAnteriorLoop = 0;

// Luz Panza
bool panzaEstado = false;

void setup()
{
    Serial.begin(115200);
    delay(2000);
    Serial.println("\n\n=== BOOT DINO ===");

    // LED panza (transistor): apagado al arrancar
    pinMode(LED_PANZA_PIN, OUTPUT);
    digitalWrite(LED_PANZA_PIN, LOW);
    iniciarBateria();
    iniciarConfiguracion();
    iniciarTiempo();
    cargarEstadoEscena();

    cargarEstadoLuz(
        modoActual,
        brilloMaster,
        colorManual,
        colorGuardado);

    iniciarSD();
    iniciarBluetooth(obtenerNombreDino());
    Serial.println("Iniciando A2DP...");
    iniciarAudio(obtenerNombreDino().c_str());
    iniciarBeatDetector();
    iniciarLEDs();
    iniciarTouch();
    iniciarTFT();
    iniciarTFT();
    iniciarWallpapers(); // ← NUEVO

    // Restaurar estado de la panza
    panzaEstado = obtenerPanzaEstado();
    digitalWrite(LED_PANZA_PIN, panzaEstado ? HIGH : LOW);
    // Restaurar modo anterior de fiesta
    modoAnteriorFiesta = obtenerModoAnteriorFiesta();

    // Si arrancamos en modo 8 sin música, saltar al modo anterior
    if (modoActual == 8)
    {
        modoActual = modoAnteriorFiesta;
        guardarEstadoLuz(modoActual, brilloMaster, colorManual, colorGuardado);
        Serial.printf("Arranque en modo 8 sin música → modo %d\n", modoActual);
    }
    modoAnteriorLoop = modoActual;
    // ---- ACTIVAR AMPLIFICADOR (último paso) ----
    delay(200);            // dejar que TFT y bus SPI se estabilicen
    activarAmplificador(); // ← NUEVO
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
    int modoAntesTouch = modoActual;
    actualizarTouch(modoActual, colorManual);
    actualizarTouchPanza(panzaEstado);

    // Si el touch cambió el modo, persistirlo
    if (modoActual != modoAntesTouch)
    {
        guardarEstadoLuz(modoActual, brilloMaster, colorManual, colorGuardado);
        Serial.println("Modo guardado por touch");
    }
    // ---- MONITOR SERIE (CABLE) ----
    if (serialDisponible())
    {
        String comando = leerComandoSerial();

        if (comando.length() > 0)
        {
            Serial.print("USB: ");
            Serial.println(comando);

            ResultadoComandoBluetooth resultado =
                procesarComandoBluetooth(
                    comando,
                    modoActual,
                    colorManual,
                    brilloMaster,
                    colorGuardado,
                    panzaEstado); // ← NUEVO

            if (resultado == FINALIZAR_LOOP)
            {
                return;
            }

            Serial.println("ACK|" + comando);
        }
    }
    // ---- BLUETOOTH (CELULAR) 📱 ----
    actualizarEstadoBluetooth();
    // Detectar conexión nueva y enviar estado de panza
    static bool clienteAnterior = false;
    bool clienteAhora = bluetoothConectado();
    if (clienteAhora && !clienteAnterior)
    {
        enviarBluetooth("PANZA|" + String(panzaEstado ? 1 : 0));
        Serial.println("PANZA enviada al conectar");
    }
    clienteAnterior = clienteAhora;

    if (bluetoothDisponible())
    {
        String comando = leerComandoBluetooth();

        if (comando.length() > 0)
        {
            Serial.print("BT: ");
            Serial.println(comando);

            int porcentaje = leerPorcentajeBateria(); // 15 lecturas, correcto
            Serial.printf("Batería: %d%%\n", porcentaje);

            // Serial.print("RAW: ");
            // Serial.print(bateriaRaw);
            // Serial.print(" | Voltaje: ");
            // Serial.print(voltajeBateria, 3);
            // Serial.print(" | Porcentaje: ");
            // Serial.println(obtenerPorcentajeBateria(voltajeBateria));

            ResultadoComandoBluetooth resultado =
                procesarComandoBluetooth(
                    comando,
                    modoActual,
                    colorManual,
                    brilloMaster,
                    colorGuardado,
                    panzaEstado); // ← NUEVO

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

    // Aplicar estado de panza (por touch o por comando BT/serial)
    digitalWrite(LED_PANZA_PIN, panzaEstado);

    // Persistir cambios de panza + broadcast si cambió
    static bool panzaAnterior = panzaEstado;
    if (panzaEstado != panzaAnterior)
    {
        panzaAnterior = panzaEstado;
        guardarPanzaEstado(panzaEstado);

        if (bluetoothConectado())
        {
            enviarBluetooth("PANZA|" + String(panzaEstado ? 1 : 0));
        }

        Serial.println(panzaEstado ? "Panza ON" : "Panza OFF");
    }

    // ---- BATERÍA (cache periódico para TFT) ----
    actualizarBateriaPeriodica();
    imprimirMetadataAVRCP();

    // ---- AUTO-FIESTA ----
    // ---- AUTO-FIESTA (silencio real, no AVRCP) ----
    static bool audioRealActivo = false;
    static uint32_t audioRealStartedEn = 0;
    static uint32_t ultimoCambioManual = 0;
    static constexpr uint32_t COOLDOWN_MANUAL_MS = 30000; // 30s

    bool realmenteDetenida = musicaRealmenteDetenida();

    // Detectar cambio manual (touch o BT) para cooldown
    if (modoActual != modoAnteriorLoop)
    {
        if (!cambioAutomaticoPendiente && modoActual != 8 && modoActual != 0)
        {
            ultimoCambioManual = millis();
            Serial.println("Cambio manual detectado, cooldown 30s");
        }
        cambioAutomaticoPendiente = false;
        modoAnteriorLoop = modoActual;
    }

    // Detectar audio real (silencio-based)
    if (!realmenteDetenida && !audioRealActivo)
    {
        audioRealActivo = true;
        audioRealStartedEn = millis();
        Serial.println("Audio real detectado");
    }
    else if (realmenteDetenida && audioRealActivo)
    {
        audioRealActivo = false;
        Serial.println("Audio real detenido");
    }

    // Auto-fiesta: solo con audio real 5s+ y cooldown expirado
    bool enCooldown = (millis() - ultimoCambioManual < COOLDOWN_MANUAL_MS);
    if (audioRealActivo &&
        (millis() - audioRealStartedEn > 5000) &&
        !enCooldown &&
        obtenerAutoFiesta() &&
        modoActual != 8 && modoActual != 0)
    {
        modoAnteriorFiesta = modoActual;               // guarda el modo real (5)
        guardarModoAnteriorFiesta(modoAnteriorFiesta); // persiste 5
        modoActual = 8;
        cambioAutomaticoPendiente = true;
        guardarEstadoLuz(modoActual, brilloMaster, colorManual, colorGuardado);
        Serial.printf("Auto-fiesta: activado (desde modo %d)\n", modoAnteriorFiesta);
    }

    // Volver si silencio real por 10s+
    if (modoActual == 8 && realmenteDetenida)
    {
        if (inicioPausaFiesta == 0)
            inicioPausaFiesta = millis();
        else if (millis() - inicioPausaFiesta > PAUSA_FIESTA_MS)
        {
            modoActual = modoAnteriorFiesta;
            inicioPausaFiesta = 0;
            cambioAutomaticoPendiente = true;
            guardarEstadoLuz(modoActual, brilloMaster, colorManual, colorGuardado);
            Serial.println("Auto-fiesta: volver al modo anterior");
        }
    }
    else if (modoActual != 8)
    {
        inicioPausaFiesta = 0;
    }

    // ---- LÓGICA DE MODOS ----
    renderizarModo(
        modoActual,
        paletaIndex,
        brilloMaster,
        colorGuardado);

    // ---- PANTALLA TFT ----
    actualizarTFT(modoActual);
}
