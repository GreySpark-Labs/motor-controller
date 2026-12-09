/* Bare-metal entry for the MotionWorks RISC-V Computer.
 * The host sets sp (top of RAM), a0 (RAM size) and a1 (bridge base). */
    .section .text.start
    .globl _start
_start:
    la   t0, __bss_start
    la   t1, __bss_end
1:  bgeu t0, t1, 2f
    sw   zero, 0(t0)
    addi t0, t0, 4
    j    1b
2:  call main
    li   t0, 0x10004088      /* bridge POWER: 1 = off */
    li   t1, 1
    sw   t1, 0(t0)
3:  j    3b
