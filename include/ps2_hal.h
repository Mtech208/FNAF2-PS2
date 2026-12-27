#ifndef PS2_HAL_H
#define PS2_HAL_H

#include <gsKit.h>
#include <gsToolkit.h>
#include <dmaKit.h>
#include <audsrv.h>
#include <libpad.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

/* ---------- Modos de video ---------- */
typedef enum {
    GSMODE_NTSC = 0,   /* 640x448 @ 60 Hz */
    GSMODE_PAL  = 1,   /* 640x512 @ 50 Hz */
} gs_mode_t;

/* ---------- Formatos de textura GS nativa ---------- */
typedef enum {
    TEX_PSM_PAL8 = 0,  /* 8-bit indexado + paleta (1 byte/pixel + 1KB paleta) */
    TEX_PSM_CT16  = 1, /* 16-bit RGB565 (2 bytes/pixel) */
    TEX_PSM_CT32  = 2, /* 32-bit RGBA8888 (4 bytes/pixel) */
} tex_psm_t;

/* ---------- Cabecera de archivo .gs2 (formato nativo GS) ---------- */
#define GS2_MAGIC 0x54325347  /* "GS2T" LE */

typedef struct {
    unsigned int magic;        /* GS2_MAGIC */
    unsigned int width;
    unsigned int height;
    unsigned int psm;          /* 0=PAL8, 1=CT16, 2=CT32 */
    unsigned int palette_entries; /* 0 si CT */
} gs2_header_t;

/* ---------- Textura gestionada en VRAM ---------- */
typedef struct {
    int      id;               /* ID del asset (índice en manifest) */
    int      width;            /* ancho real (PoT) */
    int      height;           /* alto real (PoT) */
    int      orig_w;           /* ancho original del asset */
    int      orig_h;           /* alto original del asset */
    float    u_scale;          /* factor UV para mapear real->PoT */
    float    v_scale;
    GSGLOBAL *gs;              /* contexto gsKit */
    GSTEXTURE texture;         /* textura gsKit */
    tex_psm_t psm;             /* formato de textura */
    int      vram_used;        /* bytes ocupados en VRAM */
    int      vram_clut_used;   /* bytes de paleta en VRAM (PAL8) */
    int      loaded;           /* 1 si está en VRAM */
    int      frame_used;       /* último frame en que se usó (LRU) */
    int      needs_upload;     /* 1 si hay que re-subir a VRAM */
    int      pinned;           /* 1 = nunca expulsar por LRU */
} ps2_texture_t;

/* ---------- Configuración de audio ---------- */
#define AUDIO_SAMPLE_RATE 22050

/* ---------- Límites ---------- */
#define MAX_TEXTURES 384
#define TEX_CACHE_RAM_LIMIT (15 * 1024 * 1024) /* 15 MB en EE RAM (audio 8-bit deja ~13 MB libres) */
#define VRAM_TOTAL_BYTES (4 * 1024 * 1024)     /* 4 MB eDRAM */
#define VRAM_RESERVED_CLUT (256 * 1024)        /* 256 KB reservado para paletas */

/* ---------- API pública ---------- */

/* Inicialización / apagado del sistema */
void console_init(void);
void ps2_fs_init(const char *argv0);
const char *ps2_resolve_path(const char *path, char *buf, int buf_sz);
void gs_hal_pool_init(void);
int  gs_init(gs_mode_t mode, int width, int height);
void gs_shutdown(void);
void gs_begin_frame(void);
void gs_end_frame(void);
void gs_sync_vblank(void);
void gs_clear(unsigned char r, unsigned char g, unsigned char b, unsigned char a);

/* Renderizado 2D */
void gs_draw_sprite(int tex_id, float x, float y, float w, float h,
                    float u0, float v0, float u1, float v1,
                    unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void gs_draw_rect(float x, float y, float w, float h,
                  unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void gs_draw_sprite_test(float cx, float cy);
void gs_print(int x, int y, const char *fmt, ...);
void gs_print_scaled(int x, int y, float scale, const char *fmt, ...);

/* Iconos de botones PlayStation (0=Triángulo, 1=Círculo, 2=Equis, 3=Cuadrado) */
#define PS2_ICON_TRIANGLE 0
#define PS2_ICON_CIRCLE   1
#define PS2_ICON_CROSS    2
#define PS2_ICON_SQUARE   3
void gs_draw_ps2_icon(int icon, float cx, float cy, float radius);

/* Gestión de VRAM con streaming (formato GS nativo .gs2) */
int  ps2_texture_load(int tex_id, const char *path, tex_psm_t preferred_psm);
void ps2_texture_pin(int tex_id);
void ps2_texture_free(int tex_id);
void ps2_texture_flush_unused(int current_frame);
int  ps2_vram_used(void);
int  ps2_vram_free(void);

/* Audio SPU2 (audsrv) */
int  audio_init(void);
void audio_shutdown(void);
void audio_update(void);
void audio_play_sfx(int sfx_id, int loop, int volume);
void audio_stop_sfx(int sfx_id);   /* id>=804: ese sonido; id<0: todos */
int  audio_is_playing(int sfx_id);
void audio_set_master_volume(int volume);
/* Canales logicos de Fusion (0..31): un sonido por canal, muchos canales a la vez */
void audio_ch_play(int ch, int snd, int loop, int volume);   /* ACT_PLAYCHANNEL / ACT_PLAYLOOPCHANNEL */
void audio_ch_volume(int ch, int volume);                     /* ACT_SETCHANNELVOL */
void audio_ch_stop(int ch);
int  audio_ch_active(int ch);

/* Controles DualShock 2 (libpad) */
void pad_init(void);
void pad_shutdown(void);
void pad_update(void);
int  pad_pressed(int button);
int  pad_held(int button);
float pad_stick_lx(void);   /* -1.0 .. 1.0 */
float pad_stick_ly(void);

/* Botones (máscara libpad) */
#define PAD_SELECT  0x0001
#define PAD_L3      0x0002
#define PAD_R3      0x0004
#define PAD_START   0x0008
#define PAD_UP      0x0010
#define PAD_RIGHT   0x0020
#define PAD_DOWN    0x0040
#define PAD_LEFT    0x0080
#define PAD_L2      0x0100
#define PAD_R2      0x0200
#define PAD_L1      0x0400
#define PAD_R1      0x0800
#define PAD_TRIANGLE 0x1000
#define PAD_CIRCLE    0x2000
#define PAD_CROSS     0x4000
#define PAD_SQUARE    0x8000

#endif /* PS2_HAL_H */
