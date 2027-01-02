#include "ps2_hal.h"
#include <ps2_cdfs_driver.h>
#include <libcdvd.h>
#include <stdlib.h>
#include <malloc.h>
#include <unistd.h>
#include <fcntl.h>
#include <loadfile.h>
#include <kernel.h>

/* ============ Estado global gsKit ============ */
static GSGLOBAL *gs_global = NULL;
static GSFONTM  *gs_fontm  = NULL;
static int      gs_width  = 640;
static int      gs_height = 448;
static char     padBuf[256] __attribute__((aligned(64)));

/* Pool estático de texturas (sin malloc en runtime) */
#define TEX_SLOT_MAP_MAX 1024
static ps2_texture_t g_textures[MAX_TEXTURES];
static short         g_tex_slot_map[TEX_SLOT_MAP_MAX];
static int           g_texture_count = 0;
static int           g_current_frame = 0;
static int           g_vram_used = 0;
static int           g_vram_clut_used = 0;

/* Estado de audio */
static int g_audio_initialized = 0;

/* Estado de pads */
static unsigned short g_pad_pressed = 0;
static unsigned short g_pad_held    = 0;
static float          g_stick_lx    = 0.0f;
static float          g_stick_ly    = 0.0f;

/* ============ Utilidades de archivo (host:/ mass:) ============ */
static char g_fs_prefix[128] = "host:";

void ps2_fs_init(const char *argv0)
{
    int is_disc = (argv0 && (strncmp(argv0, "cdrom0:", 7) == 0 || strncmp(argv0, "cdfs:", 5) == 0));
    if (is_disc) {
        sceCdInit(SCECdINIT);
        sceCdDiskReady(0);
        init_cdfs_driver();
        static const char *disc_prefixes[] = { "cdfs:/", "cdfs:" };
        for (int i = 0; i < 2; i++) {
            char resolved[256];
            snprintf(g_fs_prefix, sizeof(g_fs_prefix), "%s", disc_prefixes[i]);
            const char *rtest = ps2_resolve_path("host:assets_ps2/gfx/tex_319.gs2", resolved, sizeof(resolved));
            int fd = open(rtest, O_RDONLY);
            if (fd >= 0) {
                close(fd);
                printf("FS prefix desde argv[0] (ISO): %s\n", g_fs_prefix);
                return;
            }
        }
        snprintf(g_fs_prefix, sizeof(g_fs_prefix), "cdfs:/");
        printf("FS prefix fallback (ISO): %s\n", g_fs_prefix);
        return;
    }
    /* Si se lanzó desde USB/MC/HDD (mass:/ruta/fnaf2.elf), usar esa misma carpeta */
    if (argv0 && strncmp(argv0, "host:", 5) != 0) {
        const char *slash = strrchr(argv0, '/');
        const char *colon = strchr(argv0, ':');
        const char *cut = slash ? slash : colon;
        if (cut && (size_t)(cut - argv0 + 1) < sizeof(g_fs_prefix)) {
            size_t len = (size_t)(cut - argv0 + 1);
            memcpy(g_fs_prefix, argv0, len);
            g_fs_prefix[len] = '\0';
            printf("FS prefix desde argv[0]: %s\n", g_fs_prefix);
            return;
        }
    }
    /* Probar rutas candidatas (PCSX2 host:, USB carpeta, USB raíz, ISO cdfs:) */
    static const char *prefixes[] = {
        "host:",
        "mass:/FNAF2 PS2 FILES/",
        "mass:FNAF2 PS2 FILES/",
        "mass:/",
        "mass:",
        "cdfs:/",
        "cdfs:"
    };
    int cdfs_ready = 0;
    for (int i = 0; i < (int)(sizeof(prefixes) / sizeof(prefixes[0])); i++) {
        char resolved[256];
        if (!cdfs_ready && strncmp(prefixes[i], "cdfs:", 5) == 0) {
            sceCdInit(SCECdINIT);
            sceCdDiskReady(0);
            init_cdfs_driver();
            cdfs_ready = 1;
        }
        snprintf(g_fs_prefix, sizeof(g_fs_prefix), "%s", prefixes[i]);
        const char *rtest = ps2_resolve_path("host:assets_ps2/gfx/tex_319.gs2", resolved, sizeof(resolved));
        int fd = open(rtest, O_RDONLY);
        if (fd >= 0) {
            close(fd);
            printf("FS prefix detectado: %s\n", g_fs_prefix);
            return;
        }
    }
    snprintf(g_fs_prefix, sizeof(g_fs_prefix), "host:");
}

const char *ps2_resolve_path(const char *path, char *buf, int buf_sz)
{
    if (!path || !buf || buf_sz <= 0) return path;
    if (strncmp(path, "host:", 5) == 0) {
        if (strncmp(g_fs_prefix, "cdfs:", 5) == 0) {
            const char *rel = path + 5;
            while (*rel == '/' || *rel == '\\') rel++;
            int pos = snprintf(buf, (size_t)buf_sz, "%s", g_fs_prefix);
            for (; *rel && pos < buf_sz - 1; rel++) {
                char c = *rel;
                if (c == '\\') c = '/';
                else if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
                buf[pos++] = c;
            }
            buf[pos] = '\0';
            return buf;
        }
        snprintf(buf, (size_t)buf_sz, "%s%s", g_fs_prefix, path + 5);
        return buf;
    }
    return path;
}

static int file_read_all(const char *path, unsigned char **out_data, int *out_size)
{
    char resolved[256];
    const char *rpath = ps2_resolve_path(path, resolved, sizeof(resolved));
    int fd = open(rpath, O_RDONLY);
    if (fd < 0) return -1;

    off_t sz = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    if (sz <= 0) { close(fd); return -1; }

    unsigned char *buf = (unsigned char *)malloc(sz);
    if (!buf) { close(fd); return -1; }

    int total = 0;
    while (total < sz) {
        int r = read(fd, buf + total, sz - total);
        if (r <= 0) break;
        total += r;
    }
    close(fd);

    if (total != sz) {
        free(buf);
        return -1;
    }

    *out_data = buf;
    *out_size = total;
    return 0;
}

/* ============ Consola (printf vía host:/ps2link) ============ */

void console_init(void)
{
    (void)printf;
}

/* ============ gsKit / video ============ */

