#ifndef GAME_H
#define GAME_H

#include "engine.h"
#include "asset_config.h"
#include "ps2_hal.h"

/* ========================================================================
   ESTADOS DEL JUEGO
   ======================================================================== */
typedef enum {
    STATE_MENU = 0,
    STATE_NIGHT_SELECT,
    STATE_CUSTOM_NIGHT,
    STATE_NIGHT,
    STATE_6AM,
    STATE_GAME_OVER,
    STATE_MINIGAME,
    STATE_JUMPSCARE,
    STATE_CALL,
    STATE_DEV_MENU,
    STATE_WARNING,
    STATE_CUTSCENE,
} game_state_t;

/* ========================================================================
   ANIMATRÓNICOS (11 de FNAF2)
   ======================================================================== */
typedef enum {
    ANIM_TOY_FREDDY   = 0,
    ANIM_TOY_BONNIE   = 1,
    ANIM_TOY_CHICA    = 2,
    ANIM_MANGLE       = 3,
    ANIM_BALLOON_BOY  = 4,
    ANIM_WITHERED_FREDDY = 5,
    ANIM_WITHERED_BONNIE = 6,
    ANIM_WITHERED_CHICA  = 7,
    ANIM_WITHERED_FOXY   = 8,
    ANIM_PUPPET          = 9,
    ANIM_GOLDEN_FREDDY   = 10,
    NUM_ANIMATRONICS     = 11
} animatronic_id_t;

typedef enum {
    AI_OFFICE_LEFT   = 0,
    AI_OFFICE_RIGHT  = 1,
    AI_VENT_LEFT     = 2,
    AI_VENT_RIGHT    = 3,
    AI_HALLWAY       = 4,
    AI_CAMERA        = 5,
    AI_JUMPSCARE     = 6,
    AI_EXITED        = 7,
} ai_state_t;

typedef struct {
    int           id;
    animatronic_id_t type;
    int           active;
    int           ai_level;
    ai_state_t    state;
    int           x, y;
    int           cam_id;
    int           aggression;
    int           move_timer;
    int           jump_timer;
    int           jumpscared;
    int           texture_id;
    int           jump_texture_id;
    int           hallway_stage;
    int           vent_side;
    int           camera_timer;
    /* Valores alterables reales del volcado (frame_03): v:0=estado, v:1=timer, v:2=destino, v:3=foxy pasillo */
    int           avar[4];
} animatronic_t;

/* ========================================================================
   MECÁNICAS DE OFICINA
   ======================================================================== */
typedef struct {
    int      flashlight_on;
    int      flashlight_battery;
    int      vent_light_left;
    int      vent_light_right;
    int      door_left_open;
    int      door_right_open;
    int      music_box_wound;
    int      music_box_timer;
    int      mask_on;
    int      cam_open;
    int      cam_id;
    int      power;
    int      power_drain_rate;
    int      lit_counter;          /* contador "lit?" del volcado */
    int      viewing_hall_light;   /* contador "viewing hall light" del volcado */
} office_t;

typedef struct {
    int      active;
    int      night;
    int      call_id;
    int      timer;
    int      total_calls;
} phone_call_t;

/* ========================================================================
   ESTADO GLOBAL
   ======================================================================== */
typedef struct {
    game_state_t state;
    int      night;
    int      custom_night;
    int      time_seconds;
    int      six_am;
    int      game_over;
    int      jumpscare_active;
    int      power_cut;
    int      calls_made;

    office_t office;
    phone_call_t phone;

    animatronic_t anims[NUM_ANIMATRONICS];

    int      bg_office_tex;
    int      bg_cam_tex;
    int      bg_menu_tex;
    int      jumpscare_tex;
} game_t;

extern game_t g_game;
extern int g_custom_ai[NUM_ANIMATRONICS];
extern int g_saved_night;
extern int g_stars_mask;

void game_init(void);
void game_load_progress(void);
void game_save_progress(int night_completed);
void game_save_star(int star_bit);
void game_change_state(game_state_t new_state);
void game_start_night(int night);
void game_rng_stir(unsigned int v);   /* mezcla entropia externa en el RNG */
void game_start_custom_night(void);
void game_update(void);
void game_render(void);
void game_minigame_update(void);
void game_minigame_render(void);

void game_wear_mask(int on);
void game_toggle_flashlight(int on);
void game_set_vent_lights(int left, int right);
void game_toggle_door(int left, int close);
void game_open_cam(int on, int cam_id);
void game_wind_music_box(void);

void game_jumpscare(animatronic_id_t id);

int  game_is_six_am(void);
int  game_is_power_cut(void);
int  game_bb_in_office(void);
int  game_get_anim_texture(animatronic_id_t id);

void game_preload_essential_textures(void);
void game_dev_start_minigame(int type);
void game_dev_trigger_tb_slide(void);
void game_dev_trigger_office_anim(int anim_idx);
void game_dev_trigger_jumpscare(animatronic_id_t id);
void game_dev_end_night(int night, int custom);

extern int g_cine_seen;
void game_save_cine(void);

#endif /* GAME_H */
