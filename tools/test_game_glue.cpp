/* Prueba de integracion en el PC: game.cpp + fnaf2_core con una HAL falsa.
 * g++ -std=c++11 -Iinclude -Itools/stubs tools/test_game_glue.cpp src/game/game.cpp src/game/fnaf2_core.cpp src/game/snd_map.cpp */
#include "game.h"
#include "engine.h"
#include "ps2_hal.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int g_office_pan_x = 0;
engine_t g_engine;
static int g_ch_plays[40], g_ch_active[40], g_scream = 0, g_sfx_plays = 0;
void audio_ch_play(int ch, int snd, int loop, int vol) { g_ch_plays[ch]++; g_ch_active[ch] = 1; (void)snd; (void)loop; (void)vol; }
void audio_ch_stop(int ch) { g_ch_active[ch] = 0; }
int  audio_ch_active(int ch) { return (ch >= 0 && ch < 40) ? g_ch_active[ch] : 0; }
void audio_ch_volume(int ch, int v) { (void)ch; (void)v; }
int audio_is_playing(int) { return 1; }
void audio_play_sfx(int id, int, int) { g_sfx_plays++; if (id == ASSET_ID_SFX_JUMPSCARE) g_scream++; }
void audio_stop_sfx(int) { memset(g_ch_active, 0, sizeof(g_ch_active)); }
void audio_update() {}
void engine_render_objects() {}
void gs_draw_rect(float, float, float, float, unsigned char, unsigned char, unsigned char, unsigned char) {}
void gs_draw_sprite(int, float, float, float, float, float, float, float, float, unsigned char, unsigned char, unsigned char, unsigned char) {}
void gs_print(int, int, const char *, ...) {}
void gs_print_scaled(int, int, float, const char *, ...) {}
void gs_draw_ps2_icon(int, float, float, float) {}
int pad_held(int) { return 0; }
int pad_pressed(int) { return 0; }
float pad_stick_lx() { return 0; }
float pad_stick_ly() { return 0; }
const char *ps2_resolve_path(const char *p, char *, int) { return p; }
void ps2_texture_pin(int) {}
void ps2_texture_free(int) {}
int ps2_texture_load(int, const char *, tex_psm_t) { return 0; }

int main()
{
    int attackers[16] = {0}, six = 0, runs = 0, bad = 0;
    for (int night = 1; night <= 7; night++) {
        for (unsigned seed = 1; seed <= 40; seed++) {
            memset(&g_game, 0, sizeof(g_game));
            game_init();
            game_rng_stir(seed * 977u);
            if (night == 7) { for (int i = 0; i < NUM_ANIMATRONICS; i++) g_custom_ai[i] = 20; game_start_custom_night(); }
            else game_start_night(night);
            g_game.state = STATE_NIGHT;
            unsigned r = seed * 2654435761u + night;
            int frames = 0;
            while (!g_game.game_over && !g_game.six_am && frames < 60 * 450 + 400) {
                r = r * 1664525u + 1013904223u;
                game_open_cam((r >> 9) & 1 ? 1 : 0, (int)((r >> 16) % 12));
                if (((r >> 3) & 63) == 0) game_wear_mask(!g_game.office.mask_on);
                game_toggle_flashlight((r >> 25) & 1);
                if (g_game.office.cam_open && g_game.office.cam_id == 10 && ((r >> 7) & 1)) game_wind_music_box();
                game_update();
                game_render();
                frames++;
                if (g_game.office.flashlight_battery < 0 || g_game.office.flashlight_battery > 100 ||
                    g_game.office.music_box_wound < 0 || g_game.office.music_box_wound > 100) { bad++; break; }
            }
            runs++;
            if (g_game.six_am) six++;
            else for (int i = 0; i < NUM_ANIMATRONICS; i++) if (g_game.anims[i].jumpscared) attackers[i]++;
        }
    }
    printf("%d noches simuladas: %d llegaron a las 6 AM, %d fallos de rango\n", runs, six, bad);
    const char *nm[] = { "Toy Freddy","Toy Bonnie","Toy Chica","Mangle","Balloon Boy","W.Freddy","W.Bonnie","W.Chica","W.Foxy","Puppet","Golden" };
    printf("ataques por animatronico:"); for (int i = 0; i < NUM_ANIMATRONICS; i++) printf(" %s=%d", nm[i], attackers[i]); printf("\n");
    printf("gritos reproducidos: %d, sonidos de canal usados:", g_scream);
    for (int c = 0; c < 32; c++) if (g_ch_plays[c]) printf(" ch%d(%d)", c, g_ch_plays[c]);
    printf("\n");
    return bad ? 1 : 0;
}
