# FNaF 2 PS2 Port — Documento Técnico para Revisión

Este paquete contiene **únicamente el código fuente, cabeceras, herramientas de extracción/pruebas y sistema de compilación** del port de *Five Nights at Freddy's 2* para **PlayStation 2 (Emotion Engine / MIPS R5900)**, excluyendo los assets binarios (`assets_ps2/`, `.gs2`, `.wav`, `.elf`).

---

## 1. Entorno de Compilación y Estructura del Paquete

- **Toolchain:** `ps2dev` (`mips64r5900el-ps2-elf-g++`, `-std=c++17`) con `gsKit`, `dmaKit`, `audsrv`, `libpad`, `libps2_drivers` (`cdfs`), `libpng`, `zlib`, `libjpeg`.
- **Flags clave (`Makefile`):** `-O2 -G0 -D_EE -fno-exceptions -fno-rtti -fsingle-precision-constant -ffunction-sections -fdata-sections`.
  - `-G0` evita desbordar `.sdata/.sbss` (64 KB).
  - `-fsingle-precision-constant` fuerza aritmética `float` de 32 bits en la FPU del EE.

### Mapa de Archivos
| Ruta | Propósito |
| :--- | :--- |
| `Makefile` | Compilación del ELF (`fnaf2.elf` / `fnaf2_stripped.elf`). |
| `include/ps2_hal.h`, `src/ps2_hal.cpp` | HAL de PS2: inicialización GS/NTSC `640×448`, pads DualShock 2, caché de texturas en EE RAM/VRAM, mezclador de audio software sobre `audsrv`, detección de prefijo `host:` / `mass:` / `cdfs:/` (`init_cdfs_driver()`). |
| `include/engine.h`, `src/engine/loop.cpp` | Loop principal 60 Hz y gestión estática de escena/objetos (`MAX_FRAME_OBJECTS`). |
| `include/fnaf2_core.h`, `src/game/fnaf2_core.cpp` | Núcleo puro de lógica e IA de la noche (sin dependencias PS2), transcrito 1:1 del volcado de eventos de `FiveNightsatFreddys2.exe` (`frame_03.txt`). |
| `include/game.h`, `src/game/game.cpp` | Puente `fnaf2_core` ↔ renderizado 2D, audio por canales, llamadas + subtítulos, precarga de jumpscares, 4 minijuegos y helpers de `DEV MENU`. |
| `src/main.cpp` | Máquina de estados (`STATE_WARNING`, `STATE_CUTSCENE`, `STATE_MENU`, `STATE_CUSTOM_NIGHT`, `STATE_NIGHT`, `STATE_6AM`, `STATE_GAME_OVER`, `STATE_MINIGAME`, `STATE_DEV_MENU`), pantallas finales y menú dev (`L3 + R3`). |
| `src/game/snd_map.cpp`, `include/snd_map_generated.inc`, `include/snd_map.json` | Mapeo de IDs de sonido del `.exe` original → IDs `sfx_N` del port (`804 + N`). |
| `include/asset_config.h`, `include/asset_ids.h`, `include/asset_manifest.h`, `include/anim_map_generated.h` | Manifiesto de assets (`NUM_ASSETS = 870`), dimensiones originales/PoT, formato PSM y escalas UV. |
| `tools/test_core.cpp`, `tools/test_game_glue.cpp`, `tools/test_bot.cpp`, `tools/stubs/` | Pruebas unitarias e integración en PC (con stubs de `ps2sdk`/`gsKit`). |
| `tools/fnaf2_*.py` | Scripts Python de extracción y verificación contra `FiveNightsatFreddys2.exe` (eventos, layout, animaciones y sonidos). |

---

## 2. Presupuesto de Hardware PS2 Real y Gestión de Memoria (`ps2_hal.cpp`)

### 2.1 Video, Texturas y VRAM
- **Resolución:** NTSC `640×448` @ 60 Hz (entrelazado).
- **VRAM del GS:** `4 MB` eDRAM (`VRAM_TOTAL_BYTES`), con `VRAM_RESERVED_CLUT = 256 KB`.
- **Formato `.gs2` (`GS2_MAGIC = 0x54325347` `"GS2T"`):**
  - Cabecera de 20 bytes (`magic`, `width`, `height`, `psm`, `palette_entries`).
  - Mayormente `TEX_PSM_PAL8` (8-bit indexado + paleta `256×4` bytes RGBA), minimizando ancho de banda DMA y consumo de eDRAM.