int gs_init(gs_mode_t mode, int width, int height)
{
    gs_width  = width;
    gs_height = height;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gs_global = gsKit_init_global();
    if (!gs_global) {
        return 0;
    }

    gs_global->PSM = GS_PSM_CT24;
    gs_global->PSMZ = GS_PSMZ_16S;
    gs_global->DoubleBuffering = GS_SETTING_ON;
    gs_global->ZBuffering = GS_SETTING_OFF;
    gs_global->Mode = (mode == GSMODE_PAL) ? GS_MODE_PAL : GS_MODE_NTSC;
    gs_global->Interlace = GS_INTERLACED;
    gs_global->Field = GS_FIELD;
    gs_global->Width  = width;
    gs_global->Height = height;

    gsKit_init_screen(gs_global);
    gsKit_mode_switch(gs_global, GS_ONESHOT);
    gs_global->PrimAlphaEnable = GS_SETTING_ON;
    gsKit_set_primalpha(gs_global, GS_SETREG_ALPHA(0, 1, 0, 1, 0), 0);
    gsKit_set_test(gs_global, GS_ATEST_ON);
    gsKit_TexManager_init(gs_global);
    gs_fontm = gsKit_init_fontm();
    if (gs_fontm) {
        gsKit_fontm_upload(gs_global, gs_fontm);
    }
    gsKit_clear(gs_global, GS_SETREG_RGBAQ(0x00, 0x00, 0x00, 0x80, 0x00));

    return 1;
}

static void free_texture_mem(ps2_texture_t *t)
{
    if (t->loaded > 0) {
        gsKit_TexManager_free(gs_global, &t->texture);
    }
    if (t->texture.Mem) {
        free(t->texture.Mem);
        t->texture.Mem = NULL;
    }
    if (t->texture.Clut) {
        free(t->texture.Clut);
        t->texture.Clut = NULL;
    }
    if ((unsigned)t->id < TEX_SLOT_MAP_MAX && g_tex_slot_map[t->id] >= 0 &&
        &g_textures[g_tex_slot_map[t->id]] == t) {
        g_tex_slot_map[t->id] = -1;
    }
    t->texture.Vram = 0;
    t->texture.VramClut = 0;
    t->loaded = 0;
    t->vram_used = 0;
    t->vram_clut_used = 0;
    t->id = -1;
    t->needs_upload = 0;
    t->pinned = 0;
}

void gs_shutdown(void)
{
    int i;
    for (i = 0; i < g_texture_count; i++) {
        if (g_textures[i].loaded) {
            free_texture_mem(&g_textures[i]);
        }
    }
    g_texture_count = 0;
    g_vram_used = 0;
    g_vram_clut_used = 0;

    if (gs_global) {
        gsKit_vram_clear(gs_global);
        gsKit_sync_flip(gs_global);
    }
}

void gs_begin_frame(void)
{
    gsKit_clear(gs_global, GS_SETREG_RGBAQ(0x00, 0x00, 0x00, 0x80, 0x00));
}

void gs_end_frame(void)
{
    gsKit_queue_exec(gs_global);
    gsKit_sync_flip(gs_global);
    gsKit_TexManager_nextFrame(gs_global);
    g_current_frame++;
}

void gs_sync_vblank(void)
{
}

void gs_clear(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    gsKit_clear(gs_global, GS_SETREG_RGBAQ(r, g, b, (unsigned char)((a + 1) >> 1), 0x00));
}

/* ============ Gestión de VRAM (streaming con formato GS nativo) ============ */

static int vram_size_for_psm(int w, int h, tex_psm_t psm)
{
    switch (psm) {
        case TEX_PSM_PAL8: return w * h;           /* 1 byte/pixel */
        case TEX_PSM_CT16: return w * h * 2;       /* 2 bytes/pixel */
        case TEX_PSM_CT32: return w * h * 4;       /* 4 bytes/pixel */
        default: return w * h * 2;
    }
}

static int vram_clut_size_for_psm(tex_psm_t psm)
{
    return (psm == TEX_PSM_PAL8) ? 1024 : 0;  /* 256 colores * 4 bytes */
}

static int texture_find_slot(int tex_id)
{
    if ((unsigned)tex_id < TEX_SLOT_MAP_MAX) {
        return g_tex_slot_map[tex_id];
    }
    for (int i = 0; i < g_texture_count; i++) {
        if (g_textures[i].id == tex_id) {
            return i;
        }
    }
    return -1;
}

static int texture_alloc_slot(int tex_id)
{
    for (int i = 0; i < MAX_TEXTURES; i++) {
        if (g_textures[i].id == -1 || g_textures[i].loaded == 0) {
            if ((unsigned)g_textures[i].id < TEX_SLOT_MAP_MAX) {
                g_tex_slot_map[g_textures[i].id] = -1;
            }
            g_textures[i].id = tex_id;
            g_textures[i].loaded = 0;
            g_textures[i].vram_used = 0;
            g_textures[i].vram_clut_used = 0;
            g_textures[i].frame_used = 0;
            g_textures[i].needs_upload = 1;
            g_textures[i].pinned = 0;
            g_textures[i].texture.Mem = NULL;
            g_textures[i].texture.Clut = NULL;
            g_textures[i].texture.Vram = 0;
            g_textures[i].texture.VramClut = 0;
            if ((unsigned)tex_id < TEX_SLOT_MAP_MAX) {
                g_tex_slot_map[tex_id] = (short)i;
            }
            if (i >= g_texture_count) {
                g_texture_count = i + 1;
            }
            return i;
        }
    }
    return -1;
}

