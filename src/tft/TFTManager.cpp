#include "TFTManager.h"
#include <TFT_eSPI.h>
#include "../config/config.h"
#include "../audio/AudioManager.h"
#include "../battery/BatteryManager.h"
#include "../time/TimeManager.h"

static TFT_eSPI tft;
static TFT_eSprite *tituloSprite = nullptr;
static PantallaTFT pantallaActual = PantallaTFT::DASHBOARD;

// Colores
static uint16_t C_FONDO, C_TEXTO, C_SUBTEXTO, C_SPOTIFY;
static uint16_t C_BAT_ALTA, C_BAT_MEDIA, C_BAT_BAJA, C_BT;

// Estado previo
struct EstadoTFT
{
    String titulo;
    String artista;
    uint8_t bateria;
    bool bt;
    int modo;
    bool reprod;
    uint32_t horaMinuto; // solo redibuja clock cuando cambia el minuto
    bool valido;
};
static EstadoTFT prev = {"", "", 255, false, -1, false, 0, false};

// ============ HELPERS ============

static String segundosATiempo(uint32_t s)
{
    char buf[8];
    snprintf(buf, sizeof(buf), "%02u:%02u", s / 60, s % 60);
    return String(buf);
}

static const char *nombreModo(int m)
{
    switch (m)
    {
    case 0:
        return "Apagado";
    case 1:
        return "Respirar";
    case 2:
        return "Ocean";
    case 3:
        return "Lava";
    case 4:
        return "Arcoiris";
    case 5:
        return "Forest";
    case 6:
        return "Fiesta";
    case 7:
        return "Manual";
    case 8:
        return "Musica";
    case 99:
        return "Escena";
    default:
        return "?";
    }
}

// ============ ICONOS ============

static void dibujarIconoBT(bool conectado, int cx, int cy)
{
    uint16_t color = conectado ? C_BT : C_SUBTEXTO;
    // Símbolo BT: línea vertical + dos triángulos
    tft.drawLine(cx, cy - 6, cx, cy + 6, color);
    tft.drawLine(cx, cy - 6, cx + 4, cy - 2, color);
    tft.drawLine(cx + 4, cy - 2, cx - 3, cy + 3, color);
    tft.drawLine(cx, cy + 6, cx + 4, cy + 2, color);
    tft.drawLine(cx + 4, cy + 2, cx - 3, cy - 3, color);
}

static void dibujarIconoBateria(uint8_t pct, int x, int y)
{
    uint16_t color = (pct >= 60) ? C_BAT_ALTA : (pct >= 25) ? C_BAT_MEDIA
                                                            : C_BAT_BAJA;
    // Cuerpo de la pila
    tft.drawRect(x, y, 20, 10, C_SUBTEXTO);
    // Nub
    tft.fillRect(x + 20, y + 3, 2, 4, C_SUBTEXTO);
    // Relleno
    if (pct > 0)
    {
        int ancho = (pct * 18) / 100;
        if (ancho < 2)
            ancho = 2;
        tft.fillRect(x + 1, y + 1, ancho, 8, color);
    }
}

// ============ DIBUJOS DE ZONA ============

static void dibujarStatus(uint8_t bat, bool bt)
{
    tft.fillRect(0, 8, 240, 28, C_FONDO);

    // BT: x=65, y=22
    int btX = 65, btY = 22;
    uint16_t btColor = bt ? C_BT : C_SUBTEXTO;
    tft.drawLine(btX, btY - 5, btX, btY + 5, btColor);
    tft.drawLine(btX, btY - 5, btX + 3, btY - 2, btColor);
    tft.drawLine(btX + 3, btY - 2, btX - 2, btY + 2, btColor);
    tft.drawLine(btX, btY + 5, btX + 3, btY + 2, btColor);
    tft.drawLine(btX + 3, btY + 2, btX - 2, btY - 2, btColor);

    // Clock: FONT4 centrado
    uint32_t now = obtenerTiempoActual();
    char buf[8];
    if (now > 0)
    {
        uint8_t hh = (now % 86400) / 3600;
        uint8_t mm = (now % 3600) / 60;
        snprintf(buf, sizeof(buf), "%02u:%02u", hh, mm);
    }
    else
    {
        snprintf(buf, sizeof(buf), "--:--");
    }
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(4);
    tft.setTextColor(C_TEXTO, C_FONDO);
    tft.drawString(buf, 115, 22);

    // Battery: ícono + texto, centrado en y=22
    uint8_t pct = (bat == 255) ? 0 : bat;
    uint16_t batColor = (pct >= 60) ? C_BAT_ALTA : (pct >= 25) ? C_BAT_MEDIA
                                                               : C_BAT_BAJA;
    int batX = 155, batY = 18;
    tft.drawRect(batX, batY, 10, 8, C_SUBTEXTO);
    tft.fillRect(batX + 10, batY + 2, 2, 4, C_SUBTEXTO);
    if (pct > 0)
    {
        int w = (pct * 8) / 100;
        if (w < 1)
            w = 1;
        tft.fillRect(batX + 1, batY + 1, w, 6, batColor);
    }

    // Texto % a la derecha del ícono, más pegado
    tft.setTextDatum(ML_DATUM);
    tft.setTextFont(1);
    tft.setTextColor(C_SUBTEXTO, C_FONDO);
    String pctStr = (bat == 255) ? "--" : String(bat);
    tft.drawString(pctStr, batX + 14, batY + 4);
}

