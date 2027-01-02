#include "ps2_hal.h"
#include "engine.h"
#include "game.h"
#include "asset_config.h"
#include <stdio.h>
#include <stdlib.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <ps2_memcard_driver.h>

static volatile int g_running = 1;

/* ========================================================================
   MENÚ PRINCIPAL
   ======================================================================== */
static int g_menu_selection = 0;
static int g_cn_sel = 0;         /* Custom Night: 0..9 retratos, 10 = SET MAX, 11 = READY */
static int g_menu_timer = 0;

extern void game_new_game_reset(void);
static void menu_update(void)
{
    g_menu_timer++;

    int max_sel = (g_stars_mask & 2) ? 2 : 1;
    if (g_menu_selection > max_sel) g_menu_selection = max_sel;

    if (pad_pressed(PAD_UP) || pad_stick_ly() < -0.5f) {
        if (g_menu_selection > 0) g_menu_selection--;
    }
    if (pad_pressed(PAD_DOWN) || pad_stick_ly() > 0.5f) {
        if (g_menu_selection < max_sel) g_menu_selection++;
    }

    if (pad_pressed(PAD_CROSS) || pad_pressed(PAD_START)) {
        game_rng_stir((unsigned)g_menu_timer);   /* RNG distinto en cada partida */
        printf("MENU: seleccion=%d -> iniciando juego\n", g_menu_selection);
        switch (g_menu_selection) {
            case 0:
                game_new_game_reset();
                game_start_night(1);
                break;
            case 1:
                game_start_night(g_saved_night);
                break;
            case 2:
                g_game.state = STATE_CUSTOM_NIGHT;
                g_cn_sel = 0;
                break;
        }
    }
}

static void menu_render(void)
{
    /* Animación glitch del menú (frame_01.txt: cada 100ms random(50) -> 1,2,3 glitch; cada 300ms opacidad) */
    static int menu_glitch_state = 0;
    static int menu_bg_alpha = 255;
    static int menu_st_alpha = 75;
    if (g_menu_timer % 6 == 0) {
        int r = rand() % 50;
        menu_glitch_state = (r >= 1 && r <= 3) ? r : 0;
    }
    if (g_menu_timer % 5 == 0) {
        menu_st_alpha = 60 + (rand() % 65);
    }
    if (g_menu_timer % 18 == 0) {
        int a = 255 - (rand() % 130);
        menu_bg_alpha = (a < 120) ? 120 : a;
    }
    int bg_id = ASSET_ID_BG_MENU;
    if (menu_glitch_state == 1)      bg_id = ASSET_ID_MENU_GLITCH_1;
    else if (menu_glitch_state == 2) bg_id = ASSET_ID_MENU_GLITCH_2;
    else if (menu_glitch_state == 3) bg_id = ASSET_ID_MENU_GLITCH_3;

    if (IS_VALID_TEX(bg_id)) {
        ps2_texture_load(bg_id, ASSET_PATH(bg_id), ASSET_PSM(bg_id));
        gs_draw_sprite(bg_id, 0, 0, 640, 448,
                       0.0f, 0.0f, 1.0f, 1.0f,
                       255, 255, 255, (unsigned char)menu_bg_alpha);
    }

    /* Estática TV animada sobre el fondo (~20 FPS, velocidad original FNaF 2) */
    static const int static_ids[6] = {
        ASSET_ID_STATIC_0, ASSET_ID_STATIC_1, ASSET_ID_STATIC_2,
        ASSET_ID_STATIC_3, ASSET_ID_STATIC_4, ASSET_ID_STATIC_5
    };
    int st_id = static_ids[(g_menu_timer / 3) % 6];
    if (IS_VALID_TEX(st_id)) {
        ps2_texture_load(st_id, ASSET_PATH(st_id), ASSET_PSM(st_id));
        gs_draw_sprite(st_id, 0, 0, 640, 448,
                       0.0f, 0.0f, 1.0f, 1.0f,
                       255, 255, 255, (unsigned char)menu_st_alpha);
    }

    /* Logo FNAF2 arriba a la izquierda */
    ps2_texture_load(ASSET_ID_MENU_LOGO, ASSET_PATH(ASSET_ID_MENU_LOGO), ASSET_PSM(ASSET_ID_MENU_LOGO));
    gs_draw_sprite(ASSET_ID_MENU_LOGO, 40, 28, 220, 175,
                   0.0f, 0.0f, 1.0f, 1.0f,
                   255, 255, 255, 255);

    /* Opciones del menú: New Game / Continue / Custom Night */
    int a0 = (g_menu_selection == 0) ? 255 : 150;
    ps2_texture_load(ASSET_ID_MENU_NEW_GAME, ASSET_PATH(ASSET_ID_MENU_NEW_GAME), ASSET_PSM(ASSET_ID_MENU_NEW_GAME));
    gs_draw_sprite(ASSET_ID_MENU_NEW_GAME, 86, 252, 180, 25,
                   0.0f, 0.0f, 1.0f, 1.0f,
                   a0, a0, a0, 255);

    int a1 = (g_menu_selection == 1) ? 255 : 150;
    ps2_texture_load(ASSET_ID_MENU_CONTINUE, ASSET_PATH(ASSET_ID_MENU_CONTINUE), ASSET_PSM(ASSET_ID_MENU_CONTINUE));
    gs_draw_sprite(ASSET_ID_MENU_CONTINUE, 86, 298, 180, 27,
                   0.0f, 0.0f, 1.0f, 1.0f,
                   a1, a1, a1, 255);
    gs_print(280, 302, "NIGHT %d", g_saved_night);

    if (g_stars_mask & 2) {
        int a2 = (g_menu_selection == 2) ? 255 : 150;
        ps2_texture_load(ASSET_ID_MENU_CUSTOM, ASSET_PATH(ASSET_ID_MENU_CUSTOM), ASSET_PSM(ASSET_ID_MENU_CUSTOM));
        gs_draw_sprite(ASSET_ID_MENU_CUSTOM, 86, 346, 240, 30,
                       0.0f, 0.0f, 1.0f, 1.0f,
                       a2, a2, a2, 255);
    }

    /* Estrellas desbloqueadas reales (tex_584: Noche 5, Noche 6, 10/20) */
    for (int s = 0; s < 3; s++) {
        if (g_stars_mask & (1 << s)) {
            float sx = 38.0f + (float)s * 42.0f;
            ps2_texture_load(584, ASSET_PATH(584), ASSET_PSM(584));
            gs_draw_sprite(584, sx, 202, 36, 36,
                           0.0f, 0.0f, 1.0f, 1.0f,
                           255, 255, 255, 255);
        }
    }

    /* Cursor >> (parpadeo suave) */
    {
        int ca = ((g_menu_timer / 10) % 2 == 0) ? 255 : 190;
        float cursor_y = 252.0f + (float)g_menu_selection * 46.0f;
        ps2_texture_load(ASSET_ID_MENU_CURSOR, ASSET_PATH(ASSET_ID_MENU_CURSOR), ASSET_PSM(ASSET_ID_MENU_CURSOR));
        gs_draw_sprite(ASSET_ID_MENU_CURSOR, 38, cursor_y, 34, 22,
                       0.0f, 0.0f, 1.0f, 1.0f,
                       ca, ca, ca, 255);
    }

    gs_print_scaled(435, 422, 0.45f, "Ported by Mtech08");
}

