#pragma once
#include <Arduino.h>

struct BeatInfo
{
    bool beatDetectado;      // true SOLO en el frame donde hubo beat
    uint16_t bpm;            // 0 si no hay suficientes datos
    bool bpmEstable;         // true si varianza < 15%
    uint32_t ultimoBeatMs;
    uint32_t msDesdeUltimoBeat;
    float energiaGraves;     // 0.0 - 1.0
};

void iniciarBeatDetector();
void resetearBeatDetector();
void actualizarBeatDetector(const float *bandas, uint8_t numBandas);
BeatInfo obtenerBeatInfo();