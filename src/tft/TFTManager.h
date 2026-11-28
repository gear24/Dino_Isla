#pragma once
#include <Arduino.h>

// Pantallas disponibles (por ahora solo DASHBOARD se usa)
enum class PantallaTFT {
    DASHBOARD,    // Con música: canción + batería + modo
    PLAYER,       // Fase 5: carátula grande
    EXPRESION,    // Fase 4: ojitos del dino
    RELOJ,        // Fase 3: hora grande
    EASTER_EGG,   // Fase 6: fechas especiales
};

void iniciarTFT();
void actualizarTFT(int modoActual);   // ← ahora recibe modoActual
void cambiarPantallaTFT(PantallaTFT p);
PantallaTFT obtenerPantallaTFTActual();