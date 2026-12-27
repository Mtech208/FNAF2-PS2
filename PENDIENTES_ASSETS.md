# Pendiente para llegar a "identico" (necesita datos que solo tienes tu)

## 1. Sonidos (lo mas importante)
El handle de sonido de Fusion NO es el numero de `sfx_N.wav` (p. ej. el grito de jumpscare es el handle 62 y el port lo tenia en sfx_18).
```
python3 tools/fnaf2_sounds.py FiveNightsatFreddys2.exe decomp assets_ps2/sfx include/snd_map.h
```
Genera `include/snd_map.h` completo (empareja por tamano de datos). Pega aqui la salida si queda algun handle sin resolver.
Hasta entonces solo suenan los pares ya identificados (blip, caja de musica, clic de luz, mascara, jumpscare).

## 2. Posiciones del HUD
```
python3 tools/fnaf2_layout.py FiveNightsatFreddys2.exe decomp layout_out
```
Pega `layout_frame_03.txt` (o dime las lineas de `danger 1`, `danger 2`, `wind up text`, `music button`, `flip animation`).

## 3. IDs de textura que debes mirar en tu carpeta de texturas
| Que | Objeto (handle) | Que buscar |
|---|---|---|
| Aviso caja de musica, oficina | `danger 1` (170) | Animation-0 y Animation-12 |
| Aviso caja de musica, camara | `danger 2` (171) | Animation-0 y Animation-12 |
| Animacion de subir monitor | `flip animation` (97) | todos los frames -> exportar como `flip_up_0..N.gs2` |
| Animacion de bajar monitor | `flip down` (98) | todos los frames -> `flip_down_0..N.gs2` |
| Toy Chica en Main Hall con luz | Active 16, Animation-49 | confirmar que es la 440 (1600x768) |
| Toy Chica en ducto izquierdo con luz | Active 16, Animation-52 | confirmar que es la 442 |
Rellena los `ASSET_ID_DANGER_*` y `DANGER_*_X/Y/W/H` en `include/asset_config.h`.
