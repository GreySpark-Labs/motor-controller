# MotionWorks Motor Control

This is a CLI which allows you to input commands to control a motor on an arbitrary pin in the Roblox game MotionWorks

## Prerequisites

- `riscv64-unknown-elf-gcc` (with 32-bit `rv32ima` / `ilp32` `libgcc`)
- `ld.lld` (from LLVM or a Rust toolchain)
- 
## Build commands

```
make          # Build all targets (lib, bare-metal ELF, Linux binary)
make bare     # Build bare-metal firmware -> out/motor.elf
make linux    # Build Linux binary        -> out/motor-linux
make lib      # Build Linux shared lib    -> out/libmotionworks.so
make clean    # Remove build/ and out/
```