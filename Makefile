SDK ?= /home/freecarhungary2026/ps1-tools/PSn00bSDK-0.24-Linux
CC := $(SDK)/bin/mipsel-none-elf-gcc
ELF2X := $(SDK)/bin/elf2x
MKPSXISO := $(SDK)/bin/mkpsxiso

BUILD := build
TARGET := tombofthemask
SRC := art.c audio.c audio_data.c data.c draw.c game.c main.c plat_psx.c player.c progress.c \
       psx_art.c psx_gfx.c psx_math.c save.c things.c world.c
OBJS := $(addprefix $(BUILD)/,$(SRC:.c=.o))

CFLAGS := -O2 -g -Wall -Wextra -ffreestanding -fno-builtin -nostdlib \
          -ffunction-sections -fdata-sections -fsigned-char -fno-strict-overflow \
          -fno-strict-aliasing \
          -msoft-float -march=r3000 -mtune=r3000 -mabi=32 -mno-mt -mno-llsc \
          -G8 -fno-pic -mno-abicalls -mgpopt -mno-extern-sdata \
          -DPLATFORM_PSX -Isrc -Iinclude -I$(SDK)/include/libpsn00b
LDFLAGS := -nostdlib -Wl,-gc-sections -G8 -static \
           -T$(SDK)/lib/libpsn00b/ldscripts/exe.ld
LIBS := $(SDK)/lib/libpsn00b/release/libpsxgpu_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libpsxgte_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libpsxspu_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libpsxcd_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libpsxpress_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libpsxsio_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libpsxetc_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libpsxapi_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libsmd_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/liblzp_exe_gprel.a \
        $(SDK)/lib/libpsn00b/release/libc_exe_gprel.a \
        $(shell $(CC) -march=r3000 -msoft-float -mabi=32 -print-libgcc-file-name)

all: $(BUILD)/$(TARGET).exe

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) | $(BUILD)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

$(BUILD)/$(TARGET).exe: $(BUILD)/$(TARGET).elf
	$(ELF2X) -q $< $@

iso: $(BUILD)/$(TARGET).exe
	$(MKPSXISO) -y -o $(BUILD)/$(TARGET).iso iso.xml

clean:
	rm -rf $(BUILD)

.PHONY: all iso clean