int ps2_texture_load(int tex_id, const char *path, tex_psm_t preferred_psm)
{
    int slot = texture_find_slot(tex_id);
    if (slot < 0) {
        slot = texture_alloc_slot(tex_id);
        if (slot < 0) return -1;
    }

    ps2_texture_t *t = &g_textures[slot];
    if (t->loaded < 0) return -1; /* Caché negativa: archivo inexistente/inválido */
    if (t->loaded > 0 && !t->needs_upload) {
        t->frame_used = g_current_frame;
        return 0;
    }

    /* Mantener caché de texturas en EE RAM bajo TEX_CACHE_RAM_LIMIT (sin expulsar texturas fijas) */
    int max_age = 2;
    while (g_vram_used > TEX_CACHE_RAM_LIMIT) {
        int oldest_slot = -1;
        int oldest_frame = g_current_frame;
        for (int i = 0; i < g_texture_count; i++) {
            if (i != slot && g_textures[i].loaded > 0 && !g_textures[i].pinned &&
                g_textures[i].frame_used < g_current_frame - max_age &&
                g_textures[i].frame_used <= oldest_frame) {
                oldest_frame = g_textures[i].frame_used;
                oldest_slot = i;
            }
        }
        if (oldest_slot < 0) {
            if (max_age > 0) { max_age = 0; continue; }
            break;
        }
        g_vram_used -= g_textures[oldest_slot].vram_used;
        g_vram_clut_used -= g_textures[oldest_slot].vram_clut_used;
        free_texture_mem(&g_textures[oldest_slot]);
    }

    /* Abrir .gs2 y leer cabecera + paleta sin duplicar el archivo entero en EE RAM */
    char resolved[256];
    const char *rpath = ps2_resolve_path(path, resolved, sizeof(resolved));
    int fd = open(rpath, O_RDONLY);
    if (fd < 0) { t->loaded = -1; return -1; }

    off_t fsz = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    int file_size = (int)fsz;
    if (file_size < (int)sizeof(gs2_header_t)) { close(fd); t->loaded = -1; return -1; }

    gs2_header_t hdr_val;
    if (read(fd, &hdr_val, sizeof(hdr_val)) != (int)sizeof(hdr_val) || hdr_val.magic != GS2_MAGIC) {
        close(fd);
        t->loaded = -1;
        return -1;
    }
    gs2_header_t *hdr = &hdr_val;

    /* Determinar PSM efectivo (usar preferred si es válido, si no el del archivo) */
    tex_psm_t psm = preferred_psm;
    if (psm < 0 || psm > 2) psm = (tex_psm_t)hdr->psm;

    int w = hdr->width;
    int h = hdr->height;
    int psm_vram = vram_size_for_psm(w, h, psm);
    int psm_clut = vram_clut_size_for_psm(psm);

    /* Leer paleta si existe */
    unsigned char pal_buf[256 * 4];
    int n_pal = (hdr->palette_entries > 256) ? 256 : (int)hdr->palette_entries;
    if (hdr->palette_entries > 0) {
        int pal_bytes = (int)hdr->palette_entries * 4;
        int read_pal = n_pal * 4;
        if (read(fd, pal_buf, read_pal) != read_pal) { close(fd); return -1; }
        if (pal_bytes > read_pal) lseek(fd, pal_bytes - read_pal, SEEK_CUR);
    }

    int hdr_bytes = (int)sizeof(gs2_header_t) + (int)(hdr->palette_entries * 4);
    int pix_bytes = file_size - hdr_bytes;
    if (pix_bytes <= 0) { close(fd); return -1; }

    /* Liberar textura anterior si existe */
    if (t->loaded) {
        g_vram_used -= t->vram_used;
        g_vram_clut_used -= t->vram_clut_used;
        free_texture_mem(t);
    }

    /* Configurar GSTEXTURE para gsKit_TexManager (Delayed = 1) */
    memset(&t->texture, 0, sizeof(t->texture));
    t->texture.Width = w;
    t->texture.Height = h;
    t->texture.TBW = (u32)((w + 63) / 64);
    if (t->texture.TBW == 0) t->texture.TBW = 1;
    t->texture.PSM = (psm == TEX_PSM_PAL8) ? GS_PSM_T8 :
                     (psm == TEX_PSM_CT16) ? GS_PSM_CT16 : GS_PSM_CT32;
    t->texture.ClutPSM = GS_PSM_CT32;
    t->texture.Filter = GS_FILTER_LINEAR;
    t->texture.Delayed = 1;

    /* Asignar buffer de píxeles (si falla por fragmentación/RAM, desalojar texturas viejas y reintentar) */
    u32 *mem_buf = (u32 *)memalign(128, (size_t)pix_bytes);
    while (!mem_buf) {
        int oldest_slot = -1;
        int oldest_frame = g_current_frame;
        for (int i = 0; i < g_texture_count; i++) {
            if (i != slot && g_textures[i].loaded > 0 && !g_textures[i].pinned &&
                g_textures[i].frame_used < g_current_frame - 1 &&
                g_textures[i].frame_used <= oldest_frame) {
                oldest_frame = g_textures[i].frame_used;
                oldest_slot = i;
            }
        }
        if (oldest_slot < 0) break;
        g_vram_used -= g_textures[oldest_slot].vram_used;
        g_vram_clut_used -= g_textures[oldest_slot].vram_clut_used;
        free_texture_mem(&g_textures[oldest_slot]);
        g_textures[oldest_slot].id = -1;
        mem_buf = (u32 *)memalign(128, (size_t)pix_bytes);
    }
    if (!mem_buf) { close(fd); return -1; }

    int total = 0;
    unsigned char *dst_px = (unsigned char *)mem_buf;
    while (total < pix_bytes) {
        int r = read(fd, dst_px + total, pix_bytes - total);
        if (r <= 0) break;
        total += r;
    }
    close(fd);
    if (total != pix_bytes) {
        free(mem_buf);
        return -1;
    }
    t->texture.Mem = mem_buf;

    if (psm_clut > 0 && n_pal > 0) {
        u32 *clut_buf = (u32 *)memalign(128, 1024);
        if (!clut_buf) {
            free(mem_buf);
            t->texture.Mem = NULL;
            return -1;
        }
        memset(clut_buf, 0, 1024);
        unsigned char *clut_dst = (unsigned char *)clut_buf;
        for (int i = 0; i < n_pal; i++) {
            /* PS2 GS CSM1 palette swizzle: swap bits 3 y 4 (grupos de 8) + alpha 0..128 */
            int dst_idx = (i & ~0x18) | ((i & 0x08) << 1) | ((i & 0x10) >> 1);
            const unsigned char *s = pal_buf + i * 4;
            unsigned char *d = clut_dst + dst_idx * 4;
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
            d[3] = (unsigned char)((s[3] + 1) >> 1);
        }
        t->texture.Clut = clut_buf;
    }

    t->width   = w;
    t->height  = h;
    t->orig_w  = w;
    t->orig_h  = h;
    t->vram_used   = psm_vram;
    t->vram_clut_used = psm_clut;
    t->psm   = psm;
    t->loaded = 1;
    t->needs_upload = 0;
    t->frame_used = g_current_frame;
    t->u_scale = 1.0f;
    t->v_scale = 1.0f;

    g_vram_used += psm_vram;
    g_vram_clut_used += psm_clut;

    return 0;
}