static void dibujarIconoMusica()
{
    int cx = 120, cy = 54;
    int coverR = 20;

    for (int r = coverR; r > 0; r -= 2)
    {
        uint8_t g = 110 + (coverR - r) * 3;
        tft.fillCircle(cx, cy, r, tft.color565(20, constrain(g, 110, 200), 80));
    }

    // Nota musical
    tft.fillCircle(cx - 5, cy + 5, 4, TFT_WHITE);
    tft.fillRect(cx - 2, cy - 8, 2, 16, TFT_WHITE);
    tft.fillRect(cx, cy - 8, 5, 2, TFT_WHITE);
    tft.fillRect(cx + 3, cy - 8, 2, 10, TFT_WHITE);
}

// Título con scroll
static void dibujarTitulo(const String &titulo, int offset, bool scrolling)
{
    tituloSprite->fillSprite(C_FONDO);
    tituloSprite->setTextFont(2);
    tituloSprite->setTextColor(C_TEXTO, C_FONDO);
    tituloSprite->setTextDatum(TL_DATUM);

    if (scrolling)
    {
        tituloSprite->drawString(titulo, 8 - offset, 4);
    }
    else
    {
        int w = tituloSprite->textWidth(titulo);
        int x = (240 - w) / 2;
        if (x < 6)
            x = 6; // padding mínimo izquierdo
        tituloSprite->drawString(titulo, x, 4);
    }
    tituloSprite->pushSprite(0, 78);
}

static void actualizarTitulo(const String &titulo)
{
    static String prevTitulo = "";
    static int scrollOffset = 0;
    static int scrollRange = 0;
    static uint32_t lastScrollMs = 0;
    static uint32_t scrollPauseUntil = 0;
    static bool needsScroll = false;

    if (titulo != prevTitulo)
    {
        prevTitulo = titulo;
        scrollOffset = 0;
        lastScrollMs = millis();
        scrollPauseUntil = millis() + 2000;

        tituloSprite->setTextFont(2);
        int w2 = tituloSprite->textWidth(titulo);

        if (w2 <= 224)
        {
            needsScroll = false;
            dibujarTitulo(titulo, 0, false);
        }
        else
        {
            needsScroll = true;
            scrollRange = w2 - 224;
            dibujarTitulo(titulo, 0, true);
        }
        return;
    }

    if (needsScroll && millis() > scrollPauseUntil && millis() - lastScrollMs > 40)
    {
        lastScrollMs = millis();
        scrollOffset++;
        if (scrollOffset > scrollRange)
        {
            scrollOffset = 0;
            scrollPauseUntil = millis() + 2000;
        }
        dibujarTitulo(titulo, scrollOffset, true);
    }
}

static void dibujarArtista(const String &artista)
{
    tft.fillRect(0, 104, 240, 16, C_FONDO);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(1);
    tft.setTextColor(C_SUBTEXTO, C_FONDO);
    tft.drawString(artista, 120, 111);
}

static void dibujarProgressBar(uint32_t pos, uint32_t total)
{
    tft.fillRect(0, 124, 240, 24, C_FONDO);

    int barX = 20, barY = 128, barW = 200, barH = 5;
    tft.fillRoundRect(barX, barY, barW, barH, 2, tft.color565(60, 60, 60));

    if (total > 0)
    {
        int w = (barW * pos) / total;
        if (w > barW)
            w = barW;
        if (w > 0)
        {
            tft.fillRoundRect(barX, barY, w, barH, 2, C_TEXTO);
            tft.fillCircle(barX + w, barY + barH / 2, 3, C_TEXTO);
        }
    }

    tft.setTextFont(1);
    tft.setTextColor(C_SUBTEXTO, C_FONDO);
    tft.setTextDatum(TL_DATUM);
    tft.drawString(segundosATiempo(pos), barX, barY + 7);
    if (total > 0)
    {
        tft.setTextDatum(TR_DATUM);
        tft.drawString(segundosATiempo(total), barX + barW, barY + 7);
    }
}

