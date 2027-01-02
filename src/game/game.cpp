#include "game.h"
#include "asset_config.h"
#include "ps2_hal.h"
#include "fnaf2_core.h"
#if defined(__has_include)
#  if __has_include("anim_map_generated.h")
#    include "anim_map_generated.h"   /* F2_TEX_* generados por tools/fnaf2_anims.py */
#  endif
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>

game_t g_game;
int g_custom_ai[NUM_ANIMATRONICS] = { 5, 5, 5, 5, 5, 5, 5, 5, 5, 0, 0 };
int g_saved_night = 1;
int g_stars_mask = 0;
int g_cine_seen = 0;

void game_load_progress(void)
{
    char path[256];
    const char *resolved = ps2_resolve_path("host:fnaf2_save.dat", path, sizeof(path));
    int is_disc = (strncmp(resolved, "cdrom0:", 7) == 0 || strncmp(resolved, "cdfs:", 5) == 0);
    const char *cands[3] = {
        is_disc ? "mc0:fnaf2_save.dat" : resolved,
        "mc0:fnaf2_save.dat",
        is_disc ? "mc1:fnaf2_save.dat" : "fnaf2_save.dat"
    };
    FILE *f = NULL;
    for (int i = 0; i < 3 && !f; i++) f = fopen(cands[i], "rb");
    if (!f) {
        g_saved_night = 1;
        g_stars_mask = 0;
        g_cine_seen = 0;
        return;
    }
    int val = 1, stars = 0, cine = -1;
    if (fread(&val, sizeof(int), 1, f) == 1 && val >= 1 && val <= 6) {
        g_saved_night = val;
    }
    if (fread(&stars, sizeof(int), 1, f) == 1) {
        g_stars_mask = stars & 0x7;
    }
    if (fread(&cine, sizeof(int), 1, f) == 1) {
        g_cine_seen = (cine != 0) ? 1 : 0;
    } else {
        g_cine_seen = (g_saved_night > 1 || g_stars_mask > 0) ? 1 : 0;
    }
    fclose(f);
}

static void write_save_file(void)
{
    char path[256];
    const char *resolved = ps2_resolve_path("host:fnaf2_save.dat", path, sizeof(path));
    int is_disc = (strncmp(resolved, "cdrom0:", 7) == 0 || strncmp(resolved, "cdfs:", 5) == 0);
    const char *cands[3] = {
        is_disc ? "mc0:fnaf2_save.dat" : resolved,
        "mc0:fnaf2_save.dat",
        is_disc ? "mc1:fnaf2_save.dat" : "fnaf2_save.dat"
    };
    for (int i = 0; i < 3; i++) {
        FILE *f = fopen(cands[i], "wb");
        if (f) {
            fwrite(&g_saved_night, sizeof(int), 1, f);
            fwrite(&g_stars_mask, sizeof(int), 1, f);
            fwrite(&g_cine_seen, sizeof(int), 1, f);
            fclose(f);
            break;
        }
    }
}

void game_save_cine(void)
{
    g_cine_seen = 1;
    write_save_file();
}

void game_new_game_reset(void)
{
    g_saved_night = 1;
    write_save_file();
}

void game_save_progress(int night_completed)
{
    int next_night = night_completed + 1;
    if (next_night > 6) next_night = 6;
    if (next_night > g_saved_night) g_saved_night = next_night;
    if (night_completed == 5) g_stars_mask |= 1;
    if (night_completed >= 6) g_stars_mask |= 2;
    write_save_file();
}

void game_save_star(int star_bit)
{
    g_stars_mask |= (star_bit & 0x7);
    write_save_file();
}

/* Semilla determinista */
static unsigned int g_rng_seed = 0x1234567u;
static int g_jump_frame_count = 0;
static int g_jump_elapsed = 0;
static int g_from_minigame = 0;

static int g_pals_present = 1;        /* 'paper pals' de Party Room 4 */
/* Mezcla entropia externa (p.ej. los frames que tarda el jugador en pulsar START) para que cada
 * partida tenga tiradas distintas. El original usa Random() de Fusion (no determinista). */
void game_rng_stir(unsigned int v)
{
    g_rng_seed ^= v * 2654435761u;
    g_rng_seed = g_rng_seed * 1103515245u + 12345u;
}

static int rng_range(int min, int max)
{
    g_rng_seed = g_rng_seed * 1103515245u + 12345u;
    int r = (int)((g_rng_seed >> 16) % (unsigned int)(max - min + 1));
    return min + r;
}

/* ========================================================================
   INICIALIZACIÓN
   ======================================================================== */

void game_init(void)
{
    memset(&g_game, 0, sizeof(g_game));
    g_game.state = STATE_MENU;
    g_game.night = 1;
    g_game.custom_night = 0;
    g_game.time_seconds = 0;
    g_game.six_am = 0;
    g_game.game_over = 0;
    g_game.jumpscare_active = 0;
    g_game.power_cut = 0;
    g_game.calls_made = 0;

    g_game.office.flashlight_on = 0;
    g_game.office.flashlight_battery = 100;
    g_game.office.door_left_open = 1;
    g_game.office.door_right_open = 1;
    g_game.office.music_box_wound = 100;
    g_pals_present = 1;
    g_game.office.music_box_timer = 0;
    g_game.office.mask_on = 0;
    g_game.office.cam_open = 0;
    g_game.office.cam_id = 0;
    g_game.office.power = 100;
    g_game.office.power_drain_rate = 1;
    g_game.office.lit_counter = 0;
    g_game.office.viewing_hall_light = 0;

    int i;
    for (i = 0; i < NUM_ANIMATRONICS; i++) {
        animatronic_t *a = &g_game.anims[i];
        memset(a, 0, sizeof(*a));
        a->id = i;
        a->type = (animatronic_id_t)i;
        a->active = 0;
        a->ai_level = 0;
        a->state = AI_OFFICE_LEFT;
        a->x = 320;
        a->y = 224;
        a->cam_id = -1;
        a->aggression = 0;
        a->move_timer = 0;
        a->jump_timer = 0;
        a->jumpscared = 0;
        a->texture_id = -1;
        a->jump_texture_id = -1;
        a->hallway_stage = 0;
        a->vent_side = 0;
        a->camera_timer = 0;
    }

    /* IDs hardcodeados de asset_config.h */
    g_game.bg_office_tex = ASSET_ID_BG_OFFICE;
    g_game.bg_cam_tex = ASSET_ID_BG_CAM;
    g_game.bg_menu_tex = ASSET_ID_BG_MENU;
    g_game.jumpscare_tex = -1;
}

/* ============ Intro periódico / 12:00 AM / Animaciones ============ */
static int g_intro_timer = 0; /* >0: periódico (TOTAL..NIGHT) y luego '12:00 AM Nth Night' (NIGHT..0) */
static int g_anim_frame_tick = 0;
static float g_mask_y_offset = -448.0f;
static int g_mask_anim_state = 0;       /* 0=off, 1=bajando, 2=puesta, 3=subiendo */
static int g_mask_anim_frame = 0;       /* 0..8 bajando, 0..10 subiendo */
static int g_cam_blip_timer = 0;
static int g_parts_pick = 0;
static int g_random_image = 500;      /* 'random image' real: Random(1000) al abrir la cámara */
static int g_sec_frames = 0;          /* frames dentro del segundo actual (se reinicia cada noche) */
static int g_foxy_d = 0;              /* Withered Foxy: D (+1/s, 0 al iluminar el pasillo) */
static int g_arrive[NUM_ANIMATRONICS];      /* frames que quedan para ponerse la máscara */
static int g_vent_tick[NUM_ANIMATRONICS];   /* cuenta de 0,5 s con máscara puesta en el ducto */
static int g_tf_pending = 0;                /* Toy Freddy 'desaparece' y salta al abrir el monitor */
static int g_prev_cam_open = 0;
static int g_bb_in_office = 0;              /* Balloon Boy dentro: linterna y luces desactivadas */
static int g_tb_slide_timer = 0;            /* Toy Bonnie deslizándose frente al escritorio con máscara */
static int g_office_blackout[NUM_ANIMATRONICS]; /* duración del blackout con máscara puesta */
static int g_ee_jj = 0;                     /* Easter egg: JJ bajo el escritorio */
static int g_ee_shadow_bonnie = 0;          /* Easter egg: RWQFSFASXC en la oficina */
static int g_finish_fade = 0;               /* Fundido suave de gameplay -> 6 AM */

/* Llamadas de Phone Guy, noches 1..6 (FNAF2 tiene una por noche). Se identificaron por
 * duración dentro de los 66 sonidos: sfx_21 (114.6 s), sfx_31 (85.2 s), sfx_36 (63.9 s),
 * sfx_39 (52.2 s), sfx_41 (53.0 s), sfx_58 (31.4 s). Si alguna noche suena otra llamada,
 * cambia aquí el ID (804 + número de sfx_N.wav) o la duración (segundos * 60). */
static const int g_call_sfx[7]    = { 0, 805, 825, 835, 840, 843, 845 };
static const int g_call_frames[7] = { 0, 11280, 6876, 5112, 3834, 3132, 3180 };
static int g_call_delay = 0; /* g595-600: 2000 ms (120 frames) tras empezar la noche */
static int g_call_started_audio = 0;

/* Intro de cada noche: periódico -> '12:00 AM Nth Night' */
#define INTRO_PAPER_FRAMES  180
#define INTRO_NIGHT_FRAMES  150
#define INTRO_TOTAL_FRAMES  (INTRO_PAPER_FRAMES + INTRO_NIGHT_FRAMES)
static int g_flash_drain_tick = 0;
static int g_wind_tick = 0;

/* La IA (tablas por noche/hora, topes, rutas, tiempos) vive en fnaf2_core.cpp, transcrita del volcado. */
static void jump_preload_reset(void);

static void core_begin(int night, int custom);

void game_start_night(int night)
{
    game_init();
    g_game.state = STATE_NIGHT;
    g_game.night = night;
    g_game.time_seconds = 0;
    g_intro_timer = (night == 1) ? INTRO_TOTAL_FRAMES : INTRO_NIGHT_FRAMES; /* periódico solo en Noche 1 */
    g_sec_frames = 0;
    g_mask_anim_state = 0;
    g_mask_anim_frame = 0;
    g_mask_y_offset = -448.0f;
    g_cam_blip_timer = 0;
    g_flash_drain_tick = 0;
    g_wind_tick = 0;
    g_foxy_d = 0;
    g_tf_pending = 0; g_prev_cam_open = 0; g_bb_in_office = 0; g_tb_slide_timer = 0;
    g_ee_jj = 0; g_ee_shadow_bonnie = 0; g_finish_fade = 0;
    for (int k = 0; k < NUM_ANIMATRONICS; k++) { g_arrive[k] = 0; g_vent_tick[k] = 0; g_office_blackout[k] = 0; }

    /* Posiciones iniciales reales de FNAF2 */
    static const int start_cam[NUM_ANIMATRONICS] = {
        8,  /* Toy Freddy -> Show Stage (CAM 09) */
        8,  /* Toy Bonnie -> Show Stage (CAM 09) */
        8,  /* Toy Chica  -> Show Stage (CAM 09) */
        11, /* Mangle     -> Kid's Cove (CAM 12) */
        9,  /* Balloon Boy-> Game Area (CAM 10) */
        7,  /* W. Freddy  -> Parts & Service (CAM 08) */
        7,  /* W. Bonnie  -> Parts & Service (CAM 08) */
        7,  /* W. Chica   -> Parts & Service (CAM 08) */
        7,  /* W. Foxy    -> Parts & Service (CAM 08) */
        10, /* Puppet     -> Prize Corner (CAM 11) */
        7   /* Golden F.  -> Parts & Service */
    };

    int i;
    for (i = 0; i < NUM_ANIMATRONICS; i++) {
        g_game.anims[i].active = 1;
        g_game.anims[i].ai_level = 0;
        g_game.anims[i].state = AI_CAMERA;
        g_game.anims[i].cam_id = start_cam[i];
        g_game.anims[i].move_timer = i % 5; /* escalonado en segundos */
        g_game.anims[i].aggression = 0;
    }

    /* La llamada de la noche (1..6) empieza al terminar la intro y suena MIENTRAS se juega */
    g_game.phone.active = 0;
    g_game.phone.night = night;
    g_game.phone.timer = 0;
    g_call_delay = (night >= 1 && night <= 6) ? 120 : 0;
    g_call_started_audio = 0;
    audio_stop_sfx(-1);
    core_begin(night, 0);
}

void game_start_custom_night(void)
{
    game_init();
    g_game.state = STATE_NIGHT;
    g_game.custom_night = 1;
    g_game.night = 7;
    g_game.time_seconds = 0;
    g_intro_timer = INTRO_NIGHT_FRAMES; /* sin periódico en Custom Night */
    g_sec_frames = 0;
    g_mask_y_offset = -448.0f;
    g_mask_anim_state = 0;
    g_mask_anim_frame = 0;
    g_cam_blip_timer = 0;
    g_flash_drain_tick = 0;
    g_wind_tick = 0;
    g_foxy_d = 0;
    g_tf_pending = 0; g_prev_cam_open = 0; g_bb_in_office = 0; g_tb_slide_timer = 0;
    g_ee_jj = 0; g_ee_shadow_bonnie = 0; g_finish_fade = 0;
    for (int k = 0; k < NUM_ANIMATRONICS; k++) { g_arrive[k] = 0; g_vent_tick[k] = 0; g_office_blackout[k] = 0; }

    static const int start_cam[NUM_ANIMATRONICS] = {
        8, 8, 8, 11, 9, 7, 7, 7, 7, 10, 7
    };

    int i;
    for (i = 0; i < NUM_ANIMATRONICS; i++) {
        g_game.anims[i].active = 1;
        g_game.anims[i].ai_level = g_custom_ai[i];
        g_game.anims[i].state = AI_CAMERA;
        g_game.anims[i].cam_id = start_cam[i];
        g_game.anims[i].move_timer = i % 5;
        g_game.anims[i].aggression = 0;
    }
    g_game.phone.active = 0;
    g_call_delay = 0;
    audio_stop_sfx(-1);
    core_begin(7, 1);
}

void game_change_state(game_state_t new_state)
{
    g_game.state = new_state;
}

/* ========================================================================
   MECÁNICAS DE OFICINA
   ======================================================================== */

/* ---- Controles: solo registran la intencion; el nucleo (fnaf2_core) decide ---- */
static f2::Core  g_core;
static f2::Input g_in;
static int g_core_ready = 0;

void game_wear_mask(int on)
{
    if (!g_core_ready) return;
    int worn = (g_core.mask_v0 == 1 || g_core.mask_v0 == 2);
    if ((on ? 1 : 0) != worn) g_in.mask = 1;               /* g161 / g477 */
}

void game_toggle_flashlight(int on)
{
    g_in.light = (on && !g_bb_in_office) ? 1 : 0;           /* Ctrl del original */
}

void game_set_vent_lights(int left, int right)
{
    g_in.vent_left  = (left  && !g_bb_in_office) ? 1 : 0;
    g_in.vent_right = (right && !g_bb_in_office) ? 1 : 0;
}

void game_toggle_door(int left, int close)
{
    (void)left; (void)close;                                /* FNaF 2 no tiene puertas */
}

