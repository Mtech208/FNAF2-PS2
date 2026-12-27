# ASSETS_README - Cómo obtener e integrar assets reales de FNAF2 al port PS2

## Problema
El repositorio no incluye assets gráficos ni de audio de FNAF2 por copyright. Actualmente usa placeholders (cuadros de color sólido y WAVs de prueba). El juego compila y corre a 60 FPS en PCSX2, pero solo muestra placeholders.

## Solución
Debes obtener los assets de tu **propia copia legal de FNAF2** (PC/Steam, APK de Android o XAP de Windows Phone) e integrarlos siguiendo estos pasos.

---

## Paso 1: Extraer assets del .exe de FNAF2

Los assets de FNAF2 están empacados dentro del ejecutable de Steam. Se pueden extraer con dos herramientas:

### Opción A: CTFAK2.0 (Clickteam Fusion Army Knife) - RECOMENDADO
Requiere .NET 6.0 Desktop Runtime en Windows.

```powershell
# 1. Descargar CTFAK2.0 desde: https://github.com/CTFAK/CTFAK2.0
# 2. Compilar:
cd tools\ctfak2
dotnet build CTFAK.sln -c Release

# 3. Extraer imágenes:
CTFAK.Cli.exe "C:\Program Files (x86)\Steam\steamapps\common\Five Nights at Freddy's 2\FiveNightsatFreddys2.exe" -tool "Image Dumper" -closeonfinish

# 4. Extraer sonidos:
CTFAK.Cli.exe "C:\Program Files (x86)\Steam\steamapps\common\Five Nights at Freddy's 2\FiveNightsatFreddys2.exe" -tool "Sound Dumper" -closeonfinish
```

Los assets se guardan en:
```
tools\ctfak2\Interface\CTFAK.Cli\bin\Release\net6.0-windows\Dumps\Five Nights at Freddys 2\
  Images\   (imágenes extraídas)
  Sounds\   (sonidos extraídos)
```

### Opción B: SourceExplorer (alternativa)
Requiere Visual Studio Build Tools y meson.

```powershell
cd tools\sourceexplorer
git submodule update --init --recursive
setup.bat msvc
compile.bat
build\srcexp.exe "C:\Program Files (x86)\Steam\steamapps\common\Five Nights at Freddy's 2\FiveNightsatFreddys2.exe"
```

### Opción C: The Spriters Resource (assets ya ripados)
`spriters-resource.com/pc_computer/fivenightsatfreddys2/` tiene sprites y sonidos de FNAF2 PC ya extraídos. Necesitarás renombrarlos para que encajen en la convención del proyecto.

---

## Paso 2: Copiar assets a assets_raw/

```powershell
# Si usaste CTFAK2.0:
Copy-Item "tools\ctfak2\Interface\CTFAK.Cli\bin\Release\net6.0-windows\Dumps\Five Nights at Freddys 2\Images\*" assets_raw\images\
Copy-Item "tools\ctfak2\Interface\CTFAK.Cli\bin\Release\net6.0-windows\Dumps\Five Nights at Freddys 2\Sounds\*" assets_raw\sounds\
```

---

## Paso 3: Convertir a formato GS nativo (.gs2)

```bash
python tools/extract_and_convert.py
```

Esto hace:
1. Lee `assets_raw/` (prioridad) o `ref_wp/Resources/`
2. Convierte imágenes → PNG 8-bit indexada → .gs2 (formato GS nativo de PS2)
   - PAL8 (8-bit indexado + paleta): para fondos y sprites (ahorra ~75% VRAM)
   - CT16 (16-bit RGB565): para jumpscares (más calidad)
   - Canvas PoT (máximo 512×512)
3. Copia audios → `assets_ps2/sfx/sfx_N.wav`
4. Regenera `include/asset_manifest.h` con la tabla estática de rutas y dimensiones

Salida esperada:
- `assets_ps2/gfx/tex_0.gs2` .. `tex_803.gs2` (804 imágenes)
- `assets_ps2/sfx/sfx_0.wav` .. `sfx_65.wav` (66 sonidos)
- `include/asset_manifest.h` (870 entradas)

---

## Paso 4: Convertir audios a formato PS2 (requerido)

Los audios deben ser WAV PCM 22050 Hz, 16-bit, Mono. Si tus archivos no lo son, usa ffmpeg:

```powershell
# Instalar ffmpeg primero (https://ffmpeg.org/download.html)
Get-ChildItem assets_ps2\sfx\*.wav | ForEach-Object {
    ffmpeg -i $_.FullName -ar 22050 -ac 1 -acodec pcm_s16le "$($_.BaseName)_pcm.wav"
    Move-Item "$($_.BaseName)_pcm.wav" $_.FullName -Force
}
```