- **Caché en EE RAM (32 MB físicos):**
  - `MAX_TEXTURES = 384` slots estáticos (sin `malloc` para el array de descriptores).
  - `TEX_CACHE_RAM_LIMIT = 15 MB` en EE RAM.
  - Política **LRU** basada en `frame_used` (`g_current_frame`): cuando `g_vram_used > TEX_CACHE_RAM_LIMIT`, expulsa texturas no fijadas (`!pinned`) con antigüedad `> 2` frames (o `0` si hace falta).
  - `game_preload_essential_textures()` precarga y fija (`pinned`) menú, oficina, ventiladores, máscara, flip de cámaras y HUD para evitar expulsiones al cambiar de cámara.
  - `TEX_SLOT_MAP_MAX = 1024`: lookup `O(1)` por `g_tex_slot_map[tex_id]` para IDs `< 1024`; IDs `>= 1024` (como `1040..1060` del confeti de 6 AM y `1070..1078` de `WARNING!/dream/err`) usan búsqueda lineal sobre `g_texture_count`.
  - **Arranque desde ISO (`FNAF2_PS2.iso`):** `ps2_fs_init()` detecta `cdrom0:`/`cdfs:`, inicializa `init_cdfs_driver()` (`libps2_drivers.a`) y `ps2_resolve_path()` convierte rutas a `cdfs:/...` en mayúsculas; `write_save_file()` redirige `fnaf2_save.dat` a `mc0:fnaf2_save.dat`.

### 2.2 Sistema de Audio (`audsrv` + Mezclador Software)
- **Frecuencia:** `22050 Hz` (`AUDIO_SAMPLE_RATE`).
- **Carga de WAV (`load_wav_mono`):**
  - Soporta PCM 8-bit y 16-bit, mono y estéreo (reducción a mono en carga).
  - Caché LRU de muestras en EE RAM (`g_snd_cache`) con límite `SND_CACHE_LIMIT_SAMPLES` para efectos frecuentes.
  - **Llamadas largas de Phone Guy:** superan `SND_CACHE_LIMIT_SAMPLES`, por lo que no se retienen en la caché de efectos y se liberan al terminar para proteger la EE RAM libre.
  - Si `malloc` falla al cargar un sonido o textura, `evict_textures_for_ram()` libera texturas no fijadas.

---

## 3. Núcleo de Lógica (`fnaf2_core.cpp`)

El archivo `src/game/fnaf2_core.cpp` implementa la simulación exacta a **60 Hz** (`F2_FPS = 60`) transcrita del volcado de eventos de `FiveNightsatFreddys2.exe` (`frame_03.txt`, cada bloque anotado con su grupo `gNNN`):

- **Reloj de la noche:** `70 s` por hora (`g482–485`), de `12 AM` a `6 AM` (`420 s` = `25,200` frames).
- **Tablas de IA (`apply_night_start`, `apply_hour`):** niveles exactos por noche (1–6) y hora, plus `Custom Night` (`night = 7`). Topes `ai_cap`: `15` (general), `17` (Withered Foxy), `10` (Golden Freddy).
- **Animatrónicos (`N_ANIM = 12`):** `NF, NB, NC, NX, BB, OF, OB, OC, OX, SP, GF, PP (Paperpals)`.
- **Mecánicas clave:**
  - **Caja de música y Puppet (`g357–367`, `g490–505`):** mientras `music > 0`, Puppet permanece en etapa `v18 = 0`. Al agotarse (`music <= 0`), cada `1 s` (`rnd(20) <= ai[SP]`) avanza `v18` (`1 → 2 → 3`) si no se ilumina CAM 11. Con `v18 >= 3` sale de la caja y ya no lo detiene volver a dar cuerda.
  - **Toy Bonnie Slide (`F2_UNKNOWN_TB_SLIDE = 300`):** deslizamiento frente a la máscara con apagón (`blackout_visible`).
  - **Stun por linterna (`F2_UNKNOWN_STUN_TIME = 400`):** aplicado en cámaras (salvo `CAM 08` para Withereds, `CAM 09` para Toys y `CAM 11` para Mangle) y reducción de `v3` de Foxy en el pasillo.
  - **Golden Freddy (`yellowbear`, `gold_v0`, `gold_v1`):** aparición en oficina al bajar monitor o en el pasillo (`gold_v1 == 1`).
  - **Easter eggs:** `JJ` (`rare_jj`) y `Shadow Bonnie / RWQFSFASXC` (`rare_rwq`, `endgame`).

---

## 4. Capa de Render, Screamers, 6 AM y Minijuegos (`game.cpp`, `main.cpp`)

- **Renderizado de cámaras (`game_select_camera_texture`):** implementa las reglas de prioridad de `Active 16` del `.exe` (incluyendo `F2_TEX_CAM5_TOY_CHICA = 444`, Toy Chica en CAM 01 = `443`, Mangle+Foxy en pasillo = `600`, Golden Freddy en pasillo y etapas `v18` de Puppet en CAM 11).
- **Precarga de Screamers (`jump_preload_tick`):** cuando un animatrónico entra en zona de amenaza (`R_OFFICE`, `R_GOTYOU`, `R_HALL2`, Foxy en `R_HALL1`, Puppet `v18 >= 3`, Golden Freddy activo), precarga de **2 en 2 frames** las texturas `jump_<id>_<f>.gs2` (slots `900+`) para evitar congelamientos en el momento del ataque. Al terminar el jumpscare (`65` frames), `1/4` de probabilidad abre minijuego; si va a `STATE_GAME_OVER`, reproduce estática (`829`).
- **Pantalla 6 AM (`frame_05.txt`):**
  - Al cumplirse las 6 AM, `g_finish_fade` realiza un fundido a negro de `45` frames mientras precarga 1 por frame los `13` sprites de 7 segmentos (`295..430`, `293`) y los `21` sprites triangulares giratorios del confeti (`conf_0..20.gs2`).
  - Animación de reloj `5 → 6` (`18` frames @ `speed 10` = `180` frames / `3.0 s`), disparo de `CROWD_SMALL_CHIL` (`848`) en `frame 180`, emisión progresiva de hasta `20` confetis (`Active 21`, `30 fps`), y transición en `frame 480` (`8.0 s`) hacia la siguiente noche o cheque/periódico/Pink Slip (`musicbox2`, `sfx 828`).