/* ========================================================================
   CUSTOM NIGHT
   ======================================================================== */
/* Pantalla Custom Night como la de FNAF2: 2 filas x 5 retratos, etiqueta, y
 * "<  NN  >" debajo de cada uno + SET MAX (abajo izq.) y READY (abajo der.).
 * El Puppet no se elige (igual que en el original): corre siempre con AI fija. */
#define CN_COLS        5
#define CN_CELLS       10
#define CN_SEL_SETMAX  10
#define CN_SEL_READY   11
#define CN_PUPPET_AI   15   /* en TODOS los presets del Custom Night original el Puppet esta a 15 */

static int g_cn_timer = 0;
static int g_cn_rep = 0;
static int g_cn_preset = -1;

typedef struct { const char *name; int ai[CN_CELLS]; } cn_preset_t;
static const cn_preset_t g_cn_presets[10] = {
    { "20/20/20/20",       {  0,  0,  0,  0,  0, 20, 20, 20, 20,  0 } },
    { "NEW & SHINY",       { 10, 10, 10, 10, 10,  0,  0,  0,  0,  0 } },
    { "DOUBLE TROUBLE",    {  0, 20,  0,  0,  0,  0, 20,  0,  5,  0 } },
    { "NIGHT OF MISFIT",  {  0,  0,  0, 20, 20,  0,  0,  0,  0, 20 } },
    { "FOXY FOXY",        {  0,  0,  0, 20,  0,  0,  0,  0, 20,  0 } },
    { "LADIES NIGHT",     {  0,  0, 20, 20,  0,  0,  0, 20,  0,  0 } },
    { "FREDDY CIRCUS",    { 20,  0,  0,  0, 10, 20,  0,  0, 10, 20 } },
    { "CUPCAKE MODE",     {  5,  5,  5,  5,  5,  5,  5,  5,  5,  5 } },
    { "FAZBEAR FEVER",     { 10, 10, 10, 10, 10, 10, 10, 10, 10, 10 } },
    { "GOLDEN FREDDY",     { 20, 20, 20, 20, 20, 20, 20, 20, 20, 20 } },
};

/* celda -> índice de animatrónico (g_custom_ai) */
static const int cn_anim[CN_CELLS] = {
    ANIM_TOY_FREDDY, ANIM_TOY_BONNIE, ANIM_TOY_CHICA, ANIM_MANGLE, ANIM_BALLOON_BOY,
    ANIM_WITHERED_FREDDY, ANIM_WITHERED_BONNIE, ANIM_WITHERED_CHICA, ANIM_WITHERED_FOXY,
    ANIM_GOLDEN_FREDDY
};

static void cn_apply_preset(int idx)
{
    g_cn_preset = (idx + 10) % 10;
    for (int i = 0; i < CN_CELLS; i++)
        g_custom_ai[cn_anim[i]] = g_cn_presets[g_cn_preset].ai[i];
}
static const int cn_portrait[CN_CELLS] = {
    ASSET_ID_SPRITE_TOY_FREDDY, ASSET_ID_SPRITE_TOY_BONNIE, ASSET_ID_SPRITE_TOY_CHICA,
    ASSET_ID_SPRITE_MANGLE, ASSET_ID_SPRITE_BALLOON_BOY,
    ASSET_ID_SPRITE_WITHERED_FREDDY, ASSET_ID_SPRITE_WITHERED_BONNIE,
    ASSET_ID_SPRITE_WITHERED_CHICA, ASSET_ID_SPRITE_WITHERED_FOXY,
    ASSET_ID_SPRITE_GOLDEN_FREDDY
};
/* etiquetas del original (tex_NNN) y su tamaño nativo */
static const int cn_label[CN_CELLS]   = { 351, 352, 353, 354, 349, 566, 346, 347, 348, 564 };
static const int cn_label_w[CN_CELLS] = { 104, 104,  86, 105,  31, 104, 104,  86,  68, 106 };
static const int cn_label_h[CN_CELLS] = {  63,  57,  57,  28,  20,  28,  22,  22,  26,  65 };

/* Carga bajo demanda (el LRU de la HAL descarga lo que no se dibuja cada frame) */
static void cn_tex(int id, float x, float y, float w, float h,
                   unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    if (!IS_VALID_TEX(id)) return;
    ps2_texture_load(id, ASSET_PATH(id), ASSET_PSM(id));
    gs_draw_sprite(id, x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, r, g, b, a);
}

static void cn_frame(float x, float y, float w, float h,
                     unsigned char r, unsigned char g, unsigned char b)
{
    gs_draw_rect(x, y, w, 2, r, g, b, 255);
    gs_draw_rect(x, y + h - 2, w, 2, r, g, b, 255);
    gs_draw_rect(x, y, 2, h, r, g, b, 255);
    gs_draw_rect(x + w - 2, y, 2, h, r, g, b, 255);
}

static void cn_change(int cell, int delta)
{
    int *v = &g_custom_ai[cn_anim[cell]];
    *v += delta;
    if (*v < 0) *v = 0;
    if (*v > 20) *v = 20;
}

