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
// LED Panza (transistor 2N2222A, base vía 1kΩ)
#define LED_PANZA_PIN 26

// Modos: 0=apagado, 1=respirar, 2=ocean, 3=lava, 4=rainbow,
//        5=forest, 6=fiesta, 7=manual, 8=música (estilos), 99=escena
#define NUM_MODOS 9 // 0..8 (8 = modo música con estilos)

// Pantalla TFT (GC9A01 240x240)
#define TFT_CS_PIN 15

// SD Card
#define SD_CS_PIN 5