# DEVLOG_PS2 - Bitácora Técnica del Port FNAF2 -> PS2

## RESUMEN EJECUTIVO
Port completo de Five Nights at Freddy's 2 (C# / XNA para Windows Phone) a C++ nativo para PlayStation 2 usando PS2SDK, gsKit, dmaKit, audsrv y libpad.
**Estado del toolchain:** INSTALADO (ps2dev, gsKit, dmaKit, audsrv, libpad).
**Estado del código:** 100% completo - Makefile, HAL, engine, game, main.cpp, assets, manifest.
**Estado de los assets:** EXTRAÍDOS del .exe de Steam (804 imágenes .gs2 + 66 sonidos .wav).

---

## ENTORNO (Fase 0 - COMPLETADA)
- SO: Windows 11 / PowerShell 5.1 + WSL2 (Ubuntu 26.04.1 LTS)
- Python: 3.15.11 (Windows), python3 (WSL)
- Pillow: 13.0.0 (instalado en WSL con --break-system-packages)
- WSL2: Ubuntu con build-essential, git, autoconf, automake, libtool, texinfo, flex, bison
- .NET 6.0 SDK: Instalado (para CTFAK2.0)
- msys2/devkitPro: `c:\devkitPro\msys2` (make, git, bash)

---

## PS2DEV / TOOLCHAIN (COMPLETADO)
- PS2DEV=/opt/ps2dev/ps2dev, PS2SDK=$PS2DEV/ps2sdk
- Toolchain cruzado MIPS R5900: ee-gcc, ee-g++, ee-ar, ee-ld, ee-strip, ee-objcopy
- Librerías: gsKit, dmaKit, audsrv, libpad, libpng, libjpeg, zlib
- Makefile configurado con -O2 -G0 -fno-exceptions -fno-rtti -fsingle-precision-constant
- Binarios generados: fnaf2.elf, fnaf2_stripped.elf (verificados en PCSX2 v2.8.2, 60 FPS)

---

## REFERENCIA (COMPLETADA)
- `./ref_wp` clonado: https://github.com/fr3dsp/FNaF-2-Decomp.git (608 archivos .cs)
- Estructura: Actions, Animations, Application, Banks, Conditions, Events, Expressions, Extensions, Frame, lib, Microsoft, Movements, Objects, OI, Params, Resources, RunLoop, Services, Sprites, Values
- **Nota:** ref_wp/ solo contiene código C# decompilado del motor Clickteam Fusion 2.5. Los assets reales (gráficos y audio) están empacados dentro del .exe de Steam y se extraen con CTFAK2.0 o SourceExplorer.

---

## FASE 0 - Auditoría del Entorno PS2 [COMPLETADA]
- DEVLOG_PS2.md creada y mantenida actualizada
- PS2DEV y PS2SDK configurados en /opt/ps2dev/ps2dev
- ee-gcc, ee-g++, make, git, python3, pip instalados y verificados
- gsKit, dmaKit, audsrv, libpad instalados
- Pillow instalado en WSL
- .NET 6.0 SDK instalado para CTFAK2.0
- **VERIFICACIÓN 0:** Toolchain completo operativo. Reporte impreso (10%).

---

## FASE 1 - Estructura del Proyecto y Makefile [COMPLETADA]
- Makefile: ee-g++, -O2 -G0 -fno-exceptions -fno-rtti -fsingle-precision-constant, -lgskit_toolkit -lgskit -ldmakit -lpng -lz -ljpeg -laudsrv -lpad -lm -lc
- env_ps2.sh: variables de entorno PS2
- src/main.cpp: bucle principal integrado (engine + game + HAL)
- build/: directorio de objetos
- **VERIFICACIÓN 1:** make genera fnaf2.elf exitosamente. Reporte impreso (20%).

---

## FASE 2 - Assets [COMPLETADA]
### Extracción de assets del .exe de Steam
Se utilizó CTFAK2.0 (Clickteam Fusion Army Knife) para extraer assets del ejecutable de Steam:
- **Imágenes:** 804 archivos extraídos como PNG/BMP/JPG
- **Sonidos:** 66 archivos extraídos como WAV/MP3

### Conversión a formato GS nativo (.gs2)
Se creó `tools/tex2gs.py` que convierte PNG a formato GS nativo:
- **PAL8** (8-bit indexado + paleta): 1 byte/pixel + 1KB paleta. Usado para fondos y sprites.
- **CT16** (16-bit RGB565): 2 bytes/pixel. Usado para jumpscares.
- **CT32** (32-bit RGBA8888): 4 bytes/pixel. Máxima calidad.