static void custom_night_update(void)
{
    g_cn_timer++;

    /* Movimiento del cursor con la cruceta */
    if (pad_pressed(PAD_RIGHT)) {
        if (g_cn_sel < CN_CELLS) {
            if ((g_cn_sel % CN_COLS) < CN_COLS - 1) g_cn_sel++;
        } else if (g_cn_sel == CN_SEL_SETMAX) g_cn_sel = CN_SEL_READY;
    }
    if (pad_pressed(PAD_LEFT)) {
        if (g_cn_sel < CN_CELLS) {
            if ((g_cn_sel % CN_COLS) > 0) g_cn_sel--;
        } else if (g_cn_sel == CN_SEL_READY) g_cn_sel = CN_SEL_SETMAX;
    }
    if (pad_pressed(PAD_DOWN)) {
        if (g_cn_sel < CN_COLS)            g_cn_sel += CN_COLS;
        else if (g_cn_sel < CN_CELLS)      g_cn_sel = (g_cn_sel % CN_COLS) < 3 ? CN_SEL_SETMAX : CN_SEL_READY;
    }
    if (pad_pressed(PAD_UP)) {
        if (g_cn_sel >= CN_COLS && g_cn_sel < CN_CELLS) g_cn_sel -= CN_COLS;
        else if (g_cn_sel == CN_SEL_SETMAX) g_cn_sel = CN_COLS + 1;
        else if (g_cn_sel == CN_SEL_READY)  g_cn_sel = CN_COLS + 4;
    }

    /* Cambiar AI del retrato elegido: R1/X = +1, L1/Cuadrado = -1 (mantener = repetir) */
    if (g_cn_sel < CN_CELLS) {
        int plus  = pad_held(PAD_R1) || pad_held(PAD_CROSS);
        int minus = pad_held(PAD_L1) || pad_held(PAD_SQUARE);
        if (plus || minus) {
            g_cn_rep++;
            int fire = (pad_pressed(PAD_R1) || pad_pressed(PAD_CROSS) ||
                        pad_pressed(PAD_L1) || pad_pressed(PAD_SQUARE) ||
                        (g_cn_rep > 18 && (g_cn_rep % 3) == 0));
            if (fire) cn_change(g_cn_sel, plus ? 1 : -1);
        } else {
            g_cn_rep = 0;
        }
    } else {
        g_cn_rep = 0;
        if (pad_pressed(PAD_CROSS)) {
            if (g_cn_sel == CN_SEL_SETMAX) {
                /* SET MAX: todos a 20 (si ya están todos a 20, todos a 0) */
                int all20 = 1;
                for (int i = 0; i < CN_CELLS; i++) if (g_custom_ai[cn_anim[i]] != 20) all20 = 0;
                for (int i = 0; i < CN_CELLS; i++) g_custom_ai[cn_anim[i]] = all20 ? 0 : 20;
            } else {
                g_custom_ai[ANIM_PUPPET] = CN_PUPPET_AI;
                game_start_custom_night();
                return;
            }
        }
    }
    if (pad_pressed(PAD_L2)) cn_apply_preset((g_cn_preset < 0) ? 9 : g_cn_preset - 1);
    if (pad_pressed(PAD_R2)) cn_apply_preset((g_cn_preset < 0) ? 0 : g_cn_preset + 1);
    if (pad_pressed(PAD_TRIANGLE)) {
        g_cn_preset = -1;
        int all20 = 1;
        for (int i = 0; i < CN_CELLS; i++) if (g_custom_ai[cn_anim[i]] != 20) all20 = 0;
        for (int i = 0; i < CN_CELLS; i++) g_custom_ai[cn_anim[i]] = all20 ? 0 : 20;
    }
    if (pad_pressed(PAD_START)) {
        g_custom_ai[ANIM_PUPPET] = CN_PUPPET_AI;
        game_start_custom_night();
        return;
    }
    if (pad_pressed(PAD_CIRCLE)) {
        g_game.state = STATE_MENU;
    }
}

static void custom_night_render(void)
{
    static const int static_ids[6] = {
        ASSET_ID_STATIC_0, ASSET_ID_STATIC_1, ASSET_ID_STATIC_2,
        ASSET_ID_STATIC_3, ASSET_ID_STATIC_4, ASSET_ID_STATIC_5
    };
    gs_draw_rect(0, 0, 640, 448, 6, 6, 10, 255);
    cn_tex(static_ids[(g_cn_timer / 3) % 6], 0, 0, 640, 448, 255, 255, 255, 28);

    /* Título "Custom Night" (339x42 con alpha) */
    cn_tex(ASSET_ID_MENU_CUSTOM, 150, 2, 339, 38, 255, 255, 255, 255);

    const float row_y[2] = { 44.0f, 198.0f };
    const float PORT = 72.0f;      /* retrato 125x125 -> 72x72 */
    const float LBL  = 0.65f;      /* escala de etiquetas */
    const float ARW_W = 18.0f, ARW_H = 28.0f;   /* flechas */
    const float DIG_W = 12.0f, DIG_H = 22.0f;   /* dígitos */

    for (int i = 0; i < CN_CELLS; i++) {
        int col = i % CN_COLS, row = i / CN_COLS;
        float cx = (float)(col * 128 + 64);
        float ry = row_y[row];
        int ai = g_custom_ai[cn_anim[i]];
        int sel = (g_cn_sel == i);
        unsigned char br = (ai == 0) ? 95 : 255;     /* apagado si AI = 0 */

        /* retrato */
        cn_tex(cn_portrait[i], cx - PORT * 0.5f, ry, PORT, PORT, br, br, br, 255);
        if (sel) cn_frame(cx - PORT * 0.5f - 3, ry - 3, PORT + 6, PORT + 6, 255, 240, 90);

        /* etiqueta centrada bajo el retrato */
        float lw = cn_label_w[i] * LBL, lh = cn_label_h[i] * LBL;
        cn_tex(cn_label[i], cx - lw * 0.5f, ry + PORT + 4, lw, lh, br, br, br, 255);

        /* "<  NN  >" */
        float cy = ry + 116.0f;
        float dx = cx - DIG_W;
        unsigned char ab = sel ? 255 : 170;
        cn_tex(548, cx - DIG_W - 6 - ARW_W, cy, ARW_W, ARW_H, ab, ab, ab, 255);
        cn_tex(547, cx + DIG_W + 6,         cy, ARW_W, ARW_H, ab, ab, ab, 255);
        cn_tex(550 + (ai / 10), dx,          cy + 3, DIG_W, DIG_H, 255, 255, 255, 255);
        cn_tex(550 + (ai % 10), dx + DIG_W,  cy + 3, DIG_W, DIG_H, 255, 255, 255, 255);
        if (sel) cn_frame(cx - DIG_W - 6 - ARW_W - 3, cy - 3,
                          (DIG_W * 2 + 12 + ARW_W * 2) + 6, ARW_H + 6, 255, 240, 90);
    }

    /* SET MAX (abajo izquierda) */
    cn_tex(570, 12, 402, 100, 16, 255, 255, 255, 255);
    gs_draw_ps2_icon(PS2_ICON_TRIANGLE, 128.0f, 410.0f, 10.0f);
    if (g_cn_sel == CN_SEL_SETMAX) cn_frame(8, 394, 192, 30, 255, 240, 90);

    /* Preset oficial (abajo centro sin solapar) */
    if (g_cn_preset >= 0)
        gs_print(220, 370, "%s", g_cn_presets[g_cn_preset].name);
    else
        gs_print(268, 370, "CUSTOM");
    gs_print(230, 396, "[L2/R2] MODE");
    gs_draw_ps2_icon(PS2_ICON_CIRCLE, 268.0f, 428.0f, 9.0f);
    gs_print(284, 420, "BACK");

    /* READY (abajo derecha) */
    cn_tex(537, 468, 388, 160, 48, 255, 255, 255, 255);
    if (g_cn_sel == CN_SEL_READY) cn_frame(464, 384, 168, 56, 255, 240, 90);
}

