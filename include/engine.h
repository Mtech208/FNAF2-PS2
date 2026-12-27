#ifndef ENGINE_H
#define ENGINE_H

#include "ps2_hal.h"
#include "asset_manifest.h"

/* ========================================================================
   VALORES ALTERABLES (estáticos, sin malloc en runtime)
   Sistema de valores alterables del motor Clickteam Fusion
   ======================================================================== */
#define MAX_ALTERABLE_VALUES 32
#define MAX_ALTERABLE_STRINGS 16
#define MAX_STRING_LEN 64

typedef struct {
    int  v[MAX_ALTERABLE_VALUES];
    char s[MAX_ALTERABLE_STRINGS][MAX_STRING_LEN];
} object_data_t;

/* ========================================================================
   OBJETO ACTIVO (pool estático, sin malloc en runtime)
   ======================================================================== */
#define MAX_OBJECTS 256

typedef enum {
    OBJ_NONE = 0,
    OBJ_SPRITE,
    OBJ_TEXT,
    OBJ_BUTTON,
    OBJ_COUNTER,
    OBJ_PUPPET_METER,
    OBJ_FLASHLIGHT_BATTERY,
    OBJ_POWER_METER,
} object_type_t;

typedef struct {
    int      id;
    object_type_t type;
    int      x, y;            /* Posición en pantalla */
    int      w, h;            /* Tamaño */
    int      vx, vy;          /* Velocidad */
    int      anim_frame;      /* Frame actual de animación */
    int      anim_timer;      /* Temporizador de animación */
    int      texture_id;      /* Textura asociada (ID del manifest) */
    int      visible;
    int      active;
    float    scale_x, scale_y;
    object_data_t data;       /* Valores y strings alterables */
    int      collision_x, collision_y;
    int      collision_w, collision_h;
    int      layer;           /* Capa de renderizado */
} object_t;

/* ========================================================================
   FRAME / ESCENA (equivalente a CRunFrame de Clickteam)
   ======================================================================== */
#define MAX_FRAME_OBJECTS 128

typedef struct {
    int      id;
    int      bg_texture_id;
    object_t objects[MAX_FRAME_OBJECTS];
    int      object_count;
    int      timer;
    int      width;           /* Ancho virtual de la escena */
    int      height;          /* Alto virtual de la escena */
} frame_t;

/* ========================================================================
   MOTOR PRINCIPAL (equivalente a CRun de Clickteam)
   ======================================================================== */
typedef struct {
    frame_t  current_frame;
    int      running;
    int      frame_count;     /* Contador de FPS */
    int      night;
    int      time_seconds;
    int      power;
    int      game_over;
    int      six_am;
    int      vbl_count;       /* Contador de VBL (vertical blank) */
} engine_t;

extern engine_t g_engine;

/* ========================================================================
   API DEL MOTOR
   ======================================================================== */

void engine_init(void);
void engine_run_loop(void);
void engine_load_frame(int frame_id);
void engine_add_object(object_type_t type, int x, int y, int texture_id);
object_t *engine_get_object(int id);
void engine_update_objects(void);
void engine_render_objects(void);
int  engine_collides(object_t *a, object_t *b);

/* Temporizadores */
int engine_timer_expired(int *timer, int frames);
void engine_timer_reset(int *timer, int frames);

/* Gestión de escenas */
void engine_switch_frame(int frame_id);

#endif /* ENGINE_H */
