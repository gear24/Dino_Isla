
#pragma once

// Bateria
#define BATTERY_PIN 34

// Tira LED
#define LED_PIN 16
#define NUM_LEDS 60
#define LED_TYPE WS2812B
#define COLOR_ORDER GRB

// Touch
#define TOUCH_ISLA_PIN 14
// Touch 2: panza del Dino
#define TOUCH_PANZA_PIN 27
// aca cambias el numero de modos, si agregas uno nuevo, acordate de cambiarlo en el TouchManager.cpp
#define NUM_MODOS 10  // 0..9 (9 = fiesta)