#pragma once
#include <Arduino.h>

struct EstadoBateria
{
    uint8_t porcentaje;
    float voltaje;
    int raw;
    uint32_t ultimaLectura;
    bool valida;
};

void iniciarBateria();
int obtenerPorcentajeBateria(float voltaje);
int leerPorcentajeBateria();          // on-demand, sin dark read
EstadoBateria obtenerEstadoBateria(); // cache
void actualizarBateriaPeriodica();    // desde loop, cada 60s
void actualizarBateriaForzada();      // desde CommandHandler o TFT