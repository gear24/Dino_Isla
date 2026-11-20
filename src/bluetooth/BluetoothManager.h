
#pragma once

#include <Arduino.h>

void iniciarBluetooth(const String& nombre);
bool bluetoothDisponible();
String leerComandoBluetooth();
void enviarBluetooth(const String& mensaje);
void actualizarEstadoBluetooth();
bool bluetoothConectado();