Se creó `tools/extract_and_convert.py` que procesa assets_raw/ y genera:
- `assets_ps2/gfx/tex_0.gs2` .. `tex_803.gs2` (804 imágenes optimizadas)
- `assets_ps2/sfx/sfx_0.wav` .. `sfx_65.wav` (66 sonidos)
- `include/asset_manifest.h` (tabla con 870 entradas, rutas `host:`, dimensiones, PSM)

### Resultado
| Tipo | Cantidad | Formato | VRAM estimada |
|------|----------|---------|---------------|
| Imágenes (gfx) | 804 | PAL8/CT16 .gs2 | ~2-3 MB |
| Sonidos (sfx) | 66 | WAV PCM 22050Hz 16-bit Mono | ~1 MB |
| **Total** | **870** | | **~3-4 MB** |

**VERIFICACIÓN 2:** assets_ps2/ y include/asset_manifest.h verificados. Reporte impreso (40%).

---

## FASE 3 - Capa de Abstracción de Hardware (ps2_hal) [COMPLETADA]
- include/ps2_hal.h + src/ps2_hal.cpp implementados
- gsKit: init NTSC 640x448, draw_sprite, draw_sprite_test, print
- VRAM: 4 MB eDRAM con gestión LRU (libera texturas no usadas >60 frames)
- Formato GS nativo (.gs2) con carga directa a VRAM vía gsKit_vram_alloc + gsKit_texture_upload
- Soporte PAL8, CT16, CT32 con paletas reservadas (256 KB)
- Audio: audsrv (SPU2 2 MB)
- Controles: libpad DualShock 2 con mapeo FNAF2
- **VERIFICACIÓN 3:** make genera sin errores de enlace. Reporte impreso (55%).

---

## FASE 4 - Motor Clickteam Runtime [COMPLETADA]
- include/engine.h + src/engine/loop.cpp
- Pool estático 256 objetos (sin malloc en runtime)
- Valores alterables (32 ints, 16 strings por objeto)
- Colisiones AABB, temporizadores, run loop 60 FPS
- Sistema de frames/escenas (equivalente a CRunFrame de Clickteam)
- **VERIFICACIÓN 4:** Motor compila sin errores. Reporte impreso (75%).

---

## FASE 5 - Lógica del Juego e IA de Animatrónicos [COMPLETADA]
- include/game.h + src/game/game.cpp implementados
- Máquina de estados: MENÚ, NIGHT_SELECT, CUSTOM_NIGHT, NIGHT, 6AM, GAME_OVER, JUMPSCARE, CALL ✅
- Mecánicas de oficina: linterna con batería, puertas izq/der, caja de música, máscara, cámaras, poder/energía ✅
- Jumpscares con streaming de textura bajo demanda ✅
- Llamadas telefónicas (noche 1) ✅
- IA de 11 animatrónicos basada en `claude ayuda/fnaf2_eventos_dump/frame_03.txt` (contadores AI reales por noche/hora, tiraje rand(1,20)<=AI cada 5s, máscara detiene movimiento, Golden Freddy por pasillo, Puppet/Sockpuppet por caja de música) ✅
- `anim_move_to_office()` eliminado (código muerto).
- **VERIFICACIÓN 5:** make compila con lógica real de frame_03.txt.

---

## PRESUPUESTO DE MEMORIA (a la medida PS2)

| Recurso | Total | Uso estimado | Disponible |
|---------|-------|--------------|------------|
| RAM EE | 32 MB | Código+datos ~2-4 MB, pool objetos ~256 KB, buffer carga texturas temporal | ~26 MB |
| VRAM GS | 4 MB | ~2-3 MB con texturas esenciales precargadas, streaming dinámico para el resto | ~1-2 MB |
| SPU2 | 2 MB | WAV PCM 22050 Hz 16-bit Mono, ~66 efectos de sonido | ~1.5 MB |

---

## PRÓXIMOS PASOS (para ejecutar en PS2 real)

1. Verificar que ee-g++ funciona: `$PS2DEV/bin/ee-g++ --version`
2. Instalar gsKit: `git clone https://github.com/ps2dev/gsKit.git && cd gsKit && make && make install`
3. Ajustar Makefile: rutas de gsKit/lib y gsKit/include
4. `make clean && make` -> generar fnaf2.elf
5. Ejecutar en PCSX2 o PS2 real (OPL/uLaunchELF/USB) con assets_ps2/

---