/* ========================================================================
   PANTALLA 6 AM (frame_05 "next day") + CHEQUE/PERIÓDICO/PINK SLIP (frame_09..11)
   ======================================================================== */
static int g_6am_timer = 0;
static int g_6am_cheered = 0;
static int g_6am_end_music = 0;

typedef struct {
    int active;
    float x, y, vy, vx;
    int frame;
    int color_idx;
} confetti_t;
static confetti_t g_confetti[20];
static unsigned g_conf_rng = 0x5A17C0DEu;
static int conf_rand(int n)
{
    g_conf_rng = g_conf_rng * 1664525u + 1013904223u;
    return (int)((g_conf_rng >> 16) % (unsigned)n);
}

static int g_warn_timer = 0;
static int g_cine_timer = 0;
static float g_cine_pan = -180.0f;
static float g_cine_pup_x = 120.0f;
static int g_cine_err = 0;

static void enter_main_menu(void)
{
    g_game.state = STATE_MENU;
    g_menu_selection = 0;
    audio_stop_sfx(-1);
    audio_play_sfx(ASSET_ID_SFX_MENU_MUSIC, 1, 80);
}

static void state_warning_update(void)
{
    if (g_warn_timer == 0) {
        ps2_texture_load(1070, "host:assets_ps2/gfx/warn.gs2", TEX_PSM_PAL8);
    }
    g_warn_timer++;
    if (g_warn_timer >= 150 || pad_pressed(PAD_CROSS) || pad_pressed(PAD_START)) {
        g_warn_timer = 0;
        if (!g_cine_seen) {
            g_cine_timer = 0;
            g_cine_pan = -368.0f;
            g_cine_pup_x = 1265.0f;
            g_cine_err = 0;
            g_game.state = STATE_CUTSCENE;
        } else {
            enter_main_menu();
        }
    }
}

static void state_warning_render(void)
{
    gs_draw_rect(0, 0, 640, 448, 0, 0, 0, 255);
    ps2_texture_load(1070, "host:assets_ps2/gfx/warn.gs2", TEX_PSM_PAL8);
    int a = 255;
    if (g_warn_timer < 20) a = (g_warn_timer * 255) / 20;
    else if (g_warn_timer > 130) a = ((150 - g_warn_timer) * 255) / 20;
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    gs_draw_sprite(1070, 64.0f, 160.0f, 512.0f, 128.0f,
                   0.0f, 0.0f, 1.0f, 1.0f,
                   255, 255, 255, (unsigned char)a);
}

static int g_cine_st_alpha = 5;

static void state_cutscene_update(void)
{
    if (g_cine_timer == 0) {
        g_cine_st_alpha = 5;
        audio_stop_sfx(-1);
        audio_ch_play(1, 45, 1, 100); /* Scary_Space_B */
        audio_ch_play(2, 46, 1, 100); /* ambience2 */
        audio_ch_play(3, 48, 1, 0);   /* machineturn2 */
        ps2_texture_load(1071, "host:assets_ps2/gfx/dream_bg.gs2", TEX_PSM_PAL8);
        ps2_texture_load(1072, "host:assets_ps2/gfx/dream_bon0.gs2", TEX_PSM_PAL8);
        ps2_texture_load(1073, "host:assets_ps2/gfx/dream_chi0.gs2", TEX_PSM_PAL8);
        ps2_texture_load(1076, "host:assets_ps2/gfx/dream_mask.gs2", TEX_PSM_PAL8);
    }
    g_cine_timer++;

    /* frame_13 grupos 7-12: cada 100ms (6f) static casi invisible (5), salvo destellos breves */
    if (g_cine_timer % 6 == 0) {
        int r = (rand() % 10) + 1;
        if (r <= 6) g_cine_st_alpha = 5;
        else if (r <= 9) g_cine_st_alpha = 15 + (rand() % 20);
        else g_cine_st_alpha = 55 + (rand() % 80);
    }

    if (g_cine_err > 0) {
        g_cine_err++;
        if (g_cine_err >= 180 || pad_pressed(PAD_START) || pad_pressed(PAD_CROSS)) {
            int first_time = !g_cine_seen;
            game_save_cine();
            g_cine_timer = 0;
            g_cine_err = 0;
            if (first_time) {
                game_new_game_reset();
                game_start_night(1);
            } else {
                enter_main_menu();
            }
        }
        return;
    }

    int moving = 0;
    if (pad_held(PAD_LEFT) || pad_stick_lx() < -0.35f) {
        if (g_cine_pan < 0.0f) { g_cine_pan += 2.5f; moving = 1; }
        if (g_cine_pan > 0.0f) g_cine_pan = 0.0f;
    }
    if (pad_held(PAD_RIGHT) || pad_stick_lx() > 0.35f) {
        if (g_cine_pan > -818.0f) { g_cine_pan -= 2.5f; moving = 1; }
        if (g_cine_pan < -818.0f) g_cine_pan = -818.0f;
    }
    audio_ch_volume(3, moving ? 50 : 0);

    float target_pup = -g_cine_pan + 170.0f;
    if (g_cine_pup_x < target_pup) g_cine_pup_x += 1.8f;
    else if (g_cine_pup_x > target_pup) g_cine_pup_x -= 1.8f;

    if (g_cine_timer == 1800) audio_ch_play(4, 49, 0, 100); /* Robot @ 30s */
    if (g_cine_timer == 1920) audio_ch_play(4, 51, 0, 100); /* staticend2 @ 32s */
    if (g_cine_timer >= 1980 || pad_pressed(PAD_START)) {
        audio_stop_sfx(-1);
        g_cine_err = 1;
        ps2_texture_load(1078, g_cine_seen ? "host:assets_ps2/gfx/err_1.gs2" : "host:assets_ps2/gfx/err_2.gs2", TEX_PSM_PAL8);
    }
}

