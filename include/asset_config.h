#ifndef ASSET_CONFIG_H
#define ASSET_CONFIG_H

#include "asset_manifest.h"
#include "ps2_hal.h"

/* ========================================================================
   ASSET_CONFIG.h - IDs HARDCODEADOS de assets FNAF2 PS2
   ========================================================================
   IDs mapeados desde carpetas de texturas descargadas:
     C:\Users\gamer\Downloads\FNaF 2 Textures\FNaF 2 Textures\
   Los nombres de archivo (ej: 414.png) son los IDs del manifest (0-803).
   
   Sonidos: IDs 804-869 (sfx_0.wav a sfx_65.wav en assets_ps2/sfx/)
   ======================================================================== */

/* --- Fondos (mapeados y verificados contra tex_NNN.gs2) --- */
#define ASSET_ID_BG_OFFICE        123 /* Frame 1/[unsorted]/123.png (1024x512) - oficina linterna ON */
#define ASSET_ID_BG_OFFICE_DARK   92  /* Frame 1/[unsorted]/92.png  (1024x512) - oficina oscura */
#define ASSET_ID_BG_OFFICE_VENT_L 166 /* Frame 1/[unsorted]/166.png (1024x512) - vent izq luz */
#define ASSET_ID_BG_OFFICE_VENT_R 168 /* Frame 1/[unsorted]/168.png (1024x512) - vent der luz */
#define ASSET_ID_BG_OFFICE_BB     224 /* Frame 1/[unsorted]/224.png (1024x512) - BB en vent izq */
#define ASSET_ID_BG_OFFICE_TCHICA 79  /* Frame 1/[unsorted]/79.png  (1024x512) - Toy Chica vent izq */
#define ASSET_ID_BG_OFFICE_TBONNIE 180 /* Frame 1/[unsorted]/180.png (1024x512) - Toy Bonnie vent der */
#define ASSET_ID_BG_OFFICE_MANGLE 244 /* Frame 1/[unsorted]/244.png (1024x512) - Mangle en vent der */
#define ASSET_ID_BG_OFFICE_FOXY   192 /* Frame 1/[unsorted]/192.png (1024x512) - Foxy en pasillo */
#define ASSET_ID_BG_OFFICE_WFREDDY 193 /* Frame 1/[unsorted]/193.png (1024x512) - Withered Freddy pasillo */
#define ASSET_ID_BTN_LIGHT_LEFT   90  /* [109] 'left light' */
#define ASSET_ID_BTN_LIGHT_RIGHT  98  /* [110] 'right light' */
#define ASSET_ID_BG_CAM           58  /* Frame 1/[unsorted]/58.png  (1024x512) - cámara pasillo principal */
#define ASSET_ID_BG_MENU          319 /* [1] 'title'/[10] 'Active 2' (1024x768) - menú principal */

/* --- Sprites de animatrónicos normales (iconos Custom Night 125x125 + Puppet oficina) --- */
#define ASSET_ID_SPRITE_TOY_FREDDY       350 /* [12] 'customize'/[290] 'toy freddy icon' */
#define ASSET_ID_SPRITE_TOY_BONNIE       344 /* [12] 'customize'/[291] 'toy bonnie icon' */
#define ASSET_ID_SPRITE_TOY_CHICA        567 /* [12] 'customize'/[292] 'toy chica icon' */
#define ASSET_ID_SPRITE_MANGLE           568 /* [12] 'customize'/[293] 'toy foxy icon' */
#define ASSET_ID_SPRITE_BALLOON_BOY      342 /* [12] 'customize'/[289] 'BB icon' */
#define ASSET_ID_SPRITE_WITHERED_FREDDY  542 /* [12] 'customize'/[285] 'freddy icon' */
#define ASSET_ID_SPRITE_WITHERED_BONNIE  337 /* [12] 'customize'/[286] 'bonnie icon' */
#define ASSET_ID_SPRITE_WITHERED_CHICA   336 /* [12] 'customize'/[287] 'chica icon' */
#define ASSET_ID_SPRITE_WITHERED_FOXY    339 /* [12] 'customize'/[288] 'foxy icon' */
#define ASSET_ID_SPRITE_PUPPET           185 /* [3] 'Frame 1'/[160] 'puppet in office' (221x594) */
#define ASSET_ID_SPRITE_GOLDEN_FREDDY    569 /* [12] 'customize'/[294] 'gold freddy icon' */