void game_open_cam(int on, int cam_id)
{
    if (!g_core_ready) return;
    int up = (g_core.viewing > 0) || (g_core.flip_v0 == 1);
    if (cam_id < 0) cam_id = 0;
    if (cam_id >= 12) cam_id = 11;
    if (on && !up)                         g_in.monitor = 1;                 /* g146 */
    else if (!on && g_core.flip_v0 == 2)   g_in.monitor = 1;                 /* g476 */
    else if (on && up && g_core.viewing > 0 && cam_id + 1 != g_core.viewing)
        g_in.cam_select = cam_id + 1;                                          /* g3-14 */
}

void game_wind_music_box(void)
{
    g_in.wind = 1;                                          /* g491: mantener sobre el boton en CAM 11 */
}

int game_is_six_am(void)
{
    return g_game.six_am;
}

int game_is_power_cut(void)
{
    return g_game.power_cut;
}

int game_bb_in_office(void)
{
    return g_bb_in_office;
}

int game_get_anim_texture(animatronic_id_t id)
{
    /* IDs hardcodeados por animatrónico */
    switch (id) {
        case ANIM_TOY_FREDDY:   return ASSET_ID_SPRITE_TOY_FREDDY;
        case ANIM_TOY_BONNIE:   return ASSET_ID_SPRITE_TOY_BONNIE;
        case ANIM_TOY_CHICA:    return ASSET_ID_SPRITE_TOY_CHICA;
        case ANIM_MANGLE:       return ASSET_ID_SPRITE_MANGLE;
        case ANIM_BALLOON_BOY:  return ASSET_ID_SPRITE_BALLOON_BOY;
        case ANIM_WITHERED_FREDDY: return ASSET_ID_SPRITE_WITHERED_FREDDY;
        case ANIM_WITHERED_BONNIE: return ASSET_ID_SPRITE_WITHERED_BONNIE;
        case ANIM_WITHERED_CHICA:  return ASSET_ID_SPRITE_WITHERED_CHICA;
        case ANIM_WITHERED_FOXY:   return ASSET_ID_SPRITE_WITHERED_FOXY;
        case ANIM_PUPPET:          return ASSET_ID_SPRITE_PUPPET;
        case ANIM_GOLDEN_FREDDY:   return ASSET_ID_SPRITE_GOLDEN_FREDDY;
        default: return -1;
    }
}

/* ========================================================================
   NUCLEO FIEL (fnaf2_core) + SINCRONIZACION CON EL RENDER + SONIDO
   La logica de la noche ya no se escribe a mano aqui: esta transcrita de frame_03.txt en
   src/game/fnaf2_core.cpp (cada bloque lleva su numero de grupo). Este archivo solo
   (1) le pasa los controles, (2) copia su estado a las estructuras que usa el render,
   (3) dispara los sonidos con las mismas reglas de canal/volumen del volcado.
   ======================================================================== */

/* Posicion del nucleo -> estado/camara que entiende el render */
static void sync_anim(int i)
{
    const f2::Ent &e = g_core.e[i];
    animatronic_t *a = &g_game.anims[i];
    int pos = e.pos;
    a->aggression = 0;
    a->active = 1;
    if (i == ANIM_GOLDEN_FREDDY) {                    /* 'yellowbear': aparece en la oficina al bajar el monitor */
        a->state = (g_core.yellowbear && g_core.viewing == 0 && g_core.in_danger == 0) ? AI_OFFICE_LEFT : AI_EXITED;
        a->cam_id = -1;
        return;
    }
    if (pos >= f2::R_CAM1 && pos <= f2::R_CAM12) {
        if (pos == f2::R_CAM5)      { a->state = AI_VENT_LEFT;  a->cam_id = 4; }
        else if (pos == f2::R_CAM6) { a->state = AI_VENT_RIGHT; a->cam_id = 5; }
        else                        { a->state = AI_CAMERA;     a->cam_id = pos - 1; }
        return;
    }
    a->cam_id = -1;
    if (pos == f2::R_HALL1 || pos == f2::R_HALL2) {
        a->state = AI_HALLWAY;
        a->hallway_stage = (pos == f2::R_HALL2) ? 0 : 1;
        a->aggression = (pos == f2::R_HALL2) ? 100 : 0;
        return;
    }
    /* R_OFFICE / R_GOTYOU: los de ducto quedan en su ducto, los demas delante de ti */
    switch (i) {
        case ANIM_TOY_CHICA: case ANIM_BALLOON_BOY:  a->state = AI_VENT_LEFT;  break;
        case ANIM_TOY_BONNIE: case ANIM_MANGLE:      a->state = AI_VENT_RIGHT; break;
        case ANIM_WITHERED_FOXY:                     a->state = AI_HALLWAY; a->hallway_stage = 0; a->aggression = 100; break;
        case ANIM_WITHERED_CHICA:                    a->state = AI_OFFICE_RIGHT; break;
        default:                                     a->state = AI_OFFICE_LEFT; break;
    }
}

static const animatronic_id_t g_attacker_map[13] = {
    ANIM_TOY_FREDDY, ANIM_WITHERED_FREDDY, ANIM_WITHERED_BONNIE, ANIM_WITHERED_CHICA, ANIM_WITHERED_FOXY,
    ANIM_TOY_BONNIE, ANIM_TOY_CHICA, ANIM_TOY_FREDDY, ANIM_MANGLE, ANIM_PUPPET,
    ANIM_TOY_FREDDY, ANIM_TOY_FREDDY, ANIM_GOLDEN_FREDDY
};

static void core_sync(void)
{
    int i;
    office_t *o = &g_game.office;
    for (i = 0; i < NUM_ANIMATRONICS; i++) {
        if (g_game.anims[i].state == AI_JUMPSCARE) continue;
        sync_anim(i);
        g_game.anims[i].ai_level = g_core.ai[i];
    }
    g_game.anims[ANIM_PUPPET].avar[1] = g_core.e[f2::SP].v18;
    g_bb_in_office       = (g_core.e[f2::BB].pos == f2::R_GOTYOU);
    g_tb_slide_timer     = g_core.slide_anim;
    g_ee_jj              = g_core.rare_jj;
    g_ee_shadow_bonnie   = g_core.rare_rwq ? 1 : 0;
    g_random_image       = g_core.random_image;
    g_pals_present       = (g_core.e[f2::PP].pos == f2::R_CAM4);
    g_foxy_d             = g_core.e[f2::OX].v3;
    g_game.power_cut     = 0;                                  /* FNaF 2 no tiene energia de oficina */

    o->cam_open          = (g_core.viewing > 0);
    if (g_core.viewing > 0) o->cam_id = g_core.viewing - 1;
    else if (g_core.last_viewed > 0) o->cam_id = g_core.last_viewed - 1;
    o->flashlight_on     = g_core.lit;
    {
        static const int bat_max[8] = { 7000, 7000, 6000, 5000, 4000, 3000, 3000, 3000 };
        int mx = bat_max[g_core.night < 1 ? 1 : (g_core.night > 7 ? 7 : g_core.night)];
        o->flashlight_battery = (g_core.battery * 100 + mx - 1) / mx;
    }
    o->music_box_wound   = (g_core.music + 19) / 20;           /* 0..100 % */
    o->mask_on           = (g_core.mask_v0 == 1 || g_core.mask_v0 == 2);
    o->vent_light_left   = g_core.left_light;
    o->vent_light_right  = g_core.right_light;
    o->lit_counter       = g_core.lit;
    o->viewing_hall_light = g_core.hall_light;

    /* animacion de la mascara (frames reales mask_down 0..8 / mask_up 0..10) */
    if (g_core.mask_v0 == 1)      { g_mask_anim_state = 1; g_mask_anim_frame = F2_UNKNOWN_MASK_DOWN - g_core.mask_anim; g_mask_y_offset = 0.0f; }
    else if (g_core.mask_v0 == 2) { g_mask_anim_state = 2; g_mask_anim_frame = 0; g_mask_y_offset = 0.0f; }
    else if (g_core.mask_v0 == 3) { g_mask_anim_state = 3; g_mask_anim_frame = F2_UNKNOWN_MASK_UP - g_core.mask_anim; }
    else                          { g_mask_anim_state = 0; g_mask_anim_frame = 0; g_mask_y_offset = -448.0f; }
    if (g_mask_anim_frame < 0) g_mask_anim_frame = 0;
    if (g_core.blip) g_cam_blip_timer = 6;

    g_game.time_seconds = ((g_core.tod == 12) ? 0 : g_core.tod) * 70 + g_core.am_sec;
}

/* ---------------------------------------------------------------- sonido (reglas de canal del volcado) */
static int g_snd_prev_pos[NUM_ANIMATRONICS];
static int g_snd_prev_flip = 0, g_snd_prev_mask = 0, g_snd_prev_danger = 0, g_snd_puppet_out = 0, g_snd_footstep_prev[NUM_ANIMATRONICS];
static int g_snd_ready = 0;
static int g_wind_snd_cd = 0;

#define SND_VENT_CRAWL   17    /* ch15 (g534-537) */
#define SND_BB_A 21
#define SND_BB_B 24
#define SND_BB_C 23

/* Zonas exactas de frame_03.txt + layout_frame_03.txt:
   'hear footsteps' (obj 172, 264x151 en (670,533)): CAM1..CAM4, HALL1, HALL2, OFFICE
   'close by' (obj 214, 264x150 en (669,606)): CAM1, CAM2, CAM5, CAM6, HALL2, OFFICE (+HALL1 en g721/725/727) */
static int in_hear_zone(int pos)
{
    return (pos >= f2::R_CAM1 && pos <= f2::R_CAM4) ||
           pos == f2::R_HALL1 || pos == f2::R_HALL2 || pos == f2::R_OFFICE;
}
static int in_close_zone(int pos)
{
    return pos == f2::R_CAM1 || pos == f2::R_CAM2 ||
           pos == f2::R_CAM5 || pos == f2::R_CAM6 ||
           pos == f2::R_HALL2 || pos == f2::R_OFFICE || pos == f2::R_GOTYOU;
}

static void snd_begin(void)
{
    int i;
    /* g30: bucles de inicio (canal, sonido, volumen) */
    audio_ch_play(1, 1, 1, 50);   audio_ch_play(2, 0, 1, 0);    audio_ch_play(3, 3, 1, 0);
    audio_ch_play(6, 4, 1, 40);   audio_ch_play(8, 9, 1, 0);    audio_ch_play(9, 10, 1, 0);
    audio_ch_play(13, 15, 1, 0);  audio_ch_play(16, 20, 1, 0);  audio_ch_play(30, 52, 1, 0);
    audio_ch_play(31, 60, 1, 0);
    for (i = 0; i < NUM_ANIMATRONICS; i++) { g_snd_prev_pos[i] = g_core.e[i].pos; g_snd_footstep_prev[i] = 0; }
    g_snd_prev_flip = g_core.flip_v0; g_snd_prev_mask = g_core.mask_v0; g_snd_prev_danger = g_core.in_danger; g_snd_puppet_out = 0; g_wind_snd_cd = 0; g_snd_ready = 1;
}

static void snd_frame(void)
{
    const f2::Core &c = g_core;
    int i;
    if (!g_snd_ready) return;
    int view_cam = (c.viewing > 0);

    /* ---- volumenes por frame (g51-54, 167-168, 312-313, 342, 458-462, 502-504, 122-123, 733-734) ---- */
    audio_ch_volume(2, c.lit ? 60 : ((c.left_light || c.right_light) ? 75 : 0));
    audio_ch_volume(3, view_cam ? 70 : 0);
    audio_ch_volume(6, view_cam ? 25 : 40);
    audio_ch_volume(8, c.mask_v0 == 2 ? 60 : 0);
    audio_ch_volume(9, (c.in_danger > 0 || c.static_frames > 0) ? 60 : 0);
    {
        int v = 0;
        if (view_cam && c.music > 0) {
            if (c.viewing == 11) v = 40; else if (c.viewing == 10 || c.viewing == 12) v = 15; else if (c.viewing == 9) v = 5;
        }
        audio_ch_volume(13, v);
    }
    audio_ch_volume(30, (c.viewing == 0 && c.lit && c.hall_movement > 0) ? 60 : 0);
    {
        int near = 0;
        for (i = 0; i < NUM_ANIMATRONICS - 1; i++) {                 /* todos menos Golden Freddy */
            int p = c.e[i].pos;
            if (in_close_zone(p)) near = 1;
            if ((i == f2::OF || i == f2::OX || i == f2::NF || i == f2::NX) && p == f2::R_HALL1) near = 1;
        }
        audio_ch_volume(31, near ? 50 : 0);
    }
    {   /* Mangle: radio (g576-582) */
        int p = c.e[f2::NX].pos, v = 0;
        if (p == f2::R_OFFICE) v = (c.viewing == 0) ? 40 : 25;
        else if (p == f2::R_GOTYOU) v = (c.viewing == 0) ? 60 : 40;
        else if (c.viewing > 0) v = (p == c.your_view) ? 25 : 0;
        audio_ch_volume(16, v);
    }

    /* ---- eventos puntuales ---- */
    if (c.blip) audio_ch_play(4, 2, 0, 100);                                     /* g31 */
    if (c.flip_v0 != g_snd_prev_flip) {
        if (c.flip_v0 == 1) audio_ch_play(7, 5, 0, 100);                         /* g146 */
        else if (c.flip_v0 == 3) audio_ch_play(7, 6, 0, 100);                    /* g147 */
    }
    if (c.mask_v0 != g_snd_prev_mask) {
        if (c.mask_v0 == 1) audio_ch_play(7, 7, 0, 100);                         /* g161 */
        else if (c.mask_v0 == 3) audio_ch_play(7, 8, 0, 100);                    /* g162 */
    }
    g_snd_prev_flip = c.flip_v0; g_snd_prev_mask = c.mask_v0;
    if (g_in.light && c.battery > 0 && c.in_danger == 0 && c.e[f2::BB].pos == f2::R_GOTYOU && (c.frame % 20) == 0)
        audio_ch_play(12, 16, 0, 100);                                           /* g37: la linterna no responde */
    if (g_wind_snd_cd > 0) g_wind_snd_cd--;
    if (g_in.wind && c.viewing == 11) {
        if (g_wind_snd_cd == 0) {
            audio_ch_play(12, 33, 0, 100);                                       /* g490: windup2 */
            g_wind_snd_cd = 18;
        }
    } else {
        g_wind_snd_cd = 0;
    }
    if (c.in_danger > 0 && g_snd_prev_danger == 0) {                             /* g632: entrada de animatrónico en oficina */
        audio_ch_play(15, 34, 0, 100);
    }
    g_snd_prev_danger = c.in_danger;
    if (c.e[f2::SP].pos != f2::R_CAM11 && !g_snd_puppet_out) {                   /* g647: el Puppet salio de la caja */
        g_snd_puppet_out = 1; audio_ch_play(18, 43, 1, 75);
    }
    if (c.e[f2::BB].pos == f2::R_GOTYOU && (c.frame % 120) == 0) audio_ch_play(17, 24, 0, 100);   /* g635 */

    for (i = 0; i < NUM_ANIMATRONICS; i++) {
        int p = c.e[i].pos, q = g_snd_prev_pos[i];
        if (p != q) {
            /* g528-533 / g177-179 / g251 / g264-265 / g303-304 / g592-593: gateo por los ductos */
            if ((p == f2::R_CAM5 || p == f2::R_CAM6) ||
                (q == f2::R_OFFICE && (i == f2::BB || i == f2::NX || i == f2::NC)) ||
                (q == f2::R_GOTYOU && (i == f2::OB || i == f2::OC)) ||
                (i == f2::BB && p == f2::R_OFFICE))
                audio_ch_play(15, SND_VENT_CRAWL, 0, 100);
            /* g278-280: Balloon Boy mientras se acerca */
            if (i == f2::BB && ((q == f2::R_CAM7 && p == f2::R_CAM3) || (q == f2::R_CAM3 && p == f2::R_CAM1) || (q == f2::R_CAM1 && p == f2::R_CAM5))) {
                int r = c.frame % 4 + 1; if (r == 4) r = c.frame % 3 + 1;
                audio_ch_play(14, r == 1 ? SND_BB_A : (r == 2 ? SND_BB_B : SND_BB_C), 0, 25);
            }
            if (i == f2::BB && p == f2::R_OFFICE) audio_ch_play(14, SND_BB_A, 0, 100);       /* g469 */
        }
        /* g538-546: pasos al moverse dentro de la zona 'hear footsteps' */
        {
            int now = (c.e[i].v2 > 0 && in_hear_zone(p) && i != f2::GF);
            if (now && !g_snd_footstep_prev[i]) {
                if (i == f2::NX) audio_ch_play(19, 30 + (c.frame % 3), 0, 100);
                else audio_ch_play(15, 25 + (c.frame % 5), 0, 100);
            }
            g_snd_footstep_prev[i] = now;
        }
        g_snd_prev_pos[i] = p;
    }
    if (c.being_attacked > 0 && !g_game.jumpscare_active) audio_ch_play(12, 62, 0, 100);    /* g439-448 (el port lo repite en game_jumpscare) */
}

