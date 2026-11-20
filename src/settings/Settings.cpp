
#include "Settings.h"
#include <Preferences.h>

static Preferences prefs;
static String dinoName = "Dino";

void iniciarConfiguracion()
{
    prefs.begin("dino", false);
    dinoName = prefs.getString("name", "Dino");
}

String obtenerNombreDino()
{
    return dinoName;
}

void guardarNombreDino(const String& nombre)
{
    dinoName = nombre;
    prefs.putString("name", dinoName);
}

void guardarEstadoLuz(
    int modo,
    uint8_t brillo,
    bool esColorManual,
    const CRGB& color)
{
    prefs.putInt("modo", modo);
    prefs.putUChar("brillo", brillo);
    prefs.putBool("manual", esColorManual);
    prefs.putUChar("rojo", color.r);
    prefs.putUChar("verde", color.g);
    prefs.putUChar("azul", color.b);
}

void cargarEstadoLuz(
    int& modo,
    uint8_t& brillo,
    bool& esColorManual,
    CRGB& color)
{
    modo = prefs.getInt("modo", 0);
    brillo = prefs.getUChar("brillo", 100);
    esColorManual = prefs.getBool("manual", false);

    color.r = prefs.getUChar("rojo", 255);
    color.g = prefs.getUChar("verde", 50);
    color.b = prefs.getUChar("azul", 110);
}

bool obtenerAutoFiesta()
{
    return prefs.getBool("autoFiesta", true);  // default: ON
}

void guardarAutoFiesta(bool activo)
{
    prefs.putBool("autoFiesta", activo);
}

uint8_t obtenerFiestaStyle()
{
    // 0 = vumetro, 1 = beat flash, 2 = olas
    return prefs.getUChar("fiestaStyle", 1); // default: beat flash
}

void guardarFiestaStyle(uint8_t style)
{
    prefs.putUChar("fiestaStyle", constrain(style, 0, 2));
}

bool obtenerPanzaEstado()
{
    return prefs.getBool("panza", false);
}

void guardarPanzaEstado(bool activo)
{
    prefs.putBool("panza", activo);
}
int obtenerModoAnteriorFiesta()
{
    return prefs.getInt("modoFiesta", 1); // default: respiración (modo seguro)
}

void guardarModoAnteriorFiesta(int modo)
{
    prefs.putInt("modoFiesta", modo);
}