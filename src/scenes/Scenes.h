
#pragma once

#include <Arduino.h>
#include <FastLED.h>

void procesarComandoEscena(const String& comando, int& modoActual, bool& colorManual);
void renderizarEscena(uint8_t brilloMaster, uint8_t& paletaIndex);
bool escenaControlaBrillo();
void guardarEstadoEscena();
void cargarEstadoEscena();