static void jump_preload_reset(void);

static void core_begin(int night, int custom)
{
    int ai[f2::N_ANIM], i;
    for (i = 0; i < f2::N_ANIM; i++) ai[i] = (custom && i < NUM_ANIMATRONICS) ? g_custom_ai[i] : 0;
    g_rng_seed = g_rng_seed * 1664525u + 1013904223u;
    f2::init(&g_core, night, custom ? ai : NULL, g_rng_seed ^ ((unsigned)night * 2654435761u));
    memset(&g_in, 0, sizeof(g_in));
    g_core_ready = 1;
    g_ee_jj = 0; g_ee_shadow_bonnie = 0; g_finish_fade = 0; g_tb_slide_timer = 0; g_bb_in_office = 0;
    jump_preload_reset();
    g_snd_ready = 0;
    core_sync();
    if (g_intro_timer <= 0) snd_begin();
}

void game_mute_call(void)
{
    if (g_game.phone.active) {
        audio_ch_stop(21);
        g_game.phone.active = 0;
    }
}

void game_debug_skip_night(void)
{
    g_intro_timer = 0;
    g_call_delay = 0;
    g_game.phone.active = 0;
    g_game.jumpscare_active = 0;
    g_game.six_am = 1;
    g_game.state = STATE_6AM;
    if (!g_game.custom_night) {
        game_save_progress(g_game.night);
    } else {
        int all20 = 1;
        for (int k = 0; k < NUM_ANIMATRONICS; k++) {
            if (k == ANIM_PUPPET) continue;
            if (g_custom_ai[k] < 20) { all20 = 0; break; }
        }
        if (all20) game_save_star(4);
    }
    audio_stop_sfx(-1);
    audio_play_sfx(ASSET_ID_SFX_6AM, 0, 100);
}

void game_dev_end_night(int night, int custom)
{
    g_intro_timer = 0;
    g_call_delay = 0;
    g_game.phone.active = 0;
    g_game.jumpscare_active = 0;
    g_game.night = night;
    g_game.custom_night = custom;
    g_game.six_am = 1;
    g_game.state = STATE_6AM;
    audio_stop_sfx(-1);
    audio_play_sfx(ASSET_ID_SFX_6AM, 0, 100);
}

void game_dev_trigger_jumpscare(animatronic_id_t id)
{
    g_intro_timer = 0;
    g_call_delay = 0;
    g_game.phone.active = 0;
    g_game.jumpscare_active = 0;
    g_game.game_over = 0;
    g_from_minigame = 0;
    if (g_core_ready) g_core.being_attacked = 0;
    g_game.state = STATE_NIGHT;
    audio_stop_sfx(-1);
    game_jumpscare(id);
}

void game_dev_trigger_tb_slide(void)
{
    g_intro_timer = 0;
    g_game.jumpscare_active = 0;
    g_game.game_over = 0;
    g_game.six_am = 0;
    g_game.state = STATE_NIGHT;
    g_game.office.cam_open = 0;
    g_game.office.mask_on = 1;
    g_mask_anim_state = 2;
    g_mask_anim_frame = 0;
    g_mask_y_offset = 0.0f;
    g_tb_slide_timer = F2_UNKNOWN_TB_SLIDE;
    g_core.viewing = 0;
    g_core.mask_v0 = 2;
    g_core.slide_anim = F2_UNKNOWN_TB_SLIDE;
    g_core.in_danger = 1;
}

void game_dev_trigger_office_anim(int anim_idx)
{
    g_intro_timer = 0;
    g_game.jumpscare_active = 0;
    g_game.game_over = 0;
    g_game.six_am = 0;
    g_game.state = STATE_NIGHT;
    g_game.office.cam_open = 0;
    g_game.office.mask_on = 0;
    g_mask_anim_state = 0;
    g_mask_anim_frame = 0;
    g_mask_y_offset = -448.0f;
    g_tb_slide_timer = 0;
    g_bb_in_office = 0;
    g_ee_jj = 0;
    g_ee_shadow_bonnie = 0;
    g_core.viewing = 0;
    g_core.mask_v0 = 0;
    g_core.slide_anim = 0;
    g_core.in_danger = 0;
    g_core.being_attacked = f2::ATK_NONE;
    g_core.blackout_v0 = 0;
    g_core.blackout_visible = 0;
    g_core.under_table = 0;
    g_core.yellowbear = 0;
    g_core.yellowbear_v0 = 0;
    g_core.rare_jj = 0;
    g_core.rare_rwq = 0;
    g_core.rwq_frames = 0;
    g_core.hall_light = 0;
    g_core.lit = 0;
    g_core.left_light = 0;
    g_core.right_light = 0;
    for (int i = 0; i < f2::N_ANIM; i++) {
        g_core.e[i].pos = f2::R_CAM9;
        g_core.e[i].v0 = 0;
        g_core.e[i].v1 = 0;
    }
    g_game.office.vent_light_left = 0;
    g_game.office.vent_light_right = 0;
    g_game.office.viewing_hall_light = 0;
    g_game.office.lit_counter = 0;

    switch (anim_idx) {
        case 0:  g_core.e[f2::OF].pos = f2::R_OFFICE; g_core.in_danger = 1; g_core.being_attacked = f2::ATK_OF; g_core.blackout_v0 = 180; g_core.blackout_visible = 1; break;
        case 1:  g_core.e[f2::OB].pos = f2::R_OFFICE; g_core.in_danger = 1; g_core.being_attacked = f2::ATK_OB; g_core.blackout_v0 = 180; g_core.blackout_visible = 1; break;
        case 2:  g_core.e[f2::OC].pos = f2::R_OFFICE; g_core.in_danger = 1; g_core.being_attacked = f2::ATK_OC; g_core.blackout_v0 = 180; g_core.blackout_visible = 1; break;
        case 3:  g_core.e[f2::NF].pos = f2::R_OFFICE; g_core.in_danger = 1; g_core.being_attacked = f2::ATK_NF; g_core.under_table = 1; g_core.blackout_v0 = 180; g_core.blackout_visible = 1; break;
        case 4:  g_core.e[f2::BB].pos = f2::R_OFFICE; g_bb_in_office = 1; break;
        case 5:  g_core.e[f2::GF].pos = f2::R_OFFICE; g_core.yellowbear = 1; g_core.yellowbear_v0 = 1; g_core.in_danger = 1; g_core.being_attacked = f2::ATK_GF; break;
        case 6:  g_ee_jj = 1; g_core.rare_jj = 1; break;
        case 7:  g_ee_shadow_bonnie = 180; g_core.rare_rwq = 1; g_core.rwq_frames = 180; break;
        case 8:  g_core.e[f2::BB].pos = f2::R_OFFICE; g_core.left_light = 1; g_game.office.vent_light_left = 1; break;
        case 9:  g_core.e[f2::NC].pos = f2::R_OFFICE; g_core.left_light = 1; g_game.office.vent_light_left = 1; break;
        case 10: g_core.e[f2::NB].pos = f2::R_OFFICE; g_core.right_light = 1; g_game.office.vent_light_right = 1; break;
        case 11: g_core.e[f2::NX].pos = f2::R_OFFICE; g_core.right_light = 1; g_game.office.vent_light_right = 1; break;
        case 12: g_core.e[f2::OX].pos = f2::R_HALL2; g_core.hall_light = 1; g_core.lit = 1; break;
        case 13: g_core.e[f2::OF].pos = f2::R_HALL2; g_core.hall_light = 1; g_core.lit = 1; break;
        case 14: g_core.e[f2::NC].pos = f2::R_HALL2; g_core.hall_light = 1; g_core.lit = 1; break;
        case 15: g_core.e[f2::NX].pos = f2::R_HALL2; g_core.hall_light = 1; g_core.lit = 1; break;
        default: break;
    }
    core_sync();
}

typedef struct { int start_s; const char *text; } call_sub_t;
static const char *phone_subtitle_for(int night, int elapsed_s)
{
    /* Los primeros ~7-8 s de cada llamada son timbres del teléfono; los subtítulos
     * aparecen justo cuando Phone Guy empieza a hablar. */
    static const call_sub_t n1[] = {
        {   8, "Hola? Hola, hola! Bienvenido a tu nuevo empleo de verano" },
        {  15, "en el nuevo y mejorado Freddy Fazbear's Pizza." },
        {  22, "Olvida cualquier rumor negativo sobre el antiguo local." },
        {  32, "Los nuevos animatronicos tienen reconocimiento facial y" },
        {  42, "estan conectados a una base criminal para detectar intrusos." },
        {  56, "Eres el segundo guardia; el primero se quejo de que se" },
        {  68, "movian de noche e intentaron entrar a su oficina." },
        {  84, "Nuestros ingenieros creen que no tienen 'modo nocturno'" },
        {  96, "y buscan donde hay gente, es decir, tu oficina." },
        { 110, "Solucion: ve al Prize Corner (CAM 11) y dale cuerda" },
        { 122, "a la caja de musica de vez en cuando." },
        { 134, "Para los demas, ponte la cabeza vacia de Freddy Fazbear!" },
        { 150, "No hay puertas, pero tienes linterna y luces en los ductos." },
        { 166, "Revisa las luces, usa la mascara y cuida la caja musical." },
        { 179, "Que tengas buena noche, hablamos manana." },
        { -1, NULL }
    };
    static const call_sub_t n2[] = {
        {   8, "Hola? Hola! Ves? La primera noche no fue problema." },
        {  16, "Habras notado los modelos viejos en Parts & Service." },
        {  26, "Intentamos repararlos, pero eran demasiado feos y olian mal." },
        {  40, "Si llegan a caminar, el truco de la mascara funciona..." },
        {  52, "Espera... Foxy el pirata! Ese siempre fue muy nervioso." },
        {  66, "La mascara NO funciona con Foxy. Si lo ves en el pasillo," },
        {  80, "alumbralo con la linterna varias veces para reiniciarlo." },
        {  95, "Las luces brillantes desorientan a los modelos viejos." },
        { 107, "Mantente atento y hablamos manana." },
        { -1, NULL }
    };
    static const call_sub_t n3[] = {
        {   9, "Hola? Hola! Sabia que no tendrias problemas." },
        {  18, "Han pasado cosas raras en el restaurante... una investigacion" },
        {  30, "sigue en curso y quiza cerremos unos dias." },
        {  42, "Solo recuerda la caja musical: su melodia los calma." },
        {  60, "Si se acaba, no se que efecto tendra, pero nada bueno." },
        {  75, "Mantente alerta y hablamos manana." },
        { -1, NULL }
    };
    static const call_sub_t n4[] = {
        {   9, "Hola? Hola! Lograste llegar a la noche cuatro." },
        {  18, "La policia ha estado interrogando al personal." },
        {  28, "Alguien pregunta por el viejo local y por los animatronicos." },
        {  40, "Recuerda dar cuerda a la caja musical: es crucial." },
        {  50, "No creo que la mascara funcione con el Puppet!" },
        {  58, "Aguanta ahi y hablamos manana." },
        { -1, NULL }
    };
    static const call_sub_t n5[] = {
        {   9, "Hola? Noche cinco! Buen trabajo al llegar hasta aqui." },
        {  16, "Malas noticias: el local esta cerrado, nadie entra ni sale." },
        {  26, "Alguien uso un traje amarillo de repuesto atras..." },
        {  36, "Ahora ninguno de ellos actua bien. Te pasaremos al turno" },
        {  45, "de dia manana. Sobrevive la noche, es mas seguro. Suerte!" },
        { -1, NULL }
    };
    static const call_sub_t n6[] = {
        {   9, "Hola? Hola? El edificio esta totalmente clausurado." },
        {  18, "Manana hay una fiesta de cumpleanos, iras al turno de dia." },
        {  30, "Usa tu uniforme y vigilalos de cerca que no danen a nadie." },
        {  43, "Aguanta hasta el amanecer. Buenas noches y buena suerte." },
        { -1, NULL }
    };
    static const call_sub_t *tables[7] = { NULL, n1, n2, n3, n4, n5, n6 };
    if (night < 1 || night > 6) return NULL;
    const call_sub_t *tab = tables[night];
    const char *res = NULL;
    for (int i = 0; tab[i].start_s >= 0; i++) {
        if (elapsed_s >= tab[i].start_s) res = tab[i].text;
        else break;
    }
    return res;
}

int game_in_intro(void)
{
    return g_intro_timer > 0;
}

static void jump_preload_tick(void);

static void intro_preload_tick(int step)
{
    static const int warm_ids[] = {
        /* Pasillo con animatrónicos + vistas oscuras e iluminadas base de las 12 cámaras */
        192, 193, 183, 188, 196, 199, 207, 211, 214, 590,
        174, 189, 80, 84, 82, 83, 43, 331, 38, 39, 32, 33,
        51, 58, 37, 202, 117, 118, 320, 323, 76, 40, 75, 42
    };
    int n = (int)(sizeof(warm_ids) / sizeof(warm_ids[0]));
    if (step >= 0 && step < n) {
        int id = warm_ids[step];
        if (IS_VALID_TEX(id)) ps2_texture_load(id, ASSET_PATH(id), ASSET_PSM(id));
    }
}

