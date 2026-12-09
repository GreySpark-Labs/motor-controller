/*
 * motionworks.h -- the MotionWorks RISC-V Computer from C.
 *
 * Bare metal: compile src/motionworks.c into your program (it talks to the
 * hardware at its physical addresses). Linux: link -lmotionworks; the shared
 * library maps the same hardware through /dev/mem. The API is identical.
 *
 * Machine: rv32ima, ilp32 (no C, no F/D). Build with
 *   -march=rv32ima -mabi=ilp32
 */
#ifndef MOTIONWORKS_H
#define MOTIONWORKS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Physical addresses (see the documentation for every register). */
#define MW_BRIDGE_BASE   0x10004000u
#define MW_UART_BASE     0x10000000u
#define MW_VRAM_BASE     0x50000000u
#define MW_PALETTE_BASE  0x50F00000u
#define MW_VIDEO_CONTROL 0x50F00400u
#define MW_KEYBOARD_BASE 0x60000000u
#define MW_POINTER_BASE  0x60000010u

#define MW_SLOTS 6   /* Pin 1..6 of the computer           */
#define MW_LINKS 11  /* 0 = the block, 1..10 = hub links   */
#define MW_PINS  16  /* pins per block                     */

/* mw_pin_info() bits */
#define MW_PRESENT  1
#define MW_WRITABLE 2
#define MW_ANALOG   4

/* Call once before anything else. 0 = ready, -1 = no bridge (Linux: is
 * /dev/mem there, and are you root?). */
int mw_init(void);

/* Channels: slot 1..6 (the computer's Pin 1..6), link 0 for the block linked
 * there or 1..10 for a block behind an Input / Output Block, pin 1..16 in the
 * block's own order (its outputs first, then its inputs). */
int mw_channel(int slot, int link, int pin);
/* The channel of the pin called `name` (case-sensitive, as the game shows it:
 * "Speed", "Reading OK"), or -1. */
int mw_find(int slot, int link, const char *name);
int mw_pin_info(int channel);
/* Copies at most 32 characters + NUL. Returns the length. */
int mw_block_name(int channel, char out[33]);
int mw_pin_name(int channel, char out[33]);

/* Values. Bool pins read 0 / 1 and treat any non-zero write as on. A written
 * value is held until you write another or release the pin. */
float   mw_read(int channel);
int32_t mw_read_milli(int channel);          /* value * 1000 */
void    mw_write(int channel, float value);
void    mw_write_milli(int channel, int32_t value_x1000);
void    mw_release(int channel);

/* Time, as the game sees it. */
uint32_t mw_millis(void);
uint32_t mw_frame(void);
/* Changes whenever the vehicle is rebuilt and the channel layout moves. */
uint32_t mw_layout_revision(void);

/* Terminal (the same stream as the serial console). mw_getc: -1 if nothing
 * has been typed. On Linux these are stdout / stdin. */
void mw_putc(int c);
void mw_puts(const char *s);
int  mw_getc(void);

/* Screen: 640x400, one byte per pixel through a 256-colour palette.
 * mw_screen_graphics(1) takes the monitor from the terminal; (0) gives it back. */
int      mw_screen_width(void);
int      mw_screen_height(void);
uint8_t *mw_screen_pixels(void);
void     mw_screen_palette(int index, uint32_t rgb /* 0xRRGGBB */);
void     mw_screen_graphics(int on);
/* Optional double buffering: in present mode the monitor only shows frames
 * you finish with mw_screen_present(). */
void     mw_screen_present_mode(int on);
void     mw_screen_present(void);

/* Keyboard and mouse (while their blocks are captured). In terminal mode the
 * keyboard types into mw_getc() instead; in graphics mode read raw PS/2 set-2
 * scan codes here (0xF0 = release prefix, 0xE0 = extended). -1 = none. */
int  mw_key_scancode(void);
void mw_mouse(int *x, int *y, int *buttons /* bit0 left, bit1 right */);
int  mw_mouse_wheel(void);

void mw_power_off(void);
void mw_reboot(void);

#ifdef __cplusplus
}
#endif
#endif
