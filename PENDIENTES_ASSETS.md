# Estado de Assets Pendientes (Resuelto)

Todos los elementos de este registro fueron extraídos de `FiveNightsatFreddys2.exe` e integrados al port:

1. **Sonidos (`include/snd_map_generated.inc` + `src/game/snd_map.cpp`):**
   - 66/66 handles resueltos y verificados contra `FiveNightsatFreddys2.exe` (`0-based`, incluyendo llamadas 1..6, pasos, ductos, radio de Mangle, `windup2`, `chimes`, `CROWD_SMALL_CHIL`, `Robot`, `staticend2` y `Xscream2`).
2. **Posiciones del HUD y animaciones (`include/anim_map_generated.h`, `src/game/game.cpp`, `src/main.cpp`):**
   - `danger 1/2`: `492` / `494`.
   - `flip_up` / `flip_down`: 10 frames reales (`97..113`).
   - Toy Chica en CAM 01 (`443`), CAM 05 (`F2_TEX_CAM5_TOY_CHICA = 444`), CAM 07 (`438/442`), Mangle+Foxy en pasillo (`600`) y Golden Freddy en pasillo.
   - Transparencia en animaciones de oficina (`187`, `221`, `246`, `615`) y los `132` frames de screamers (`jump_*_*.gs2`).
3. **Minijuegos, 6 AM e Intro (`assets_ps2/gfx/`):**
   - `mg_*.gs2` (58 sprites + animaciones de caminata/muerte para los 4 minijuegos).
   - `conf_0..20.gs2` (21 frames triangulares giratorios de `Active 21`).
   - `warn.gs2`, `dream_bg.gs2`, `dream_mask.gs2`, `dream_bon0..2.gs2`, `dream_chi0..2.gs2`, `dream_gf.gs2`, `dream_pup.gs2`, `err_1.gs2`, `err_2.gs2`.
