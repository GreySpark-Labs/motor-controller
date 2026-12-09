/*
 * motionworks.c -- implementation of motionworks.h.
 *
 * Built two ways:
 *   bare metal   compiled into the program; hardware at physical addresses.
 *   -DMW_LINUX   libmotionworks.so; maps the hardware through /dev/mem. Uses
 *                raw system calls and no C library, so the same .so loads
 *                under any libc the guest has (uClibc today).
 */
#include "motionworks.h"

#define REG(base, off) (*(volatile uint32_t *)((uintptr_t)(base) + (off)))

static volatile uint8_t *bridge   = (volatile uint8_t *)MW_BRIDGE_BASE;
static volatile uint8_t *vram     = (volatile uint8_t *)MW_VRAM_BASE;
static volatile uint8_t *videoreg = (volatile uint8_t *)MW_PALETTE_BASE;   /* palette + control */
static volatile uint8_t *inputreg = (volatile uint8_t *)MW_KEYBOARD_BASE;  /* keyboard + pointer */

#define VRAM_BYTES (640u * 400u)

#ifdef MW_LINUX
static long sys6(long n, long a, long b, long c, long d, long e, long f)
{
    register long a0 asm("a0") = a, a1 asm("a1") = b, a2 asm("a2") = c;
    register long a3 asm("a3") = d, a4 asm("a4") = e, a5 asm("a5") = f;
    register long a7 asm("a7") = n;
    asm volatile("ecall" : "+r"(a0) : "r"(a1), "r"(a2), "r"(a3), "r"(a4), "r"(a5), "r"(a7) : "memory");
    return a0;
}
#define SYS_openat 56
#define SYS_close  57
#define SYS_read   63
#define SYS_write  64
#define SYS_mmap2  222
#define SYS_fcntl64 25
#define F_GETFL    3
#define F_SETFL    4
#define O_NONBLOCK 0x800
#define AT_FDCWD   (-100)
#define O_RDWR     2
#define O_SYNC     0x101000
#define PROT_RW    3
#define MAP_SHARED 1

static int ready;

static volatile uint8_t *map(int fd, uint32_t phys, uint32_t bytes)
{
    long p = sys6(SYS_mmap2, 0, (long)bytes, PROT_RW, MAP_SHARED, fd, (long)(phys >> 12));
    if (p < 0 && p > -4096) return 0;
    return (volatile uint8_t *)p;
}

int mw_init(void)
{
    if (ready) return 0;
    int fd = (int)sys6(SYS_openat, AT_FDCWD, (long)"/dev/mem", O_RDWR | O_SYNC, 0, 0, 0);
    if (fd < 0) return -1;
    volatile uint8_t *b = map(fd, MW_BRIDGE_BASE, 0x9000);
    volatile uint8_t *v = map(fd, MW_VRAM_BASE, (VRAM_BYTES + 4095) & ~4095u);
    volatile uint8_t *c = map(fd, MW_PALETTE_BASE, 0x1000);
    volatile uint8_t *k = map(fd, MW_KEYBOARD_BASE, 0x1000);
    sys6(SYS_close, fd, 0, 0, 0, 0, 0);
    if (!b || REG(b, 0) != 0x5652574Du) return -1;
    /* mw_getc() must not block, as on bare metal: stdin non-blocking */
    long flags = sys6(SYS_fcntl64, 0, F_GETFL, 0, 0, 0, 0);
    if (flags >= 0) sys6(SYS_fcntl64, 0, F_SETFL, flags | O_NONBLOCK, 0, 0, 0);
    bridge = b; vram = v; videoreg = c; inputreg = k;
    ready = 1;
    return 0;
}
#else
int mw_init(void)
{
    return REG(bridge, 0) == 0x5652574Du ? 0 : -1;
}
#endif

int mw_channel(int slot, int link, int pin)
{
    if (slot < 1 || slot > MW_SLOTS || link < 0 || link >= MW_LINKS || pin < 1 || pin > MW_PINS) return -1;
    return (slot - 1) * 176 + link * 16 + (pin - 1);
}

int mw_pin_info(int ch) { return ch < 0 ? 0 : (int)REG(bridge, 0x1000 + ch * 4); }