- **Minijuegos (`STATE_MINIGAME`):** implementados con sprites `mg_*.gs2` extraídos del `.exe` y lógica/animaciones de `frame_19.txt` (SAVE THEM, grilla `5×5` con barreras, caminata 2 frames/dir, Mangle, `gf`, Puppet guía, Purple Guy), `frame_23.txt` (TAKE CAKE, tiempos `10s/20s`, auto + desaceleración `add_to_timer`, muerte de `kid 2` en 8 frames → Puppet jumpscare), `frame_24.txt` (GIVE GIFTS → 5.º niño → Golden Freddy jumpscare) y `frame_25.txt` (FOXY GO! GO! GO! → 3 ciclos → desaceleración en ciclo 2 → Foxy jumpscare).
- **Inicio (`STATE_WARNING` + `STATE_CUTSCENE`) y Menú:**
  - `STATE_WARNING` muestra `warn.gs2` (`150` frames / `2.5 s` o saltar con `X`/`START`). Si `g_cine_seen == 0` en `fnaf2_save.dat`, entra a `STATE_CUTSCENE` (`frame_13` `"dream"`, `33 s`, máscara `dream_mask.gs2`, panorama `1458×448`, sonidos `45, 46, 48, 49, 51`, texto `err` en `(19, 7)` la primera vez o `it's me` en `(12, 9)` después) antes de iniciar Noche 1 o Menú.
  - En `STATE_MENU`, crédito `"Ported by Mtech08"` en esquina inferior derecha y opción **Custom Night** oculta/bloqueada hasta completar la Noche 6 (`g_stars_mask & 2`).
- **DEV MENU (`L3 + R3`):** 39 opciones para probar finales, animación 6 AM, animaciones en oficina/ventilación/pasillo, cinemática `dream`, los 4 minijuegos y los 10 screamers.

---

## 5. Áreas Sugeridas para Revisión y Mejora (para Claude)

1. **Rendimiento en PS2 real (I/O desde `mass:` USB 1.1):**
   - Cada cambio de cámara o carga de animación no fijada llama a `ps2_texture_load()` de forma síncrona (`open/read`). En USB 1.1 (~700 KB/s), cargar texturas grandes (`tex_*.gs2` de ~280 KB) puede causar micro-tirones si se expulsa de `TEX_CACHE_RAM_LIMIT` (`15 MB`). Evaluar qué texturas adicionales conviene comprimir/reducir o pre-cachear por escena, o reducir `TEX_CACHE_RAM_LIMIT` si hay presión de RAM con llamadas WAV largas.
2. **Lookup de texturas `>= 1024` en `ps2_hal.cpp`:**
   - `TEX_SLOT_MAP_MAX` es `1024`, mientras que los frames de confeti usan IDs `1040..1060` y `WARNING!/dream/err` usan `1070..1078` (caen en el loop lineal de `texture_find_slot`). Subir `TEX_SLOT_MAP_MAX` a `1100` o reubicar IDs evitaría la búsqueda lineal.
3. **Presión de EE RAM durante llamadas largas (`Phone Guy`):**
   - Verificar que la carga completa del WAV de Noche 1 en `load_wav_mono` (`file_read_all` + `realloc`) no fragmente el heap cuando `g_vram_used` está cerca de `15 MB`. Evaluar streaming por bloques para llamadas largas.
4. **Limpieza menor en `src/game/game.cpp`:**
   - Quitar warnings de compilación: `cam_present_ext` y `g_parts_pick` declarados sin usar.
5. **Fidelidad de `fnaf2_core.cpp` y `game.cpp`:**
   - Revisar si queda alguna discrepancia sutil en tiempos de máscara/flip, zonas de audio o comportamiento de los minijuegos respecto a los dumps `frame_*.txt`.

---

## 6. Pruebas Automatizadas en PC

Desde Linux/WSL con `g++`:
```bash
g++ -std=c++17 -O2 -Iinclude tools/test_core.cpp src/game/fnaf2_core.cpp -o /tmp/test_core && /tmp/test_core
g++ -std=c++17 -O2 -Iinclude -Itools/stubs tools/test_game_glue.cpp src/game/game.cpp src/game/fnaf2_core.cpp src/game/snd_map.cpp -o /tmp/test_game_glue && /tmp/test_game_glue
```
Compilación para PS2:
```bash
make clean && make -j4
```
