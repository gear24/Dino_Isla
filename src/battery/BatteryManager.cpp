#include "BatteryManager.h"
#include "./config/config.h"
#include <FastLED.h>

static EstadoBateria estadoBateria = {0, 0.0f, 0, 0, false};
static uint32_t ultimaActualizacion = 0;
static constexpr uint32_t INTERVALO_MS = 60000; // 60s

void iniciarBateria()
{
    analogReadResolution(12);
    analogSetPinAttenuation(BATTERY_PIN, ADC_11db);
}

int obtenerPorcentajeBateria(float voltaje)
{
    if (voltaje >= 4.15) return 100;
    if (voltaje >= 4.05) return 90;
    if (voltaje >= 3.95) return 80;
    if (voltaje >= 3.85) return 70;
    if (voltaje >= 3.78) return 60;
    if (voltaje >= 3.70) return 50;
    if (voltaje >= 3.65) return 40;
    if (voltaje >= 3.58) return 30;
    if (voltaje >= 3.50) return 20;
    if (voltaje >= 3.40) return 10;
    if (voltaje >= 3.30) return 5;
    return 0;
}

int leerPorcentajeBateria()
{
    long suma = 0;
    for (int i = 0; i < 15; i++) suma += analogRead(BATTERY_PIN);
    int raw = suma / 15;
    float v = raw * (3.909f / 2167.0f);
    return obtenerPorcentajeBateria(v);
}

// Lee 64 muestras y devuelve la mediana (robusta a ruido PWM)
static int leerADCMuestrasMedianas()
{
    constexpr int N = 64;
    int muestras[N];
    for (int i = 0; i < N; i++)
        muestras[i] = analogRead(BATTERY_PIN);

    // Insertion sort (N pequeño, no importa rendimiento)
    for (int i = 1; i < N; i++)
    {
        int v = muestras[i];
        int j = i - 1;
        while (j >= 0 && muestras[j] > v)
        {
            muestras[j + 1] = muestras[j];
            j--;
        }
        muestras[j + 1] = v;
    }
    return muestras[N / 2]; // mediana
}

static void leerBateriaDark()
{
    // Brillo casi invisible pero mantiene la fuente cargada
    FastLED.setBrightness(2);
    FastLED.show();
    delayMicroseconds(3000); // 3ms para estabilizar el riel

    int raw = leerADCMuestrasMedianas();
    float v = raw * (3.909f / 2167.0f);

    estadoBateria.raw = raw;
    estadoBateria.voltaje = v;
    estadoBateria.porcentaje = obtenerPorcentajeBateria(v);
    estadoBateria.ultimaLectura = millis();
    estadoBateria.valida = true;
    ultimaActualizacion = millis();

    Serial.printf("Batería: %d%% (%.3fV) [mediana de 64]\n",
                  estadoBateria.porcentaje, v);
}

EstadoBateria obtenerEstadoBateria()
{
    return estadoBateria;
}

void actualizarBateriaPeriodica()
{
    uint32_t ahora = millis();
    if (ahora < 10000) return; // primeros 10s: estabilización
    if (estadoBateria.valida && (ahora - ultimaActualizacion < INTERVALO_MS))
        return;
    leerBateriaDark();
}

void actualizarBateriaForzada()
{
    leerBateriaDark();
}