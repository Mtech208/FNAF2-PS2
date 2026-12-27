#ifndef ASSET_IDS_H
#define ASSET_IDS_H

#include "asset_manifest.h"
#include "ps2_hal.h"

/* ========================================================================
   ASSET_IDS.h - Nombres de archivo de assets para FNAF2 PS2
   ========================================================================
   Los IDs se resuelven en tiempo de ejecución buscando el nombre de archivo
   en asset_manifest.h usando asset_find_by_name().
   
   El usuario NO necesita editar este archivo a menos que cambie los nombres
   de los archivos extraídos.
   ======================================================================== */

/* --- Fondos y escenarios --- */
#define ASSET_NAME_BG_OFFICE      "tex_bg_office.gs2"
#define ASSET_NAME_BG_CAM         "tex_bg_cam.gs2"
#define ASSET_NAME_BG_MENU        "tex_bg_menu.gs2"

/* --- Sprites de animatrónicos --- */
#define ASSET_NAME_SPRITE_ANIMATRONIC "tex_sprite_animatronic.gs2"
#define ASSET_NAME_SPRITE_FREDDY_MASK "tex_sprite_freddy_mask.gs2"
#define ASSET_NAME_SPRITE_GOLDEN      "tex_sprite_golden.gs2"
#define ASSET_NAME_SPRITE_PUPPET      "tex_sprite_puppet.gs2"
#define ASSET_NAME_SPRITE_FLASHLIGHT  "tex_sprite_flashlight.gs2"

/* --- Sonidos (IDs empiezan en 804 en el manifest) --- */
#define ASSET_SFX_BASE 804  /* Primer sonido en el manifest */

/* ========================================================================
   FUNCIONES DE BÚSQUEDA DE ASSETS
   ======================================================================== */

/* Busca un asset por nombre de archivo en el manifest y devuelve su ID */
static inline int asset_id_by_name(const char *name)
{
    int i;
    for (i = 0; i < NUM_ASSETS; i++) {
        const char *p = g_asset_manifest[i].path;
        const char *base = p;
        const char *slash = p;
        while (*slash) {
            if (*slash == '/') base = slash + 1;
            slash++;
        }
        if (strcmp(base, name) == 0) {
            return g_asset_manifest[i].id;
        }
    }
    return -1;
}

/* Convenience: devuelve el ID y el path de un asset por nombre */
static inline int asset_get(const char *name, const char **out_path, tex_psm_t *out_psm)
{
    int i;
    for (i = 0; i < NUM_ASSETS; i++) {
        const char *p = g_asset_manifest[i].path;
        const char *base = p;
        const char *slash = p;
        while (*slash) {
            if (*slash == '/') base = slash + 1;
            slash++;
        }
        if (strcmp(base, name) == 0) {
            if (out_path) *out_path = g_asset_manifest[i].path;
            if (out_psm)  *out_psm  = (tex_psm_t)g_asset_manifest[i].psm;
            return g_asset_manifest[i].id;
        }
    }
    return -1;
}

/* Macros de comodidad para los assets más usados */
#define ASSET_BG_OFFICE_ID      asset_id_by_name(ASSET_NAME_BG_OFFICE)
#define ASSET_BG_CAM_ID         asset_id_by_name(ASSET_NAME_BG_CAM)
#define ASSET_BG_MENU_ID        asset_id_by_name(ASSET_NAME_BG_MENU)
#define ASSET_SPRITE_ANIM_ID    asset_id_by_name(ASSET_NAME_SPRITE_ANIMATRONIC)
#define ASSET_MASK_ID           asset_id_by_name(ASSET_NAME_SPRITE_FREDDY_MASK)
#define ASSET_GOLDEN_ID         asset_id_by_name(ASSET_NAME_SPRITE_GOLDEN)
#define ASSET_PUPPET_ID         asset_id_by_name(ASSET_NAME_SPRITE_PUPPET)
#define ASSET_FLASHLIGHT_ID     asset_id_by_name(ASSET_NAME_SPRITE_FLASHLIGHT)

#endif /* ASSET_IDS_H */
