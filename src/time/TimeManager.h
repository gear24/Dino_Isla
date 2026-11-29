#pragma once
#include <Arduino.h>

void iniciarTiempo();
void sincronizarTiempo(uint32_t epoch);
uint32_t obtenerTiempoActual();   // 0 si no sincronizado
bool tiempoSincronizado();