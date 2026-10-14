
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