void game_update(void)
{
    g_anim_frame_tick++;
    if (g_intro_timer > 0) {
        intro_preload_tick(120 - g_intro_timer);
        g_intro_timer--;
        if (g_intro_timer == 0 && !g_snd_ready) snd_begin();
        return;
    }
    if (!g_snd_ready) snd_begin();

    /* g595-600: la llamada empieza 2000 ms (120 frames) después de iniciar la noche 1..6 */
    if (g_call_delay > 0) {
        g_call_delay--;
        if (g_call_delay == 0 && !g_game.custom_night &&
            g_game.night >= 1 && g_game.night <= 6) {
            g_game.phone.active = 1;
            g_game.phone.timer = g_call_frames[g_game.night];
            audio_ch_play(21, 34 + g_game.night, 0, 90);         /* snd 35..40 en canal 21 */
            g_call_started_audio = audio_ch_active(21);
        }
    }

    /* La llamada no pausa el juego: solo cuenta su duracion */
    if (g_game.phone.active) {
        g_game.phone.timer--;
        if (g_game.phone.timer <= 0 || (g_call_started_audio && !audio_ch_active(21)))
            g_game.phone.active = 0;
    }

    /* Jumpscare activo */
    if (g_game.jumpscare_active) {
        g_jump_elapsed++;
        int i;
        for (i = 0; i < NUM_ANIMATRONICS; i++) {
            animatronic_t *a = &g_game.anims[i];
            if (a->state == AI_JUMPSCARE && a->jump_texture_id >= 0) {
                a->jump_timer--;
                if (a->jump_timer <= 0) {
                    a->state = AI_EXITED;
                    if (g_jump_frame_count > 0) {
                        for (int f = 0; f < g_jump_frame_count; f++)
                            ps2_texture_free(900 + f);
                        g_jump_frame_count = 0;
                    } else {
                        ps2_texture_free(a->jump_texture_id);
                    }
                    jump_preload_reset();
                    a->jump_texture_id = -1;
                    g_game.jumpscare_active = 0;
                    g_game.game_over = 1;
                    if (g_core_ready) g_core.being_attacked = 0;
                    if (g_from_minigame) {
                        g_from_minigame = 0;
                        audio_play_sfx(829, 0, 75);
                        g_game.state = STATE_GAME_OVER;
                    } else if (rng_range(1, 4) == 1) {
                        g_game.state = STATE_MINIGAME;
                    } else {
                        audio_play_sfx(829, 0, 75);
                        g_game.state = STATE_GAME_OVER;
                    }
                }
            }
        }
        return;
    }

    if (g_finish_fade > 0) {
        static const int preload_6am[13] = {
            295, 288, 298, 300, 302, 307, 431, 334, 333, 425, 362, 430, 293
        };
        int idx = g_finish_fade - 1;
        if (idx < 13) {
            int id = preload_6am[idx];
            ps2_texture_load(id, ASSET_PATH(id), ASSET_PSM(id));
        } else if (idx < 34) {
            char cpath[64];
            int cidx = idx - 13;
            snprintf(cpath, sizeof(cpath), "host:assets_ps2/gfx/conf_%d.gs2", cidx);
            ps2_texture_load(1040 + cidx, cpath, TEX_PSM_PAL8);
        }
        g_finish_fade++;
        if (g_finish_fade >= 45) {
            g_finish_fade = 0;
            g_game.six_am = 1;
            g_game.state = STATE_6AM;
            if (!g_game.custom_night) {
                game_save_progress(g_game.night);
            } else {
                int all20 = 1;
                for (int k = 0; k < NUM_ANIMATRONICS; k++) {
                    if (k == ANIM_PUPPET) continue;
                    if (g_custom_ai[k] < 20) { all20 = 0; break; }
                }
                if (all20) game_save_star(4);
            }
            g_game.phone.active = 0;
            audio_stop_sfx(-1);
            audio_play_sfx(ASSET_ID_SFX_6AM, 0, 100);
        }
        return;
    }

    if (g_game.game_over || g_game.six_am || !g_core_ready) return;

    if (g_cam_blip_timer > 0) g_cam_blip_timer--;

    /* ---- un frame de la logica real (60 Hz) ---- */
    f2::step(&g_core, &g_in);
    core_sync();
    snd_frame();
    g_in.monitor = 0; g_in.mask = 0; g_in.cam_select = 0; g_in.wind = 0;
    jump_preload_tick();

    if (g_core.endgame) {                       /* RWQFSFASXC cierra el juego (g627) */
        g_game.game_over = 1;
        g_game.state = STATE_GAME_OVER;
        return;
    }
    if (g_core.finished) {
        g_finish_fade = 1;
        g_game.phone.active = 0;
        audio_stop_sfx(-1);
        return;
    }
    if (g_core.being_attacked > 0) {
        animatronic_id_t who = g_attacker_map[g_core.being_attacked > 12 ? 0 : g_core.being_attacked];
        game_jumpscare(who);
    }
}

/* ========================================================================
   JUMPSCARE
   ======================================================================== */


static const int g_jump_frame_counts[NUM_ANIMATRONICS] = {
    12, /* ANIM_TOY_FREDDY (Animation-18) */
    13, /* ANIM_TOY_BONNIE (Animation-16) */
    13, /* ANIM_TOY_CHICA (Animation-17) */
    16, /* ANIM_MANGLE (Animation-19) */
    0,  /* ANIM_BALLOON_BOY */
    13, /* ANIM_WITHERED_FREDDY (Animation-12) */
    16, /* ANIM_WITHERED_BONNIE (Animation-13) */
    12, /* ANIM_WITHERED_CHICA (Animation-14) */
    14, /* ANIM_WITHERED_FOXY (Animation-15) */
    15, /* ANIM_PUPPET (Animation-20) */
    13  /* ANIM_GOLDEN_FREDDY (Animation-21) */
};

static int jump_frames_for(int idx) { return (idx >= 0 && idx < NUM_ANIMATRONICS) ? g_jump_frame_counts[idx] : 0; }

/* ---- Precarga de screamers: cargar 12-16 texturas de disco en el instante del ataque congelaba el
 * juego y retrasaba el grito. Ahora se cargan de 2 en 2 por frame cuando un animatronico ya esta
 * a punto de atacar (oficina / boca de ducto / pasillo cercano / Foxy en el pasillo). ---- */
static int g_jp_id = -1, g_jp_next = 0, g_jp_loaded = 0;
static void jump_preload_reset(void) { g_jp_id = -1; g_jp_next = 0; g_jp_loaded = 0; }

static int jump_frames_for(int idx);
static void jump_preload_tick(void)
{
    int want = -1, i;
    if (!g_core_ready || g_game.jumpscare_active) return;
    for (i = 0; i < NUM_ANIMATRONICS && want < 0; i++) {
        int p = g_core.e[i].pos;
        if (i == f2::BB) continue;
        if (i == f2::GF) { if (g_core.yellowbear || g_core.gold_v1 == 1) want = i; continue; }
        if (p == f2::R_OFFICE || p == f2::R_GOTYOU || p == f2::R_HALL2 ||
            (i == f2::OX && p == f2::R_HALL1) || (i == f2::SP && g_core.e[f2::SP].v18 >= 3)) want = i;
    }
    if (want < 0) return;
    if (want != g_jp_id) { g_jp_id = want; g_jp_next = 0; g_jp_loaded = 0; }
    int total = jump_frames_for(want);
    for (int n = 0; n < 2 && g_jp_next < total; n++, g_jp_next++) {
        char path[96];
        snprintf(path, sizeof(path), "host:assets_ps2/gfx/jump_%d_%d.gs2", want, g_jp_next);
        if (ps2_texture_load(900 + g_jp_next, path, TEX_PSM_PAL8) == 0) g_jp_loaded = g_jp_next + 1;
    }
}

void game_jumpscare(animatronic_id_t id)
{
    if (g_game.jumpscare_active) return;
    g_game.jumpscare_active = 1;
    g_game.game_over = 1;
    g_game.office.cam_open = 0;
    g_game.office.mask_on = 0;
    g_mask_anim_state = 0;
    g_mask_anim_frame = 0;
    g_mask_y_offset = -448.0f;
    g_tb_slide_timer = 0;
    for (int k = 0; k < NUM_ANIMATRONICS; k++) g_office_blackout[k] = 0;

    animatronic_t *a = &g_game.anims[(int)id];
    a->jumpscared = 1;
    a->state = AI_JUMPSCARE;
    a->jump_timer = 65; /* ~1.1 s igual que FNAF2 */
    g_jump_elapsed = 0;

    int idx = (int)id;
    int fcount = (idx >= 0 && idx < NUM_ANIMATRONICS) ? g_jump_frame_counts[idx] : 0;
    g_jump_frame_count = 0;
    if (fcount > 0 && g_jp_id == idx && g_jp_loaded >= fcount) {
        g_jump_frame_count = fcount;                         /* ya precargado: ataque sin pausa */
    } else if (fcount > 0) {
        for (int f = 0; f < fcount; f++) {
            char path[96];
            snprintf(path, sizeof(path), "host:assets_ps2/gfx/jump_%d_%d.gs2", idx, f);
            if (ps2_texture_load(900 + f, path, TEX_PSM_PAL8) == 0) {
                g_jump_frame_count = f + 1;
            }
        }
    }

    if (g_jump_frame_count > 0) {
        a->jump_texture_id = 900;
    } else {
        static const int jump_ids[NUM_ANIMATRONICS] = {
            ASSET_ID_JUMP_TOY_FREDDY,
            ASSET_ID_JUMP_TOY_BONNIE,
            ASSET_ID_JUMP_TOY_CHICA,
            ASSET_ID_JUMP_MANGLE,
            ASSET_ID_JUMP_BALLOON_BOY,
            ASSET_ID_JUMP_WITHERED_FREDDY,
            ASSET_ID_JUMP_WITHERED_BONNIE,
            ASSET_ID_JUMP_WITHERED_CHICA,
            ASSET_ID_JUMP_WITHERED_FOXY,
            ASSET_ID_JUMP_PUPPET,
            ASSET_ID_JUMP_GOLDEN_FREDDY
        };
        int jid = (idx >= 0 && idx < NUM_ANIMATRONICS) ? jump_ids[idx] : -1;
        if (IS_VALID_TEX(jid)) {
            a->jump_texture_id = jid;
            ps2_texture_load(jid, ASSET_PATH(jid), ASSET_PSM(jid));
        } else {
            a->jump_texture_id = -1;
        }
    }
    g_jp_id = -1; g_jp_next = 0; g_jp_loaded = 0;
    audio_stop_sfx(-1);
    audio_play_sfx(ASSET_ID_SFX_JUMPSCARE, 0, 100);        /* snd 62 (g439-448) */
}

/* ========================================================================
   RENDERIZADO
   ======================================================================== */

static int cam_has_anim(int cam_id, animatronic_id_t type)
{
    const animatronic_t *a = &g_game.anims[type];
    return a->active && a->cam_id == cam_id && a->state == AI_CAMERA;
}

/* Selector de vista de cámara: lógica copiada de los eventos reales de FNAF2
 * (objeto "Active 16"; 'new X' = Toy, 'old X' = Withered, 'new foxy' = Mangle).
 * Cuando varios grupos coinciden, gana el último (igual que Clickteam). */
static int cam_present_ext(int k, animatronic_id_t t) { (void)k; (void)t; return 0; }

#ifndef F2_TEX_MUSIC_WARNING
#define F2_TEX_MUSIC_WARNING        492
#endif
#ifndef F2_TEX_MUSIC_WARNING_URGENT
#define F2_TEX_MUSIC_WARNING_URGENT 494
#endif

#ifndef F2_SHOW_CONTROL_HINTS
#define F2_SHOW_CONTROL_HINTS 0   /* 1 = ayudas de botones en pantalla ([L1], [SQ], [R1]...) */
#endif

static int game_select_camera_texture(int cam_id)
{
    const int lit = (g_game.office.flashlight_on && g_game.office.flashlight_battery > 0 && !g_game.power_cut);
    const int cam = cam_id % 12;
    #define AT(k,id) (cam_has_anim(k, id) || cam_present_ext(k, id))
    switch (cam) {
    case 0: { /* CAM 01 Party Room 1 */
        int nc = cam_has_anim(0, ANIM_TOY_CHICA), ob = cam_has_anim(0, ANIM_WITHERED_BONNIE);
        if (!lit) return 174;
        int t = 189;
        if (nc && !ob) t = 443;
        if (ob) t = 197;
        return t; }
    case 1: { /* CAM 02 Party Room 2 */
        int nb = cam_has_anim(1, ANIM_TOY_BONNIE), oc = cam_has_anim(1, ANIM_WITHERED_CHICA);
        if (!lit) return oc ? 203 : 80;
        if (oc) return 204;
        return nb ? 181 : 84; }
    case 2: { /* CAM 03 Party Room 3 */
        int nb = cam_has_anim(2, ANIM_TOY_BONNIE), of = cam_has_anim(2, ANIM_WITHERED_FREDDY);
        if (!lit) return of ? 209 : 82;
        if (of) return 213;
        return nb ? 85 : 83; }
    case 3: { /* CAM 04 Party Room 4 */
        int nb = cam_has_anim(3, ANIM_TOY_BONNIE), nc = cam_has_anim(3, ANIM_TOY_CHICA);
        int oc = cam_has_anim(3, ANIM_WITHERED_CHICA);
        if (nc || oc) g_pals_present = 0;
        if (!lit) return nb ? 129 : 43;
        if (nb) return 130;
        if (nc) return 148;
        if (oc) return 205;
        return g_pals_present ? 45 : 331; }
    case 4: { /* CAM 05 Left Air Vent  (dump g99-103: se ve a quien este en CAM5, no en la boca del ducto) */
        if (!lit) return 38;
        int nc = (g_core.e[f2::NC].pos == f2::R_CAM5);
        int ob = (g_core.e[f2::OB].pos == f2::R_CAM5);
        int bb = (g_core.e[f2::BB].pos == f2::R_CAM5);
        int t = (g_random_image == 3) ? 514 : 39;
        /* 442 es la imagen del Main Hall con Toy Chica (CAM 07), NO la del ducto: la del ducto es la anim 52
         * de 'Active 16'. Su id sale de tools/fnaf2_anims.py -> include/anim_map_generated.h */
#ifdef F2_TEX_CAM5_TOY_CHICA
        if (nc && !ob) t = F2_TEX_CAM5_TOY_CHICA;
#endif
        (void)nc;
        if (ob) t = 198;
        if (bb) t = 379;
        return t; }
    case 5: { /* CAM 06 Right Air Vent */
        if (!lit) return 32;
        int nb = (g_core.e[f2::NB].pos == f2::R_CAM6);
        int oc = (g_core.e[f2::OC].pos == f2::R_CAM6);
        int mg = (g_core.e[f2::NX].pos == f2::R_CAM6);
        int t = 33;
        if (nb && !oc) t = 182;
        if (oc) t = 206;
        if (mg) t = 222;
        return t; }
    case 6: { /* CAM 07 Main Hall */
        int nc = cam_has_anim(6, ANIM_TOY_CHICA), ob = cam_has_anim(6, ANIM_WITHERED_BONNIE);
        int of = cam_has_anim(6, ANIM_WITHERED_FREDDY);
        if (!lit) return (nc && !ob) ? 438 : 51;
        int t = 58;
        if (nc && !ob) t = 442;
        if (ob) t = 194;
        if (of && !nc) t = 212;
        return t; }
    case 7: { /* CAM 08 Parts/Service */
        if (!lit) return 37;
        int ob = cam_has_anim(7, ANIM_WITHERED_BONNIE), oc = cam_has_anim(7, ANIM_WITHERED_CHICA);
        int of = cam_has_anim(7, ANIM_WITHERED_FREDDY), ox = cam_has_anim(7, ANIM_WITHERED_FOXY);
        if (!of && !ox) return (g_random_image > 100) ? 202 : 269;
        if (!of && ox) return 208;
        return ob ? 18 : (oc ? 200 : 201); }
    case 8: { /* CAM 09 Show Stage */
        int f = cam_has_anim(8, ANIM_TOY_FREDDY), b = cam_has_anim(8, ANIM_TOY_BONNIE), c = cam_has_anim(8, ANIM_TOY_CHICA);
        if (b && c) return lit ? 118 : 117;
        if (c)      return lit ? 177 : 176;
        if (f)      return lit ? 179 : 178;
        if (b)      return lit ? 118 : 117;
        return 496; }
    case 9: { /* CAM 10 Game Area */
        int bb = cam_has_anim(9, ANIM_BALLOON_BOY), tf = cam_has_anim(9, ANIM_TOY_FREDDY);
        if (!lit) return bb ? 41 : 320;
        if (!tf) return bb ? 50 : 323;
        return bb ? 503 : 505; }
    case 10: { /* CAM 11 Prize Corner (g93-98: según etapa v18 del Puppet) */
        if (!lit) return 76;
        if (g_core.e[f2::SP].pos != f2::R_CAM11 || g_core.e[f2::SP].v18 >= 3)
            return (g_random_image > 100) ? 72 : 378;
        if (g_core.e[f2::SP].v18 == 1) return 69;
        if (g_core.e[f2::SP].v18 == 2) return 71;
        return 40; }
    case 11: /* CAM 12 Kid's Cove */
    default:
        if (!lit) return 77;
        return cam_has_anim(11, ANIM_MANGLE) ? 81 : 75;
    }
    #undef AT
}