void ps2_texture_pin(int tex_id)
{
    int slot = texture_find_slot(tex_id);
    if (slot >= 0 && g_textures[slot].loaded > 0) {
        g_textures[slot].pinned = 1;
    }
}

void ps2_texture_free(int tex_id)
{
    int slot = texture_find_slot(tex_id);
    if (slot < 0) return;
    ps2_texture_t *t = &g_textures[slot];
    if (t->loaded) {
        g_vram_used -= t->vram_used;
        g_vram_clut_used -= t->vram_clut_used;
        free_texture_mem(t);
    }
}

void ps2_texture_flush_unused(int current_frame)
{
    int i;
    /* Con Delayed=1 las texturas viven en RAM EE (32 MB) y gsKit_TexManager gestiona
     * los 4 MB de VRAM bajo demanda. Presupuesto de caché en EE RAM = 14 MB y respetar pinned. */
    const int EE_TEX_CACHE_MAX = 14 * 1024 * 1024;
    int target_reduce = (g_vram_used + g_vram_clut_used) - EE_TEX_CACHE_MAX;
    if (target_reduce <= 0) return;

    /* Primera pasada: liberar las no usadas en >60 frames (~1s) que no estén fijadas */
    for (i = 0; i < g_texture_count; i++) {
        ps2_texture_t *t = &g_textures[i];
        if (t->loaded && !t->pinned && (current_frame - t->frame_used) > 60) {
            g_vram_used -= t->vram_used;
            g_vram_clut_used -= t->vram_clut_used;
            free_texture_mem(t);
            target_reduce -= t->vram_used + t->vram_clut_used;
            if (target_reduce <= 0) return;
        }
    }

    /* Segunda pasada: liberar la más antigua no fijada */
    int oldest = -1;
    int oldest_frame = 0x7FFFFFFF;
    for (i = 0; i < g_texture_count; i++) {
        ps2_texture_t *t = &g_textures[i];
        if (t->loaded && !t->pinned && t->frame_used < oldest_frame) {
            oldest_frame = t->frame_used;
            oldest = i;
        }
    }
    if (oldest >= 0) {
        ps2_texture_t *t = &g_textures[oldest];
        g_vram_used -= t->vram_used;
        g_vram_clut_used -= t->vram_clut_used;
        free_texture_mem(t);
    }
}

int ps2_vram_used(void)
{
    return g_vram_used + g_vram_clut_used;
}

int ps2_vram_free(void)
{
    return VRAM_TOTAL_BYTES - VRAM_RESERVED_CLUT - ps2_vram_used();
}

/* ============ Renderizado 2D ============ */

void gs_draw_sprite(int tex_id, float x, float y, float w, float h,
                    float u0, float v0, float u1, float v1,
                    unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    int slot = texture_find_slot(tex_id);
    if (slot < 0 || g_textures[slot].loaded <= 0) return;

    ps2_texture_t *t = &g_textures[slot];
    t->frame_used = g_current_frame;

    gsKit_TexManager_bind(gs_global, &t->texture);

    gsKit_prim_sprite_texture(gs_global, &t->texture,
                              x, y,
                              u0 * (float)t->texture.Width, v0 * (float)t->texture.Height,
                              x + w, y + h,
                              u1 * (float)t->texture.Width, v1 * (float)t->texture.Height,
                              0,
                              GS_SETREG_RGBAQ((unsigned char)((r + 1) >> 1),
                                              (unsigned char)((g + 1) >> 1),
                                              (unsigned char)((b + 1) >> 1),
                                              (unsigned char)((a + 1) >> 1), 0x00));
}

void gs_draw_rect(float x, float y, float w, float h,
                  unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    gsKit_prim_sprite(gs_global, x, y, x + w, y + h, 0,
                      GS_SETREG_RGBAQ(r, g, b, (unsigned char)((a + 1) >> 1), 0x00));
}

void gs_draw_sprite_test(float cx, float cy)
{
    gsKit_prim_sprite(gs_global,
                      cx - 40.0f, cy - 40.0f,
                      cx + 40.0f, cy + 40.0f,
                      0, GS_SETREG_RGBAQ(255, 0, 0, 0x80, 0x00));
}

void gs_print(int x, int y, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (gs_fontm) {
        gsKit_fontm_print_scaled(gs_global, gs_fontm,
                                 (float)x, (float)y, 0, 0.72f,
                                 GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0x00),
                                 buf);
    }
}

void gs_print_scaled(int x, int y, float scale, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (gs_fontm) {
        gsKit_fontm_print_scaled(gs_global, gs_fontm,
                                 (float)x, (float)y, 0, scale,
                                 GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0x00),
                                 buf);
    }
}

