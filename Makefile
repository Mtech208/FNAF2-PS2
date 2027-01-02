# Makefile para port FNAF2 -> PlayStation 2 (EE / MIPS R5900)
# Toolchain: ps2dev (ee-gcc / ee-g++). Libs: gsKit, dmaKit, audsrv, libpad.

# --- Entorno PS2 (sobrescribible) ---
PS2DEV      ?= /opt/ps2dev/ps2dev
PS2SDK      ?= $(PS2DEV)/ps2sdk
EE_BIN      ?= $(PS2DEV)/ee/bin

EE_CC       := $(EE_BIN)/mips64r5900el-ps2-elf-gcc
EE_CXX      := $(EE_BIN)/mips64r5900el-ps2-elf-g++
EE_AR       := $(EE_BIN)/mips64r5900el-ps2-elf-ar
EE_STRIP    := $(EE_BIN)/mips64r5900el-ps2-elf-strip
EE_OBJCOPY  := $(EE_BIN)/mips64r5900el-ps2-elf-objcopy

# --- Rutas del proyecto ---
SRCDIR      := src
INCDIR      := include
OBJDIR      := build
ASSETS_DIR  := assets_ps2

# --- Banderas de compilación (a la medida del hardware PS2) ---
# -O2 -G0 : evita desbordar .sdata/.sbss (64 KB) del MIPS
# -fno-exceptions -fno-rtti : sin excepciones ni RTTI
# -fsingle-precision-constant : float 32 bits (FPU del GS acelera solo float)
# -mno-cheap-libcalls : llamadas completas a libc
CFLAGS   := -O2 -G0 -D_EE -fno-exceptions -fno-rtti -fsingle-precision-constant \
            -Wall -Wextra -Wno-unused-parameter \
            -ffunction-sections -fdata-sections \
            -I$(INCDIR) -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include \
            -I$(PS2DEV)/gsKit/include -I$(PS2SDK)/ports/include
CXXFLAGS := $(CFLAGS) -fno-exceptions -fno-rtti -fno-threadsafe-statics \
            -std=c++17

ASFLAGS  := -I$(INCDIR)
LDFLAGS  := -L$(PS2SDK)/ee/lib -L$(PS2DEV)/gsKit/lib -L$(PS2SDK)/ports/lib \
            -lgskit_toolkit -lgskit -ldmakit -lpng -lz -ljpeg \
            -laudsrv -lpad -lps2_drivers -lpatches -lcdvd -lm -lc \
            -T$(PS2SDK)/ee/startup/linkfile

EE_BIN_TARGET := fnaf2.elf
EE_BIN_STRIPPED := fnaf2_stripped.elf

# --- Fuentes ---
ENGINE_SRCS := $(wildcard $(SRCDIR)/engine/*.cpp)
GAME_SRCS   := $(wildcard $(SRCDIR)/game/*.cpp)
HAL_SRCS    := $(SRCDIR)/ps2_hal.cpp
MAIN_SRCS   := $(SRCDIR)/main.cpp

SRCS := $(MAIN_SRCS) $(HAL_SRCS) $(ENGINE_SRCS) $(GAME_SRCS)
OBJS := $(patsubst $(SRCDIR)/%.cpp,$(OBJDIR)/%.o,$(SRCS))

# --- Reglas por defecto ---
.PHONY: all clean run distro

all: $(EE_BIN_TARGET)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp
	@mkdir -p $(dir $@)
	$(EE_CXX) $(CXXFLAGS) -c $< -o $@

$(EE_BIN_TARGET): $(OBJS)
	$(EE_CXX) $(CXXFLAGS) $(OBJS) -o $@ $(LDFLAGS)
	$(EE_STRIP) --strip-unneeded $@ -o $(EE_BIN_STRIPPED) 2>/dev/null || true
	@echo "=== Generado: $(EE_BIN_TARGET) ==="

clean:
	rm -rf $(OBJDIR) $(EE_BIN_TARGET) $(EE_BIN_STRIPPED)

run: $(EE_BIN_TARGET)
	@echo "Ejectuar en PCSX2 o consola real con OPL/uLaunchELF."

distro: clean all
	@mkdir -p distro
	cp $(EE_BIN_TARGET) distro/
	cp -r $(ASSETS_DIR) distro/
	@echo "Paquete listo en distro/"
