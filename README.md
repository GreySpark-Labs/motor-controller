# MotionWorks Motor Control

This is a CLI which allows you to input commands to control a motor on an arbitrary pin in the Roblox game MotionWorks

## Command Reference

**help**
Displays a version of this manual

**status**
Shows the current status of the motor control program

**stop**
Stops any current movement of the motor

**quit**
Shuts down the program and turns off the computer

**move**
Moves the motor in a given direction a specified amount of degrees. Example: ``move right 25`` or ``move left 90``

**speed**
Changes the speed of the motor, accepts a number from 1-100. Example: ``speed 25`` or ``speed 100``

## Hosted Binaries

🖥️ Bare Metal
https://bin.greyspark.dev/motor.elf

🐧 Linux
https://bin.greyspark.dev/motor.bin

## Required Setup (In-Game)

Simply connect the RISC-V Computer to a keyboard and a motor on any pin. A screen is preferred but not required. You can press enter on startup to auto select a pin, or type in a specific pin number.

## Build Prerequisites

- `riscv64-unknown-elf-gcc` (with 32-bit `rv32ima` / `ilp32` `libgcc`)
- `ld.lld` (from LLVM or a Rust toolchain)

## Build commands

```
make          # Build all targets (lib, bare-metal ELF, Linux binary)
make bare     # Build bare-metal firmware -> out/motor.elf
make linux    # Build Linux binary        -> out/motor-linux
make lib      # Build Linux shared lib    -> out/libmotionworks.so
make clean    # Remove build/ and out/
```