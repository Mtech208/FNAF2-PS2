#include "engine.h"

/* ========================================================================
   ESTADO GLOBAL DEL MOTOR (pool estático, sin malloc en runtime)
   ======================================================================== */
engine_t g_engine;

static int g_frame_timer = 0;
static int g_target_frame_ms = 16; /* ~60 FPS NTSC */

/* ========================================================================
   INICIALIZACIÓN
   ======================================================================== */

void engine_init(void)
{
    memset(&g_engine, 0, sizeof(g_engine));
    g_engine.running = 1;
    g_engine.night = 1;
    g_engine.time_seconds = 0;
    g_engine.power = 100;
    g_engine.game_over = 0;
    g_engine.six_am = 0;
    g_engine.vbl_count = 0;

    engine_load_frame(0); /* Escena 0: menú principal */
}

void engine_load_frame(int frame_id)
{
    int i;
    g_engine.current_frame.id = frame_id;
    g_engine.current_frame.bg_texture_id = -1;
    g_engine.current_frame.object_count = 0;
    g_engine.current_frame.timer = 0;
    g_engine.current_frame.width = 640;
    g_engine.current_frame.height = 448;

    for (i = 0; i < MAX_FRAME_OBJECTS; i++) {
        memset(&g_engine.current_frame.objects[i], 0, sizeof(object_t));
        g_engine.current_frame.objects[i].id = -1;
        g_engine.current_frame.objects[i].active = 0;
        g_engine.current_frame.objects[i].visible = 0;
        g_engine.current_frame.objects[i].layer = 0;
    }
}

void engine_switch_frame(int frame_id)
{
    engine_load_frame(frame_id);
}

/* ========================================================================
   GESTIÓN DE OBJETOS (equivalente a CRun::f_CreateObject)
   ======================================================================== */

void engine_add_object(object_type_t type, int x, int y, int texture_id)
{
    frame_t *f = &g_engine.current_frame;
    if (f->object_count >= MAX_FRAME_OBJECTS) return;

    int i;
    for (i = 0; i < MAX_FRAME_OBJECTS; i++) {
        if (!f->objects[i].active) {
            object_t *o = &f->objects[i];
            memset(o, 0, sizeof(*o));
            o->id = f->object_count;
            o->type = type;
            o->x = x;
            o->y = y;
            o->w = 64;
            o->h = 64;
            o->texture_id = texture_id;
            o->visible = 1;
            o->active = 1;
            o->scale_x = 1.0f;
            o->scale_y = 1.0f;
            o->layer = 0;
            f->object_count++;
            return;
        }
    }
}

object_t *engine_get_object(int id)
{
    frame_t *f = &g_engine.current_frame;
    int i;
    for (i = 0; i < f->object_count; i++) {
        if (f->objects[i].active && f->objects[i].id == id) {
            return &f->objects[i];
        }
    }
    return NULL;
}

int engine_collides(object_t *a, object_t *b)
{
    if (!a || !b) return 0;
    int ax1 = a->x - a->w/2;
    int ay1 = a->y - a->h/2;
    int ax2 = a->x + a->w/2;
    int ay2 = a->y + a->h/2;
    int bx1 = b->x - b->w/2;
    int by1 = b->y - b->h/2;
    int bx2 = b->x + b->w/2;
    int by2 = b->y + b->h/2;
    return (ax1 < bx2 && ax2 > bx1 && ay1 < by2 && ay2 > by1) ? 1 : 0;
}

/* ========================================================================
   TEMPORIZADORES
   ======================================================================== */

int engine_timer_expired(int *timer, int frames)
{
    if (!timer) return 0;
    if (*timer <= 0) return 1;
    return 0;
}

void engine_timer_reset(int *timer, int frames)
{
    if (!timer) return;
    *timer = frames;
}

/* ========================================================================
   ACTUALIZACIÓN DE OBJETOS
   ======================================================================== */

void engine_update_objects(void)
{
    frame_t *f = &g_engine.current_frame;
    int i;
    g_engine.current_frame.timer++;
    g_engine.vbl_count++;

    /* Temporizador global de la noche (~1 segundo = 60 frames) */
    g_frame_timer++;
    if (g_frame_timer >= 60) {
        g_frame_timer = 0;
        g_engine.time_seconds++;
        if (g_engine.time_seconds >= 360) { /* 6 min -> 6 AM */
            g_engine.six_am = 1;
        }
    }

    for (i = 0; i < f->object_count; i++) {
        object_t *o = &f->objects[i];
        if (!o->active || !o->visible) continue;

        /* Aplicar velocidad */
        o->x += o->vx;
        o->y += o->vy;

        /* Temporizador de animación */
        if (o->anim_timer > 0) {
            o->anim_timer--;
        } else {
            o->anim_frame++;
            o->anim_timer = 8; /* ~7.5 fps de animación */
        }
    }
}

/* ========================================================================
   RENDERIZADO DE OBJETOS
   ======================================================================== */

void engine_render_objects(void)
{
    frame_t *f = &g_engine.current_frame;
    int i;

    /* Fondo de la escena */
    if (f->bg_texture_id >= 0) {
        gs_draw_sprite(f->bg_texture_id, 0, 0, 640, 448,
                       0.0f, 0.0f, 1.0f, 1.0f,
                       255, 255, 255, 255);
    }

    /* Objetos ordenados por capa */
    int layer;
    for (layer = 0; layer < 4; layer++) {
        for (i = 0; i < f->object_count; i++) {
            object_t *o = &f->objects[i];
            if (!o->active || !o->visible || o->texture_id < 0) continue;
            if (o->layer != layer) continue;

            float w = (float)o->w * o->scale_x;
            float h = (float)o->h * o->scale_y;

            gs_draw_sprite(o->texture_id, o->x, o->y, w, h,
                           0.0f, 0.0f, 1.0f, 1.0f,
                           255, 255, 255, 255);
        }
    }
}

/* ========================================================================
   BUCLE PRINCIPAL DEL MOTOR (equivalente a CRun::doRunLoop)
   ======================================================================== */

void engine_run_loop(void)
{
    while (g_engine.running) {
        /* El bucle principal está en main.cpp para manejar estados de juego */
    }
}
