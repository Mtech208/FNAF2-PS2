@echo off
setlocal EnableDelayedExpansion

:: --- Configura aquí la ruta a tu toolchain ps2dev (EE/bin) ---
set "PS2DEV_ROOT=%PS2DEV%"
if "%PS2DEV_ROOT%"=="" set "PS2DEV_ROOT=C:\ps2dev"

set "EE_BIN=%PS2DEV_ROOT%\ee\bin"
set "MAKE=make"

if not exist "%EE_BIN%\mips64r5900el-ps2-elf-g++.exe" (
    echo ERROR: no se encuentra el toolchain en %EE_BIN%
    echo Define la variable PS2DEV o edita compilar.bat
    pause
    exit /b 1
)

set PATH=%EE_BIN%;%PATH%

if "%1"=="" (
    echo Uso: compilar.bat [all|clean|distro] [PS2DEV=<ruta>]
    echo Ejemplo: compilar.bat all PS2DEV=C:\ps2dev
    goto :fin
)

if "%1"=="PS2DEV=" (
    set "PS2DEV_ROOT=%2"
    set "EE_BIN=%PS2DEV_ROOT%\ee\bin"
    set PATH=%EE_BIN%;%PATH%
    shift /2
)

if "%1"=="all" (
    echo Compilando fnaf2.elf con PS2DEV=%PS2DEV_ROOT%...
    make PS2DEV=%PS2DEV_ROOT% all
) else if "%1"=="clean" (
    echo Limpiando...
    make PS2DEV=%PS2DEV_ROOT% clean
) else if "%1"=="distro" (
    echo Generando distro...
    make PS2DEV=%PS2DEV_ROOT% distro
) else (
    make PS2DEV=%PS2DEV_ROOT% %*
)

:fin
endlocal