void gs_draw_ps2_icon(int icon, float cx, float cy, float radius)
{
    if (!gs_global || radius < 3.0f) return;
    static const char *icon_paths[4] = {
        "host:assets_ps2/gfx/ps2_btn_tri.gs2",
        "host:assets_ps2/gfx/ps2_btn_cir.gs2",
        "host:assets_ps2/gfx/ps2_btn_cross.gs2",
        "host:assets_ps2/gfx/ps2_btn_sq.gs2"
    };
    int idx = (icon >= 0 && icon < 4) ? icon : 3;
    int tid = 960 + idx;
    if (ps2_texture_load(tid, icon_paths[idx], TEX_PSM_PAL8) == 0) {
        float sz = radius * 2.2f;
        gs_draw_sprite(tid, cx - radius * 1.1f, cy - radius * 1.1f, sz, sz,
                       0.0f, 0.0f, 1.0f, 1.0f, 255, 255, 255, 255);
        return;
    }
    float r = radius;
    /* Fallback vectorial si faltan los .gs2 */
    u64 bg_col = GS_SETREG_RGBAQ(28, 28, 34, 0x70, 0x00);
    gsKit_prim_sprite(gs_global, cx - r, cy - r, cx + r, cy + r, 0, bg_col);
    float ir = r * 0.65f;
    if (icon == PS2_ICON_TRIANGLE) {
        u64 col = GS_SETREG_RGBAQ(70, 225, 130, 0x80, 0x00);
        float x0 = cx,            y0 = cy - ir;
        float x1 = cx + ir * 0.9f, y1 = cy + ir * 0.72f;
        float x2 = cx - ir * 0.9f, y2 = cy + ir * 0.72f;
        gsKit_prim_line(gs_global, x0, y0, x1, y1, 0, col);
        gsKit_prim_line(gs_global, x1, y1, x2, y2, 0, col);
        gsKit_prim_line(gs_global, x2, y2, x0, y0, 0, col);
        /* Doble trazo interior para mayor grosor en 480i */
        float ir2 = ir * 0.78f;
        float ix0 = cx,             iy0 = cy - ir2;
        float ix1 = cx + ir2 * 0.9f, iy1 = cy + ir2 * 0.72f;
        float ix2 = cx - ir2 * 0.9f, iy2 = cy + ir2 * 0.72f;
        gsKit_prim_line(gs_global, ix0, iy0, ix1, iy1, 0, col);
        gsKit_prim_line(gs_global, ix1, iy1, ix2, iy2, 0, col);
        gsKit_prim_line(gs_global, ix2, iy2, ix0, iy0, 0, col);
    } else if (icon == PS2_ICON_CIRCLE) {
        u64 col = GS_SETREG_RGBAQ(235, 85, 85, 0x80, 0x00);
        static const float cs[8][2] = {
            {1.0f, 0.0f}, {0.707f, 0.707f}, {0.0f, 1.0f}, {-0.707f, 0.707f},
            {-1.0f, 0.0f}, {-0.707f, -0.707f}, {0.0f, -1.0f}, {0.707f, -0.707f}
        };
        for (int k = 0; k < 8; k++) {
            int n = (k + 1) & 7;
            gsKit_prim_line(gs_global, cx + cs[k][0]*ir, cy + cs[k][1]*ir,
                            cx + cs[n][0]*ir, cy + cs[n][1]*ir, 0, col);
        }
    } else if (icon == PS2_ICON_CROSS) {
        u64 col = GS_SETREG_RGBAQ(95, 165, 245, 0x80, 0x00);
        float d = ir * 0.78f;
        gsKit_prim_line(gs_global, cx - d, cy - d, cx + d, cy + d, 0, col);
        gsKit_prim_line(gs_global, cx + d, cy - d, cx - d, cy + d, 0, col);
        gsKit_prim_line(gs_global, cx - d + 1, cy - d, cx + d + 1, cy + d, 0, col);
        gsKit_prim_line(gs_global, cx + d - 1, cy - d, cx - d - 1, cy + d, 0, col);
    } else {
        u64 col = GS_SETREG_RGBAQ(230, 125, 195, 0x80, 0x00);
        float d = ir * 0.75f;
        gsKit_prim_line(gs_global, cx - d, cy - d, cx + d, cy - d, 0, col);
        gsKit_prim_line(gs_global, cx + d, cy - d, cx + d, cy + d, 0, col);
        gsKit_prim_line(gs_global, cx + d, cy + d, cx - d, cy + d, 0, col);
        gsKit_prim_line(gs_global, cx - d, cy + d, cx - d, cy - d, 0, col);
    }
}

/* ============ Audio (audsrv / SPU2) ============ */
/* ============ Audio: mezclador por software con CANALES LOGICOS como Fusion ============
 * El original usa canales numerados (ACT_PLAYCHANNEL / ACT_PLAYLOOPCHANNEL /
 * ACT_SETCHANNELVOL): un canal reproduce un solo sonido a la vez, pero pueden sonar
 * muchos canales a la vez (ventilador, zumbido de linterna, ambiente, caja de musica,
 * respiracion de la mascara...). Antes solo habia 6 voces y cada bucle nuevo mataba a
 * los demas, por eso casi nada sonaba a la vez.
 * Voces 0..31 = canales logicos del original; 32..39 = sonidos sueltos (menu, etc.).
 * Salida fija: 22050 Hz, 16 bit, estereo. Cada sonido se carga a mono 16 bit. */
#define MIX_CHANNELS   40
#define MIX_LOGICAL    32
#define MIX_OUT_RATE   22050
#define MIX_CHUNK      512          /* frames estereo por envio (2048 bytes) */
#define SND_CACHE_MAX  24
#define SND_CACHE_LIMIT_SAMPLES (22050 * 8)   /* solo se cachean sonidos de <= 8 s */

typedef struct {
    int       active;
    int       id;
    int       loop;
    int       vol;                  /* 0..128 */
    short    *data;                 /* mono (16-bit signed o 8-bit unsigned si is_u8=1) */
    int       len;                  /* muestras */
    int       cached;               /* 1: 'data' pertenece a la cache (no liberar) */
    int       is_u8;                /* 1: PCM 8-bit sin signo (ahorra 50% RAM en llamadas) */
    unsigned long long pos;         /* 48.16 (evita desbordar a los ~2.97 s) */
    unsigned long long step;        /* 48.16 */
} mix_ch_t;

static mix_ch_t g_mix[MIX_CHANNELS];

typedef struct { int key; short *data; int len; int freq; int is_u8; unsigned stamp; } snd_cache_t;
static snd_cache_t g_snd_cache[SND_CACHE_MAX];
static unsigned g_snd_stamp = 0;

static void mix_free_channel(mix_ch_t *c)
{
    if (c->data && !c->cached) free(c->data);
    c->data = NULL;
    c->active = 0;
    c->cached = 0;
    c->id = -1;
}

static void evict_textures_for_ram(int needed_bytes)
{
    int freed = 0;
    while (freed < needed_bytes) {
        int oldest_slot = -1;
        int oldest_frame = g_current_frame + 1;
        for (int i = 0; i < g_texture_count; i++) {
            if (g_textures[i].loaded > 0 && !g_textures[i].pinned &&
                g_textures[i].frame_used < g_current_frame - 1 &&
                g_textures[i].frame_used < oldest_frame) {
                oldest_frame = g_textures[i].frame_used;
                oldest_slot = i;
            }
        }
        if (oldest_slot < 0) break;
        freed += g_textures[oldest_slot].vram_used + g_textures[oldest_slot].vram_clut_used;
        g_vram_used -= g_textures[oldest_slot].vram_used;
        g_vram_clut_used -= g_textures[oldest_slot].vram_clut_used;
        free_texture_mem(&g_textures[oldest_slot]);
    }
}