static void dibujarPlayPause(bool reproduciendo)
{
    tft.fillRect(100, 154, 40, 22, C_FONDO);
    if (reproduciendo)
    {
        tft.fillRect(112, 158, 5, 14, C_TEXTO);
        tft.fillRect(123, 158, 5, 14, C_TEXTO);
    }
    else
    {
        tft.fillTriangle(112, 158, 112, 172, 128, 165, C_TEXTO);
    }
}

static void dibujarModo(int modo)
{
    tft.fillRect(0, 186, 240, 22, C_FONDO);
    tft.setTextDatum(MC_DATUM);
    tft.setTextFont(2);
    tft.setTextColor(C_SUBTEXTO, C_FONDO);
    tft.drawString(nombreModo(modo), 120, 197);
}

// ============ API PÚBLICA ============

void iniciarTFT()
{
    pinMode(TFT_CS_PIN, OUTPUT);
    digitalWrite(TFT_CS_PIN, HIGH);

    tft.init();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);

    C_FONDO = TFT_BLACK;
    C_TEXTO = TFT_WHITE;
    C_SUBTEXTO = tft.color565(160, 160, 160);
    C_SPOTIFY = tft.color565(29, 185, 84);
    C_BAT_ALTA = tft.color565(76, 175, 80);
    C_BAT_MEDIA = tft.color565(255, 193, 7);
    C_BAT_BAJA = tft.color565(244, 67, 54);
    C_BT = tft.color565(33, 150, 243);

    tituloSprite = new TFT_eSprite(&tft);
    tituloSprite->createSprite(240, 24);
    tituloSprite->fillSprite(C_FONDO);

    dibujarIconoMusica();

    Serial.println("TFT OK");
}

void actualizarTFT(int modoActual)
{
    InfoPista p = obtenerInfoPista();
    EstadoBateria bat = obtenerEstadoBateria();
    bool bt = audioConectado();
    uint32_t now = obtenerTiempoActual();
    uint32_t horaMinuto = now / 60;

    // Validación: pista completa
    bool pistaCompleta = p.valida && p.titulo.length() > 0;
    String titulo = pistaCompleta ? p.titulo : "Sin musica";
    String artista = pistaCompleta ? p.artista : "---";
    if (pistaCompleta && artista.length() == 0)
        artista = "---";

    // Cambios
    bool cambioStatus = (bat.porcentaje != prev.bateria) || (bt != prev.bt) || (horaMinuto != prev.horaMinuto);
    bool cambioTitulo = (titulo != prev.titulo);
    bool cambioArtista = (artista != prev.artista);
    bool cambioModo = (modoActual != prev.modo);
    bool cambioPlay = (p.reproduciendo != prev.reprod);

    if (cambioStatus)
        dibujarStatus(bat.porcentaje, bt);
    // if (cambioTitulo) actualizarTitulo(titulo);
    actualizarTitulo(titulo);
    if (cambioArtista)
        dibujarArtista(artista);
    if (cambioPlay)
        dibujarPlayPause(p.reproduciendo);
    if (cambioModo)
        dibujarModo(modoActual);

    // pero limitar a 4 Hz para no saturar SPI
    // Progress bar: redibujar siempre que haya pista
    static uint32_t lastProgressMs = 0;
    static String prevTituloProgress = "";
    bool tituloCambio = (p.titulo != prevTituloProgress);

    if (pistaCompleta)
    {
        if (tituloCambio || cambioPlay)
        {
            // Cambio de pista o play/pause: dibujar inmediato
            dibujarProgressBar(obtenerPosicionActual(), p.duracionSegundos);
            prevTituloProgress = p.titulo;
            lastProgressMs = millis();
        }
        else if (p.reproduciendo && millis() - lastProgressMs > 250)
        {
            // Reproduciendo: actualizar cada 250ms
            dibujarProgressBar(obtenerPosicionActual(), p.duracionSegundos);
            lastProgressMs = millis();
        }
    }

    // Actualizar prev
    prev.titulo = titulo;
    prev.artista = artista;
    prev.bateria = bat.porcentaje;
    prev.bt = bt;
    prev.modo = modoActual;
    prev.reprod = p.reproduciendo;
    prev.horaMinuto = horaMinuto;
    prev.valido = p.valida;
}

void cambiarPantallaTFT(PantallaTFT p)
{
    if (p == pantallaActual)
        return;
    pantallaActual = p;
    Serial.printf("Pantalla TFT: %d\n", (int)p);
}

PantallaTFT obtenerPantallaTFTActual()
{
    return pantallaActual;
}