static void state_cutscene_render(void)
{
    gs_draw_rect(0, 0, 640, 448, 0, 0, 0, 255);
    if (g_cine_err > 0) {
        /* frame_14/15 grupo 2: Active visible solo 1000ms (60f) en la esquina superior izquierda, luego negro */
        if (g_cine_err <= 60) {
            if (g_cine_seen) {
                ps2_texture_load(1078, "host:assets_ps2/gfx/err_1.gs2", TEX_PSM_PAL8);
                gs_draw_sprite(1078, 12.0f, 9.0f, 66.0f, 12.0f, 0, 0, 1, 1, 255, 255, 255, 255);
            } else {
                ps2_texture_load(1078, "host:assets_ps2/gfx/err_2.gs2", TEX_PSM_PAL8);
                gs_draw_sprite(1078, 19.0f, 7.0f, 27.0f, 8.0f, 0, 0, 1, 1, 255, 255, 255, 255);
            }
        }
        return;
    }

    int variant = (g_saved_night == 3) ? 1 : (g_saved_night >= 4) ? 2 : 0;
    const char *bpath = (variant == 1) ? "host:assets_ps2/gfx/dream_bon1.gs2"
                      : (variant == 2) ? "host:assets_ps2/gfx/dream_bon2.gs2"
                      :                  "host:assets_ps2/gfx/dream_bon0.gs2";
    const char *cpath = (variant == 1) ? "host:assets_ps2/gfx/dream_chi1.gs2"
                      : (variant == 2) ? "host:assets_ps2/gfx/dream_chi2.gs2"
                      :                  "host:assets_ps2/gfx/dream_chi0.gs2";

    /* Frame 13: 2500x768 -> 1458x448 */
    ps2_texture_load(1071, "host:assets_ps2/gfx/dream_bg.gs2", TEX_PSM_PAL8);
    gs_draw_sprite(1071, g_cine_pan, 0.0f, 1458.0f, 448.0f, 0, 0, 1, 1, 255, 255, 255, 255);

    /* Active (Bonnie, 1024x768 -> 597x448 en extremo izq.) y Active 2 (Chica, extremo der.) */
    ps2_texture_load(1072, bpath, TEX_PSM_PAL8);
    gs_draw_sprite(1072, g_cine_pan, 0.0f, 597.0f, 448.0f, 0, 0, 1, 1, 255, 255, 255, 255);

    ps2_texture_load(1073, cpath, TEX_PSM_PAL8);
    gs_draw_sprite(1073, g_cine_pan + 861.0f, 0.0f, 597.0f, 448.0f, 0, 0, 1, 1, 255, 255, 255, 255);

    if (g_saved_night == 4 && g_cine_pan >= -20.0f) {
        ps2_texture_load(1074, "host:assets_ps2/gfx/dream_gf.gs2", TEX_PSM_PAL8);
        gs_draw_sprite(1074, g_cine_pan + 671.0f, 0.0f, 422.0f, 448.0f, 0, 0, 1, 1, 255, 255, 255, 255);
    }
    if (g_saved_night >= 5) {
        ps2_texture_load(1075, "host:assets_ps2/gfx/dream_pup.gs2", TEX_PSM_PAL8);
        gs_draw_sprite(1075, g_cine_pan + g_cine_pup_x, 20.0f, 298.0f, 419.0f, 0, 0, 1, 1, 255, 255, 255, 255);
    }

    ps2_texture_load(1076, "host:assets_ps2/gfx/dream_mask.gs2", TEX_PSM_PAL8);
    gs_draw_sprite(1076, 0.0f, 0.0f, 640.0f, 448.0f, 0, 0, 1, 1, 255, 255, 255, 255);

    static const int static_ids[6] = {
        ASSET_ID_STATIC_0, ASSET_ID_STATIC_1, ASSET_ID_STATIC_2,
        ASSET_ID_STATIC_3, ASSET_ID_STATIC_4, ASSET_ID_STATIC_5
    };
    int st_id = static_ids[(g_cine_timer / 3) % 6];
    ps2_texture_load(st_id, ASSET_PATH(st_id), ASSET_PSM(st_id));
    gs_draw_sprite(st_id, 0, 0, 640, 448, 0, 0, 1, 1, 255, 255, 255, (unsigned char)g_cine_st_alpha);

    /* frame_13 grupos 16-19: blackout empieza opaco (255) y aclara 1 cada 110ms (~6.6f), corte negro a los 32s (1920f) */
    if (g_cine_timer >= 1920) {
        gs_draw_rect(0, 0, 640, 448, 0, 0, 0, 255);
    } else {
        int ba = 255 - (g_cine_timer * 10) / 66;
        if (ba > 0) gs_draw_rect(0, 0, 640, 448, 0, 0, 0, (unsigned char)ba);
    }
    gs_print_scaled(24, 422, 0.42f, "[IZQ/DER] MIRAR   [START] SALTAR");
}

static void state_6am_advance(void)
{
    g_6am_timer = 0;
    g_6am_cheered = 0;
    g_6am_end_music = 0;
    if (g_game.custom_night || g_game.night >= 5) {
        g_game.state = STATE_MENU;
        g_menu_selection = 0;
        audio_stop_sfx(-1);
        audio_play_sfx(ASSET_ID_SFX_MENU_MUSIC, 1, 80);
    } else {
        game_start_night(g_game.night + 1);
    }
}