/* Lee un WAV PCM (8/16 bit, 1 o 2 canales) en mono. 8-bit mono queda en 8-bit (is_u8=1). */
static short *load_wav_mono(const char *path, int *out_frames, int *out_freq, int *out_u8)
{
    *out_u8 = 0;
    unsigned char *raw = NULL;
    int raw_sz = 0;
    if (file_read_all(path, &raw, &raw_sz) != 0 || raw_sz < 44) {
        if (raw) free(raw);
        evict_textures_for_ram(2 * 1024 * 1024);
        if (file_read_all(path, &raw, &raw_sz) != 0 || raw_sz < 44) {
            if (raw) free(raw);
            return NULL;
        }
    }
    int freq = 22050, bits = 16, channels = 1;
    const unsigned char *pcm = NULL;
    int pcm_len = 0;
    int off = 12;
    while (off + 8 <= raw_sz) {
        unsigned int cid = (unsigned int)raw[off] | ((unsigned int)raw[off+1] << 8) |
                           ((unsigned int)raw[off+2] << 16) | ((unsigned int)raw[off+3] << 24);
        int csz = (int)((unsigned int)raw[off+4] | ((unsigned int)raw[off+5] << 8) |
                        ((unsigned int)raw[off+6] << 16) | ((unsigned int)raw[off+7] << 24));
        if (cid == 0x20746d66 && csz >= 16 && off + 8 + csz <= raw_sz) {           /* 'fmt ' */
            channels = raw[off+10] | (raw[off+11] << 8);
            freq     = raw[off+12] | (raw[off+13] << 8) | (raw[off+14] << 16) | (raw[off+15] << 24);
            bits     = raw[off+22] | (raw[off+23] << 8);
        } else if (cid == 0x61746164 && csz > 0) {                                  /* 'data' */
            pcm = raw + off + 8;
            pcm_len = (off + 8 + csz <= raw_sz) ? csz : (raw_sz - off - 8);
            break;
        }
        off += 8 + csz + (csz & 1);
    }
    if (!pcm || pcm_len <= 0 || (bits != 16 && bits != 8) || channels < 1 || channels > 2 || freq <= 0) {
        free(raw);
        return NULL;
    }
    int bps = bits / 8;
    int frames = pcm_len / (bps * channels);
    if (frames <= 0) { free(raw); return NULL; }
    if (bits == 16 && channels == 1) {
        size_t pcm_bytes = (size_t)frames * 2;
        memmove(raw, pcm, pcm_bytes);
        short *shrunk = (short *)realloc(raw, pcm_bytes);
        *out_frames = frames;
        *out_freq = freq;
        return shrunk ? shrunk : (short *)raw;
    }
    if (bits == 8 && channels == 1) {
        memmove(raw, pcm, (size_t)frames);
        unsigned char *shrunk = (unsigned char *)realloc(raw, (size_t)frames);
        *out_frames = frames;
        *out_freq = freq;
        *out_u8 = 1;
        return shrunk ? (short *)shrunk : (short *)raw;
    }
    short *mono = (short *)malloc((size_t)frames * 2);
    if (!mono) {
        evict_textures_for_ram(frames * 2);
        mono = (short *)malloc((size_t)frames * 2);
    }
    if (!mono) { free(raw); return NULL; }
    for (int i = 0; i < frames; i++) {
        int l = 0;
        if (bits == 8) {
            l = ((int)pcm[i * channels] - 128) << 8;
            if (channels == 2) {
                int r = ((int)pcm[i * 2 + 1] - 128) << 8;
                l = (l + r) / 2;
            }
        } else {
            l = (short)(pcm[i * 2 * channels] | (pcm[i * 2 * channels + 1] << 8));
            if (channels == 2) {
                int r = (short)(pcm[i * 4 + 2] | (pcm[i * 4 + 3] << 8));
                l = (l + r) / 2;
            }
        }
        mono[i] = (short)l;
    }
    free(raw);
    *out_frames = frames;
    *out_freq = freq;
    return mono;
}

/* Carga con cache LRU (clave = id de sonido). Devuelve 1 si 'data' es de la cache. */
static int load_snd_cached(int key, const char *path, short **data, int *frames, int *freq, int *is_u8)
{
    for (int i = 0; i < SND_CACHE_MAX; i++)
        if (g_snd_cache[i].data && g_snd_cache[i].key == key) {
            g_snd_cache[i].stamp = ++g_snd_stamp;
            *data = g_snd_cache[i].data; *frames = g_snd_cache[i].len;
            *freq = g_snd_cache[i].freq; *is_u8 = g_snd_cache[i].is_u8;
            return 1;
        }
    short *d = load_wav_mono(path, frames, freq, is_u8);
    if (!d) { *data = NULL; return 0; }
    *data = d;
    if (*frames > SND_CACHE_LIMIT_SAMPLES) return 0;       /* llamadas largas: no se cachean */
    int slot = -1;
    for (int i = 0; i < SND_CACHE_MAX; i++) if (!g_snd_cache[i].data) { slot = i; break; }
    if (slot < 0) {                                         /* LRU que no este sonando */
        unsigned best = 0xFFFFFFFFu;
        for (int i = 0; i < SND_CACHE_MAX; i++) {
            int busy = 0;
            for (int m = 0; m < MIX_CHANNELS; m++) if (g_mix[m].active && g_mix[m].data == g_snd_cache[i].data) busy = 1;
            if (!busy && g_snd_cache[i].stamp < best) { best = g_snd_cache[i].stamp; slot = i; }
        }
        if (slot < 0) return 0;
        free(g_snd_cache[slot].data);
        g_snd_cache[slot].data = NULL;
    }
    g_snd_cache[slot].key = key; g_snd_cache[slot].data = d; g_snd_cache[slot].len = *frames;
    g_snd_cache[slot].freq = *freq; g_snd_cache[slot].is_u8 = *is_u8; g_snd_cache[slot].stamp = ++g_snd_stamp;
    return 1;
}

