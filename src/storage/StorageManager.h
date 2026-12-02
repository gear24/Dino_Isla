#pragma once
#include <Arduino.h>
#include <SdFat.h>

bool iniciarSD();
bool sdDisponible();
SdFat& obtenerSD();