static void state_6am_update(void)
{
    static const int preload_6am[13] = {
        295, 288, 298, 300, 302, 307, 431, 334, 333, 425, 362, 430, 293
    };
    if (g_6am_timer == 0) {
        g_6am_cheered = 0;
        g_6am_end_music = 0;
        for (int i = 0; i < 20; i++) g_confetti[i].active = 0;
        for (int i = 0; i < 13; i++) {
            int id = preload_6am[i];
            ps2_texture_load(id, ASSET_PATH(id), ASSET_PSM(id));
        }
        for (int i = 0; i < 21; i++) {
            char cpath[64];
            snprintf(cpath, sizeof(cpath), "host:assets_ps2/gfx/conf_%d.gs2", i);
            ps2_texture_load(1040 + i, cpath, TEX_PSM_PAL8);
        }
    }
    g_6am_timer++;

    /* frame_05 grupo 2: al terminar el giro 5->6 (18 frames * speed 10 = 180f = 3.0s) suena CROWD_SMALL_CHIL (848) */
    if (!g_6am_cheered && g_6am_timer >= 180) {
        g_6am_cheered = 1;
        audio_play_sfx(848, 0, 95);
    }

    /* frame_05 grupos 15-17: hasta 20 confetis ('Active 21', speed 50 = 30fps), spawn cada 50ms (3f) con Random(5)==1 */
    if ((g_6am_timer % 3) == 0 && conf_rand(5) == 1) {
        for (int i = 0; i < 20; i++) {
            if (!g_confetti[i].active) {
                g_confetti[i].active = 1;
                g_confetti[i].x = (float)(16 + conf_rand(600));
                g_confetti[i].y = -20.0f;
                g_confetti[i].vy = 1.4f + (float)conf_rand(20) * 0.14f;
                g_confetti[i].vx = ((float)conf_rand(11) - 5.0f) * 0.12f;
                g_confetti[i].frame = conf_rand(21);
                g_confetti[i].color_idx = conf_rand(6);
                break;
            }
        }
    }
    for (int i = 0; i < 20; i++) {
        if (!g_confetti[i].active) continue;
        g_confetti[i].x += g_confetti[i].vx;
        g_confetti[i].y += g_confetti[i].vy;
        if ((g_6am_timer % 2) == 0) g_confetti[i].frame = (g_confetti[i].frame + 1) % 21;
        if (g_confetti[i].y > 464.0f) g_confetti[i].active = 0;
    }

    int has_end_card = (g_game.custom_night || g_game.night >= 5);
    /* En noches 1..4 avanza tras 180f (giro) + 300f (Active 3 > 300) = 480 frames (~8.0 s) */
    if (!has_end_card && g_6am_timer >= 480) {
        state_6am_advance();
        return;
    }

    /* frame_09/10/11: al entrar a cheque/periódico/pink slip suena musicbox2 (snd 41 -> sfx 828) en bucle */
    if (has_end_card && !g_6am_end_music && g_6am_timer >= 480) {
        g_6am_end_music = 1;
        audio_stop_sfx(-1);
        audio_play_sfx(828, 1, 100);
    }
    /* frame_09/10/11 grupo 1: CND_TIMER2 15000 ms (900 frames) -> vuelve al menú */
    if (has_end_card && g_6am_timer >= 1380) {
        state_6am_advance();
        return;
    }

    int min_wait = has_end_card ? 525 : 40;
    if (g_6am_timer > min_wait && (pad_pressed(PAD_CROSS) || pad_pressed(PAD_START))) {
        state_6am_advance();
    }
}

static void state_6am_render(void)
{
    gs_draw_rect(0, 0, 640, 448, 0, 0, 0, 255);

    /* Noche 5 (cheque 578), Noche 6 (periódico 581), Custom Night (pink slip 613) */
    int end_tex = -1;
    if (g_game.custom_night)        end_tex = 613;
    else if (g_game.night == 5)     end_tex = 578;
    else if (g_game.night >= 6)     end_tex = 581;

    if (end_tex >= 0 && g_6am_timer >= 480) {
        cn_tex(end_tex, 0, 0, 640, 448, 255, 255, 255, 255);
        int fade = 0;
        if (g_6am_timer < 525) fade = ((525 - g_6am_timer) * 255) / 45;
        else if (g_6am_timer > 1340) fade = ((g_6am_timer - 1340) * 255) / 40;
        if (fade > 255) fade = 255;
        if (fade > 0) gs_draw_rect(0, 0, 640, 448, 0, 0, 0, (unsigned char)fade);
        return;
    }

    /* Confeti oficial cayendo (frame_05 'Active 21': 21 frames triangulares girando) */
    {
        static const unsigned char conf_col[6][3] = {
            { 80, 175, 255 },  /* azul */
            { 255, 70, 175 },  /* rosa/magenta */
            { 255, 235, 70 },  /* amarillo */
            { 255, 175, 55 },  /* naranja/dorado */
            { 140, 245, 75 },  /* verde lima */
            { 170, 175, 255 }  /* lavanda */
        };
        for (int i = 0; i < 20; i++) {
            if (!g_confetti[i].active) continue;
            int f = g_confetti[i].frame;
            int ci = g_confetti[i].color_idx % 6;
            char cpath[64];
            snprintf(cpath, sizeof(cpath), "host:assets_ps2/gfx/conf_%d.gs2", f);
            ps2_texture_load(1040 + f, cpath, TEX_PSM_PAL8);
            gs_draw_sprite(1040 + f, g_confetti[i].x, g_confetti[i].y, 14, 14,
                           0.0f, 0.0f, 1.0f, 1.0f,
                           conf_col[ci][0], conf_col[ci][1], conf_col[ci][2], 255);
        }
    }

    /* Animación real de 7 segmentos 5 -> 6 AM (obj 224: 18 frames @ speed 10 = 10 ticks/frame = 180 frames) */
    static const int seg_seq[18] = {
        295, 295, 295, 288, 298, 300, 302, 307, 307, 307, 307, 307,
        431, 334, 333, 425, 362, 430
    };
    const float dx = 224.0f;
    const float dy = 181.0f;
    const float dw = 57.0f;
    const float dh = 86.0f;
    int dig_tex = 430;
    if (g_6am_timer < 180) {
        int fidx = g_6am_timer / 10;
        if (fidx > 17) fidx = 17;
        dig_tex = seg_seq[fidx];
    }
    cn_tex(dig_tex, dx, dy, dw, dh, 255, 255, 255, 255);
    cn_tex(293, dx + 68.0f, dy + 1.0f, 179.0f, 84.0f, 255, 255, 255, 255);

    /* Fade-in suave al entrar desde el gameplay + fade-out antes del cheque/periódico/pink slip */
    if (g_6am_timer < 30) {
        int fade_in = ((30 - g_6am_timer) * 255) / 30;
        gs_draw_rect(0, 0, 640, 448, 0, 0, 0, (unsigned char)fade_in);
    } else if (g_6am_timer >= 450) {
        int fade = ((g_6am_timer - 450) * 255) / 30;
        if (fade > 255) fade = 255;
        gs_draw_rect(0, 0, 640, 448, 0, 0, 0, (unsigned char)fade);
    }
}

/* ========================================================================
   PANTALLA GAME OVER
   ======================================================================== */
static void state_gameover_update(void)
{
    if (pad_pressed(PAD_CROSS) || pad_pressed(PAD_START)) {
        g_game.state = STATE_MENU;
        g_menu_selection = 0;
        audio_stop_sfx(-1);
        audio_play_sfx(ASSET_ID_SFX_MENU_MUSIC, 1, 80);
    }
}

static void state_gameover_render(void)
{
    ps2_texture_load(ASSET_ID_GAMEOVER_BG, ASSET_PATH(ASSET_ID_GAMEOVER_BG), ASSET_PSM(ASSET_ID_GAMEOVER_BG));
    gs_draw_sprite(ASSET_ID_GAMEOVER_BG, 0, 0, 640, 448,
                   0.0f, 0.0f, 1.0f, 1.0f,
                   255, 255, 255, 255);
    ps2_texture_load(ASSET_ID_GAMEOVER_TEXT, ASSET_PATH(ASSET_ID_GAMEOVER_TEXT), ASSET_PSM(ASSET_ID_GAMEOVER_TEXT));
    gs_draw_sprite(ASSET_ID_GAMEOVER_TEXT, 217, 40, 206, 27,
                   0.0f, 0.0f, 1.0f, 1.0f,
                   255, 255, 255, 255);
    gs_print(205, 400, "PRESS [X] FOR MENU");
}

