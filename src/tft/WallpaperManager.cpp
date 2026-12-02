#include "WallpaperManager.h"
#include <TFT_eSPI.h>
#include <SdFat.h>
#include "../storage/StorageManager.h"

// Necesitamos acceso al tft global (extern declarado en TFTManager)
extern TFT_eSPI tft;

void iniciarWallpapers()
{
    Serial.println("[WP] WallpaperManager inicializado");
}

bool dibujarWallpaper(const char *path)
{
    if (!sdDisponible())
    {
        Serial.println("[WP] SD no disponible");
        return false;
    }

    SdFat &sd = obtenerSD();
    FsFile f = sd.open(path, FILE_READ);
    if (!f)
    {
        Serial.printf("[WP] No se pudo abrir %s\n", path);
        return false;
    }

    // ---- Leer header BMP ----
    uint8_t header[54];
    if (f.read(header, 54) != 54)
    {
        Serial.println("[WP] Header incompleto");
        f.close();
        return false;
    }

    // Validar magic "BM"
    if (header[0] != 'B' || header[1] != 'M')
    {
        Serial.println("[WP] No es BMP");
        f.close();
        return false;
    }

    // Leer dimensiones y bit depth
    int32_t width = *(int32_t *)(header + 18);
    int32_t height = *(int32_t *)(header + 22);
    uint16_t bitDepth = *(uint16_t *)(header + 28);

    Serial.printf("[WP] %dx%d %d-bit\n", width, height, bitDepth);

    if (width != 240 || height != 240 || bitDepth != 24)
    {
        Serial.println("[WP] Formato no soportado (necesita 240x240 24-bit)");
        f.close();
        return false;
    }

    // ---- Buffer para una fila (240 px × 3 bytes = 720) ----
    static uint8_t rowBGR[720];
    static uint16_t row565[240];

    bool prevSwap = tft.getSwapBytes();
    tft.setSwapBytes(true);
    // BMP es bottom-up: leer 240 filas, dibujar de abajo hacia arriba
    for (int y = 239; y >= 0; y--)
    {
        if (f.read(rowBGR, 720) != 720)
        {
            Serial.printf("[WP] Error leyendo fila %d\n", y);
            tft.setSwapBytes(prevSwap);
            f.close();
            return false;
        }

        // BGR → RGB565
        for (int x = 0; x < 240; x++)
        {
            uint8_t b = rowBGR[x * 3 + 0];
            uint8_t g = rowBGR[x * 3 + 1];
            uint8_t r = rowBGR[x * 3 + 2];
            row565[x] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
        }

        tft.pushImage(0, y, 240, 1, row565);
    }
    tft.setSwapBytes(prevSwap);
    f.close();
    Serial.printf("[WP] Dibujado %s\n", path);
    return true;
}