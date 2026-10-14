
#include "BatteryManager.h"
#include "./config/config.h"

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

    for (int i = 0; i < 15; i++)
    {
        suma += analogRead(BATTERY_PIN);
    }

    int bateriaRaw = suma / 15;
    float voltaje = bateriaRaw * (3.909f / 2167.0f);

    return obtenerPorcentajeBateria(voltaje);
}