int g_office_pan_x = -140; /* -280 .. 0 */

extern int game_in_intro(void);
extern void game_mute_call(void);
extern void game_debug_skip_night(void);

static int g_dev_sel = 0;
static game_state_t g_dev_prev_state = STATE_MENU;

static void dev_menu_update(void)
{
    const int total = 39;
    if (pad_pressed(PAD_UP))   g_dev_sel = (g_dev_sel + total - 1) % total;
    if (pad_pressed(PAD_DOWN)) g_dev_sel = (g_dev_sel + 1) % total;
    if (pad_pressed(PAD_LEFT))  g_dev_sel = (g_dev_sel >= 6) ? g_dev_sel - 6 : 0;
    if (pad_pressed(PAD_RIGHT)) g_dev_sel = (g_dev_sel + 6 < total) ? g_dev_sel + 6 : total - 1;

    if (pad_pressed(PAD_CIRCLE) || pad_pressed(PAD_SELECT)) {
        g_game.state = g_dev_prev_state;
        return;
    }

    if (pad_pressed(PAD_CROSS) || pad_pressed(PAD_START)) {
        switch (g_dev_sel) {
            case 0:  g_6am_timer = 0; game_debug_skip_night(); break;
            case 1:  g_6am_timer = 0; game_dev_end_night(1, 0); break;
            case 2:  g_6am_timer = 480; game_dev_end_night(5, 0); break;
            case 3:  g_6am_timer = 480; game_dev_end_night(6, 0); break;
            case 4:  g_6am_timer = 480; game_dev_end_night(7, 1); break;
            case 5:  audio_stop_sfx(-1); audio_play_sfx(829, 0, 75); g_game.state = STATE_GAME_OVER; break;
            case 6:  game_dev_trigger_tb_slide(); break;
            case 7:  case 8:  case 9:  case 10: case 11: case 12: case 13: case 14:
            case 15: case 16: case 17: case 18: case 19: case 20: case 21: case 22:
                game_dev_trigger_office_anim(g_dev_sel - 7);
                break;
            case 23: game_dev_start_minigame(0); break;
            case 24: game_dev_start_minigame(1); break;
            case 25: game_dev_start_minigame(2); break;
            case 26: game_dev_start_minigame(3); break;
            case 27: game_dev_trigger_jumpscare(ANIM_TOY_FREDDY); break;
            case 28: game_dev_trigger_jumpscare(ANIM_TOY_BONNIE); break;
            case 29: game_dev_trigger_jumpscare(ANIM_TOY_CHICA); break;
            case 30: game_dev_trigger_jumpscare(ANIM_MANGLE); break;
            case 31: game_dev_trigger_jumpscare(ANIM_WITHERED_FREDDY); break;
            case 32: game_dev_trigger_jumpscare(ANIM_WITHERED_BONNIE); break;
            case 33: game_dev_trigger_jumpscare(ANIM_WITHERED_CHICA); break;
            case 34: game_dev_trigger_jumpscare(ANIM_WITHERED_FOXY); break;
            case 35: game_dev_trigger_jumpscare(ANIM_PUPPET); break;
            case 36: game_dev_trigger_jumpscare(ANIM_GOLDEN_FREDDY); break;
            case 37:
                audio_stop_sfx(-1);
                g_cine_timer = 0; g_cine_pan = -368.0f; g_cine_pup_x = 1265.0f; g_cine_err = 0;
                g_game.state = STATE_CUTSCENE;
                break;
            default:
                enter_main_menu();
                break;
        }
    }
}

static void dev_menu_render(void)
{
    static const char *items[39] = {
        "SALTAR A 6:00 AM (NOCHE ACTUAL)",
        "ANIM 5 AM -> 6 AM + CONFETI",
        "FINAL NOCHE 5 (CHEQUE + MUSICA)",
        "FINAL NOCHE 6 (PERIODICO)",
        "FINAL CUSTOM NIGHT (PINK SLIP)",
        "PANTALLA GAME OVER",
        "ANIM: TOY BONNIE SLIDE",
        "ANIM: W.FREDDY EN OFICINA",
        "ANIM: W.BONNIE EN OFICINA",
        "ANIM: W.CHICA EN OFICINA",
        "ANIM: TOY FREDDY EN OFICINA",
        "ANIM: BB EN OFICINA",
        "ANIM: GOLDEN FREDDY EN OFICINA",
        "ANIM: JJ BAJO ESCRITORIO",
        "ANIM: SHADOW BONNIE",
        "ANIM: BB EN VENT IZQ",
        "ANIM: TOY CHICA EN VENT IZQ",
        "ANIM: TOY BONNIE EN VENT DER",
        "ANIM: MANGLE EN VENT DER",
        "ANIM: FOXY EN PASILLO",
        "ANIM: W.FREDDY EN PASILLO",
        "ANIM: TOY CHICA EN PASILLO",
        "ANIM: MANGLE EN PASILLO",
        "MINIJUEGO 1: SAVE THEM",
        "MINIJUEGO 2: TAKE CAKE",
        "MINIJUEGO 3: GIVE GIFTS",
        "MINIJUEGO 4: FOXY GO! GO! GO!",
        "SCREAMER: TOY FREDDY",
        "SCREAMER: TOY BONNIE",
        "SCREAMER: TOY CHICA",
        "SCREAMER: MANGLE",
        "SCREAMER: WITHERED FREDDY",
        "SCREAMER: WITHERED BONNIE",
        "SCREAMER: WITHERED CHICA",
        "SCREAMER: WITHERED FOXY",
        "SCREAMER: THE PUPPET",
        "SCREAMER: GOLDEN FREDDY",
        "CINEMATICA DREAM (INTRO)",
        "VOLVER AL MENU PRINCIPAL"
    };
    gs_draw_rect(0, 0, 640, 448, 10, 12, 18, 255);
    gs_draw_rect(24, 16, 592, 32, 30, 40, 65, 255);
    gs_print_scaled(36, 22, 0.52f, "DEV MENU FNaF2  [X] IR  [O] VOLVER");

    const int vis = 12;
    int top = g_dev_sel - vis / 2;
    if (top < 0) top = 0;
    if (top > 39 - vis) top = 39 - vis;

    for (int i = 0; i < vis; i++) {
        int idx = top + i;
        float y = 62.0f + (float)i * 27.0f;
        if (idx == g_dev_sel) {
            gs_draw_rect(28, y - 2.0f, 584, 23, 55, 85, 135, 255);
            gs_print_scaled(38, (int)y + 1, 0.50f, "> %s", items[idx]);
        } else {
            gs_print_scaled(38, (int)y + 1, 0.50f, "  %s", items[idx]);
        }
    }
    gs_draw_rect(24, 396, 592, 28, 20, 24, 36, 255);
    gs_print_scaled(36, 401, 0.48f, "ITEM %02d/39  ARRIBA/ABAJO  IZQ/DER: PAG", g_dev_sel + 1);
}

