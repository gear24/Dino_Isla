#include "TFTManager.h"
#include <TFT_eSPI.h>
#include "../config/config.h"
#include "../audio/AudioManager.h"
#include "../battery/BatteryManager.h"
#include "../time/TimeManager.h"
#include <FastLED.h>
#include "../audio/BeatDetector.h"
#include "../settings/Settings.h"
#include "WallpaperManager.h"

TFT_eSPI tft;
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

// Estado de ojos
static int gazeX = 0;
static int gazeY = 0;
static bool parpadeando = false;
static uint32_t parpadeoInicioMs = 0;
static uint32_t proximoParpadeoMs = 0;
static uint32_t proximoCambioGazeMs = 0;
static bool ojosPrevValidos = false;
static bool ojosPrevAbiertos = true;
static int ojosPrevX = 0;
static int ojosPrevY = 0;

// Icono central
static int rotacionDisco = 0;
static bool vizPrevValida = false;
static int vizPrevModo = -1;
static bool forzarRedibujoTitulo = false;
static bool forzarRedibujoProgress = false;
static bool wallpaperActualDibujado = false;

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

// ============ ICONO CENTRAL: DISCO O VIZ ============

static void dibujarDisco()
{
    int cx = 120, cy = 54;
    int r = 20;

    // Fondo del disco (negro con borde)
    tft.fillCircle(cx, cy, r, TFT_BLACK);
    tft.drawCircle(cx, cy, r, tft.color565(80, 80, 80));
    tft.drawCircle(cx, cy, r - 1, tft.color565(60, 60, 60));

    // Surcos (círculos concéntricos girando)
    for (int groove = 3; groove < r - 3; groove += 3)
    {
        // Ángulo para efecto de rotación
        int ang = (rotacionDisco + groove * 10) % 360;
        float rad = ang * PI / 180.0;
        int px = cx + (int)(cos(rad) * groove * 0.6);
        int py = cy + (int)(sin(rad) * groove * 0.6);
        tft.drawPixel(px, py, tft.color565(50, 50, 50));
    }

    // Centro con label (mini círculo naranja girando)
    tft.fillCircle(cx, cy, 6, C_SPOTIFY);
    tft.fillCircle(cx, cy, 2, TFT_BLACK);

    // Marcador de rotación (punto en el label)
    int anguloMarcador = rotacionDisco % 360;
    float radM = anguloMarcador * PI / 180.0;
    int mx = cx + (int)(cos(radM) * 4);
    int my = cy + (int)(sin(radM) * 4);
    tft.drawPixel(mx, my, TFT_WHITE);
}

