
#include "./colors/colors.h"

CRGBPalette16 paletaLava = LavaColors_p;
CRGBPalette16 paletaOceano = OceanColors_p;
CRGBPalette16 paletaforest = ForestColors_p;
CRGBPalette16 paletafiesta = PartyColors_p;


// Mapeo de brillo bajo calibrado

uint8_t obtenerBrilloReal(uint8_t brilloPorcentaje)
{
    if (brilloPorcentaje == 0)
        return 0;

    return map(brilloPorcentaje, 1, 100, 1, 110);
}
