
#ifndef AUDIO_MANAGER_H
#define AUDIO_MANAGER_H

#include <Arduino.h>

// Bandas de la FFT disponibles para efectos LED
static constexpr uint8_t NUM_BANDS_AUDIO = 12;

// ========== Metadata de pista ==========
struct InfoPista
{
    String titulo;
    String artista;
    String album;
    String tiempoActual;         // "00:00"
    String duracion;             // "02:36"
    String fuente;               // package Android
    uint32_t posicionSegundos;   // ← NUEVO: posición al recibir SONG|
    uint32_t duracionSegundos;   // ← NUEVO: duración total en segundos
    uint32_t posicionMillisBase; // ← NUEVO: millis() al recibir SONG|
    bool reproduciendo;
    bool valida;
    uint32_t ultimaActualizacion;
};

// ========== Audio (API existente) ==========

void iniciarAudio(const char *nombre);
void establecerVolumenAudio(uint8_t volumen);
uint8_t obtenerVolumenAudio();

// Devuelve true si hay nuevas bandas listas (llamado desde loop)
bool actualizarBandasAudio();

// Acceso a las bandas suavizadas (0.0 - 1.0)
const float *obtenerBandasAudio();

// Control de análisis (para ahorrar CPU cuando no se usa)
void activarAnalisisAudio(bool activo);
bool analisisAudioActivo();

// Útil para comandos BT/serial
bool audioConectado();

void actualizarEstadoReproduccion(bool reproduciendo);

// ========== Metadata (API nueva) ==========
InfoPista obtenerInfoPista();
void notificarSongRecibido(const String &comando);
void actualizarEstadoReproduccion(bool reproduciendo);
bool musicaRealmenteDetenida();
void imprimirMetadataAVRCP();

// Eventos para auto-fiesta
bool consumirMusicaIniciada(); // true UNA vez cuando A2DP STARTED
bool musicaDetenida();         // estado actual

// mutear ampli durante arranque
void activarAmplificador();

//  posición extrapolada en segundos
uint32_t obtenerPosicionActual();  
#endif