static void dibujarVizModo(uint8_t estilo)
{
    int cx = 120, cy = 54;
    const float *bandas = obtenerBandasAudio();

    // Limpiar zona
    tft.fillCircle(cx, cy, 22, C_FONDO);

    if (estilo == 1)
    {
        // BEAT FLASH: círculo que pulsa con el beat. Usa ventana de 150ms
        // (más robusto que beatDetectado de 1 frame)
        BeatInfo beat = obtenerBeatInfo();
        int r = 8;
        if (beat.msDesdeUltimoBeat < 250)
        {
            // r = 20 - (beat.msDesdeUltimoBeat * 12 / 150);
            // if (r < 8)
            //    r = 8;
            r = 8 + (20 - 8) * (250 - beat.msDesdeUltimoBeat) / 250;
        }
        tft.fillCircle(cx, cy, r, C_SPOTIFY);
    }
    else if (estilo == 2)
    {
        // OLAS: anillo que se desplaza
        static uint32_t ultimoOlasMs = 0;
        static int olaOffset = 0;
        if (millis() - ultimoOlasMs > 50)
        {
            ultimoOlasMs = millis();
            olaOffset = (olaOffset + 3) % 360;
        }
        for (int a = 0; a < 360; a += 15)
        {
            int ang = (a + olaOffset) % 360;
            float rad = ang * PI / 180.0;
            int r = 12 + (int)(bandas[a / 30] * 8);
            int px = cx + (int)(cos(rad) * r);
            int py = cy + (int)(sin(rad) * r);
            CRGB rgb = CHSV(a * 255 / 360, 255, 255);
            tft.fillCircle(px, py, 2, tft.color565(rgb.r, rgb.g, rgb.b));
        }
    }
    else
    {
        // VUMETRO (default): 12 barras en anillo
        for (int b = 0; b < 12; b++)
        {
            float ang = (b * 30) - 90;
            float rad = ang * PI / 180.0;
            int rIn = 8;
            int rOut = rIn + (int)(bandas[b] * 14);
            int x1 = cx + (int)(cos(rad) * rIn);
            int y1 = cy + (int)(sin(rad) * rIn);
            int x2 = cx + (int)(cos(rad) * rOut);
            int y2 = cy + (int)(sin(rad) * rOut);
            uint16_t color = tft.color565(
                (b < 4) ? 244 : ((b < 8) ? 255 : 76),
                (b < 4) ? 67 : ((b < 8) ? 193 : 175),
                (b < 4) ? 54 : ((b < 8) ? 7 : 80));
            tft.drawLine(x1, y1, x2, y2, color);
        }
    }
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

    if (forzarRedibujoTitulo)
    {
        forzarRedibujoTitulo = false;
        prevTitulo = "";
    }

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

    // Track fondo siempre visible
    tft.fillRoundRect(barX, barY, barW, barH, 2, tft.color565(60, 60, 60));

    if (total > 0)
    {
        // Con duración: barra llena + thumb
        int w = (barW * pos) / total;
        if (w > barW)
            w = barW;
        if (w > 0)
        {
            tft.fillRoundRect(barX, barY, w, barH, 2, C_TEXTO);
            tft.fillCircle(barX + w, barY + barH / 2, 3, C_TEXTO);
        }

        tft.setTextFont(1);
        tft.setTextColor(C_SUBTEXTO, C_FONDO);
        tft.setTextDatum(TL_DATUM);
        tft.drawString(segundosATiempo(pos), barX, barY + 7);
        tft.setTextDatum(TR_DATUM);
        tft.drawString(segundosATiempo(total), barX + barW, barY + 7);
    }
    else
    {
        // Sin duración: mostrar "—:—" para indicar que falta info
        tft.setTextFont(1);
        tft.setTextColor(C_SUBTEXTO, C_FONDO);
        tft.setTextDatum(TC_DATUM);
        tft.drawString("-:--", 120, barY + 7);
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

// ============ EXPRESIÓN (OJOS) ============

enum class TipoExpresion
{
    NORMAL,
    FELIZ,
    DORMIDO,
    MUSICA
};

static TipoExpresion ojosPrevExp = TipoExpresion::NORMAL;

static TipoExpresion resolverExpresion(int modoActual)
{
    if (modoActual == 0)
        return TipoExpresion::DORMIDO;
    if (modoActual == 8)
        return TipoExpresion::MUSICA;
    if (modoActual == 4 || modoActual == 6)
        return TipoExpresion::FELIZ;
    return TipoExpresion::NORMAL;
}

static void dibujarArcoFeliz(int cx, int cy, int radio, int grosor, uint16_t color)
{
    for (int t = 0; t < grosor; t++)
    {
        int r = radio - t;
        for (int ang = 200; ang <= 340; ang += 4)
        {
            float rad = ang * 0.0174533f;
            int x = cx + (int)(cosf(rad) * r);
            int y = cy + (int)(sinf(rad) * r) + (radio / 2);
            tft.fillCircle(x, y, 2, color);
        }
    }
}

static void dibujarOjos(TipoExpresion exp, bool abiertos, int gx, int gy)
{
    tft.fillRect(55, 78, 130, 74, C_FONDO);

    int lx = 90, rx = 150, cy = 115;

    if (exp == TipoExpresion::DORMIDO)
    {
        int w = 32;
        tft.fillRoundRect(lx - w / 2, cy + 2, w, 4, 2, C_SUBTEXTO);
        tft.fillRoundRect(rx - w / 2, cy + 2, w, 4, 2, C_SUBTEXTO);
        return;
    }

    if (exp == TipoExpresion::FELIZ)
    {
        dibujarArcoFeliz(lx, cy, 16, 4, TFT_WHITE);
        dibujarArcoFeliz(rx, cy, 16, 4, TFT_WHITE);
        return;
    }

    if (exp == TipoExpresion::MUSICA)
    {
        int ojoW = 36, ojoH = 44, ojoR = 17;
        uint16_t acento = C_SPOTIFY;

        if (!abiertos)
        {
            tft.fillRoundRect(lx - 17, cy - 2, 34, 4, 2, acento);
            tft.fillRoundRect(rx - 17, cy - 2, 34, 4, 2, acento);
            return;
        }

        tft.fillRoundRect(lx - ojoW / 2, cy - ojoH / 2, ojoW, ojoH, ojoR, TFT_WHITE);
        tft.fillRoundRect(rx - ojoW / 2, cy - ojoH / 2, ojoW, ojoH, ojoR, TFT_WHITE);

        int pupW = 15, pupH = 20, pupR = 7;
        int pxL = lx + gx - pupW / 2;
        int pxR = rx + gx - pupW / 2;
        int py = cy + gy - pupH / 2;

        tft.fillRoundRect(pxL, py, pupW, pupH, pupR, TFT_BLACK);
        tft.fillRoundRect(pxR, py, pupW, pupH, pupR, TFT_BLACK);

        tft.fillCircle(pxL + 4, py + 5, 3, acento);
        tft.fillCircle(pxR + 4, py + 5, 3, acento);
        tft.fillCircle(pxL + 11, py + 14, 2, TFT_WHITE);
        tft.fillCircle(pxR + 11, py + 14, 2, TFT_WHITE);
        return;
    }

    // NORMAL: ojos ovalados con brillo
    int ojoW = 36, ojoH = 46, ojoR = 17;
    if (abiertos)
    {
        tft.fillRoundRect(lx - ojoW / 2, cy - ojoH / 2, ojoW, ojoH, ojoR, TFT_WHITE);
        tft.fillRoundRect(rx - ojoW / 2, cy - ojoH / 2, ojoW, ojoH, ojoR, TFT_WHITE);

        int pupW = 15, pupH = 20, pupR = 7;
        int pxL = lx + gx - pupW / 2;
        int pxR = rx + gx - pupW / 2;
        int py = cy + gy - pupH / 2;

        tft.fillRoundRect(pxL, py, pupW, pupH, pupR, TFT_BLACK);
        tft.fillRoundRect(pxR, py, pupW, pupH, pupR, TFT_BLACK);

        tft.fillCircle(pxL + 4, py + 5, 3, TFT_WHITE);
        tft.fillCircle(pxR + 4, py + 5, 3, TFT_WHITE);
    }
    else
    {
        int cerradoW = 34, cerradoH = 4;
        tft.fillRoundRect(lx - cerradoW / 2, cy - cerradoH / 2, cerradoW, cerradoH, 2, TFT_WHITE);
        tft.fillRoundRect(rx - cerradoW / 2, cy - cerradoH / 2, cerradoW, cerradoH, 2, TFT_WHITE);
    }
}

static void actualizarOjos(TipoExpresion exp, bool abiertos, int gx, int gy)
{
    if (ojosPrevValidos &&
        ojosPrevExp == exp &&
        ojosPrevAbiertos == abiertos &&
        ojosPrevX == gx &&
        ojosPrevY == gy)
        return;

    dibujarOjos(exp, abiertos, gx, gy);
    ojosPrevValidos = true;
    ojosPrevExp = exp;
    ojosPrevAbiertos = abiertos;
    ojosPrevX = gx;
    ojosPrevY = gy;
}

static void limpiarCentral()
{
    tft.fillRect(0, 34, 240, 150, C_FONDO);
    ojosPrevValidos = false;
}

static void actualizarExpresion(int modoActual)
{
    uint32_t ahora = millis();
    TipoExpresion exp = resolverExpresion(modoActual);

    if (exp == TipoExpresion::DORMIDO || exp == TipoExpresion::FELIZ)
    {
        actualizarOjos(exp, false, 0, 0);
        return;
    }

    if (!parpadeando && ahora > proximoParpadeoMs)
    {
        parpadeando = true;
        parpadeoInicioMs = ahora;
    }

    if (parpadeando)
    {
        if (ahora - parpadeoInicioMs > 150)
        {
            parpadeando = false;
            proximoParpadeoMs = ahora + random(3000, 6000);
            actualizarOjos(exp, true, gazeX, gazeY);
        }
        else
        {
            actualizarOjos(exp, false, gazeX, gazeY);
        }
        return;
    }

    if (ahora > proximoCambioGazeMs)
    {
        proximoCambioGazeMs = ahora + random(4000, 8000);
        int opcion = random(0, 5);
        switch (opcion)
        {
        case 0:
            gazeX = -3;
            gazeY = 0;
            break;
        case 1:
            gazeX = 3;
            gazeY = 0;
            break;
        case 2:
            gazeX = 0;
            gazeY = -2;
            break;
        case 3:
            gazeX = 0;
            gazeY = 2;
            break;
        default:
            gazeX = 0;
            gazeY = 0;
            break;
        }
    }

    actualizarOjos(exp, true, gazeX, gazeY);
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
    // Inicializar timers de ojos
    uint32_t ahora = millis();
    proximoParpadeoMs = ahora + 2000;
    proximoCambioGazeMs = ahora + 3000;
    tituloSprite->createSprite(240, 24);
    tituloSprite->fillSprite(C_FONDO);

    dibujarDisco();

    Serial.println("TFT OK");
}

void actualizarTFT(int modoActual)
{

    InfoPista p = obtenerInfoPista();
    EstadoBateria bat = obtenerEstadoBateria();
    bool bt = audioConectado();
    uint32_t now = obtenerTiempoActual();
    uint32_t horaMinuto = now / 60;

    static uint32_t ultimoPlayMs = 0;
    if (p.reproduciendo)
        ultimoPlayMs = millis();

    bool enGraciaPausa = (millis() - ultimoPlayMs < 2000) && (ultimoPlayMs > 0);

    bool pistaCompleta = p.valida && p.titulo.length() > 0;
    bool debeMostrarDashboard = pistaCompleta && (p.reproduciendo || enGraciaPausa);
    // ---- Detectar transición de pantalla ----
    PantallaTFT nuevaPantalla = debeMostrarDashboard
                                    ? PantallaTFT::DASHBOARD
                                    : PantallaTFT::EXPRESION;

    if (nuevaPantalla != pantallaActual)
    {
        pantallaActual = nuevaPantalla;

        if (nuevaPantalla == PantallaTFT::DASHBOARD)
        {
            tft.fillScreen(C_FONDO); // limpiar todo

            // Dibujo inmediato del icono para evitar flash al entrar
            if (modoActual == 8)
            {
                dibujarVizModo(obtenerFiestaStyle());
            }
            else
            {
                dibujarDisco();
            }
            vizPrevValida = true;
            vizPrevModo = modoActual;
            prev.titulo = "";
            prev.artista = "";
            prev.reprod = !p.reproduciendo;
            forzarRedibujoTitulo = true;
            forzarRedibujoProgress = true;
            wallpaperActualDibujado = false;
        }
        else
        {
            // EXPRESION: intentar wallpaper, fallback a negro
            tft.fillScreen(C_FONDO); // limpiar todo primero

            bool ok = dibujarWallpaper("/wallpapers/idle4.bmp");
            dibujarStatus(bat.porcentaje, bt); // porque fillScreen la borró

            if (!ok)
            {
                Serial.println("[TFT] Sin wallpaper, fondo negro");
            }

            // Redibujar status bar (el fillScreen la borró)
            dibujarStatus(bat.porcentaje, bt);

            wallpaperActualDibujado = true;

            uint32_t ahora = millis();
            proximoParpadeoMs = ahora + 2000;
            proximoCambioGazeMs = ahora + 3000;
            parpadeando = false;
            gazeX = 0;
            gazeY = 0;
            ojosPrevValidos = false;
        }
    }
    // ---- ICONO CENTRAL: DISCO o VIZ ----
    uint8_t estilo = obtenerFiestaStyle();
    bool esModoMusica = (modoActual == 8);

    static uint32_t lastVizMs = 0;

    if (esModoMusica)
    {
        // Viz (más rápido, 10 Hz)
        if (millis() - lastVizMs > 66)
        {
            lastVizMs = millis();
            dibujarVizModo(estilo);
        }
    }
    else
    {
        // Disco (gira solo si reproduciendo)
        if (p.reproduciendo)
        {
            static uint32_t lastRotMs = 0;
            if (millis() - lastRotMs > 50)
            {
                lastRotMs = millis();
                rotacionDisco = (rotacionDisco + 3) % 360;
                dibujarDisco();
            }
        }
        else if (vizPrevValida == false || vizPrevModo != modoActual)
        {
            dibujarDisco();
        }
    }

    vizPrevValida = true;
    vizPrevModo = modoActual;
    // ---- Status bar (siempre) ----
    bool cambioStatus = (bat.porcentaje != prev.bateria) ||
                        (bt != prev.bt) ||
                        (horaMinuto != prev.horaMinuto);
    if (cambioStatus)
        dibujarStatus(bat.porcentaje, bt);

    // ---- Contenido central según pantalla ----
    if (pantallaActual == PantallaTFT::DASHBOARD)
    {
        String titulo = pistaCompleta ? p.titulo : "Sin musica";
        String artista = pistaCompleta ? p.artista : "---";
        if (pistaCompleta && artista.length() == 0)
            artista = "---";

        bool cambioArtista = (artista != prev.artista);
        bool cambioPlay = (p.reproduciendo != prev.reprod);

        actualizarTitulo(titulo); // siempre, gestiona scroll internamente
        if (cambioArtista)
            dibujarArtista(artista);
        if (cambioPlay)
            dibujarPlayPause(p.reproduciendo);

        // Progress bar
        static uint32_t lastProgressMs = 0;
        static String prevTituloProgress = "";
        bool tituloCambio = (p.titulo != prevTituloProgress);

        if (forzarRedibujoProgress)
        {
            forzarRedibujoProgress = false;
            tituloCambio = true; // forzar redibujado
        }

        if (pistaCompleta)
        {
            if (tituloCambio || cambioPlay)
            {
                dibujarProgressBar(obtenerPosicionActual(), p.duracionSegundos);
                prevTituloProgress = p.titulo;
                lastProgressMs = millis();
            }
            else if (p.reproduciendo && millis() - lastProgressMs > 250)
            {
                dibujarProgressBar(obtenerPosicionActual(), p.duracionSegundos);
                lastProgressMs = millis();
            }
        }

        prev.titulo = titulo;
        prev.artista = artista;
        prev.reprod = p.reproduciendo;
    }
    else
    {
        // EXPRESION
        actualizarExpresion(modoActual);
    }

    // ---- Modo (siempre) ----
    if (modoActual != prev.modo)
    {
        dibujarModo(modoActual);
        prev.modo = modoActual;
    }

    // ---- Actualizar prev común ----
    prev.bateria = bat.porcentaje;
    prev.bt = bt;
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