---

## Paso 5: Verificar y mapear IDs de assets

Los archivos en `assets_ps2/` usan nombres genéricos (`tex_0.gs2`, `sfx_0.wav`, etc.). Para saber qué imagen es cada cosa:

### Ver las imágenes en Windows
```bash
python tools/gs2_to_png_batch.py
```
Esto convierte todos los `.gs2` a `.png` en `assets_ps2/gfx_png_viewer/` para que puedas abrirlos con cualquier visor de Windows.

### Editar include/asset_config.h
Revisa `contact_sheet.png` (o los PNG generados) y anota qué ID es cada cosa. Luego edita `include/asset_config.h`:

```c
#define ASSET_ID_BG_OFFICE        <ID_de_oficina>
#define ASSET_ID_BG_CAM           <ID_de_camaras>
#define ASSET_ID_BG_MENU          <ID_de_menu>
#define ASSET_ID_SPRITE_TOY_FREDDY <ID_de_toy_freddy>
#define ASSET_ID_SPRITE_TOY_BONNIE <ID_de_toy_bonnie>
#define ASSET_ID_SPRITE_TOY_CHICA  <ID_de_toy_chica>
#define ASSET_ID_SPRITE_MANGLE     <ID_de_mangle>
#define ASSET_ID_SPRITE_BALLOON_BOY <ID_de_balloon_boy>
#define ASSET_ID_SPRITE_WITHERED_FREDDY <ID_de_withered_freddy>
#define ASSET_ID_SPRITE_WITHERED_BONNIE <ID_de_withered_bonnie>
#define ASSET_ID_SPRITE_WITHERED_CHICA  <ID_de_withered_chica>
#define ASSET_ID_SPRITE_WITHERED_FOXY   <ID_de_withered_foxy>
#define ASSET_ID_SPRITE_PUPPET          <ID_de_puppet>
#define ASSET_ID_SPRITE_GOLDEN_FREDDY   <ID_de_golden_freddy>
#define ASSET_ID_SPRITE_FLASHLIGHT      <ID_de_flashlight>
#define ASSET_ID_SPRITE_FREDDY_MASK     <ID_de_mask>
#define ASSET_ID_SPRITE_ANIMATRONIC     <ID_de_sprite_generico>
```

Los IDs de sonidos empiezan en 804 (según el manifest):
```c
#define ASSET_ID_SFX_BASE           804
#define ASSET_ID_SFX_FLASHLIGHT       805
#define ASSET_ID_SFX_DOOR             806
#define ASSET_ID_SFX_MUSIC_BOX        807
#define ASSET_ID_SFX_CAMERA           808
#define ASSET_ID_SFX_PHONE            809
#define ASSET_ID_SFX_JUMPSCARE        810
#define ASSET_ID_SFX_6AM              811
```

---

## Paso 6: Verificar y ejecutar

Los archivos en `assets_ps2/` usan los mismos nombres que los placeholders originales, por lo que **no hace falta recompilar `fnaf2.elf`** si mantienes los mismos nombres de archivo.

Estructura esperada en `assets_ps2/`:
```
assets_ps2/
  gfx/
    tex_0.gs2 .. tex_803.gs2  (804 imágenes en formato GS nativo)
  sfx/
    sfx_0.wav .. sfx_65.wav   (66 sonidos WAV PCM 22050Hz 16-bit Mono)
```

Copia `fnaf2.elf` + carpeta `assets_ps2/` a PCSX2 o a una PS2 real (USB con OPL/uLaunchELF) y ejecuta.

---

## Flujo completo resumido

```bash
# 1. Extraer assets del .exe de Steam (con CTFAK2.0 o SourceExplorer)
# 2. Copiar a assets_raw/
# 3. Convertir a formato GS nativo
python tools/extract_and_convert.py

# 4. Convertir audios con ffmpeg (en Windows PowerShell)
Get-ChildItem assets_ps2\sfx\*.wav | ForEach-Object {
    ffmpeg -i $_.FullName -ar 22050 -ac 1 -acodec pcm_s16le "$($_.BaseName)_pcm.wav"
    Move-Item "$($_.BaseName)_pcm.wav" $_.FullName -Force
}

# 5. Editar include/asset_config.h con los IDs correctos
# 6. Compilar y ejecutar
make clean && make
# Copiar fnaf2.elf + assets_ps2/ a PCSX2 o PS2 real
```

---

## ADVERTENCIA LEGAL

Los assets de Five Nights at Freddy's 2 son propiedad de ScottGames / Clickteam. Esta guía es únicamente para usuarios que posean una copia legal del juego y deseen usarla con este port homebrew de PS2. No distribuyas assets extraídos.
