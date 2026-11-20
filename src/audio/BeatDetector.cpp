#include "BeatDetector.h"

// Configuración
static constexpr uint8_t HISTORY_SIZE = 43; // ~500ms a 12ms/FFT
static constexpr uint8_t BEATS_HISTORY = 8;
static constexpr uint32_t COOLDOWN_MS = 250;  // mínimo entre beats
static constexpr float THRESHOLD_MULT = 1.4f; // sensibilidad
static constexpr float ENERGIA_MIN = 0.15f;   // ignora silencio
static constexpr float BPM_MIN_MS = 333.0f;   // 180 BPM
static constexpr float BPM_MAX_MS = 1000.0f;  // 60 BPM

// Estado
static float historiaGraves[HISTORY_SIZE];
static uint8_t histIdx = 0;
static uint8_t histLlenos = 0;

static uint32_t beatTimestamps[BEATS_HISTORY];
static uint8_t beatIdx = 0;
static uint8_t beatCount = 0;

//static BeatInfo beatInfo = {false, 0, false, 0, 0, 0.0f};
static BeatInfo beatInfo = {false, 0, false, 0, 999999, 0.0f};


void iniciarBeatDetector()
{
    for (int i = 0; i < HISTORY_SIZE; i++) historiaGraves[i] = 0.0f;
    for (int i = 0; i < BEATS_HISTORY; i++) beatTimestamps[i] = 0;
    histIdx = histLlenos = 0;
    beatIdx = beatCount = 0;
    beatInfo = {false, 0, false, 0, 999999, 0.0f};  // ← msDesdeUltimoBeat = 999999
}

void resetearBeatDetector()
{
    iniciarBeatDetector();
}

static void calcularBPM()
{
    if (beatCount < 4)
    {
        beatInfo.bpm = 0;
        beatInfo.bpmEstable = false;
        return;
    }

    // Recolectar intervalos válidos (más viejo → más nuevo)
    float intervalos[BEATS_HISTORY - 1];
    uint8_t n = 0;
    for (int i = 0; i < beatCount - 1; i++)
    {
        int idx1 = (beatIdx - 1 - i + BEATS_HISTORY) % BEATS_HISTORY;
        int idx2 = (beatIdx - 2 - i + BEATS_HISTORY) % BEATS_HISTORY;
        uint32_t delta = beatTimestamps[idx1] - beatTimestamps[idx2];
        if (delta >= BPM_MIN_MS && delta <= BPM_MAX_MS)
            intervalos[n++] = (float)delta;
    }

    if (n < 3)
    {
        beatInfo.bpm = 0;
        beatInfo.bpmEstable = false;
        return;
    }

    float suma = 0;
    for (int i = 0; i < n; i++)
        suma += intervalos[i];
    float media = suma / n;

    float varSum = 0;
    for (int i = 0; i < n; i++)
    {
        float d = intervalos[i] - media;
        varSum += d * d;
    }
    float stddev = sqrtf(varSum / n);

    beatInfo.bpm = (uint16_t)(60000.0f / media);
    beatInfo.bpmEstable = (stddev / media) < 0.15f;
}

void actualizarBeatDetector(const float *bandas, uint8_t numBandas)
{
    uint32_t ahora = millis();
    beatInfo.beatDetectado = false;

    if (numBandas < 2)
        return;

    // Energía de medios: B2 + B3 + B4
    float energia = (bandas[2] + bandas[3] + bandas[4]) / 3.0f;
    beatInfo.energiaGraves = energia;

    historiaGraves[histIdx] = energia;
    histIdx = (histIdx + 1) % HISTORY_SIZE;
    if (histLlenos < HISTORY_SIZE)
        histLlenos++;

    if (histLlenos >= 20)
    {
        float suma = 0;
        for (int i = 0; i < histLlenos; i++)
            suma += historiaGraves[i];
        float media = suma / histLlenos;

        bool pasaCooldown = (ahora - beatInfo.ultimoBeatMs) > COOLDOWN_MS;
        bool superaUmbral = (energia > media * THRESHOLD_MULT) &&
                            (energia > ENERGIA_MIN);

        if (pasaCooldown && superaUmbral)
        {
            beatInfo.beatDetectado = true;
            beatInfo.ultimoBeatMs = ahora;
            beatTimestamps[beatIdx] = ahora;
            beatIdx = (beatIdx + 1) % BEATS_HISTORY;
            if (beatCount < BEATS_HISTORY)
                beatCount++;
            calcularBPM();
        }
    }

    beatInfo.msDesdeUltimoBeat = (beatInfo.ultimoBeatMs == 0)
                                     ? 999999
                                     : (ahora - beatInfo.ultimoBeatMs);
}

BeatInfo obtenerBeatInfo()
{
    return beatInfo;
}