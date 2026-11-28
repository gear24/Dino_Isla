#include "TFTManager.h"
#include <TFT_eSPI.h>
#include "../config/config.h"

static TFT_eSPI tft;
static PantallaTFT pantallaActual = PantallaTFT::DASHBOARD;
static uint32_t ultimoRedibujado = 0;
static constexpr uint32_t INTERVALO_REDIBUJADO_MS = 250; // 4 Hz

void iniciarTFT() {
    // CRÍTICO: CS HIGH antes de tocar SPI
    // (el módulo tiene pull-down R8 que lo auto-selecciona sin esto)
    pinMode(TFT_CS_PIN, OUTPUT);
    digitalWrite(TFT_CS_PIN, HIGH);

    tft.init();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);

    // Placeholder: "DINO" en el centro
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(4);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("DINO", 120, 120);

    Serial.println("TFT OK");
}

void actualizarTFT() {
    uint32_t ahora = millis();
    if (ahora - ultimoRedibujado < INTERVALO_REDIBUJADO_MS) return;
    ultimoRedibujado = ahora;

    // FASE 1: no redibuja nada (pantalla estática)
    // FASE 2: aquí irá el redibujado selectivo del dashboard
}

void cambiarPantallaTFT(PantallaTFT p) {
    if (p == pantallaActual) return;
    pantallaActual = p;
    // FASE 1: solo log. FASE 4+: transición real
    Serial.printf("Pantalla TFT: %d\n", (int)p);
}

PantallaTFT obtenerPantallaTFTActual() {
    return pantallaActual;
}