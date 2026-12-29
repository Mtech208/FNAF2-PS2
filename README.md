# Five Nights at Freddy's 2 — PlayStation 2 Port

Port nativo en C/C++ de **Five Nights at Freddy's 2** para **PlayStation 2 (Emotion Engine / MIPS R5900)** usando **ps2dev**, **gsKit**, **dmaKit**, **audsrv**, **libpad** y **ps2_drivers (`cdfs`)**, transcrito directamente desde el volcado de eventos y propiedades de `FiveNightsatFreddys2.exe` (Clickteam Fusion 2.5).

---

## Características Principales

- **Flujo de inicio fiel al original:**
  - Pantalla de **`WARNING!`** al arrancar (`2.5 s` o saltar con `X` / `START`).
  - **Cinemática inicial (`dream`)** en primera persona dentro de la cabeza de Freddy al iniciar por primera vez (`g_cine_seen == 0`), con paneo horizontal, estática dinámica, variantes por noche (Bonnie, Chica, Golden Freddy, Puppet), audio posicional y texto post-cinemática **`err`** / **`it's me`**.
  - Menú principal con estática animada, estrellas desbloqueadas, crédito **`Ported by Mtech08`** y **Custom Night** desbloqueable únicamente al completar la **Noche 6**.
- **Núcleo de lógica fiel 1:1 (`src/game/fnaf2_core.cpp`):**
  - Simulación exacta a **60 Hz** (`F2_FPS = 60`), `70 s` por hora (`420 s` por noche).
  - Tablas reales de IA por noche (Noches 1–6) y **Custom Night** (10 presets + ajuste `0..20` por animatrónico).
  - Comportamiento fiel de los **11 animatrónicos** (Toy Freddy, Toy Bonnie, Toy Chica, Mangle, Balloon Boy, Withered Freddy, Withered Bonnie, Withered Chica, Withered Foxy, Puppet y Golden Freddy) + **Paperpals** y easter eggs (**JJ** y **Shadow Bonnie / RWQFSFASXC**).
  - Mecánica real de **caja de música** (CAM 11, etapas `v18` de Puppet saliendo de la caja al llegar a `0`) y **Toy Bonnie Slide** frente a la máscara.
- **Gráficos nativos para Graphics Synthesizer (`640×448` NTSC):**
  - Texturas convertidas a formato propio **`.gs2` (`GS2T`)** en **PAL8** (8-bit indexado + paleta RGBA `256×4` B) para ajustarse a los **4 MB de VRAM (eDRAM)** y **32 MB de EE RAM** de una PS2 real.
  - Caché LRU en EE RAM (`15 MB`, `MAX_TEXTURES = 384`) con texturas esenciales fijadas (`pinned`) para evitar tirones al cambiar de cámara o iluminar ductos/pasillo.
  - Precarga progresiva de **screamers** (`12..16` frames animados) antes del ataque.
- **Audio multi-canal por software (`audsrv` @ 22050 Hz):**
  - Mezclador por canales respetando los canales y volúmenes del juego original (ventilador, zumbido de linterna, estática, caja de música por distancia de cámara, radio de Mangle, pasos, gateo en ductos, risas de BB).
  - **Llamadas de Phone Guy (Noches 1–6)** con **subtítulos dinámicos** en español y botón `MUTE CALL`.
- **Pantallas de fin de noche y minijuegos:**
  - Transición suave a **6 AM** con animación real de reloj de 7 segmentos (`5 → 6`), **21 frames de confeti triangular giratorio (`Active 21`)**, audio sincronizado (`chimes` + `CROWD_SMALL_CHIL`) y finales (Cheque Noche 5, Periódico Noche 6, Pink Slip Custom Night).
  - Los **4 minijuegos Atari** (`SAVE THEM`, `TAKE CAKE TO THE CHILDREN`, `GIVE GIFTS, GIVE LIFE` y `FOXY GO! GO! GO!`) con sprites reales, voces por letras y lógica extraída del `.exe`.
- **DEV MENU integrado (`L3 + R3`):**
  - Menú de pruebas con **39 opciones** para lanzar directamente cualquier final, animación de oficina/ducto/pasillo, cinemática `dream`, minijuego o screamer.
- **Soporte multi-medio (`cdrom0:`/`cdfs:`, USB `mass:`, `host:`):**
  - Incluye soporte embebido del driver **`cdfs:`** (`init_cdfs_driver()`) para ejecutar desde **`.iso` booteable (`FNAF2_PS2.iso`)** en PS2 real (OPL/disco) y PCSX2, guardando el progreso automáticamente en Memory Card (`mc0:fnaf2_save.dat`).

---

## Controles (DualShock 2)

