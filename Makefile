# MotionWorks RISC-V Computer SDK
#   make            build everything (lib + motor for bare metal & Linux)
#   make lib        build out/libmotionworks.so
#   make bare       build out/motor.elf (bare metal)
#   make linux      build out/motor.bin (Linux guest)
#   make clean      remove build/ and out/

CC      = riscv64-unknown-elf-gcc
ARCH    = -march=rv32ima_zicsr_zifencei -mabi=ilp32
CFLAGS  = $(ARCH) -Os -Wall -Wextra -Iinclude -ffreestanding -fno-builtin

SRC_DIR   = src
BARE_DIR  = bare
BUILD_DIR = build
OUT_DIR   = out

# A GNU-flavoured LLD for the shared library: riscv64-unknown-elf-ld has
# no -shared. rust-lld (any Rust toolchain) or ld.lld both work.
LLD    ?= $(firstword $(wildcard $(HOME)/.rustup/toolchains/*/lib/rustlib/*/bin/gcc-ld/ld.lld) ld.lld)
LIBGCC  = $(shell $(CC) -march=rv32im -mabi=ilp32 -print-libgcc-file-name)

LDFLAGS_SHARED = -m elf32lriscv -shared --hash-style=sysv
LDFLAGS_PIE    = -m elf32lriscv -pie --hash-style=sysv -dynamic-linker /lib/ld-uClibc.so.0 -e _start

.PHONY: all lib bare linux motor clean

all: motor

motor: lib bare linux

lib: $(OUT_DIR)/libmotionworks.so

bare: $(OUT_DIR)/motor.elf

linux: $(OUT_DIR)/motor.bin

$(BUILD_DIR) $(OUT_DIR):
	mkdir -p $@

# --- Shared Library (Linux guest) ----------------------------------------

$(BUILD_DIR)/motionworks.pic.o: $(SRC_DIR)/motionworks.c include/motionworks.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -DMW_LINUX -fPIC -c $< -o $@

$(OUT_DIR)/libmotionworks.so: $(BUILD_DIR)/motionworks.pic.o | $(OUT_DIR)
	$(LLD) $(LDFLAGS_SHARED) -soname libmotionworks.so $< -o $@

# --- Bare-Metal Firmware -------------------------------------------------

$(BUILD_DIR)/start.bare.o: $(BARE_DIR)/start.S | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/motionworks.bare.o: $(SRC_DIR)/motionworks.c include/motionworks.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/motor.bare.o: $(SRC_DIR)/motor.c include/motionworks.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT_DIR)/motor.elf: $(BUILD_DIR)/start.bare.o $(BUILD_DIR)/motionworks.bare.o $(BUILD_DIR)/motor.bare.o $(BARE_DIR)/bare.ld | $(OUT_DIR)
	$(CC) $(CFLAGS) -nostdlib -T $(BARE_DIR)/bare.ld \
	      $(BUILD_DIR)/start.bare.o $(BUILD_DIR)/motionworks.bare.o $(BUILD_DIR)/motor.bare.o \
	      $(LIBGCC) -o $@

# --- Linux Executable ----------------------------------------------------

$(BUILD_DIR)/linux_start.o: $(SRC_DIR)/linux_start.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -DMW_LINUX -fPIE -c $< -o $@

$(BUILD_DIR)/motor.linux.o: $(SRC_DIR)/motor.c include/motionworks.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -DMW_LINUX -fPIE -c $< -o $@

$(OUT_DIR)/motor.bin: $(BUILD_DIR)/linux_start.o $(BUILD_DIR)/motor.linux.o $(OUT_DIR)/libmotionworks.so | $(OUT_DIR)
	$(LLD) $(LDFLAGS_PIE) $(BUILD_DIR)/linux_start.o $(BUILD_DIR)/motor.linux.o \
	       -L$(OUT_DIR) -lmotionworks $(LIBGCC) -o $@

clean:
	rm -rf $(BUILD_DIR) $(OUT_DIR)