/* --- Menú principal ([1] 'title') --- */
#define ASSET_ID_MENU_LOGO            467 /* [11] 'Active' (300x280) - Five Nights at Freddy's 2 */
#define ASSET_ID_MENU_NEW_GAME        299 /* [12] 'new game' (222x31) */
#define ASSET_ID_MENU_CONTINUE        301 /* [13] 'continue word' (222x34) */
#define ASSET_ID_MENU_CUSTOM          436 /* [28] 'custom night' (339x42) */
#define ASSET_ID_MENU_CURSOR          229 /* [14] 'Active 4' (43x26) - >> */
#define ASSET_ID_MENU_GLITCH_1        360 /* [10] 'Active 2' Animation-12 */
#define ASSET_ID_MENU_GLITCH_2        468 /* [10] 'Active 2' Animation-13 */
#define ASSET_ID_MENU_GLITCH_3        215 /* [10] 'Active 2' Animation-14 */
#define ASSET_ID_STATIC_0             640 /* [8] 'static' Frame-0 */
#define ASSET_ID_STATIC_1             641 /* [8] 'static' Frame-1 */
#define ASSET_ID_STATIC_2             326 /* [8] 'static' Frame-2 */
#define ASSET_ID_STATIC_3             327 /* [8] 'static' Frame-3 */
#define ASSET_ID_STATIC_4             328 /* [8] 'static' Frame-4 */
#define ASSET_ID_STATIC_5             329 /* [8] 'static' Frame-5 */
#define ASSET_ID_CAM_MAP              2   /* [47] 'map' (416x312) */
#define ASSET_ID_NEWSPAPER            272 /* [8] 'ad' (1024x768) - Grand Reopening */
#define ASSET_ID_NIGHT_INTRO          427 /* [2] 'what day' (235x116) - 12:00 AM 1st Night */
#define ASSET_ID_FAN_0                291 /* [95] 'table fan' Frame-0 */
#define ASSET_ID_FAN_1                289 /* [95] 'table fan' Frame-1 */
#define ASSET_ID_FAN_2                294 /* [95] 'table fan' Frame-2 */
#define ASSET_ID_BTN_MASK             119 /* [101] 'flip mask button' */
#define ASSET_ID_BTN_CAM              127 /* [108] 'drop button' */
#define ASSET_ID_GAMEOVER_BG          226 /* [6] 'gameover' bg */
#define ASSET_ID_GAMEOVER_TEXT        228 /* [6] 'gameover' text */

/* --- Efectos visuales --- */
#define ASSET_ID_SPRITE_FLASHLIGHT    90  /* [3] 'Frame 1'/[109] 'left light' (92x141) */
#define ASSET_ID_SPRITE_FREDDY_MASK   125 /* [3] 'Frame 1'/[104] 'mask' (1224x918) */
#define ASSET_ID_SPRITE_ANIMATRONIC   350 /* sprite genérico (Toy Freddy) */

/* --- Jumpscares (IDs basados en carpetas Jumpscares/) --- */
#define ASSET_ID_JUMP_TOY_FREDDY      414  /* Jumpscares/Toy Freddy/414.png */
#define ASSET_ID_JUMP_TOY_BONNIE      700  /* Jumpscares/Toy Bonnie/700.png */
#define ASSET_ID_JUMP_TOY_CHICA       745  /* Jumpscares/Toy Chica/745.png */
#define ASSET_ID_JUMP_MANGLE          385  /* Jumpscares/Mangle/385.png */
#define ASSET_ID_JUMP_PUPPET          195  /* Jumpscares/The Marionette/195.png */
#define ASSET_ID_JUMP_WITHERED_FREDDY 365  /* Jumpscares/Withered Freddy/365.png */
#define ASSET_ID_JUMP_WITHERED_BONNIE 729  /* Jumpscares/Withered Bonnie/729.png */
#define ASSET_ID_JUMP_WITHERED_CHICA  447  /* Jumpscares/Withered Chica/447.png */
#define ASSET_ID_JUMP_WITHERED_FOXY   387  /* Jumpscares/Withered Foxy/387.png */
#define ASSET_ID_JUMP_GOLDEN_FREDDY   246  /* Jumpscares/Withered Golden Freddy/246.png */
#define ASSET_ID_JUMP_BALLOON_BOY     342  /* BB no tiene jumpscare en FNAF2; usa sprite BB */

/* --- Sonidos (verificados por tamaño exacto en assets_ps2/sfx/) --- */
#define ASSET_ID_SFX_BASE           804
#define ASSET_ID_SFX_FLASHLIGHT       859  /* buzzlight.wav (sfx_55.wav) */
#define ASSET_ID_SFX_DOOR             847  /* FENCING_43_GEN-HDF10954.wav (sfx_43.wav) */
#define ASSET_ID_SFX_MUSIC_BOX        855  /* Music_Box_Melody_Playful.wav (sfx_51.wav) */
#define ASSET_ID_SFX_CAMERA           834  /* blip3.wav (sfx_30.wav) */
#define ASSET_ID_SFX_PHONE            839  /* call */
#define ASSET_ID_SFX_JUMPSCARE        822  /* Xscream2.wav (sfx_18.wav) */
#define ASSET_ID_SFX_MENU_MUSIC       858  /* The_Sand_Temple_Loop_G.wav (sfx_54.wav) */
#define ASSET_ID_SFX_FAN              864  /* fansound.wav (sfx_60.wav) */
#define ASSET_ID_SFX_AMBIENT          854  /* In_The_Depths_C.wav (sfx_50.wav) */
#define ASSET_ID_SFX_6AM              850  /* Clocks_Chimes_Cl_02480702.wav (sfx_46.wav) */

/* ========================================================================
   MACROS DE CONVENIENCIA - Usar estas en el código C++
   ======================================================================== */

/* Devuelve el ID de textura del manifest */
#define TEX(id) (id)

/* Devuelve la ruta de un asset por ID */
#define ASSET_PATH(id) (g_asset_manifest[id].path)

/* Devuelve el PSM de un asset por ID */
#define ASSET_PSM(id) ((tex_psm_t)g_asset_manifest[id].psm)

/* Verifica si un ID de textura es válido */
#define IS_VALID_TEX(id) ((id) >= 0 && (id) < NUM_ASSETS && g_asset_manifest[id].type == 0)

#endif /* ASSET_CONFIG_H */