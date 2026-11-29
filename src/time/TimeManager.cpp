#include "TimeManager.h"

static uint32_t epochBase  = 0;   // epoch en el último sync
static uint32_t millisBase = 0;   // millis() en el último sync
static bool sincronizado   = false;

void iniciarTiempo() {
    epochBase  = 0;
    millisBase = 0;
    sincronizado = false;
}

void sincronizarTiempo(uint32_t epoch) {
    epochBase  = epoch;
    millisBase = millis();
    sincronizado = true;
}

uint32_t obtenerTiempoActual() {
    if (!sincronizado) return 0;
    return epochBase + (millis() - millisBase) / 1000;
}

bool tiempoSincronizado() {
    return sincronizado;
}