/* Dibuja una textura del manifest cargándola si hace falta. La HAL libera por LRU lo
 * que no se usó en 2 frames y gs_draw_sprite NO dibuja texturas descargadas, así que
 * todo lo que no se dibuja cada frame (ventilador, botones, barras...) debe pasar por aquí. */
static void draw_tex(int id, float x, float y, float w, float h,
                     unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    if (!IS_VALID_TEX(id)) return;
    ps2_texture_load(id, ASSET_PATH(id), ASSET_PSM(id));
    gs_draw_sprite(id, x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, r, g, b, a);
}

/* Igual, para texturas fuera del manifest (máscara animada, botones *_on). */
static void draw_tex_file(int id, const char *path, float x, float y, float w, float h,
                          unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    ps2_texture_load(id, path, TEX_PSM_PAL8);
    gs_draw_sprite(id, x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, r, g, b, a);
}

/* '12:00 AM  Nth Night': 1st=427, 2nd=428, 3rd=429, 4th=434, 5th=435, 6th=424, 7th/Custom=423 */
static int night_intro_tex(int night, int *w, int *h)
{
    *w = 235; *h = 116;
    switch (night) {
    case 1:  *w = 256; *h = 128; return 427;
    case 2:  return 428;
    case 3:  return 429;
    case 4:  *w = 234; return 434;
    case 5:  return 435;
    case 6:  return 424;
    default: return 423;
    }
}

/* Alpha con fundido de entrada/salida (fade_frames) */
static unsigned char fade_alpha(int elapsed, int remaining, int fade_frames)
{
    int a = 255;
    if (elapsed < fade_frames)   a = (elapsed * 255) / fade_frames;
    if (remaining < fade_frames) { int b = (remaining * 255) / fade_frames; if (b < a) a = b; }
    if (a < 0) a = 0;
    return (unsigned char)a;
}

static void render_night_intro(void)
{
    if (g_intro_timer > INTRO_NIGHT_FRAMES) {
        /* 1) Periódico (colores normales, sin tinte) */
        int elapsed   = INTRO_TOTAL_FRAMES - g_intro_timer;
        int remaining = g_intro_timer - INTRO_NIGHT_FRAMES;
        draw_tex(ASSET_ID_NEWSPAPER, 0, 0, 640, 448, 255, 255, 255,
                 fade_alpha(elapsed, remaining, 20));
    } else {
        /* 2) 12:00 AM + número de noche (1st, 2nd, 3rd... según g_game.night) */
        int w, h;
        int night = g_game.custom_night ? 7 : g_game.night;
        int id = night_intro_tex(night, &w, &h);
        int elapsed   = INTRO_NIGHT_FRAMES - g_intro_timer;
        int remaining = g_intro_timer;
        draw_tex(id, (float)((640 - w) / 2), (float)((448 - h) / 2), (float)w, (float)h,
                 255, 255, 255, fade_alpha(elapsed, remaining, 25));
        /* Relojito oficial de carga en la esquina inferior derecha mientras precarga la noche */
        unsigned char clk_a = ((g_anim_frame_tick / 12) % 2 == 0) ? 235 : 110;
        draw_tex_file(965, "host:assets_ps2/gfx/load_clock.gs2", 578.0f, 386.0f, 36.0f, 36.0f,
                      255, 255, 255, clk_a);
    }
}