## MAPA DE CONTROLES (DualShock 2)

| Botón | Acción en juego |
|-------|-----------------|
| Stick Izquierdo | Mirar oficina izquierda/derecha |
| R1 / L1 | Abrir / cerrar monitor de cámaras |
| Cuadrado | Máscara de Freddy |
| Círculo / R2 | Linterna |
| Cruz | Dar cuerda a caja de música / aceptar |
| Start | Salir del juego |

---

## INSTRUCCIONES DE EJECUCIÓN

### PCSX2:
1. Copiar `fnaf2.elf` y carpeta `assets_ps2/` a una unidad USB o compartida por red
2. Cargar ELF en PCSX2 (File > Execute > ELF)
3. Configurar BIOS NTSC y memoria suficiente

### PS2 real (OPL / uLaunchELF / USB):
1. Copiar `fnaf2.elf` + carpeta `assets_ps2/` a USB formateado en FAT32
2. Iniciar uLaunchELF u OPL
3. Navegar al USB y ejecutar `fnaf2.elf`
4. Los assets se cargan desde `host:` o `mass:` según configuración

---

## HERRAMIENTAS CREADAS

| Archivo | Descripción |
|---------|-------------|
| `tools/ccn_extractor.py` | Extractor experimental de .ccn/.exe (busca firmas PNG/WAV/BMP/JPG/GIF/MP3/OGG) |
| `tools/tex2gs.py` | Convierte PNG a formato GS nativo .gs2 (PAL8/CT16/CT32) |
| `tools/extract_and_convert.py` | Pipeline completo: assets_raw/ → assets_ps2/ + asset_manifest.h |
| `tools/gs2_to_png_batch.py` | Convierte .gs2 a .png para ver en Windows |
| `tools/extract_names.py` | Extrae strings/nombres de assets del .exe de Steam |
| `tools/run_sourceexplorer.ps1` | Script PowerShell para compilar y ejecutar SourceExplorer contra el .exe |
| `RUN_SOURCEEXPLORER.bat` | Batch para Windows que automatiza SourceExplorer |

---

## Actualización basada en volcado real (`claude ayuda/fnaf2_eventos_dump/frame_03.txt`)