static int copy_name(int ch, uint32_t window, char out[33])
{
    int n = 0;
    if (ch >= 0) {
        REG(bridge, 0x20) = (uint32_t)ch;
        for (; n < 32; n++) {
            char c = (char)bridge[window + n];
            if (!c) break;
            out[n] = c;
        }
    }
    out[n] = 0;
    return n;
}
int mw_block_name(int ch, char out[33]) { return copy_name(ch, 0x40, out); }
int mw_pin_name(int ch, char out[33])   { return copy_name(ch, 0x60, out); }

int mw_find(int slot, int link, const char *name)
{
    char buf[33];
    for (int pin = 1; pin <= MW_PINS; pin++) {
        int ch = mw_channel(slot, link, pin);
        if (ch < 0 || !(mw_pin_info(ch) & MW_PRESENT)) continue;
        mw_pin_name(ch, buf);
        int i = 0;
        while (buf[i] && name[i] && buf[i] == name[i]) i++;
        if (buf[i] == 0 && name[i] == 0) return ch;
    }
    return -1;
}

typedef union { float f; uint32_t u; } bits_t;

float mw_read(int ch)
{
    bits_t b; b.u = ch < 0 ? 0 : REG(bridge, 0x3000 + ch * 4);
    return b.f;
}
int32_t mw_read_milli(int ch) { return ch < 0 ? 0 : (int32_t)REG(bridge, 0x5000 + ch * 4); }
void mw_write(int ch, float value)
{
    bits_t b; b.f = value;
    if (ch >= 0) REG(bridge, 0x3000 + ch * 4) = b.u;
}
void mw_write_milli(int ch, int32_t v) { if (ch >= 0) REG(bridge, 0x5000 + ch * 4) = (uint32_t)v; }
void mw_release(int ch) { if (ch >= 0) REG(bridge, 0x7000 + ch * 4) = 1; }

uint32_t mw_millis(void) { return REG(bridge, 0x18); }
uint32_t mw_frame(void) { return REG(bridge, 0x14); }
uint32_t mw_layout_revision(void) { return REG(bridge, 0x1C); }

#ifdef MW_LINUX
void mw_putc(int c) { char ch = (char)c; sys6(SYS_write, 1, (long)&ch, 1, 0, 0, 0); }
void mw_puts(const char *s)
{
    long n = 0;
    while (s[n]) n++;
    sys6(SYS_write, 1, (long)s, n, 0, 0, 0);
}
int mw_getc(void)
{
    unsigned char ch;
    return sys6(SYS_read, 0, (long)&ch, 1, 0, 0, 0) == 1 ? ch : -1;
}
#else
void mw_putc(int c) { REG(bridge, 0x80) = (uint32_t)(unsigned char)c; }
void mw_puts(const char *s) { while (*s) mw_putc(*s++); }
int mw_getc(void)
{
    uint32_t v = REG(bridge, 0x84);
    return v == 0xFFFFFFFFu ? -1 : (int)v;
}
#endif

int mw_screen_width(void) { return (int)REG(videoreg, 0x404); }
int mw_screen_height(void) { return (int)REG(videoreg, 0x408); }
uint8_t *mw_screen_pixels(void) { return (uint8_t *)vram; }
void mw_screen_palette(int index, uint32_t rgb) { if (index >= 0 && index < 256) REG(videoreg, index * 4) = rgb; }

static uint32_t video_mode;
void mw_screen_graphics(int on)
{
    video_mode = on ? (video_mode | 1u) : (video_mode & ~1u);
    REG(videoreg, 0x400) = video_mode;
}
void mw_screen_present_mode(int on)
{
    video_mode = on ? (video_mode | 2u) : (video_mode & ~2u);
    REG(videoreg, 0x400) = video_mode;
}
void mw_screen_present(void) { REG(videoreg, 0x410) = 1; }

int mw_key_scancode(void)
{
    if (!REG(inputreg, 4)) return -1;
    return (int)REG(inputreg, 0);
}
void mw_mouse(int *x, int *y, int *buttons)
{
    int px = (int)REG(inputreg, 0x10), py = (int)REG(inputreg, 0x14), pb = (int)REG(inputreg, 0x18);
    if (x) *x = px;
    if (y) *y = py;
    if (buttons) *buttons = pb;
}
int mw_mouse_wheel(void) { return (int32_t)REG(inputreg, 0x1C); }

void mw_power_off(void) { REG(bridge, 0x88) = 1; for (;;) {} }
void mw_reboot(void) { REG(bridge, 0x88) = 2; for (;;) {} }
