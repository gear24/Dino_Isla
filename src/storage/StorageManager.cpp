#include "StorageManager.h"
#include "../config/config.h"
#include <SPI.h>
#include <SdFat.h>

static SdFat sd;
static bool sdOk = false;

bool iniciarSD()
{
    Serial.println("[SD] Iniciando...");

    pinMode(TFT_CS_PIN, OUTPUT);
    digitalWrite(TFT_CS_PIN, HIGH);
    pinMode(SD_CS_PIN, OUTPUT);
    digitalWrite(SD_CS_PIN, HIGH);
    Serial.println("[SD] CS HIGH en ambos");

    SPI.begin(18, 19, 23);
    Serial.println("[SD] SPI.begin OK");

    SPI.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
    for (int i = 0; i < 10; i++)
        SPI.transfer(0xFF);
    SPI.endTransaction();
    Serial.println("[SD] Reset SPI enviado");

    digitalWrite(SD_CS_PIN, LOW);
    delay(1);
    digitalWrite(SD_CS_PIN, HIGH);
    delay(10);
    Serial.println("[SD] Pulse CS completado");

    SdSpiConfig cfg(SD_CS_PIN, SHARED_SPI, SD_SCK_MHZ(4));
    Serial.println("[SD] Llamando sd.begin()...");

    if (!sd.begin(cfg))
    {
        Serial.println("[SD] FAIL: sd.begin retornó false");
        Serial.printf("[SD] errorCode: 0x%02X\n", sd.sdErrorCode());
        sdOk = false;
        return false;
    }

    Serial.printf("[SD] OK (%lu MB)\n", sd.card()->sectorCount() / 2048);

    // ls CORRECTO en SdFat 2.x
    FsFile root = sd.open("/");
    if (root)
    {
        Serial.println("[SD] Listando raiz:");
        root.ls(&Serial, LS_R | LS_DATE | LS_SIZE);
        root.close();
    }
    else
    {
        Serial.println("[SD] No se pudo abrir raiz para ls");
    }

    sdOk = true;
    return true;
}

bool sdDisponible()
{
    return sdOk;
}

SdFat &obtenerSD()
{
    return sd;
}