static void night_input_update(void)
{

    /* Durante el periódico / "12:00 AM Nth Night" no se puede jugar todavía */
    if (game_in_intro()) {
        if (pad_pressed(PAD_SELECT)) {
            g_game.state = STATE_MENU;
            audio_stop_sfx(-1);
            audio_play_sfx(ASSET_ID_SFX_MENU_MUSIC, 1, 80);
        }
        return;
    }

    /* Triángulo: silenciar la llamada de Phone Guy (como 'MUTE CALL' del original) */
    if (pad_pressed(PAD_TRIANGLE)) game_mute_call();
    /* Cámaras: R1 abre/cierra (no se puede si llevas la máscara puesta) */
    if (pad_pressed(PAD_R1) && !g_game.office.mask_on) {
        game_open_cam(!g_game.office.cam_open, g_game.office.cam_id);
    }

    if (g_game.office.cam_open) {
        /* Cambiar de cámara con L1 o D-Pad Izq/Der */
        if (pad_pressed(PAD_L1) || pad_pressed(PAD_RIGHT)) {
            game_open_cam(1, (g_game.office.cam_id + 1) % 12);
        } else if (pad_pressed(PAD_LEFT)) {
            game_open_cam(1, (g_game.office.cam_id + 11) % 12);
        }
        /* Dar cuerda a la caja de música con X en CAM 11 (Prize Corner) */
        if (pad_held(PAD_CROSS) && g_game.office.cam_id == 10) {
            game_wind_music_box();
        }
        /* Linterna en cámara con Círculo */
        game_toggle_flashlight(pad_held(PAD_CIRCLE) ? 1 : 0);
        game_set_vent_lights(0, 0);
    } else {
        /* Mover vista en la oficina con D-Pad Izq/Der o Stick Izquierdo (6 px/frame ≈ velocidad original) */
        if (pad_held(PAD_LEFT) || pad_stick_lx() < -0.35f) {
            g_office_pan_x += 6;
            if (g_office_pan_x > 0) g_office_pan_x = 0;
        }
        if (pad_held(PAD_RIGHT) || pad_stick_lx() > 0.35f) {
            g_office_pan_x -= 6;
            if (g_office_pan_x < -280) g_office_pan_x = -280;
        }

        /* Máscara de Freddy: Cuadrado (toggle o mantener) */
        if (pad_pressed(PAD_SQUARE)) {
            game_wear_mask(!g_game.office.mask_on);
        }

        /* Luces de ventilación: L2 = Izquierda, R2 = Derecha (bloqueadas si BB está en oficina) */
        int lights_ok = (!g_game.office.mask_on && !g_game.power_cut && !game_bb_in_office());
        game_set_vent_lights((lights_ok && pad_held(PAD_L2)) ? 1 : 0,
                             (lights_ok && pad_held(PAD_R2)) ? 1 : 0);

        /* Linterna pasillo central: Círculo */
        if (lights_ok && pad_held(PAD_CIRCLE)) {
            game_toggle_flashlight(1);
        } else {
            game_toggle_flashlight(0);
        }
    }

    if (pad_pressed(PAD_SELECT)) {
        g_game.state = STATE_MENU;
        audio_stop_sfx(-1);
        audio_play_sfx(ASSET_ID_SFX_MENU_MUSIC, 1, 80);
    }
}

/* ========================================================================
   BUCLE PRINCIPAL
   ======================================================================== */
int main(int argc, char **argv)
{
    SifInitRpc(0);
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    SifLoadModule("rom0:LIBSD", 0, NULL);
    init_memcard_driver(false);

    console_init();
    ps2_fs_init(argc > 0 ? argv[0] : NULL);

    if (!gs_init(GSMODE_NTSC, 640, 448)) {
        printf("ERROR: no se pudo inicializar gsKit\n");
        return 1;
    }
    audio_init();
    pad_init();

    gs_hal_pool_init();

    game_preload_essential_textures();
    printf("VRAM usada: %d / %d (libre: %d)\n",
           ps2_vram_used(), 4 * 1024 * 1024, ps2_vram_free());

    engine_init();
    game_init();
    game_load_progress();
    g_warn_timer = 0;
    g_game.state = STATE_WARNING;

    while (g_running) {
        gs_begin_frame();

        pad_update();
        audio_update();

        /* Combo global L3 + R3: abre o cierra el DEV MENU desde cualquier pantalla */
        if (pad_held(PAD_L3) && pad_held(PAD_R3) && (pad_pressed(PAD_L3) || pad_pressed(PAD_R3))) {
            if (g_game.state == STATE_DEV_MENU) {
                g_game.state = g_dev_prev_state;
            } else {
                g_dev_prev_state = g_game.state;
                g_game.state = STATE_DEV_MENU;
            }
        }

        switch (g_game.state) {
            case STATE_WARNING:
                state_warning_update();
                state_warning_render();
                break;

            case STATE_CUTSCENE:
                state_cutscene_update();
                state_cutscene_render();
                break;

            case STATE_MENU:
                menu_update();
                menu_render();
                break;

            case STATE_CUSTOM_NIGHT:
                custom_night_update();
                custom_night_render();
                break;

            case STATE_NIGHT:
            case STATE_CALL:
                night_input_update();
                game_update();
                game_render();
                break;

            case STATE_6AM:
                state_6am_update();
                state_6am_render();
                break;

            case STATE_GAME_OVER:
                state_gameover_update();
                state_gameover_render();
                break;

            case STATE_MINIGAME:
                game_minigame_update();
                game_minigame_render();
                break;

            case STATE_JUMPSCARE:
                game_update();
                game_render();
                break;

            case STATE_DEV_MENU:
                dev_menu_update();
                dev_menu_render();
                break;

            default:
                g_game.state = STATE_MENU;
                break;
        }

        gs_end_frame();
        gs_sync_vblank();
    }

    audio_shutdown();
    pad_shutdown();
    gs_shutdown();

    printf("Saliendo limpiamente.\n");
    return 0;
}
