CROSS ?= mipsel-linux-gnu-
SDK_ROOT ?= ../ps1-mmce
BUILD ?= build
SDK_VERSION := $(shell grep -o 'ps1_mmce VERSION [0-9.]*' $(SDK_ROOT)/CMakeLists.txt 2>/dev/null | cut -d' ' -f3)
ifeq ($(filter 1.%,$(SDK_VERSION)),)
$(error ps1-mmce 1.x is required in $(SDK_ROOT) (found '$(SDK_VERSION)'))
endif
ARCH := -march=mips1 -mabi=32 -EL -msoft-float -mno-abicalls -fno-pic -fno-pie -G0
FLAGS := $(ARCH) -Os -flto -ffreestanding -fno-builtin -fno-stack-protector -fno-strict-aliasing -ffunction-sections -fdata-sections -Wall -Wextra -Werror -Isrc -I$(SDK_ROOT)/src
SDK := $(addprefix $(SDK_ROOT)/src/,sio/sio.c sio/transport.c util/time.c util/calibration.c mmce/mmce.c mmce/mmce_fs.c mmce/mcfs.c)
SOURCES := $(SDK) src/loader.c src/loader_start.S src/loader_handoff.S src/loader_tail.S src/loader_bios.c src/loader_bios.S src/psx_exe.c src/link_speed.c src/platform.c src/gpu.c
.PHONY: all
all: $(BUILD)/mmce-loader.exe
$(BUILD):
	mkdir -p $@
$(BUILD)/loader-layout.ld: src/loader_layout.h tools/loader_layout.py | $(BUILD)
	python3 tools/loader_layout.py $@
$(BUILD)/mmce-loader.elf: $(SOURCES) $(wildcard src/*.h) $(wildcard $(SDK_ROOT)/src/*/*.h) loader.ld $(BUILD)/loader-layout.ld
	$(CROSS)gcc $(FLAGS) -nostdlib -static -no-pie -Wl,--build-id=none,--gc-sections,-Map=$(BUILD)/mmce-loader.map -L$(BUILD) -T loader.ld $(SOURCES) -o $@
$(BUILD)/mmce-loader.bin: $(BUILD)/mmce-loader.elf
	$(CROSS)objcopy -O binary $< $@
$(BUILD)/mmce-loader.exe: $(BUILD)/mmce-loader.bin tools/mkloaderexe.py tools/loader_layout.py src/loader_layout.h
	python3 tools/mkloaderexe.py $< $@
