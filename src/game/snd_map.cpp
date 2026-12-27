/* snd_map.cpp - sonido del banco del original (el numero que usa el volcado) -> sfx_N del port.
 *
 * El volcado referencia los sonidos por su numero en el banco del .exe (p. ej. snd 0 = zumbido de
 * linterna, snd 62 = grito). Los archivos del port se llaman sfx_N con OTRO orden, asi que la
 * correspondencia hay que generarla:  python3 tools/fnaf2_sounds.py <exe> <assets_ps2/sfx> ...
 * Eso escribe assets_ps2/snd/snd_<N>.wav (por numero exacto, ya sin tabla) y/o
 * include/snd_map_generated.inc. Mientras tanto, estas son las unicas equivalencias CONFIRMADAS
 * (por nombre/duracion en DEVLOG_PS2.md) y unas pocas PROVISIONALES marcadas con '?'.
 * Devuelve 804 + N (id de ps2_hal) o -1 (silencio). */
#include "asset_config.h"

struct snd_pair { int snd; int sfx; };

static const snd_pair g_snd_pairs[] = {
    /* ---- confirmadas ---- */
    {  0, 859 },   /* buzzlight.wav        : zumbido de linterna / luces de ducto (ch2) */
    {  2, 834 },   /* blip3.wav            : cambio de camara (ch4) */
    { 15, 855 },   /* Music_Box_Melody     : caja de musica (ch13) */
    { 62, 822 },   /* Xscream2.wav         : grito de jumpscare */
    { 35, 825 }, { 36, 835 }, { 37, 840 }, { 38, 843 }, { 39, 845 }, { 40, 862 },  /* llamadas noches 1..6 */
    /* ---- provisionales (?), se reemplazan al correr tools/fnaf2_sounds.py ---- */
    {  1, 864 },   /* ? fansound.wav       : ventilador de la oficina (ch1) */
    {  4, 854 },   /* ? ambiente           : ch6 */
    {  7, 847 },   /* ? mascara puesta */
    {  8, 847 },   /* ? mascara quitada */
};

#if defined(__has_include)
#  if __has_include("snd_map_generated.inc")
static const snd_pair g_snd_gen[] = {
#    include "snd_map_generated.inc"
    { -1, -1 }
};
#    define HAVE_GEN 1
#  endif
#endif

int snd_map_lookup(int snd)
{
#ifdef HAVE_GEN
    for (unsigned i = 0; g_snd_gen[i].snd >= 0; i++) if (g_snd_gen[i].snd == snd) return g_snd_gen[i].sfx;
#endif
    for (unsigned i = 0; i < sizeof(g_snd_pairs) / sizeof(g_snd_pairs[0]); i++)
        if (g_snd_pairs[i].snd == snd) return g_snd_pairs[i].sfx;
    return -1;
}
