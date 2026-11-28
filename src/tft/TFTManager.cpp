#include "TFTManager.h"
#include <TFT_eSPI.h>
#include "../config/config.h"
#include "../audio/AudioManager.h"
#include "../battery/BatteryManager.h"

static TFT_eSPI tft;
static PantallaTFT pantallaActual = PantallaTFT::DASHBOARD;

// Colores (inicializados en iniciarTFT porque color565 necesita tft)
static uint16_t C_FONDO, C_TEXTO, C_SUBTEXTO, C_SPOTIFY;
static uint16_t C_BAT_ALTA, C_BAT_MEDIA, C_BAT_BAJA, C_BT;

// Estado previo para redibujado selectivo
struct EstadoTFT {
    String titulo;
    String artista;
    uint8_t bateria;
    bool bt;
    int modo;
    bool reprod;
    bool valido;
};
static EstadoTFT prev = { "", "", 255, false, -1, false, false };

// ============ HELPERS ============

static String truncar(const String& s, int maxChars) {
    if (s.length() <= maxChars) return s;
    return s.substring(0, maxChars - 2) + "..";
}

static const char* nombreModo(int m) {
    switch (m) {
        case 0:  return "Apagado";
        case 1:  return "Respirar";
        case 2:  return "Ocean";
        case 3:  return "Lava";
        case 4:  return "Arcoiris";
        case 5:  return "Forest";
        case 6:  return "Fiesta";
        case 7:  return "Manual";
        case 8:  return "Musica";
        case 99: return "Escena";
        default: return "?";
    }
}

// ============ DIBUJOS ============

static void dibujarIconoMusica() {
    int cx = 120, cy = 70;
    int coverR = 26;

    // Degradado verde (círculos concéntricos)
    for (int r = coverR; r > 0; r -= 2) {
        uint8_t g = 110 + (coverR - r) * 3;
        tft.fillCircle(cx, cy, r, tft.color565(20, constrain(g, 110, 200), 80));
    }

    // Nota musical
    tft.fillCircle(cx - 6, cy + 7, 5, TFT_WHITE);
    tft.fillRect(cx - 2, cy - 10, 3, 20, TFT_WHITE);
    tft.fillRect(cx + 1, cy - 10, 7, 3, TFT_WHITE);
    tft.fillRect(cx + 5, cy - 10, 3, 12, TFT_WHITE);
}

static void dibujarStatus(uint8_t bat, bool bt) {
    // Limpiar zona (y=8 a y=32)
    tft.fillRect(0, 8, 240, 26, C_FONDO);

    // BT (izquierda)
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(2);
    tft.setTextColor(bt ? C_BT : C_SUBTEXTO, C_FONDO);
    tft.drawString("BT", 65, 20);

    // Batería (derecha)
    uint16_t colorBat;
    if (bat >= 60)      colorBat = C_BAT_ALTA;
    else if (bat >= 25) colorBat = C_BAT_MEDIA;
    else                colorBat = C_BAT_BAJA;

    String batStr = (bat == 255) ? "--%" : String(bat) + "%";
    tft.setTextColor(colorBat, C_FONDO);
    tft.drawString(batStr, 175, 20);
}

static void dibujarTituloArtista(const InfoPista& p) {
    // Limpiar zona (y=100 a y=150)
    tft.fillRect(0, 100, 240, 52, C_FONDO);

    String titulo = p.valida ? p.titulo : "Sin musica";
    String artista = p.valida ? p.artista : "—";

    int fuente = 4;
    if (titulo.length() > 14) fuente = 2;
    titulo = truncar(titulo, fuente == 4 ? 14 : 24);

    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(fuente);
    tft.setTextColor(C_TEXTO, C_FONDO);
    tft.drawString(titulo, 120, 112);

    tft.setTextFont(2);
    tft.setTextColor(C_SUBTEXTO, C_FONDO);
    tft.drawString(truncar(artista, 26), 120, 140);
}

static void dibujarPlayPause(bool reproduciendo) {
    // Limpiar zona (y=160 a y=180)
    tft.fillRect(100, 158, 40, 24, C_FONDO);

    if (reproduciendo) {
        // Pausa: dos barras
        tft.fillRect(112, 162, 5, 16, C_TEXTO);
        tft.fillRect(123, 162, 5, 16, C_TEXTO);
    } else {
        // Play: triángulo
        tft.fillTriangle(112, 162, 112, 178, 130, 170, C_TEXTO);
    }
}

static void dibujarModo(int modo) {
    // Limpiar zona (y=192 a y=216)
    tft.fillRect(0, 192, 240, 24, C_FONDO);

    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(1);
    tft.setTextColor(C_SUBTEXTO, C_FONDO);
    tft.drawString(nombreModo(modo), 120, 204);
}

// ============ API PÚBLICA ============

void iniciarTFT() {
    pinMode(TFT_CS_PIN, OUTPUT);
    digitalWrite(TFT_CS_PIN, HIGH);

    tft.init();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);

    // Inicializar colores
    C_FONDO     = TFT_BLACK;
    C_TEXTO     = TFT_WHITE;
    C_SUBTEXTO  = tft.color565(160, 160, 160);
    C_SPOTIFY   = tft.color565(29, 185, 84);
    C_BAT_ALTA  = tft.color565(76, 175, 80);
    C_BAT_MEDIA = tft.color565(255, 193, 7);
    C_BAT_BAJA  = tft.color565(244, 67, 54);
    C_BT        = tft.color565(33, 150, 243);

    // Dibujar elementos estáticos
    dibujarIconoMusica();

    Serial.println("TFT OK");
}

void actualizarTFT(int modoActual) {
    InfoPista p = obtenerInfoPista();
    EstadoBateria bat = obtenerEstadoBateria();
    bool bt = audioConectado();

    // Detectar cambios
    bool cambioTituloArtista = (p.titulo != prev.titulo) || (p.artista != prev.artista) || (p.valida != prev.valido);
    bool cambioStatus = (bat.porcentaje != prev.bateria) || (bt != prev.bt);
    bool cambioModo = (modoActual != prev.modo);
    bool cambioPlay = (p.reproduciendo != prev.reprod);

    // Redibujar solo lo que cambió
    if (cambioTituloArtista) dibujarTituloArtista(p);
    if (cambioStatus)        dibujarStatus(bat.porcentaje, bt);
    if (cambioModo)          dibujarModo(modoActual);
    if (cambioPlay)          dibujarPlayPause(p.reproduciendo);

    // Actualizar prev
    prev.titulo = p.titulo;
    prev.artista = p.artista;
    prev.bateria = bat.porcentaje;
    prev.bt = bt;
    prev.modo = modoActual;
    prev.reprod = p.reproduciendo;
    prev.valido = p.valida;
}

void cambiarPantallaTFT(PantallaTFT p) {
    if (p == pantallaActual) return;
    pantallaActual = p;
    Serial.printf("Pantalla TFT: %d\n", (int)p);
}

PantallaTFT obtenerPantallaTFTActual() {
    return pantallaActual;
}