int audio_init(void)
{
    if (g_audio_initialized) return 0;
    char irx_path[256];
    const char *irx = ps2_resolve_path("host:audsrv.irx", irx_path, sizeof(irx_path));
    int is_cdfs = (strncmp(irx, "cdfs:", 5) == 0);
    if ((is_cdfs ? SifLoadModule("cdrom0:\\AUDSRV.IRX;1", 0, NULL) : SifLoadModule(irx, 0, NULL)) < 0 &&
        (is_cdfs ? SifLoadModule(irx, 0, NULL) : SifLoadModule("cdrom0:\\AUDSRV.IRX;1", 0, NULL)) < 0 &&
        SifLoadModule("host:audsrv.irx", 0, NULL) < 0 &&
        SifLoadModule("mass:/FNAF2 PS2 FILES/audsrv.irx", 0, NULL) < 0 &&
        SifLoadModule("mass:audsrv.irx", 0, NULL) < 0) {
        printf("AVISO: audsrv.irx no encontrado (%s), audio desactivado\n", irx);
        return -1;
    }
    audsrv_init();
    for (int i = 0; i < MIX_CHANNELS; i++) { g_mix[i].data = NULL; g_mix[i].active = 0; g_mix[i].id = -1; g_mix[i].cached = 0; }
    for (int i = 0; i < SND_CACHE_MAX; i++) g_snd_cache[i].data = NULL;

    struct audsrv_fmt_t fmt;
    fmt.freq = MIX_OUT_RATE;
    fmt.bits = 16;
    fmt.channels = 2;
    audsrv_set_format(&fmt);
    audsrv_set_volume(MAX_VOLUME);
    g_audio_initialized = 1;
    return 0;
}

void audio_shutdown(void)
{
    if (!g_audio_initialized) return;
    audsrv_stop_audio();
    for (int i = 0; i < MIX_CHANNELS; i++) mix_free_channel(&g_mix[i]);
    for (int i = 0; i < SND_CACHE_MAX; i++) if (g_snd_cache[i].data) { free(g_snd_cache[i].data); g_snd_cache[i].data = NULL; }
    audsrv_quit();
    g_audio_initialized = 0;
}

void audio_update(void)
{
    if (!g_audio_initialized) return;

    mix_ch_t *act[MIX_CHANNELS];
    int n_act = 0;
    for (int i = 0; i < MIX_CHANNELS; i++) {
        if (g_mix[i].active) act[n_act++] = &g_mix[i];
    }

    static short out[MIX_CHUNK * 2];
    for (int iter = 0; iter < 4; iter++) {
        if (audsrv_available() < MIX_CHUNK * 4) break;

        /* Avanzar canales en silencio (vol == 0) sin mezclar muestra por muestra */
        mix_ch_t *audible[MIX_CHANNELS];
        int n_aud = 0;
        for (int k = 0; k < n_act; k++) {
            mix_ch_t *c = act[k];
            if (!c->active) continue;
            if (c->vol <= 0) {
                unsigned long long adv = c->step * (unsigned long long)MIX_CHUNK;
                unsigned long long tot = (unsigned long long)c->len << 16;
                c->pos += adv;
                if (c->pos >= tot) {
                    if (c->loop && tot > 0) c->pos %= tot;
                    else mix_free_channel(c);
                }
            } else {
                audible[n_aud++] = c;
            }
        }

        if (n_aud == 0) {
            memset(out, 0, sizeof(out));
        } else {
            for (int n = 0; n < MIX_CHUNK; n++) {
                int acc = 0;
                for (int k = 0; k < n_aud; k++) {
                    mix_ch_t *c = audible[k];
                    if (!c->active) continue;
                    int idx = (int)(c->pos >> 16);
                    if (idx >= c->len) {
                        if (c->loop) { c->pos = 0; idx = 0; }
                        else { mix_free_channel(c); continue; }
                    }
                    int s0, s1;
                    if (c->is_u8) {
                        const unsigned char *u8 = (const unsigned char *)c->data;
                        s0 = ((int)u8[idx] - 128) << 8;
                        s1 = (idx + 1 < c->len) ? (((int)u8[idx + 1] - 128) << 8) : s0;
                    } else {
                        s0 = c->data[idx];
                        s1 = (idx + 1 < c->len) ? c->data[idx + 1] : s0;
                    }
                    int frac = (int)(c->pos & 0xFFFF);
                    int s = s0 + (((s1 - s0) * frac) >> 16);
                    acc += (s * c->vol) >> 7;
                    c->pos += c->step;
                }
                if (acc > 32767) acc = 32767;
                if (acc < -32768) acc = -32768;
                out[n * 2]     = (short)acc;
                out[n * 2 + 1] = (short)acc;
            }
        }
        audsrv_play_audio((const char *)out, MIX_CHUNK * 4);
    }
}

/* Arranca un sonido en una voz concreta */
static void mix_start(int slot, int key, const char *path, int loop, int volume)
{
    short *data = NULL; int frames = 0, freq = 22050, is_u8 = 0;
    int cached = load_snd_cached(key, path, &data, &frames, &freq, &is_u8);
    if (!data) return;
    mix_free_channel(&g_mix[slot]);
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    g_mix[slot].data   = data;
    g_mix[slot].cached = cached;
    g_mix[slot].is_u8  = is_u8;
    g_mix[slot].len    = frames;
    g_mix[slot].pos    = 0;
    g_mix[slot].step   = ((unsigned long long)freq << 16) / MIX_OUT_RATE;
    g_mix[slot].loop   = loop ? 1 : 0;
    g_mix[slot].vol    = (volume * 128) / 100;
    g_mix[slot].id     = key;
    g_mix[slot].active = 1;
}

/* Sonidos sueltos (menu, llamadas, jumpscare...): usa voces 32..39 */
void audio_play_sfx(int sfx_id, int loop, int volume)
{
    if (!g_audio_initialized) return;
    if (sfx_id < 804 || sfx_id > 869) return;
    for (int i = MIX_LOGICAL; i < MIX_CHANNELS; i++)
        if (g_mix[i].active && g_mix[i].id == sfx_id && loop) return;      /* mismo bucle: no reiniciar */

    char path[128];
    snprintf(path, sizeof(path), "host:assets_ps2/sfx/sfx_%d.wav", sfx_id - 804);

    int slot = -1;
    for (int i = MIX_LOGICAL; i < MIX_CHANNELS; i++)
        if (g_mix[i].active && g_mix[i].id == sfx_id) { slot = i; break; }
    if (slot < 0) for (int i = MIX_LOGICAL; i < MIX_CHANNELS; i++) if (!g_mix[i].active) { slot = i; break; }
    if (slot < 0) for (int i = MIX_LOGICAL; i < MIX_CHANNELS; i++) if (!g_mix[i].loop) { slot = i; break; }
    if (slot < 0) slot = MIX_LOGICAL;
    mix_start(slot, sfx_id, path, loop, volume);
}

