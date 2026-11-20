
#pragma once

#include <Arduino.h>
#include <FastLED.h>

void iniciarConfiguracion();
String obtenerNombreDino();
void guardarNombreDino(const String &nombre);
void guardarEstadoLuz(
    int modo,
    uint8_t brillo,
    bool esColorManual,
    const CRGB &color);

void cargarEstadoLuz(
    int &modo,
    uint8_t &brillo,
    bool &esColorManual,
    CRGB &color);

bool obtenerAutoFiesta();
void guardarAutoFiesta(bool activo);

uint8_t obtenerFiestaStyle();
void guardarFiestaStyle(uint8_t style);

//panza
bool obtenerPanzaEstado();
void guardarPanzaEstado(bool activo);
int obtenerModoAnteriorFiesta();
void guardarModoAnteriorFiesta(int modo);