void game_render(void)
{
    /* Intro de cada noche: periódico -> 12:00 AM Nth Night */
    if (g_intro_timer > 0) {
        render_night_intro();
        return;
    }

    /* Fondo según estado */
    if (g_game.state == STATE_MENU || g_game.state == STATE_6AM ||
        g_game.state == STATE_GAME_OVER) {
        if (ASSET_ID_BG_MENU >= 0)
            gs_draw_sprite(ASSET_ID_BG_MENU, 0, 0, 640, 448,
                           0.0f, 0.0f, 1.0f, 1.0f,
                           255, 255, 255, 255);
    } else {
        if (g_game.office.cam_open) {
            int cam_tex = game_select_camera_texture(g_game.office.cam_id);
            int lit = (g_game.office.flashlight_on && g_game.office.flashlight_battery > 0 && !g_game.power_cut);
            unsigned char tint = (!lit && (g_game.office.cam_id % 12) <= 5) ? 65 : 255;
            float cu0 = ((g_game.office.cam_id % 12) == 5 && cam_tex == 37) ? 1.0f : 0.0f;
            float cu1 = ((g_game.office.cam_id % 12) == 5 && cam_tex == 37) ? 0.0f : 1.0f;
            if (IS_VALID_TEX(cam_tex)) {
                ps2_texture_load(cam_tex, ASSET_PATH(cam_tex), ASSET_PSM(cam_tex));
                /* Paneo automático de FNaF 2 en cámaras anchas (orig_w > 1024, más tex_442 de Main Hall) */
                float cw = 640.0f, cx = 0.0f;
                if (g_asset_manifest[cam_tex].orig_w > 1024 || cam_tex == 442) {
                    int cycle = g_anim_frame_tick % 480;
                    float t = (cycle < 180) ? (float)cycle / 180.0f
                            : (cycle < 240) ? 1.0f
                            : (cycle < 420) ? 1.0f - (float)(cycle - 240) / 180.0f
                            : 0.0f;
                    cw = 920.0f;
                    cx = -280.0f * t;
                }
                gs_draw_sprite(cam_tex, cx, 0, cw, 448,
                               cu0, 0.0f, cu1, 1.0f,
                               tint, tint, tint, 255);
            }
            /* Punto rojo REC oficial (676.png -> rec_dot.gs2) parpadeante arriba a la izquierda en cámaras */
            if ((g_anim_frame_tick / 30) % 2 == 0) {
                draw_tex_file(964, "host:assets_ps2/gfx/rec_dot.gs2", 34.0f, 74.0f, 26.0f, 26.0f,
                              255, 255, 255, 255);
            }
            /* Estática mínima normal (alpha 15); fuerte solo al cambiar cámara o moverse un animatrónico */
            static const int cam_static[6] = {
                ASSET_ID_STATIC_0, ASSET_ID_STATIC_1, ASSET_ID_STATIC_2,
                ASSET_ID_STATIC_3, ASSET_ID_STATIC_4, ASSET_ID_STATIC_5
            };
            unsigned char st_alpha = (g_cam_blip_timer > 0 || (g_core_ready && g_core.static_frames > 0)) ? 185 : 15;
            draw_tex(cam_static[(g_anim_frame_tick / 3) % 6],
                     0, 0, 640, 448, 255, 255, 255, st_alpha);
            draw_tex(ASSET_ID_CAM_MAP, 396, 256, 224, 168, 255, 255, 255, 255);
            /* Indicador de cámara activa en el mapa (CAM 01..12, posiciones exactas FNaF 2) */
            static const int cam_dot_xy[12][2] = {
                {430, 364}, /* CAM 01 Party Room 1 */
                {494, 364}, /* CAM 02 Party Room 2 */
                {430, 334}, /* CAM 03 Party Room 3 */
                {494, 334}, /* CAM 04 Party Room 4 */
                {434, 402}, /* CAM 05 Left Air Vent */
                {490, 402}, /* CAM 06 Right Air Vent */
                {506, 308}, /* CAM 07 Main Hall */
                {431, 302}, /* CAM 08 Parts/Service */
                {580, 290}, /* CAM 09 Show Stage */
                {548, 342}, /* CAM 10 Game Area */
                {598, 322}, /* CAM 11 Prize Corner */
                {590, 362}  /* CAM 12 Kid's Cove */
            };
            int cur = g_game.office.cam_id % 12;
            {
                int ci;
                ps2_texture_load(16, ASSET_PATH(16), ASSET_PSM(16));
                ps2_texture_load(17, ASSET_PATH(17), ASSET_PSM(17));
                for (ci = 0; ci < 12; ci++) {
                    float bx = (float)cam_dot_xy[ci][0] - 17.0f;
                    float by = (float)cam_dot_xy[ci][1] - 11.0f;
                    draw_tex((ci == cur) ? 17 : 16, bx, by, 35, 23, 255, 255, 255, 255);
                    draw_tex(19 + ci, bx + 4.0f, by + 4.0f, 19, 15, 255, 255, 255, 255);
                }
            }
            static const int cam_name_tex[12] = {
                46, 47, 48, 49, 52, 53, 54, 55, 56, 57, 60, 61
            };
#if F2_SHOW_CONTROL_HINTS
            gs_print(396, 192, lit ? "LIGHT [O] ON" : "LIGHT [O]");
            gs_print(396, 212, "CAM %02d [L1]", g_game.office.cam_id + 1);
#endif
            draw_tex(cam_name_tex[g_game.office.cam_id % 12], 396, 232, 210, 20, 255, 255, 255, 255);
            /* Medidor circular oficial de la caja de música (tex_500 / tex_516..536) + botón WIND UP (CAM 11) */
            if (g_game.office.cam_id == 10) {
                int mb_tex = 500;
                if (g_game.office.music_box_wound > 0) {
                    int idx = (g_game.office.music_box_wound * 20) / 100;
                    if (idx > 20) idx = 20;
                    mb_tex = 516 + idx;
                }
                draw_tex(mb_tex, 144, 336, 44, 44, 255, 255, 255, 255);
                draw_tex(g_in.wind ? 273 : 251, 198, 326, 156, 65, 255, 255, 255, 255);
                draw_tex(470, 205, 334, 142, 37, 255, 255, 255, 255);
                draw_tex(484, 200, 374, 150, 14, 255, 255, 255, 255);
                gs_draw_ps2_icon(PS2_ICON_CROSS, 368.0f, 358.0f, 11.0f);
            }
            if (g_cam_blip_timer > 0)
                gs_draw_rect(0, 0, 640, 448, 255, 255, 255, (unsigned char)(g_cam_blip_timer * 20));
        } else {
            /* Seleccionar fondo de oficina según luz activa (pasillo, vent izq, vent der u oscura) */
            int office_tex = ASSET_ID_BG_OFFICE_DARK;
            if (!g_game.power_cut) {
                if (g_game.anims[ANIM_WITHERED_BONNIE].active &&
                    (g_game.anims[ANIM_WITHERED_BONNIE].state == AI_OFFICE_LEFT ||
                     g_game.anims[ANIM_WITHERED_BONNIE].state == AI_OFFICE_RIGHT)) {
                    office_tex = 199; /* Withered Bonnie en oficina */
                } else if (g_game.anims[ANIM_WITHERED_CHICA].active &&
                           (g_game.anims[ANIM_WITHERED_CHICA].state == AI_OFFICE_LEFT ||
                            g_game.anims[ANIM_WITHERED_CHICA].state == AI_OFFICE_RIGHT)) {
                    office_tex = 207; /* Withered Chica en oficina */
                } else if (g_game.office.vent_light_left) {
                    if (g_core.e[f2::BB].pos == f2::R_OFFICE)
                        office_tex = ASSET_ID_BG_OFFICE_BB;
                    else if (g_core.e[f2::NC].pos == f2::R_OFFICE)
                        office_tex = ASSET_ID_BG_OFFICE_TCHICA;
                    else
                        office_tex = ASSET_ID_BG_OFFICE_VENT_L;
                } else if (g_game.office.vent_light_right) {
                    if (g_core.e[f2::NX].pos == f2::R_OFFICE)
                        office_tex = ASSET_ID_BG_OFFICE_MANGLE;
                    else if (g_core.e[f2::NB].pos == f2::R_OFFICE)
                        office_tex = ASSET_ID_BG_OFFICE_TBONNIE;
                    else
                        office_tex = ASSET_ID_BG_OFFICE_VENT_R;
                } else if (g_game.office.flashlight_on && g_game.office.flashlight_battery > 0) {
                    /* Pasillo iluminado: reglas reales (el último grupo coincidente gana) */
                    #define HALL(t) (g_game.anims[t].active && g_game.anims[t].state == AI_HALLWAY)
                    office_tex = ASSET_ID_BG_OFFICE;                 /* 123 officelit */
                    if (HALL(ANIM_MANGLE))          office_tex = 188; /* foxyinhall */
                    if (HALL(ANIM_WITHERED_FOXY))   office_tex = 214; /* foxyoffice */
                    if (HALL(ANIM_MANGLE) && HALL(ANIM_WITHERED_FOXY)) office_tex = 600;
                    if (HALL(ANIM_TOY_CHICA))       office_tex = 183; /* officechicafar */
                    if (HALL(ANIM_TOY_FREDDY))      office_tex = 192; /* officefreddy1 */
                    if (HALL(ANIM_WITHERED_BONNIE)) office_tex = 196; /* officehalbonnie */
                    if (HALL(ANIM_WITHERED_BONNIE) && HALL(ANIM_WITHERED_FOXY)) office_tex = 590;
                    if (HALL(ANIM_TOY_FREDDY) && g_game.anims[ANIM_TOY_FREDDY].aggression > 50) office_tex = 193;
                    if (HALL(ANIM_WITHERED_FREDDY)) office_tex = 211; /* officeoldfreddy1 */
                    #undef HALL
                }
            }

            if (IS_VALID_TEX(office_tex)) {
                extern int g_office_pan_x;
                const float pan = (float)g_office_pan_x;
                draw_tex(office_tex, pan, 0, 920, 448, 255, 255, 255, 255);

                /* Botones LIGHT de las ventilaciones (128x128 con alpha, sin deformar) */
                {
                    /* Posición medida sobre la textura del fondo (1024x512 -> 920x448): el ducto izquierdo está en
                     * x 35..235 y el derecho en x 895..1010 (coords de textura), con la pared libre justo
                     * encima (y 250..320). El gráfico (128x128, dibujado a 74x74) queda pegado a la pared,
                     * centrado sobre cada ducto. */
                    const float bl_x = pan + 58.0f, br_x = pan + 810.0f, b_y = 215.0f;
                    if (g_game.office.vent_light_left)
                        draw_tex_file(951, "host:assets_ps2/gfx/tex_90_on.gs2", bl_x, b_y, 52, 74, 255, 255, 255, 255);
                    else
                        draw_tex(ASSET_ID_BTN_LIGHT_LEFT, bl_x, b_y, 52, 74, 255, 255, 255, 255);
                    if (g_game.office.vent_light_right)
                        draw_tex_file(952, "host:assets_ps2/gfx/tex_98_on.gs2", br_x, b_y, 52, 74, 255, 255, 255, 255);
                    else
                        draw_tex(ASSET_ID_BTN_LIGHT_RIGHT, br_x, b_y, 52, 74, 255, 255, 255, 255);
#if F2_SHOW_CONTROL_HINTS
                    gs_print((int)bl_x + 10, (int)b_y + 76, "[L2]");
                    gs_print((int)br_x + 10, (int)b_y + 76, "[R2]");
#endif
                }

                /* Escritorio con ventilador girando (3 frames con alpha; tex_290 es una
                 * variante opaca y tapaba la oficina, ya no se usa) */
                static const int fan_ids[3] = { ASSET_ID_FAN_0, ASSET_ID_FAN_1, ASSET_ID_FAN_2 };
                draw_tex(fan_ids[(g_anim_frame_tick / 2) % 3],
                         pan + 220.0f, 195.0f, 480.0f, 253.0f, 255, 255, 255, 255);

                /* Easter eggs raros: JJ bajo el escritorio y Shadow Bonnie (RWQFSFASXC) */
                if (g_ee_jj) {
                    draw_tex(221, pan + 310.0f, 350.0f, 90.0f, 95.0f, 180, 120, 255, 235);
                }
                if (g_ee_shadow_bonnie > 0) {
                    draw_tex(187, pan + 95.0f, 145.0f, 170.0f, 235.0f, 12, 12, 16, 230);
                }

                /* Balloon Boy / Golden Freddy dentro de la oficina (izquierda) */
                if (g_bb_in_office) {
                    draw_tex(221, pan + 150.0f, 150.0f, 220.0f, 250.0f, 255, 255, 255, 255);
                }
                if (g_game.anims[ANIM_GOLDEN_FREDDY].active &&
                    g_game.anims[ANIM_GOLDEN_FREDDY].state == AI_OFFICE_LEFT) {
                    draw_tex(ASSET_ID_JUMP_GOLDEN_FREDDY, pan + 100.0f, 145.0f, 240.0f, 240.0f, 255, 255, 255, 220);
                }
                if (g_core_ready && g_core.viewing == 0 && g_core.lit && g_core.battery > 0 &&
                    g_core.gold_v1 == 1 && g_core.hall_movement == 0 && office_tex == ASSET_ID_BG_OFFICE) {
                    draw_tex(ASSET_ID_JUMP_GOLDEN_FREDDY, pan + 388.0f, 142.0f, 144.0f, 144.0f, 210, 210, 210, 215);
                }

                /* Toy Freddy / Withered Freddy dentro de la oficina (anclados al centro de la oficina) */
                if (g_game.anims[ANIM_TOY_FREDDY].active &&
                    (g_game.anims[ANIM_TOY_FREDDY].state == AI_OFFICE_LEFT ||
                     g_game.anims[ANIM_TOY_FREDDY].state == AI_OFFICE_RIGHT)) {
                    draw_tex(504, pan + 335.0f, 35.0f, 250.0f, 360.0f, 255, 255, 255, 255);
                }
                if (g_game.anims[ANIM_WITHERED_FREDDY].active &&
                    (g_game.anims[ANIM_WITHERED_FREDDY].state == AI_OFFICE_LEFT ||
                     g_game.anims[ANIM_WITHERED_FREDDY].state == AI_OFFICE_RIGHT)) {
                    draw_tex(615, pan + 310.0f, 20.0f, 300.0f, 380.0f, 255, 255, 255, 255);
                }

                /* Toy Bonnie deslizándose de derecha a izquierda frente a la máscara */
                if (g_tb_slide_timer > 0) {
                    int elapsed = F2_UNKNOWN_TB_SLIDE - g_tb_slide_timer;
                    float tbx = 165.0f;
                    if (elapsed < 85)
                        tbx = 640.0f - ((float)elapsed / 85.0f) * (640.0f - 165.0f);
                    else if (elapsed > 215)
                        tbx = 165.0f - ((float)(elapsed - 215) / 85.0f) * (165.0f + 330.0f);
                    else
                        tbx = 165.0f + sinf((float)elapsed * 0.25f) * 6.0f;
                    draw_tex(187, tbx, 20.0f, 310.0f, 415.0f, 255, 255, 255, 255);
                }

                /* Barras inferiores: máscara (izq) / monitor (der) */
                /* Barras como en el PC: máscara (rosada, izq.) y monitor (blanca, der.) */
                gs_draw_rect(8, 412, 300, 24, 0, 0, 0, 90);
                draw_tex(ASSET_ID_BTN_MASK, 8, 412, 300, 24, 255, 150, 170, 235);
                gs_draw_ps2_icon(PS2_ICON_SQUARE, 22.0f, 424.0f, 9.0f);
#if F2_SHOW_CONTROL_HINTS
                gs_print(14, 414, "[SQ]");
#endif
                gs_draw_rect(312, 412, 300, 24, 0, 0, 0, 90);
                draw_tex(ASSET_ID_BTN_MASK, 312, 412, 300, 24, 255, 255, 255, 235);
#if F2_SHOW_CONTROL_HINTS
                gs_print(318, 414, "[R1]");
#endif
            }

            /* 'blackout' (g378-385): parpadeo de la oficina mientras estas 'in danger' */
            {
                int blackout_on = (g_tb_slide_timer > 0) || (g_core_ready && g_core.in_danger > 0 && g_core.blackout_visible);
                if (blackout_on) {
                    int p = g_anim_frame_tick % 17;
                    int flick = (p == 0 || p == 1 || p == 5 || p == 11 || p == 12) ? 210 : 25;
                    if (g_core_ready && g_core.blackout_v0 >= 200) flick = 235;
                    gs_draw_rect(0, 0, 640, 448, 0, 0, 0, (unsigned char)flick);
                }
            }
        }
    }

    /* Animacion real del monitor al subir/bajar ('flip animation' g146-150 / 'flip down' g147-152) */
    if (g_core_ready && (g_core.flip_up_anim > 0 || g_core.flip_down_anim > 0) &&
        (g_game.state == STATE_NIGHT || g_game.state == STATE_CALL)) {
        static const int cam_flip_ids[10] = { 97, 116, 99, 103, 104, 105, 106, 110, 112, 113 };
        float p = (g_core.flip_up_anim > 0)
                ? 1.0f - (float)g_core.flip_up_anim / (float)F2_UNKNOWN_FLIP_UP
                : (float)g_core.flip_down_anim / (float)F2_UNKNOWN_FLIP_DOWN;
        int idx = (int)(p * 10.0f);
        if (idx < 0) idx = 0;
        if (idx > 9) idx = 9;
        draw_tex(cam_flip_ids[idx], 0, 0, 640, 448, 255, 255, 255, 255);
    }

    /* Aviso de caja de musica baja ('danger 1' en oficina / 'danger 2' en camaras, g506-513):
     * solo mientras el Puppet sigue en CAM 11; anim 0 cuando la musica <= 400/2000 (20 %), anim 12 cuando <= 200 (10 %). */
    if ((g_game.state == STATE_NIGHT || g_game.state == STATE_CALL) && g_core_ready &&
        g_core.e[f2::SP].pos == f2::R_CAM11 && g_core.music <= 400) {
        int urgent = (g_core.music <= 200);
        int period = urgent ? 6 : 14;
        if ((g_anim_frame_tick / period) % 2 == 0) {
#ifdef F2_TEX_MUSIC_WARNING
            float wx = g_game.office.cam_open ? 542.0f : 574.0f;
            float wy = g_game.office.cam_open ? 342.0f : 366.0f;
            float ww = g_game.office.cam_open ? 38.0f  : 44.0f;
            float wh = g_game.office.cam_open ? 33.0f  : 38.0f;
            draw_tex(urgent ? F2_TEX_MUSIC_WARNING_URGENT : F2_TEX_MUSIC_WARNING, wx, wy, ww, wh, 255, 255, 255, 255);
#else
            /* sprite real pendiente de extraer (objetos 'danger 1' / 'danger 2'): triangulo de aviso provisional */
            unsigned char r = urgent ? 235 : 255, g = urgent ? 40 : 200;
            for (int row = 0; row < 30; row++)
                gs_draw_rect(590.0f - row * 0.6f, 352.0f + row, 1.0f + row * 1.2f, 1.0f, r, g, 20, 235);
            gs_print(586, 372, "!");
#endif
        }
    }

    /* Máscara real de Freddy (frames mask_down / puesta oversized con respiración / mask_up) */
    if (g_mask_anim_state == 1) {
        char mpath[64];
        int mf = g_mask_anim_frame % 9;
        snprintf(mpath, sizeof(mpath), "host:assets_ps2/gfx/mask_down_%d.gs2", mf);
        draw_tex_file(930 + mf, mpath, 0, 0, 640, 448, 255, 255, 255, 255);
    } else if (g_mask_anim_state == 3) {
        char mpath[64];
        int mf = g_mask_anim_frame % 11;
        snprintf(mpath, sizeof(mpath), "host:assets_ps2/gfx/mask_up_%d.gs2", mf);
        draw_tex_file(940 + mf, mpath, 0, 0, 640, 448, 255, 255, 255, 255);
    } else if (g_mask_anim_state == 2 && ASSET_ID_SPRITE_FREDDY_MASK >= 0) {
        float bob_y = sinf((float)g_anim_frame_tick * 0.08f) * 5.0f;
        float sway_x = cosf((float)g_anim_frame_tick * 0.05f) * 8.0f;
        draw_tex(ASSET_ID_SPRITE_FREDDY_MASK, -24.0f + sway_x, -20.0f + bob_y, 688, 492,
                 255, 255, 255, 255);
    }

    /* HUD de Noche, Hora y Batería de Linterna */
    if (g_game.state == STATE_NIGHT || g_game.state == STATE_CALL) {
        int hour = g_game.time_seconds / 70; /* frame_03 grupos 483-485: 70 s/hora */
        int disp_hour = (hour == 0) ? 12 : hour;
        gs_print(510, 18, "%d AM", disp_hour);
        draw_tex(120, 506, 40, 74, 18, 255, 255, 255, 255);
        gs_print(586, 40, "%d", g_game.night);

        /* Linterna: etiqueta oficial (tex_680) + icono de batería real (tex_132/141/142/144/145) */
        draw_tex(680, 24, 18, 86, 12, 255, 255, 255, 255);
        {
            int bat = g_game.office.flashlight_battery;
            int bat_tex = (bat > 75) ? 132 : (bat > 50) ? 141 : (bat > 25) ? 142 : (bat > 0) ? 144 : 145;
            int show_bat = !(g_core_ready && g_core.battery > 0 && g_core.battery <= 500 &&
                             ((g_anim_frame_tick / 12) % 2 == 1));
            if (show_bat)
                draw_tex(bat_tex, 24, 32, 74, 36, 255, 255, 255, 255);
            gs_draw_ps2_icon(PS2_ICON_CIRCLE, 112.0f, 50.0f, 9.5f);
        }
        if (g_game.phone.active) {
            int elapsed_f = g_call_frames[g_game.night] - g_game.phone.timer;
            if (elapsed_f < 1620) { /* g602: visible ~27 s (hasta 29000 ms); layout_frame_03: (145,33) junto a batería */
                draw_tex(191, 138, 33, 121, 31, 255, 255, 255, 255);
                gs_draw_ps2_icon(PS2_ICON_TRIANGLE, 274.0f, 48.0f, 11.0f);
            }
            const char *sub = phone_subtitle_for(g_game.night, elapsed_f / 60);
            if (sub) {
                char l1[64], l2[64];
                int slen = (int)strlen(sub);
                l1[0] = '\0'; l2[0] = '\0';
                if (slen <= 46) {
                    snprintf(l1, sizeof(l1), "%s", sub);
                } else {
                    int split = 46;
                    while (split > 16 && sub[split] != ' ') split--;
                    if (sub[split] != ' ') split = 46;
                    int n1 = (split < 63) ? split : 63;
                    memcpy(l1, sub, (size_t)n1);
                    l1[n1] = '\0';
                    const char *rest = sub + split + (sub[split] == ' ' ? 1 : 0);
                    snprintf(l2, sizeof(l2), "%s", rest);
                }
                int two = (l2[0] != '\0');
                float box_y = two ? 372.0f : 390.0f;
                float box_h = two ? 42.0f  : 24.0f;
                gs_draw_rect(16, box_y, 608, box_h, 0, 0, 0, 195);
                int x1 = 320 - ((int)strlen(l1) * 11) / 2;
                if (x1 < 22) x1 = 22;
                gs_print_scaled(x1, (int)box_y + 3, 0.45f, "%s", l1);
                if (two) {
                    int x2 = 320 - ((int)strlen(l2) * 11) / 2;
                    if (x2 < 22) x2 = 22;
                    gs_print_scaled(x2, (int)box_y + 21, 0.45f, "%s", l2);
                }
            }
        }
    }

    /* Puertas cerradas */
    int sprite_anim = ASSET_ID_SPRITE_ANIMATRONIC;
    if (!g_game.office.door_left_open && sprite_anim >= 0)
        gs_draw_sprite(sprite_anim, 0, 150, 64, 64,
                       0.0f, 0.0f, 1.0f, 1.0f,
                       100, 100, 100, 200);
    if (!g_game.office.door_right_open && sprite_anim >= 0)
        gs_draw_sprite(sprite_anim, 576, 150, 64, 64,
                       0.0f, 0.0f, 1.0f, 1.0f,
                       100, 100, 100, 200);

    engine_render_objects();

    /* Jumpscare animado frame a frame (carga bajo demanda con draw_tex_file para no perder frames por LRU) */
    if (g_game.jumpscare_active) {
        int i;
        for (i = 0; i < NUM_ANIMATRONICS; i++) {
            animatronic_t *a = &g_game.anims[i];
            if (a->state == AI_JUMPSCARE && a->jump_texture_id >= 0) {
                float sx = (float)((g_anim_frame_tick % 3) - 1) * 6.0f;
                float sy = (float)(((g_anim_frame_tick / 2) % 3) - 1) * 4.0f;
                if (g_jump_frame_count > 0) {
                    int f = g_jump_elapsed / 3;
                    if (f >= g_jump_frame_count) {
                        int tail = (g_jump_frame_count >= 3) ? 3 : g_jump_frame_count;
                        f = (g_jump_frame_count - tail) + ((f - g_jump_frame_count) % tail);
                    }
                    char jpath[96];
                    snprintf(jpath, sizeof(jpath), "host:assets_ps2/gfx/jump_%d_%d.gs2", i, f);
                    draw_tex_file(900 + f, jpath, sx - 8.0f, sy - 6.0f, 656, 460, 255, 255, 255, 255);
                } else {
                    draw_tex(a->jump_texture_id, sx - 8.0f, sy - 6.0f, 656, 460, 255, 255, 255, 255);
                }
            }
        }
    }
    if (g_finish_fade > 0) {
        int fade = (g_finish_fade * 255) / 45;
        if (fade > 255) fade = 255;
        gs_draw_rect(0, 0, 640, 448, 0, 0, 0, (unsigned char)fade);
    }
}