| Acción | Botón |
| :--- | :--- |
| **Mover vista en oficina / Navegar menús** | Stick Izquierdo / Cruceta (`Izq` / `Der`) |
| **Linterna (Pasillo o Cámaras)** | `Círculo` (`O`, mantener) |
| **Luz Vent Izquierda / Derecha** | `L2` / `R2` (mantener) |
| **Máscara de Freddy** | `Cuadrado` (`[]`) |
| **Subir / Bajar Monitor de Cámaras** | `R1` |
| **Cambiar de Cámara (con monitor arriba)** | `L1` / `Cruceta Izq-Der` |
| **Dar cuerda a la Caja de Música (CAM 11)** | `Equis` (`X`, mantener) |
| **Colgar llamada (Mute Call)** | `Triángulo` (`/_\`) |
| **Pausar / Saltar minijuego** | `START` |
| **Abrir DEV MENU** | `L3 + R3` |

---

## Estructura del Repositorio

```text
├── Makefile                        # Build principal para PS2 (mips64r5900el-ps2-elf-g++)
├── compilar.bat                    # Script de compilación rápida en Windows/WSL
├── audsrv.irx                      # Módulo IOP de audio requerido junto al ELF
├── REPORTE_TECNICO_CLAUDE.md       # Documentación técnica detallada de arquitectura y memoria
├── DEVLOG_PS2.md                   # Registro de desarrollo y hallazgos
├── ASSETS_README.md                # Instrucciones sobre assets (.gs2 / .wav)
├── include/
│   ├── ps2_hal.h                   # API de hardware PS2 (GS, VRAM/LRU, audsrv, libpad)
│   ├── engine.h                    # Motor de frames y objetos estáticos
│   ├── fnaf2_core.h                # Definiciones y estado del núcleo de IA/lógica
│   ├── game.h                      # Estructuras de juego y prototipos públicos
│   ├── asset_*.h                   # Manifiesto de texturas/sonidos (IDs, dimensiones, UVs)
│   └── anim_map_generated.h        # IDs verificados desde FiveNightsatFreddys2.exe
├── src/
│   ├── main.cpp                    # Entry point, estados (Menú, Custom Night, 6AM, Game Over, Dev Menu)
│   ├── ps2_hal.cpp                 # Implementación HAL, caché LRU y mezclador de audio
│   ├── engine/loop.cpp             # Loop principal 60 Hz
│   └── game/
│       ├── fnaf2_core.cpp          # Lógica e IA exacta transcrita del .exe
│       ├── game.cpp                # Renderizado 2D, audio, subtítulos, precarga y minijuegos
│       └── snd_map.cpp             # Mapeo de sonidos del banco original -> sfx_N
└── tools/
    ├── fnaf2_*.py                  # Extractores/verificadores de eventos, animaciones, layout y sonidos
    ├── test_core.cpp               # Suite de pruebas unitarias de fnaf2_core (sin PS2)
    ├── test_game_glue.cpp          # Test de integración simulando noches completas
    └── stubs/                      # Stubs de ps2sdk/gsKit para compilar tests en PC
```

> **Nota sobre assets:** Por derechos de autor, este repositorio **no incluye** los archivos binarios extraídos del juego original (`assets_ps2/`, `FiveNightsatFreddys2.exe`, ni `.elf` precompilados). Consulta [ASSETS_README.md](ASSETS_README.md) para generar/colocar `assets_ps2/gfx/` y `assets_ps2/sfx/`.

---

## Compilación

### 1. Compilar para PlayStation 2 (ps2dev / WSL / Linux)

Requisitos: toolchain `ps2dev` (`PS2DEV`, `PS2SDK`, `GSKIT` configurados en el entorno).

```bash
make clean
make -j4
```

Esto genera `fnaf2.elf` (y `fnaf2_stripped.elf`).

- **Opción A — Imagen `.iso` (PS2 real y PCSX2):** inicia directamente `FNAF2_PS2.iso` (generada en ISO9660 Nivel 2 con `SYSTEM.CNF`, `FNAF2.ELF`, `AUDSRV.IRX` y `ASSETS_PS2/`). El juego inicializa `cdfs:/` automáticamente y guarda en `mc0:fnaf2_save.dat`.
- **Opción B — Archivos sueltos (USB `mass:` o PCSX2 `host:`):** coloca `fnaf2.elf`, `audsrv.irx` y la carpeta `assets_ps2/` en el mismo directorio.

### 2. Ejecutar Pruebas en PC (sin hardware PS2)

```bash
g++ -std=c++17 -O2 -Iinclude tools/test_core.cpp src/game/fnaf2_core.cpp -o /tmp/test_core && /tmp/test_core
g++ -std=c++17 -O2 -Iinclude -Itools/stubs tools/test_game_glue.cpp src/game/game.cpp src/game/fnaf2_core.cpp src/game/snd_map.cpp -o /tmp/test_game_glue && /tmp/test_game_glue
```