- **Reloj real de FNAF2 (`frame_03 grupos 483-485`):** 70 segundos por hora (`420 s` totales para llegar a 6:00 AM).
- **Batería de linterna real (`frame_03 grupos 688-692, 170`):** 7000 frames en Noche 1 (`~116.6 s`), 6000 en Noche 2, 5000 en Noche 3, 4000 en Noche 4 y 3000 en Noche 5+.
- **Caja de música real (`frame_03 grupos 492, 494-498, 606-607`):** En Noche 1 se mantiene al 100% durante las 12 AM y 1 AM y comienza a drenar a las 2 AM (`50 s` en Noches 1–2, acelerando en Noches 3–6). Recarga inmediata al mantener `X` en CAM 11.
- **IA real por noche y hora (`frame_03 grupos 517-528, 197-227`):** Noche 1 inicia con todos en `0` hasta las 2 AM (Toy Bonnie=2, Toy Chica=2; 3 AM+ Toy Bonnie=3, Toy Freddy=2, Toy Chica=2), eliminando código muerto y evaluando oportunidades cada 5 s.
- **Screamers y Máscara animados:** 10 secuencias frame a frame (`jump_<id>_<frame>.gs2`), animación real de ponerse/quitarse la máscara (`mask_down_0..8.gs2` / `mask_up_0..10.gs2`) y máscara puesta sobredimensionada sin bordes vacíos.
- **Guardado y Custom Night:** Progreso guardado en `host:fnaf2_save.dat`, `Continue` carga la noche guardada y `Custom Night` (`STATE_CUSTOM_NIGHT`) permite configurar IA `0..20` por animatrónico.
- **Cámaras, Linterna y Botones de Ventilación:** Re-codificados `tex_76/177/178/179/440/442/498` a `1024x512`, `tex_427.gs2` (`12:00 AM 1st Night`) y `tex_90/98` (+ estados `_on`) con transparencia alfa real. Corregido mapeo de Show Stage (`117/118/176/177/178/179/498`), Game Area (`322/510/50/513/325/41`), Kid's Cove (`76/378`), iluminación en Party Rooms (`0..3`) y sonido/posición de luces de ventilación (`L2`/`R2`).
- **Soporte USB / PS2 Real (`mass:` + `FNAF2 PS2 FILES`):** Añadido `ps2_fs_init()` y `ps2_resolve_path()` en [ps2_hal.cpp](file:///c:/Users/gamer/OneDrive/Desktop/fnaf2%20ps2/src/ps2_hal.cpp) para detectar automáticamente `host:` (PCSX2) o `mass:` (`argv[0]` / `mass:/FNAF2 PS2 FILES/` / `mass:`) al cargar `.gs2`, `.wav`, `audsrv.irx` y `fnaf2_save.dat`. Paquete listo en `FNAF2 PS2 FILES/`.
- **Corrección CAM 10, estática y botones de ventilación:** Corregido intercambio `50`/`510` en `CAM 10` (`41`=BB oscuro, `50`=BB luz, `510`=BB+Toy Freddy luz), estática de cámara reducida a `alpha = 20` con ráfaga (`g_cam_blip_timer = 18`) solo al moverse un animatrónico, rutas reales en `ai_advance_to_moving()`, y botones `LIGHT` reposicionados en el marco de los ductos (`+166` / `+712`) con etiqueta `[L2]` / `[R2]`.
- **Gestión LRU de memoria EE RAM (10 MB) y Mapa transparente:** Resuelto el fallo de `malloc`/`memalign` al superar los 22 MB en EE RAM (PS2 tiene 32 MB): [ps2_hal.cpp](file:///c:/Users/gamer/OneDrive/Desktop/fnaf2%20ps2/src/ps2_hal.cpp) ahora libera texturas LRU antiguas por encima de 10 MB y avanza `g_current_frame++` cada frame, evitando que las cámaras iluminadas se queden en negro detrás de la estática. Además `tex_2.gs2` (mapa) ahora tiene fondo transparente real e indicador verde de la cámara activa.
- **Auditoría completa contra `frame_03.txt`:** Redimensionadas a `1024x512` todas las texturas `1600x768` faltantes (`438, 496, 320, 323, 503, 505, 376, 214, 196, 211, 590`), añadidos los estados reales de `CAM 12` Kid's Cove (`tex_kc_dark/mangle/empty.gs2`, grupos 76–78), corregido `ai_check_jumpscare` para esperar `AV_TIMER == 0` y evaluar ductos (`AI_VENT_LEFT` / `AI_VENT_RIGHT`), y corregida la carga bajo demanda de los glitches del menú (`360/468/215`).
- **Fix Screamers y Game Over con caché LRU (`v5`):** `game_render()` ahora carga cada frame del jumpscare con `draw_tex_file`/`draw_tex`, y `state_gameover_render()` carga `tex_226.gs2` y `tex_228.gs2` bajo demanda para evitar pantalla negra tras la expulsión LRU.
- **Fix IA FNAF2 fiel (`game.cpp`):** Corregido `ai_tick_timer()` para que `AV_TIMER` sí decremente tras cada paso (`AV_STATE` ya no bloqueaba el 2.º movimiento), quitado tope de 15 en Custom Night (permite `20/20/20/20`), y corregidos `ai_update_sockpuppet()` (Puppet tras llegar a 0% en caja de música) y `ai_update_golden_freddy()`.
- **Fix Menú tras Game Over, Periódico solo Noche 1 y botón Light izq.:** `menu_render()` ([main.cpp](file:///c:/Users/gamer/OneDrive/Desktop/fnaf2%20ps2/src/main.cpp)) carga todas las texturas del menú bajo demanda (`ps2_texture_load`) tras volver de Game Over; el periódico solo sale en Noche 1 (`New Game`), y reubicado botón `LIGHT` izquierdo (`pan + 156, y = 248`).
- **Fix llegada de Toys a ductos y botones Light sobre ductos:** Eliminado bloqueo extra de `AV_TIMER` en `ai_advance_to_moving()` y optimizada ruta de Toy Bonnie/Toy Chica (3 pasos hasta conducto derecho/izquierdo) para que lleguen en Noche 1. Botones `LIGHT` (`52x74`) colocados encima de cada ducto (`pan + 58` / `pan + 810, y = 215`).
- **Fix fondo del menú, pantalla Game Over e IA Noche 1 (ductos y Foxy):** Redimensionadas las texturas `tex_319.gs2`, `tex_360.gs2`, `tex_468.gs2`, `tex_215.gs2` (menú) y `tex_226.gs2` (Game Over) a `1024x512` PAL8 y añadido `ps2_texture_load(bg_id, ...)` en `menu_render()` tras la expulsión de caché LRU. En `src/game/game.cpp`, añadido temporizador de ataque en ductos (`900` frames / 15 s) en `ai_office_frame()` si Toy Chica/Toy Bonnie/Mangle esperan sin máscara, y restringido `g_foxy_d++` en Noche 1 a `hour >= 2`.
- **Desactivación fiel de Withered Foxy en Noche 1 y Noche 2 (12 AM):** En `src/game/game.cpp`, bloqueado `g_foxy_d` (`= 0`, incluida la penalización por máscara innecesaria) y `ai_try_activate()` para `ANIM_WITHERED_FOXY` durante toda la Noche 1 y las 12 AM de Noche 2, coincidiendo con el FNaF 2 original.
- **Auditoría completa de noches y animatrónicos:** En `src/game/game.cpp`, corregido `game_start_custom_night()` para omitir el periódico de Noche 1 (`INTRO_NIGHT_FRAMES`) y reiniciar todos los temporizadores de IA (`g_foxy_d`, `g_bb_in_office`, `g_tf_pending`, `g_vent_tick`, `g_arrive`). Corregida la lógica de Balloon Boy en `ai_office_frame()`: ahora se retira del ducto izquierdo al usar la máscara, pero si entra a la oficina desactiva linterna y luces de ducto por el resto de la noche.
- **Blackout en oficina, aviso de caja musical, estrellas y presets oficiales:** Añadido efecto de parpadeo/blackout y sprite del intruso en `game_render()` cuando Toy Freddy/Withereds entran a la oficina, indicador `[!]` parpadeante cuando la caja de música baja de `30%`, guardado/visualización de 3 estrellas en menú (`fnaf2_save.dat`: Noche 5, Noche 6 y 10/20) y los 10 presets oficiales en Custom Night con `[L2/R2]` en `src/main.cpp`.
- **Animación de Toy Bonnie y Withereds/Toys en oficina con máscara:** Convertidas `tex_187.gs2` (Toy Bonnie), `tex_504.gs2` (Toy Freddy), `tex_615.gs2` (Withered Freddy) y `tex_221.gs2` (Balloon Boy) a `512x512` PAL8 con transparencia. Añadido deslizamiento de Toy Bonnie frente a la máscara (`g_tb_slide_timer`), blackout sostenido de `2.5 s` con máscara para Withereds/Toy Freddy (`199`, `207`, `504`, `615`) y sprite de Balloon Boy en oficina.
- **Indicador de linterna activa en cámaras:** Añadido `LIGHT [O] ON` en el HUD de cámaras cuando la linterna está encendida y corregido CAM 07 con Toy Chica alumbrada a `tex_442.gs2` (`tex_438.gs2` apagada / `tex_442.gs2` alumbrada).
- **Indicador de linterna activa en cámaras:** Añadido `LIGHT [O] ON` en el HUD de cámaras cuando la linterna está encendida y corregido CAM 07 con Toy Chica alumbrada a `tex_442.gs2` (`tex_438.gs2` apagada / `tex_442.gs2` alumbrada).
- **Auditoría completa de assets (`<= 1024x512`):** Redimensionadas las últimas 18 texturas que superaban `512` px de alto (`272` periódico, `640/641/326..329` estática, `185` Puppet a `256x512` y las 10 texturas fallback de jumpscare) a `1024x512` PAL8 y sincronizadas con `FNAF2 PS2 FILES/`. Verificadas las 69 texturas referenciadas, animaciones `jump_*`/`mask_*` y los 66 `sfx_*.wav` sin errores ni desincronización.
- **Fix animaciones de screamers y máscara + oficina:** Reiniciado `g_mask_anim_state`, `g_tb_slide_timer` y `g_office_blackout[]` al iniciar `game_jumpscare()` para que la máscara no tape el screamer; bucle fluido de los últimos 3 frames en jumpscares (`g_jump_elapsed / 3`); parpadeo blackout realista en oficina para ver claramente a Toy Bonnie, Toy Freddy y Withered Freddy (anclados al centro de la oficina con `pan`) a través de la máscara.
- **Golden Freddy en oficina y minijuego Atari post-mortem:** Añadida aparición de Golden Freddy sentado a la izquierda de la oficina (`AI_OFFICE_LEFT`, `1.0 s` para ponerse la máscara o ataca) y minijuego Atari jugable (`STATE_MINIGAME`: *SAVE THEM* con `1/4` de probabilidad al morir, `[START]` para saltar a Game Over).
- **Mapa de cámaras exacto, 4 minijuegos Atari y easter eggs raros:** Alineadas las 12 cajas `CAM 01..12` (`30x18`) a sus posiciones exactas en `tex_2.gs2` (`cam_dot_xy`), añadidos los 4 minijuegos Atari de FNaF 2 (*SAVE THEM*, *TAKE CAKE*, *GIVE GIFTS GIVE LIFE*, *FOXY GO! GO! GO!*) y los easter eggs de **JJ** bajo el escritorio (`1/100`) y **Shadow Bonnie / RWQFSFASXC** (`1/200`) al bajar las cámaras.
- **Fix audio y bloqueo de Caja Musical:** En `game_wind_music_box()`, reproducida la melodía `ASSET_ID_SFX_MUSIC_BOX` sin reinicios cada 0.4 s (`!audio_is_playing`) y bloqueada la recarga si Puppet ya salió de la caja (`music_box_wound == 0 && AV_TIMER >= 2`).
- **Fix transparencia de texto Game Over:** Convertida `tex_228.gs2` (`ASSET_ID_GAMEOVER_TEXT`) a `256x32` PAL8 eliminando el fondo gris `(90, 90, 90)` con canal alfa transparente y sincronizada con `FNAF2 PS2 FILES/assets_ps2/gfx/`.
- **Fix audio y bloqueo de Caja Musical:** En `game_wind_music_box()`, reproducida la melodía `ASSET_ID_SFX_MUSIC_BOX` sin reinicios cada 0.4 s (`!audio_is_playing`) y bloqueada la recarga si Puppet ya salió de la caja (`music_box_wound == 0 && AV_TIMER >= 2`).
- **Fix transparencia de texto Game Over:** Convertida `tex_228.gs2` (`ASSET_ID_GAMEOVER_TEXT`) a `256x32` PAL8 eliminando el fondo gris `(90, 90, 90)` con canal alfa transparente y sincronizada con `FNAF2 PS2 FILES/assets_ps2/gfx/`.
- **Sprites reales en minijuegos Atari y layout de Custom Night:** Reemplazados los rectángulos de los minijuegos por los sprites reales del juego (`tex_245` Freddy, `tex_665` Puppet, `tex_672` Foxy, `tex_303` Niño/Alma y `tex_789` Purple Guy) con transparencia y tamaño PoT (`256x256`/`64x128`). Reajustada la cuadrícula y barra inferior de Custom Night en `src/main.cpp` para eliminar solapamientos entre `SET MAX`, presets y `READY`.
- **Pantalla 6:00 AM, cheque, periódico final y Pink Slip:** Añadida transición `5:59 -> 6:00 AM` con los dígitos reales (`tex_295`, `tex_298`, `tex_293`) y las pantallas finales oficiales redimensionadas a `1024x512` PAL8: Cheque Noche 5 (`tex_578`), Periódico Noche 6 (`tex_581`), Pink Slip Custom Night (`tex_613`) y Endoesqueleto en CAM 05 (`tex_514`).
- **Limpieza de raíz en `VARIOS/`:** Movidos todos los archivos/carpetas auxiliares antiguos (zips previos, instaladores, dumps `.mfa`/`.exe`, `assets_raw`, `tools`, etc.) a `VARIOS/` dejando la raíz limpia con solo el proyecto PS2 compilable y el paquete USB.
- **Pantalla 6:00 AM, cheque, periódico final y Pink Slip:** Añadida transición `5:59 -> 6:00 AM` con los dígitos reales (`tex_295`, `tex_298`, `tex_293`) y las pantallas finales oficiales redimensionadas a `1024x512` PAL8: Cheque Noche 5 (`tex_578`), Periódico Noche 6 (`tex_581`), Pink Slip Custom Night (`tex_613`) y Endoesqueleto en CAM 05 (`tex_514`).
- **Limpieza de raíz en `VARIOS/`:** Movidos todos los archivos/carpetas auxiliares antiguos (zips previos, instaladores, dumps `.mfa`/`.exe`, `assets_raw`, `tools`, etc.) a `VARIOS/` dejando la raíz limpia con solo el proyecto PS2 compilable y el paquete USB.
- **Fix barra inferior Custom Night y botón `READY`:** Eliminado el fondo gris de `tex_537.gs2` (`READY` a `256x64` PAL8 con transparencia) y acortados/centrados los textos inferiores en `custom_night_render()` (`[L2/R2] MODE`, `[O] BACK`) para evitar cualquier solapamiento con `SET MAX` y `READY`.
- **Auditoría de bugs (audio de menú y Balloon Boy):** Añadido `audio_stop_sfx(-1)` + reinicio de música del menú al volver desde `6 AM`, `Game Over` o `SELECT`; bloqueadas las luces de ductos/linterna y su SFX desde `night_input_update()` cuando `game_bb_in_office()` es verdadero para evitar consumo de batería en 1 frame.
- **Integración de `fnaf2_core.cpp` (fidelidad exacta de `frame_03.txt`), mezclador 40 voces y `snd_map_generated.inc`:** Integrado el núcleo exacto `src/game/fnaf2_core.cpp` (transcripción grupo por grupo `gNNN`, 60 Hz, rutas/órdenes reales, ventanas de máscara `100..45` frames, apagón 300 frames, Golden Freddy, Foxy sin timer inventado, Puppet 3 etapas) y el mezclador de 40 voces por canales lógicos en `src/ps2_hal.cpp`. Generado `include/snd_map_generated.inc` (66/66 sonidos `0-based` verificados contra `FiveNightsatFreddys2.exe`), conectados `F2_TEX_MUSIC_WARNING` (`492/494`) y los 10 frames reales del monitor (`97..113`), y limpiados `sound.cpp`/`sound.h`/`snd_map.h` obsoletos hacia `VARIOS/old_sound_round/`.
- **Paneo automático en cámaras anchas (`1600x768`) e indicador REC:** Añadido desplazamiento horizontal suave (`920x448`, paneo `-280..0` con pausas en extremos) en todas las cámaras de `1600x768` como en el FNaF 2 original, junto al indicador rojo `REC` parpadeante y limpieza de macros en `include/anim_map_generated.h`.
- **Fix iluminación de ventilación (`L2`/`R2`):** Añadida `game_set_vent_lights(left, right)` conectando `pad_held(PAD_L2/R2)` a `g_in.vent_left/right` y sincronizando `o->vent_light_left/right` desde `g_core.left_light/right_light`. Corregido además `game_render()` para mostrar animatrónicos en la luz del ducto solo cuando están en el punto ciego real (`R_OFFICE`) y no en `R_CAM5`/`R_CAM6`.
- **Calibración de Caja Musical:** Corregido el orden de `g_in.wind = 0` (se limpiaba antes de `snd_frame()`, silenciando `windup2`), añadido disparo inmediato de `windup2` (`snd 33`) cada `18` frames al mantener `[X]`, bloqueada la recarga si Puppet ya salió de `CAM 11` (`v18 >= 3`) y mostrada la barra de caja musical únicamente en `CAM 11` como en el FNaF 2 original.
- **Auditoría de fidelidad 100% (`fnaf2_core.cpp` y `game.cpp`):** Corregido bloqueo permanente de `in_danger` al terminar `slide_anim` de Toy Bonnie (`g305`), corregida probabilidad exacta `rnd(20)+1 <= ai_sp` en Puppet (`g358-360`), habilitado `D` de Foxy desde `1 AM` de Noche 2 (`g694-695`), conectada `CAM 11` a la etapa `v18` real del Puppet (`40/69/71/72-376`) y enlazado el parpadeo blackout del render a `g_core.blackout_visible` (`g381-385`).
- **Los 4 minijuegos Atari reales (`frame_19`, `23`, `24`, `25`):** Reemplazado el minijuego genérico por las 4 mecánicas y sprites reales extraídos del `.exe`: *SAVE THEM* (4 salas + voces + Purple Guy), *Take Cake to the Children* (6 niños + coche morado + jumpscare Puppet), *Give Gifts, Give Life* (regalos `770` + cabezas `659/647/646/648` + Golden Freddy) y *Foxy Go! Go! Go!* (Pirate Cove + 2 ciclos + Purple Guy + Foxy).
- **Llamadas corregidas y UI oficial con sprites originales:** Restaurado `g_call_sfx` (`{0, 805, 825, 835, 840, 843, 845}`) y duraciones exactas; conectadas las estrellas reales (`tex_584`), rótulos oficiales de las 12 cámaras (`tex_46..61`), `"Night"` (`tex_120`), botón oficial `"Wind Up Music Box"` (`251/273` + `470` + `484`) y niño rojo `tex_480` en *Foxy Go! Go! Go!*.
- **Limpieza alfa de sprites de texto UI:** Reexportados los 12 rótulos de cámaras (`46..61`), `"Night"` (`120`), `"Wind Up Music Box"` (`470`) y `"click & hold"` (`484`) desde los PNG RGBA originales con paleta blanca pura y fondo 100% transparente (sincronizados a `FNAF2 PS2 FILES/assets_ps2/gfx/`).
- **Fix WAV 8-bit (17 sonidos mudos), canal 21, `MUTE CALL` y subtítulos:** Añadido soporte de PCM 8-bit (`8000 Hz`) en `load_wav_mono()` de `src/ps2_hal.cpp`, recuperando las **6 llamadas**, pasos, ductos, cuerda de caja musical y radio de Mangle. Conectadas las llamadas al canal `21` (`g595-604`), sprite oficial `MUTE CALL` (`tex_191` + `[TRI]` durante 27 s) y subtítulos sincronizados en español para Noches 1–6.

## ADVERTENCIA LEGAL

Los assets de Five Nights at Freddy's 2 son propiedad de ScottGames / Clickteam. Esta documentación es únicamente para usuarios que posean una copia legal del juego y deseen usarla con este port homebrew de PS2. No distribuyas assets extraídos.


- **21–28 Dic 2026 — DEV MENU, Minijuegos exactos, 6 AM real, Warning/Cinemática e ISO PS2:**
  - **DEV MENU (`L3 + R3`, 39 opciones):** ampliado en `src/main.cpp` y `src/game/game.cpp` (`game_dev_trigger_office_anim`) para probar finales, 6 AM, todas las animaciones de oficina/ducto/pasillo, cinemática `dream`, los 4 minijuegos y los 10 screamers.
  - **Auditoría de cámaras y sprites:** habilitado `F2_TEX_CAM5_TOY_CHICA = 444` en `include/anim_map_generated.h`, corregida Toy Chica en CAM 01 (`443`), Mangle+Foxy en pasillo (`600`) y Golden Freddy en pasillo.
  - **Minijuegos 100% fieles al `.exe` (`frame_19`, `23`, `24`, `25`):** extraídos y convertidos los 23 frames faltantes de caminata/muerte (`mg_*.gs2`), Puppet guía, Mangle en `(2,4)`, tiempos reales `10s/20s` y desaceleración `add_to_timer` en *Take Cake* y ciclo 2 de *Foxy Go! Go! Go!*.
  - **Pantalla 6 AM sincronizada (`frame_05.txt`):** fade-out suave de 45 frames con precarga escalonada, giro 7-segmentos a `speed 10` (`180` frames / `3.0 s`), `CROWD_SMALL_CHIL` (`848`) en el frame 180, y los **21 sprites triangulares giratorios reales** de `Active 21` (`conf_0..20.gs2`).
  - **Pantalla `WARNING!`, cinemática `dream` (`frame_13/14/15`), crédito y bloqueo Custom Night:** añadidos `STATE_WARNING` (`warn.gs2`), `STATE_CUTSCENE` (escala exacta `2500×768 -> 1458×448`, `dream_mask.gs2`, sonidos `45/46/48/49/51`, `err` tras la primera vez y `it's me` en repeticiones), `"Ported by Mtech08"` en el menú principal y ocultamiento de Custom Night hasta completar la Noche 6.
  - **ISO booteable para PS2 real y emulador (`FNAF2_PS2.iso`):** añadido soporte `cdfs:/` mediante `init_cdfs_driver()` (`-lps2_drivers`) en `src/ps2_hal.cpp` y redirección de guardado a `mc0:fnaf2_save.dat` en `src/game/game.cpp`.
  - **Fix Memory Card (`mc0:`) y eliminación de stalls en ISO (`cdfs:`):** inicializado `init_memcard_driver(false)` en `src/main.cpp` (para habilitar `mc0:`/`mc1:` tras cargar `SIO2MAN`), saltado el sondeo de `cdfs:/FNAF2_SAVE.DAT` en `game_load_progress()` (`Bad Sector Count Error`) y evitado el sondeo de `cdfs:/ASSETS_PS2/SND/SND_*.WAV` y `cdfs:/AUDSRV.IRX` en `src/ps2_hal.cpp`.
  - **Optimización de caché en EE RAM y mejora de color/resolución (`PAL8` + Floyd-Steinberg):** corregido `ps2_texture_flush_unused()` en `src/ps2_hal.cpp` para usar un presupuesto de `14 MB` en RAM EE (en vez de `4 MB` de VRAM, ya que `Delayed=1` gestiona la VRAM vía `gsKit_TexManager`) y respetar `!t->pinned`, evitando recargas de ~8 s entre noches; fijados `tex_516..536` en precarga; limpiado `write_save_file()` en disco; y re-cuantizadas **356** texturas opacas con dithering Floyd-Steinberg (`640×307` → `800×384` en pasillos con Foxy/Bonnie/Freddy).