void game_preload_essential_textures(void)
{
    /* Precarga + fijado (pin) en EE RAM (~5.2 MB): menú, oficina, máscara, flip de monitor y HUD.
       Al estar fijadas, el caché LRU de 15 MB nunca las expulsa al cambiar de cámara. */
    static const int ids[] = {
        /* Menú principal (fondo + 3 glitches + logo + opciones + cursor + estrella) */
        ASSET_ID_BG_MENU, ASSET_ID_MENU_GLITCH_1, ASSET_ID_MENU_GLITCH_2, ASSET_ID_MENU_GLITCH_3,
        ASSET_ID_MENU_LOGO, ASSET_ID_MENU_NEW_GAME, ASSET_ID_MENU_CONTINUE, ASSET_ID_MENU_CUSTOM,
        ASSET_ID_MENU_CURSOR, 584,
        /* Oficina: oscura, linterna, ventilaciones, animatrónicos en ductos/deslizamiento */
        ASSET_ID_BG_OFFICE_DARK, ASSET_ID_BG_OFFICE, ASSET_ID_BG_OFFICE_VENT_L, ASSET_ID_BG_OFFICE_VENT_R,
        ASSET_ID_BG_OFFICE_BB, ASSET_ID_BG_OFFICE_TCHICA,
        ASSET_ID_BG_OFFICE_TBONNIE, ASSET_ID_BG_OFFICE_MANGLE, 187,
        ASSET_ID_BTN_LIGHT_LEFT, ASSET_ID_BTN_LIGHT_RIGHT,
        ASSET_ID_FAN_0, ASSET_ID_FAN_1, ASSET_ID_FAN_2,
        ASSET_ID_BTN_MASK, ASSET_ID_BTN_CAM, ASSET_ID_SPRITE_FREDDY_MASK,
        /* Flip del monitor (10 frames usados en cam_flip_ids) */
        97, 116, 99, 103, 104, 105, 106, 110, 112, 113,
        /* Estática + HUD */
        ASSET_ID_STATIC_0, ASSET_ID_STATIC_1, ASSET_ID_STATIC_2,
        ASSET_ID_STATIC_3, ASSET_ID_STATIC_4, ASSET_ID_STATIC_5,
        ASSET_ID_CAM_MAP, 16, 17,
        19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
        119, 120, 132, 141, 142, 144, 145, 191,
        251, 273, 470, 484, 500, 680,
        516, 517, 518, 519, 520, 521, 522, 523, 524, 525, 526, 527, 528, 529, 530, 531, 532, 533, 534, 535, 536,
        F2_TEX_MUSIC_WARNING, F2_TEX_MUSIC_WARNING_URGENT,
    };
    for (int i = 0; i < (int)(sizeof(ids) / sizeof(ids[0])); i++) {
        int id = ids[i];
        if (IS_VALID_TEX(id) && ps2_texture_load(id, ASSET_PATH(id), ASSET_PSM(id)) == 0)
            ps2_texture_pin(id);
        if ((i & 3) == 3) audio_update();
    }
    if (ps2_texture_load(951, "host:assets_ps2/gfx/tex_90_on.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(951);
    if (ps2_texture_load(952, "host:assets_ps2/gfx/tex_98_on.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(952);
    if (ps2_texture_load(960, "host:assets_ps2/gfx/ps2_btn_tri.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(960);
    if (ps2_texture_load(961, "host:assets_ps2/gfx/ps2_btn_cir.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(961);
    if (ps2_texture_load(962, "host:assets_ps2/gfx/ps2_btn_cross.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(962);
    if (ps2_texture_load(963, "host:assets_ps2/gfx/ps2_btn_sq.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(963);
    if (ps2_texture_load(964, "host:assets_ps2/gfx/rec_dot.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(964);
    if (ps2_texture_load(965, "host:assets_ps2/gfx/load_clock.gs2", TEX_PSM_PAL8) == 0) ps2_texture_pin(965);
    for (int f = 0; f < 9; f++) {
        char mpath[96];
        snprintf(mpath, sizeof(mpath), "host:assets_ps2/gfx/mask_down_%d.gs2", f);
        if (ps2_texture_load(930 + f, mpath, TEX_PSM_PAL8) == 0) ps2_texture_pin(930 + f);
        if ((f & 3) == 3) audio_update();
    }
    for (int f = 0; f < 11; f++) {
        char mpath[96];
        snprintf(mpath, sizeof(mpath), "host:assets_ps2/gfx/mask_up_%d.gs2", f);
        if (ps2_texture_load(940 + f, mpath, TEX_PSM_PAL8) == 0) ps2_texture_pin(940 + f);
        if ((f & 3) == 3) audio_update();
    }
}

/* ========================================================================
   4 MINIJUEGOS ATARI REALES DE FNaF 2 (frame_19, frame_23, frame_24, frame_25)
   0=SAVE THEM (5x5 grid), 1=TAKE CAKE, 2=GIVE GIFTS GIVE LIFE, 3=FOXY GO! GO! GO!
   ======================================================================== */
static int   g_mg_init = 0;
static int   g_mg_type = 0;
static int   g_mg_forced_type = -1;

void game_dev_start_minigame(int type)
{
    g_intro_timer = 0;
    g_call_delay = 0;
    g_game.phone.active = 0;
    g_game.jumpscare_active = 0;
    g_mg_init = 0;
    g_mg_forced_type = (type >= 0 && type <= 3) ? type : -1;
    g_game.state = STATE_MINIGAME;
}
static int   g_mg_timer = 0;
static int   g_mg_phase = 0;
static int   g_mg_cycles = 0;
static int   g_mg_gx = 3, g_mg_gy = 2; /* SAVE THEM 5x5 grid (1..5, 1..5) */
static int   g_mg_dir = 0; /* 0=R, 1=L, 2=U, 3=D */
static int   g_mg_voice_cd = 0;
static int   g_mg_voice_idx = 0;
static float g_mg_px = 314.0f, g_mg_py = 206.0f;
static float g_mg_car_x = -120.0f;
static int   g_mg_kid_state[6];
static int   g_mg_kid_timer[6];
static int   g_mg_purple_active = 0;
static float g_mg_purple_x = 0.0f, g_mg_purple_y = 0.0f;
static int   g_mg_add_timer = 0;
static int   g_mg_pupp_spawn = 0;
static int   g_mg_gf_timer = 0;
static int   g_mg_man_timer = 0;
static int   g_mg_car_steps = 0;
static int   g_mg_start_fading = 0;
static int   g_mg_moving = 0;
static int   g_mg_kid2_frame = 0;

/* Barreras exactas de frame_19.txt (SAVE THEM) para grilla vertical 1..5, horizontal 1..5:
   bit0=UP, bit1=DOWN, bit2=LEFT, bit3=RIGHT (1 = bloqueado) */
enum { MG_UP = 1, MG_DN = 2, MG_LT = 4, MG_RT = 8 };
static unsigned char mg_savethem_barriers(int gx, int gy)
{
    if (gx == 1 && gy == 4) return MG_UP | MG_LT | MG_RT;
    if (gx == 2 && gy == 1) return MG_UP | MG_DN | MG_LT;
    if (gx == 2 && gy == 2) return MG_UP;
    if (gx == 2 && gy == 3) return MG_UP | MG_DN;
    if (gx == 2 && gy == 4) return MG_RT;
    if (gx == 3 && gy == 1) return MG_UP | MG_DN | MG_LT;
    if (gx == 3 && gy == 2) return 0;
    if (gx == 3 && gy == 3) return MG_UP | MG_DN | MG_RT;
    if (gx == 3 && gy == 4) return MG_LT;
    if (gx == 3 && gy == 5) return MG_UP | MG_DN | MG_RT;
    if (gx == 4 && gy == 1) return MG_UP | MG_DN | MG_LT;
    if (gx == 4 && gy == 2) return 0;
    if (gx == 4 && gy == 3) return MG_UP | MG_DN | MG_RT;
    if (gx == 4 && gy == 4) return MG_DN | MG_LT | MG_RT;
    if (gx == 5 && gy == 2) return MG_DN | MG_LT | MG_RT;
    return MG_UP | MG_DN | MG_LT | MG_RT;
}

static void mg_end_to_gameover(void)
{
    g_mg_init = 0;
    audio_stop_sfx(-1);
    audio_play_sfx(829, 0, 75); /* static2 */
    g_game.state = STATE_GAME_OVER;
}

static void mg_trigger_jumpscare(animatronic_id_t id)
{
    g_mg_init = 0;
    g_from_minigame = 1;
    g_game.state = STATE_NIGHT;
    game_jumpscare(id);
}

void game_minigame_update(void)
{
    if (!g_mg_init) {
        g_mg_init = 1;
        g_mg_type = (g_mg_forced_type >= 0) ? g_mg_forced_type : rng_range(0, 3);
        g_mg_forced_type = -1;
        g_mg_timer = 0;
        g_mg_phase = 0;
        g_mg_cycles = 0;
        g_mg_pupp_spawn = rng_range(0, 3);
        g_mg_gx = (g_mg_pupp_spawn == 1) ? 1 : (g_mg_pupp_spawn == 2) ? 3 : (g_mg_pupp_spawn == 3) ? 2 : 3;
        g_mg_gy = (g_mg_pupp_spawn == 1) ? 3 : (g_mg_pupp_spawn == 2) ? 4 : (g_mg_pupp_spawn == 3) ? 5 : 2;
        g_mg_dir = 0;
        g_mg_voice_cd = 30;
        g_mg_voice_idx = 0;
        g_mg_car_x = -85.0f;
        g_mg_purple_active = 0;
        g_mg_add_timer = 0;
        g_mg_gf_timer = 0;
        g_mg_man_timer = 0;
        g_mg_car_steps = 0;
        g_mg_start_fading = 0;
        g_mg_moving = 0;
        g_mg_kid2_frame = 0;
        for (int i = 0; i < 6; i++) { g_mg_kid_state[i] = 0; g_mg_kid_timer[i] = 180 + i * 75; }
        audio_stop_sfx(-1);
        if (g_mg_type == 0) { g_mg_px = 314.0f; g_mg_py = 206.0f; }
        else if (g_mg_type == 1) { g_mg_px = 333.0f; g_mg_py = 268.0f; }
        else if (g_mg_type == 2) { g_mg_px = 324.0f; g_mg_py = 269.0f; }
        else { g_mg_px = 166.0f; g_mg_py = 162.0f; }
    }

    if (pad_pressed(PAD_START)) { mg_end_to_gameover(); return; }

    g_mg_timer++;
    float spd = 3.0f;
    if (g_mg_type == 1) {
        spd = 3.0f * (10.0f / (10.0f + (float)g_mg_add_timer));
    } else if (g_mg_type == 2) {
        spd = 3.0f * (10.0f / (10.0f + (float)g_mg_add_timer));
    } else if (g_mg_type == 3) {
        spd = (g_mg_cycles == 2 && g_mg_px > 320.0f) ? 1.68f : 4.2f;
    }
    float dx_in = 0.0f, dy_in = 0.0f;
    if (pad_held(PAD_LEFT)  || pad_stick_lx() < -0.35f) { dx_in = -spd; g_mg_dir = 1; }
    if (pad_held(PAD_RIGHT) || pad_stick_lx() >  0.35f) { dx_in =  spd; g_mg_dir = 0; }
    if (pad_held(PAD_UP)    || pad_stick_ly() < -0.35f) { dy_in = -spd; g_mg_dir = 2; }
    if (pad_held(PAD_DOWN)  || pad_stick_ly() >  0.35f) { dy_in =  spd; g_mg_dir = 3; }
    g_mg_moving = (dx_in != 0.0f || dy_in != 0.0f);
    float nx = g_mg_px + dx_in, ny = g_mg_py + dy_in;

    /* Voz robótica Atari por letras (S-A-V-E-T-H-E-M / S-A-V-E-H-I-M) */
    if ((g_mg_type == 0 || g_mg_type == 1) && --g_mg_voice_cd <= 0) {
        static const int sv_them[8] = { 810, 812, 820, 813, 816, 818, 813, 819 }; /* S A V E T H E M */
        static const int sv_him[7]  = { 810, 812, 820, 813, 818, 814, 819 };      /* S A V E H I M */
        int sid = (g_mg_type == 0) ? sv_them[g_mg_voice_idx % 8] : sv_him[g_mg_voice_idx % 7];
        audio_play_sfx(sid, 0, 75);
        g_mg_voice_idx++;
        g_mg_voice_cd = 65;
    }

    if (g_mg_type == 0) {
        /* SAVE THEM (frame_19, 1024x768 -> 640x448): grilla 5x5 con barreras exactas */
        unsigned char bar = mg_savethem_barriers(g_mg_gx, g_mg_gy);
        if (nx < 64.0f) {
            if (!(bar & MG_LT) && g_mg_gx > 1) { g_mg_gx--; g_mg_px = 540.0f; }
            else g_mg_px = 64.0f;
        } else if (nx > 560.0f) {
            if (!(bar & MG_RT) && g_mg_gx < 5) { g_mg_gx++; g_mg_px = 84.0f; }
            else g_mg_px = 560.0f;
        } else {
            g_mg_px = nx;
        }
        if (ny < 54.0f) {
            if (!(bar & MG_UP) && g_mg_gy > 1) { g_mg_gy--; g_mg_py = 368.0f; }
            else g_mg_py = 54.0f;
        } else if (ny > 388.0f) {
            if (!(bar & MG_DN) && g_mg_gy < 5) { g_mg_gy++; g_mg_py = 74.0f; }
            else g_mg_py = 388.0f;
        } else {
            g_mg_py = ny;
        }
        /* Golden Freddy ("gf"): desaparece tras 30 frames al tocarlo (grupos 70-75) */
        if (g_mg_gf_timer > 0 && g_mg_gf_timer <= 30) g_mg_gf_timer++;
        if (g_mg_gx == 3 && g_mg_gy == 4 && g_mg_gf_timer == 0) {
            float gdx = g_mg_px - 320.0f, gdy = g_mg_py - 220.0f;
            if (gdx * gdx + gdy * gdy < 1500.0f) g_mg_gf_timer = 1;
        }
        /* Purple Guy ("man", grupos 104-106): avanza -20px (-12.5ps2) cada 100ms (6f) */
        if ((g_mg_gx == 3 && g_mg_gy >= 3) || (g_mg_gx == 4 && g_mg_gy == 3)) {
            if (!g_mg_purple_active) { g_mg_purple_active = 1; g_mg_purple_x = 490.0f; g_mg_purple_y = 290.0f; }
        }
        if (g_mg_purple_active) {
            if (g_mg_timer % 6 == 0) g_mg_purple_x -= 12.5f;
            float dx = g_mg_px - g_mg_purple_x, dy = g_mg_py - g_mg_purple_y;
            if (dx * dx + dy * dy < 1500.0f) { mg_end_to_gameover(); return; }
        }
        /* Cada 30s (1800f), random(3)==1 termina el minijuego (grupo 107) */
        if (g_mg_timer > 0 && (g_mg_timer % 1800) == 0 && rng_range(0, 2) == 1) {
            mg_end_to_gameover(); return;
        }
        if (g_mg_timer > 2400) { mg_end_to_gameover(); return; }
    } else if (g_mg_type == 1) {
        /* TAKE CAKE TO THE CHILDREN (frame_23): sala (101,99) size 440x269 */
        g_mg_px = (nx < 120.0f) ? 120.0f : (nx > 515.0f) ? 515.0f : nx;
        g_mg_py = (ny < 115.0f) ? 115.0f : (ny > 345.0f) ? 345.0f : ny;
        static const float kx[6] = { 181.0f, 181.0f, 181.0f, 485.0f, 481.0f, 479.0f };
        static const float ky[6] = { 163.0f, 243.0f, 320.0f, 162.0f, 239.0f, 314.0f };
        for (int i = 0; i < 6; i++) {
            float dx = g_mg_px - kx[i], dy = g_mg_py - ky[i];
            if (g_mg_purple_active == 0 && dx * dx + dy * dy < 1700.0f) {
                if (g_mg_kid_state[i] > 0) audio_play_sfx(824, 0, 75); /* cake2 */
                g_mg_kid_state[i] = 0;
                g_mg_kid_timer[i] = 600; /* 10s hasta verde */
            } else if (--g_mg_kid_timer[i] <= 0) {
                g_mg_kid_state[i] = (g_mg_kid_timer[i] < -600) ? 2 : 1; /* 10s verde, 20s rojo */
            }
        }
        /* Grupos 8-9, 16-20: primeros 20s (1200f) sin desaceleracion; luego llega el auto (15 pasos @ 500ms) */
        if (g_mg_timer < 1200) g_mg_add_timer = 0;
        if (g_mg_timer >= 1200 && g_mg_car_steps < 15 && (g_mg_timer % 30) == 0) {
            g_mg_car_x += 22.0f;
            g_mg_car_steps++;
            g_mg_add_timer += 25;
        }
        if (g_mg_car_steps >= 15 && g_mg_purple_active == 0) {
            g_mg_purple_active = 1;
            g_mg_purple_x = 292.0f; g_mg_purple_y = 49.0f;
        }
        if (g_mg_purple_active == 1 && (g_mg_timer % 60) == 0) {
            g_mg_man_timer++;
            g_mg_add_timer += 10;
            if (g_mg_man_timer > 17) {
                g_mg_purple_active = 2; /* man destruido, car se va */
                g_mg_start_fading = 1;
            }
        }
        if (g_mg_purple_active >= 1 && (g_mg_timer % 8) == 0 && g_mg_kid2_frame < 7) {
            g_mg_kid2_frame++; /* anim 14: 683->713->716->717->718->701->720->719 */
        }
        if (g_mg_start_fading && (g_mg_timer % 60) == 0 && rng_range(0, 1) == 1) {
            mg_trigger_jumpscare(ANIM_PUPPET); return;
        }
    } else if (g_mg_type == 2) {
        /* GIVE GIFTS, GIVE LIFE (frame_24): sala (41,56) size 544x367 */
        g_mg_px = (nx < 58.0f) ? 58.0f : (nx > 555.0f) ? 555.0f : nx;
        g_mg_py = (ny < 72.0f) ? 72.0f : (ny > 390.0f) ? 390.0f : ny;
        static const float bx[4] = { 142.0f, 128.0f, 519.0f, 519.0f };
        static const float by[4] = { 139.0f, 370.0f, 139.0f, 363.0f };
        int done = 0;
        for (int i = 0; i < 4; i++) {
            float dx = g_mg_px - bx[i], dy = g_mg_py - by[i];
            if (dx * dx + dy * dy < 1900.0f && g_mg_kid_state[i] == g_mg_phase) {
                g_mg_kid_state[i] = g_mg_phase + 1;
                if (g_mg_phase == 1) g_mg_add_timer += 5;
                audio_play_sfx(824, 0, 80);
            }
            if (g_mg_kid_state[i] > g_mg_phase) done++;
        }
        if (done == 4) {
            if (g_mg_phase == 0) g_mg_phase = 1;
            else {
                /* 5to nino en el centro -> Golden Freddy jumpscare (grupos 39-44) */
                g_mg_cycles++;
                float cdx = g_mg_px - 320.0f, cdy = g_mg_py - 224.0f;
                if ((cdx * cdx + cdy * cdy < 1600.0f) || g_mg_cycles > 45) {
                    mg_trigger_jumpscare(ANIM_GOLDEN_FREDDY); return;
                }
            }
        }
    } else {
        /* FOXY GO! GO! GO! (frame_25): Pirate Cove -> Party Room */
        g_mg_px = (nx < 40.0f) ? 40.0f : (nx > 585.0f) ? 585.0f : nx;
        g_mg_py = (ny < 75.0f) ? 75.0f : (ny > 380.0f) ? 380.0f : ny;
        if (g_mg_cycles == 2 && !g_mg_purple_active) {
            g_mg_purple_active = 1; g_mg_purple_x = 56.0f; g_mg_purple_y = 326.0f;
        }
        if (g_mg_cycles >= 2 && g_mg_px >= 457.0f) {
            mg_trigger_jumpscare(ANIM_WITHERED_FOXY); return;
        }
        if (g_mg_px > 430.0f && g_mg_phase == 0) {
            g_mg_phase = 1;
            if (g_mg_cycles < 2) audio_play_sfx(848, 0, 85); /* CROWD_SMALL_CHIL */
        }
        if (g_mg_phase > 0) {
            g_mg_phase++;
            if (g_mg_phase > 110) {
                g_mg_cycles++;
                g_mg_phase = 0;
                g_mg_px = 166.0f; g_mg_py = 162.0f;
            }
        }
    }
}

static void draw_mg(int handle, float x, float y, float w, float h)
{
    static const int mg_handles[58] = {
        245, 598, 618, 634, 652, 655, 656, 657, 660, 664, 665, 671, 673, 380,
        409, 412, 692, 519, 693, 683, 715, 699,
        758, 760, 761, 728, 763, 762, 765,
        682, 722, 799, 787, 794, 384,
        597, 605, 633, 635, 666, 667, 668, 674,
        406, 417, 685, 482, 696, 697, 713, 716, 717, 718, 701, 720, 719,
        694, 726
    };
    int tid = -1;
    for (int i = 0; i < 58; i++) {
        if (mg_handles[i] == handle) { tid = 970 + i; break; }
    }
    if (tid < 0) return;
    char path[64];
    snprintf(path, sizeof(path), "host:assets_ps2/gfx/mg_%d.gs2", handle);
    draw_tex_file(tid, path, x, y, w, h, 255, 255, 255, 255);
}

void game_minigame_render(void)
{
    gs_draw_rect(0, 0, 640, 448, 0, 0, 0, 255);

    if (g_mg_type == 0) {
        /* SAVE THEM (frame_19, 5x5 grid) */
        unsigned char bar = mg_savethem_barriers(g_mg_gx, g_mg_gy);
        if (bar & MG_UP) gs_draw_rect(42, 42, 556, 10, 80, 80, 120, 255);
        if (bar & MG_DN) gs_draw_rect(42, 404, 556, 10, 80, 80, 120, 255);
        if (bar & MG_LT) gs_draw_rect(42, 42, 10, 372, 80, 80, 120, 255);
        if (bar & MG_RT) gs_draw_rect(588, 42, 10, 372, 80, 80, 120, 255);

        /* Props exactos por celda (frame_19.txt + layout_frame_19.txt) */
        if (g_mg_gx == 3 && g_mg_gy == 2) {
            draw_mg(660, 272.0f, 120.0f, 140.0f, 86.0f); /* stage */
        }
        if (g_mg_gx == 3 && g_mg_gy == 3) {
            /* Main Dining / Party Tables + Blood + Dead Bonnie */
            draw_mg(652, 155.0f, 95.0f, 84.0f, 52.0f);
            draw_mg(652, 415.0f, 95.0f, 84.0f, 52.0f);
            draw_mg(652, 155.0f, 230.0f, 84.0f, 52.0f);
            draw_mg(652, 415.0f, 230.0f, 84.0f, 52.0f);
            draw_mg(655, 302.0f, 206.0f, 36.0f, 32.0f); /* table fan */
            draw_mg(380, 198.0f, 179.0f, 64.0f, 28.0f); /* blood */
            draw_mg(657, 175.0f, 168.0f, 46.0f, 52.0f); /* dead bonnie */
        }
        if (g_mg_gx == 2 && g_mg_gy == 2) {
            draw_mg(656, 115.0f, 305.0f, 46.0f, 42.0f); /* dead chica */
            draw_mg(380, 444.0f, 273.0f, 64.0f, 28.0f); /* blood */
        }
        if (g_mg_gx == 4 && g_mg_gy == 2) {
            draw_mg(664, 420.0f, 225.0f, 88.0f, 52.0f); /* gift box */
        }
        /* Mangle ('he was here', grupo 98) en sala (2,4) */
        if (g_mg_gx == 2 && g_mg_gy == 4) {
            int mtex = ((g_mg_timer / 10) % 2 == 0) ? 665 : 666;
            draw_mg(mtex, 195.0f, 255.0f, 64.0f, 44.0f);
        }
        /* Puppet guia + Golden Freddy (gf, grupos 70-75, 89-94) */
        if ((g_mg_gx <= 3 && g_mg_gy <= 3) || (g_mg_pupp_spawn >= 1 && g_mg_gx == 2 && (g_mg_gy == 3 || g_mg_gy == 4))) {
            float pupp_off = (float)((g_mg_timer / 30) % 4) * 14.0f;
            draw_mg(758, 470.0f + pupp_off, 175.0f, 44.0f, 70.0f);
        }
        if (g_mg_gx == 3 && g_mg_gy == 4 && g_mg_gf_timer <= 30) {
            int gftex = (g_mg_gf_timer > 0) ? 674 : 673;
            draw_mg(gftex, 294.0f, 198.0f, 52.0f, 44.0f);
        }

        int wf = (g_mg_moving && ((g_mg_timer / 8) % 2 == 1)) ? 1 : 0;
        int ftex = (g_mg_dir == 1) ? (wf ? 633 : 618)
                 : (g_mg_dir == 2) ? (wf ? 605 : 598)
                 : (g_mg_dir == 3) ? (wf ? 635 : 634)
                 :                   (wf ? 597 : 245);
        draw_mg(ftex, g_mg_px - 28.0f, g_mg_py - 28.0f, 56.0f, 56.0f);
        if (g_mg_purple_active) {
            draw_mg(671, g_mg_purple_x, g_mg_purple_y, 44.0f, 74.0f);
            gs_print(248, 66, "you can't");
        }
        gs_print(210, 14, "S - A - V - E   T - H - E - M");
        gs_print(40, 424, "ROOM (%d,%d)   [START] SKIP", g_mg_gx, g_mg_gy);
    } else if (g_mg_type == 1) {
        /* TAKE CAKE TO THE CHILDREN (frame_23): sala (101,99) size 440x269 */
        gs_print(110, 14, "T A K E   C A K E   T O   T H E   C H I L D R E N");
        gs_draw_rect(101, 99, 440, 8, 95, 130, 95, 255);
        gs_draw_rect(101, 360, 440, 8, 95, 130, 95, 255);
        gs_draw_rect(101, 99, 8, 269, 95, 130, 95, 255);
        gs_draw_rect(533, 99, 8, 269, 95, 130, 95, 255);

        /* Outside crying kid: anim 0 (683,697) -> anim 14 death (683,713,716,717,718,701,720,719) */
        {
            static const int kid2_death[8] = { 683, 713, 716, 717, 718, 701, 720, 719 };
            int k2tex = (g_mg_purple_active >= 1)
                      ? kid2_death[g_mg_kid2_frame]
                      : (((g_mg_timer / 16) % 2 == 0) ? 683 : 697);
            draw_mg(k2tex, 252.0f, 52.0f, 32.0f, 32.0f);
        }
        if (g_mg_timer >= 1200 && !g_mg_start_fading) {
            draw_mg(715, g_mg_car_x, 38.0f, 110.0f, 30.0f);
        }
        if (g_mg_purple_active == 1) {
            draw_mg(699, g_mg_purple_x, g_mg_purple_y, 32.0f, 64.0f);
        }
        static const float kx[6] = { 181.0f, 181.0f, 181.0f, 485.0f, 481.0f, 479.0f };
        static const float ky[6] = { 163.0f, 243.0f, 320.0f, 162.0f, 239.0f, 314.0f };
        int kstep = (g_mg_timer / 12) % 2;
        for (int i = 0; i < 6; i++) {
            int ktex = (g_mg_kid_state[i] == 2) ? (kstep ? 696 : 693)
                     : (g_mg_kid_state[i] == 1) ? (kstep ? 482 : 519)
                     :                            (kstep ? 685 : 692);
            draw_mg(ktex, kx[i] - 18.0f, ky[i] - 18.0f, 36.0f, 36.0f);
        }
        int bstep = (g_mg_moving && ((g_mg_timer / 8) % 2 == 1)) ? 1 : 0;
        int btex = (g_mg_dir == 1) ? (bstep ? 417 : 412) : (bstep ? 406 : 409);
        draw_mg(btex, g_mg_px - 26.0f, g_mg_py - 26.0f, 52.0f, 52.0f);
        gs_print(40, 424, "SERVE CAKE!   [START] SKIP");
    } else if (g_mg_type == 2) {
        /* GIVE GIFTS, GIVE LIFE (frame_24): sala (41,56) size 544x367 */
        gs_print(150, 14, (g_mg_phase == 0) ? "G I V E   G I F T S" : "G I V E   L I F E");
        gs_draw_rect(41, 56, 544, 8, 90, 90, 150, 255);
        gs_draw_rect(41, 415, 544, 8, 90, 90, 150, 255);
        gs_draw_rect(41, 56, 8, 367, 90, 90, 150, 255);
        gs_draw_rect(577, 56, 8, 367, 90, 90, 150, 255);
        static const float bx[4] = { 142.0f, 128.0f, 519.0f, 519.0f };
        static const float by[4] = { 139.0f, 370.0f, 139.0f, 363.0f };
        static const int heads[4] = { 728, 763, 762, 765 }; /* Chica, Bonnie, Freddy, Foxy */
        for (int i = 0; i < 4; i++) {
            draw_mg(761, bx[i] - 20.0f, by[i] - 20.0f, 40.0f, 40.0f);
            if (g_mg_kid_state[i] >= 1) draw_mg(664, bx[i] + 18.0f, by[i] - 8.0f, 44.0f, 28.0f);
            if (g_mg_kid_state[i] >= 2) draw_mg(heads[i], bx[i] - 24.0f, by[i] - 26.0f, 48.0f, 44.0f);
        }
        if (g_mg_cycles > 0) draw_mg(761, 315.0f, 222.0f, 40.0f, 40.0f);
        draw_mg((g_mg_dir == 1) ? 760 : 758, g_mg_px - 22.0f, g_mg_py - 34.0f, 44.0f, 68.0f);
        gs_print(40, 426, "[START] SKIP");
    } else {
        /* FOXY GO! GO! GO! (frame_25): Pirate Cove (22,56,270,360) y Party Room (294,56,326,360) */
        gs_print(180, 14, "F O X Y   G O !   G O !   G O !");
        gs_draw_rect(22, 56, 270, 360, 75, 25, 95, 255);
        gs_draw_rect(294, 56, 326, 8, 130, 60, 60, 255);
        gs_draw_rect(294, 408, 326, 8, 130, 60, 60, 255);
        gs_draw_rect(612, 56, 8, 360, 130, 60, 60, 255);
        if (g_mg_phase == 0 && (g_mg_timer / 15) % 2 == 0)
            draw_mg(787, 250.0f, 200.0f, 52.0f, 38.0f);
        if (g_mg_purple_active)
            draw_mg(799, g_mg_purple_x, g_mg_purple_y, 38.0f, 78.0f);
        static const float fx[5] = { 502.0f, 556.0f, 484.0f, 552.0f, 501.0f };
        static const float fy[5] = { 127.0f, 188.0f, 236.0f, 296.0f, 346.0f };
        for (int i = 0; i < 5; i++) {
            draw_mg((g_mg_cycles >= 2) ? 384 : 794, fx[i] - 20.0f, fy[i] - 20.0f, 42.0f, 40.0f);
        }
        if (g_mg_phase > 0 && g_mg_cycles < 2)
            gs_print(430, 84, "HURRAY!");
        int fstep = (g_mg_moving && ((g_mg_timer / 6) % 2 == 1)) ? 1 : 0;
        int fxtex = (g_mg_dir == 1) ? (fstep ? 726 : 722) : (fstep ? 694 : 682);
        draw_mg(fxtex, g_mg_px - 26.0f, g_mg_py - 28.0f, 52.0f, 58.0f);
        gs_print(40, 424, "RUN RIGHT ->   [START] SKIP");
    }

    /* Scanlines Atari */
    for (int y = 0; y < 448; y += 6)
        gs_draw_rect(0, (float)y, 640, 2, 0, 0, 0, 85);
}
