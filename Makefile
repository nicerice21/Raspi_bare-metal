# Makefile - Raspberry Pi Zero WH bare-metal falling-block game
#
# Build with:  mingw32-make          (or a GNU make from MSYS2)
#
# Produces boot/kernel.img, which is copied to the SD card along with the
# firmware files that are already in boot/ (bootcode.bin, start.elf,
# fixup.dat) and config.txt.

# Use '>' as the recipe prefix so that the Makefile does not depend on
# literal tab characters.
.RECIPEPREFIX := >

TOOLCHAIN ?= arm-none-eabi-
CC       := $(TOOLCHAIN)gcc
OBJCOPY  := $(TOOLCHAIN)objcopy

# Commands for deleting build artifacts (Windows cmd vs POSIX sh).
ifeq ($(OS),Windows_NT)
  CLEAN_CMD := del /Q build\*.o kernel.elf boot\kernel.img 2>NUL
else
  CLEAN_CMD := rm -f build/*.o kernel.elf boot/kernel.img
endif

CPU      := arm1176jzf-s

CFLAGS   := -mcpu=$(CPU) -mfloat-abi=soft -O2 -Wall -Wextra \
            -ffreestanding -fno-common -fno-builtin \
            -DRASPPI=1 \
            -Iinclude -Ithird_party/uspi/include

ASFLAGS  := -mcpu=$(CPU) -Iinclude

SRC_C    := $(wildcard src/*.c)
SRC_S    := $(wildcard src/*.S)
USPI_C   := $(wildcard third_party/uspi/lib/*.c)

OBJS     := $(addprefix build/, $(notdir $(SRC_C:.c=.o) $(SRC_S:.S=.o)))
OBJS     += $(addprefix build/, $(notdir $(USPI_C:.c=.o)))

.PHONY: all clean

all: boot/kernel.img

# --- compile -----------------------------------------------------------------

build/%.o: src/%.c
> $(CC) $(CFLAGS) -c $< -o $@

build/%.o: src/%.S
> $(CC) $(ASFLAGS) -c $< -o $@

build/%.o: third_party/uspi/lib/%.c
> $(CC) $(CFLAGS) -c $< -o $@

# --- link --------------------------------------------------------------------

kernel.elf: $(OBJS) link.ld
> $(CC) $(CFLAGS) -nostdlib -nostartfiles -Wl,-T,link.ld -o kernel.elf $(OBJS) -lgcc

# --- image -------------------------------------------------------------------

boot/kernel.img: kernel.elf
> $(OBJCOPY) -O binary kernel.elf boot/kernel.img

# --- clean -------------------------------------------------------------------

clean:
>-$(CLEAN_CMD)