/* ---- Canales logicos de Fusion ----
 * snd = numero de sonido del banco del original (el que usa el volcado). Se busca primero
 * assets_ps2/snd/snd_<snd>.wav (generado por tools/fnaf2_sounds.py); si no existe se usa la
 * correspondencia snd->sfx_N de include/snd_map.h. */
int snd_map_lookup(int snd);                       /* game/snd_map.cpp: id de sfx (804..869) o -1 */

void audio_ch_play(int ch, int snd, int loop, int volume)
{
    static signed char have_snd[256];                /* 0 = sin comprobar, 1 = existe snd_N.wav, -1 = no existe */
    if (!g_audio_initialized || ch < 0 || ch >= MIX_LOGICAL || snd < 0 || snd >= 256) return;
    char path[128];
    int key = 10000 + snd;
    if (have_snd[snd] == 0) {
        char resolved[256];
        snprintf(path, sizeof(path), "host:assets_ps2/snd/snd_%d.wav", snd);
        const char *rpath = ps2_resolve_path(path, resolved, sizeof(resolved));
        if (strncmp(rpath, "cdfs:", 5) == 0 && snd_map_lookup(snd) >= 804 && snd_map_lookup(snd) <= 869) {
            have_snd[snd] = -1;
        } else {
            int fd = open(rpath, O_RDONLY);
            if (fd >= 0) {
                off_t sz = lseek(fd, 0, SEEK_END);
                close(fd);
                have_snd[snd] = (sz >= 44) ? 1 : -1;
            } else {
                have_snd[snd] = -1;
            }
        }
    }
    if (have_snd[snd] > 0) {
        snprintf(path, sizeof(path), "host:assets_ps2/snd/snd_%d.wav", snd);
    } else {
        int sfx = snd_map_lookup(snd);
        if (sfx < 804 || sfx > 869) return;          /* sin archivo ni correspondencia: silencio */
        snprintf(path, sizeof(path), "host:assets_ps2/sfx/sfx_%d.wav", sfx - 804);
        key = sfx;
    }
    mix_start(ch, key, path, loop, volume);
}

void audio_ch_volume(int ch, int volume)
{
    if (!g_audio_initialized || ch < 0 || ch >= MIX_LOGICAL) return;
    if (volume < 0) volume = 0;
    if (volume > 100) volume = 100;
    g_mix[ch].vol = (volume * 128) / 100;
}

void audio_ch_stop(int ch)
{
    if (!g_audio_initialized || ch < 0 || ch >= MIX_LOGICAL) return;
    mix_free_channel(&g_mix[ch]);
}

int audio_ch_active(int ch)
{
    return (ch >= 0 && ch < MIX_LOGICAL) ? g_mix[ch].active : 0;
}

/* sfx_id >= 804: detiene ese sonido; sfx_id < 0: detiene TODO */
void audio_stop_sfx(int sfx_id)
{
    if (!g_audio_initialized) return;
    for (int i = 0; i < MIX_CHANNELS; i++)
        if (g_mix[i].active && (sfx_id < 0 || g_mix[i].id == sfx_id))
            mix_free_channel(&g_mix[i]);
}

int audio_is_playing(int sfx_id)
{
    for (int i = 0; i < MIX_CHANNELS; i++)
        if (g_mix[i].active && g_mix[i].id == sfx_id) return 1;
    return 0;
}

void audio_set_master_volume(int volume)
{
    if (!g_audio_initialized) return;
    if (volume < 0) volume = 0;
    if (volume > MAX_VOLUME) volume = MAX_VOLUME;
    audsrv_set_volume(volume);
}

/* ============ Controles (libpad) ============ */

void pad_init(void)
{
    padInit(0);
    padPortOpen(0, 0, padBuf);
}

void pad_shutdown(void)
{
    padPortClose(0, 0);
    padEnd();
}

void pad_update(void)
{
    int state = padGetState(0, 0);
    if (state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) {
        struct padButtonStatus buttons;
        if (padRead(0, 0, &buttons) != 0) {
            unsigned short paddata = (unsigned short)(0xffff ^ buttons.btns);
            g_pad_pressed = paddata & ~g_pad_held;
            g_pad_held    = paddata;

            /* Solo leer sticks si el mando está en modo analógico (0x7x) */
            if ((buttons.mode >> 4) == 0x7) {
                g_stick_lx = ((float)buttons.ljoy_h - 128.0f) / 128.0f;
                g_stick_ly = ((float)buttons.ljoy_v - 128.0f) / 128.0f;
                if (g_stick_lx > -0.15f && g_stick_lx < 0.15f) g_stick_lx = 0.0f;
                if (g_stick_ly > -0.15f && g_stick_ly < 0.15f) g_stick_ly = 0.0f;
            } else {
                g_stick_lx = 0.0f;
                g_stick_ly = 0.0f;
            }
        }
    } else {
        g_pad_pressed = 0;
    }
}

int pad_pressed(int button)
{
    return (g_pad_pressed & button) ? 1 : 0;
}

int pad_held(int button)
{
    return (g_pad_held & button) ? 1 : 0;
}

float pad_stick_lx(void) { return g_stick_lx; }
float pad_stick_ly(void) { return g_stick_ly; }

/* Inicializar slots de texturas vacíos */
static int gs_hal_initialized = 0;
void gs_hal_pool_init(void)
{
    int i;
    if (gs_hal_initialized) return;
    for (i = 0; i < TEX_SLOT_MAP_MAX; i++) {
        g_tex_slot_map[i] = -1;
    }
    for (i = 0; i < MAX_TEXTURES; i++) {
        g_textures[i].id = -1;
        g_textures[i].loaded = 0;
        g_textures[i].texture.Mem = NULL;
        g_textures[i].texture.Clut = NULL;
        g_textures[i].texture.Vram = 0;
        g_textures[i].texture.VramClut = 0;
    }
    gs_hal_initialized = 1;
}
