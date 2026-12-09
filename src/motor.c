/*
 * motor.c -- turn a Motor from the terminal.
 *
 *   move right 90     turn 90 degrees to the right
 *   move left 1       turn 1 degree to the left
 *   speed 20          set the speed, 1-100 (% of the Motor's own Speed setting)
 *   stop              stop now (works while a move is running)
 *   status            show the speed and the motor's angle
 *   help, quit
 *
 * Wiring: a Motor on any of the computer's pins (it asks which at the start),
 * and a Keyboard so you can type.
 *
 * How it works, in MotionWorks terms:
 *   - mw_find(pin, 0, "Speed") finds the Motor's Speed input. Writing -1..1 to
 *     it spins the motor at that fraction of its Speed setting: negative is
 *     right, positive is left, 0 stops it (and Hold Position keeps it there).
 *   - mw_find(pin, 0, "Angle") finds its Angle output, in degrees, -180..180.
 *     It wraps around, so the program adds up the small change it sees each
 *     time through the loop to know how far the motor has really turned.
 *   - mw_getc() never waits, so one loop both reads what you type and keeps
 *     an eye on the motor.
 *
 * It uses only the MotionWorks API (no printf), so the same file builds for
 * Linux and for bare metal. With the Buildroot toolchain you could use
 * printf/fgets instead of the little helpers below.
 */
#include "motionworks.h"

/* ---- tiny text helpers ------------------------------------------------- */

static void print_int(int32_t v)
{
    char buf[12]; int n = 0;
    uint32_t u = v < 0 ? (uint32_t)-v : (uint32_t)v;
    if (v < 0) mw_putc('-');
    do { buf[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) mw_putc(buf[--n]);
}

/* thousandths -> "12.3" (one decimal place is plenty for degrees) */
static void print_milli(int32_t v)
{
    if (v < 0) { mw_putc('-'); v = -v; }
    v = (v + 50) / 100;               /* tenths, rounded */
    print_int(v / 10); mw_putc('.'); mw_putc((char)('0' + v % 10));
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

/* Split a line into up to 3 words, in place. Returns how many. */
static int split(char *line, char *word[3])
{
    int n = 0;
    while (*line && n < 3) {
        while (*line == ' ' || *line == '\t') *line++ = 0;
        if (!*line) break;
        word[n++] = line;
        while (*line && *line != ' ' && *line != '\t') line++;
    }
    return n;
}

/* "90" or "12.5" -> thousandths. Returns -1 if it isn't a positive number. */
static int32_t parse_milli(const char *s)
{
    int32_t whole = 0, frac = 0, scale = 1000;
    int digits = 0;
    for (; *s >= '0' && *s <= '9'; s++, digits++) {
        if (whole > 1000000) return -1;
        whole = whole * 10 + (*s - '0');
    }
    if (*s == '.') for (s++; *s >= '0' && *s <= '9'; s++, digits++)
        if (scale > 1) { scale /= 10; frac += (*s - '0') * scale; }
    if (*s || !digits) return -1;
    return whole * 1000 + frac;
}

/* ---- the motor ---------------------------------------------------------- */

static int speed_pin, angle_pin;
static int32_t speed_pct = 20;        /* 1..100 */

static int32_t moving;                /* 0 idle, +1 left, -1 right */
static int32_t target;                /* thousandths of a degree to turn */
static int32_t turned;                /* how far we have turned so far */
static int32_t last_angle;            /* last Angle reading, thousandths */
static uint32_t last_progress;        /* mw_millis() when it last moved */

static void drive(int32_t pct)        /* -100..100 */
{
    mw_write_milli(speed_pin, pct * 10);
}

static void start_move(int dir, int32_t degrees_milli)
{
    moving = dir;
    target = degrees_milli;
    turned = 0;
    last_angle = mw_read_milli(angle_pin);
    last_progress = mw_millis();
}

static void finish_move(const char *why)
{
    drive(0);
    moving = 0;
    mw_puts(why); mw_puts(", turned "); print_milli(turned); mw_puts(" degrees\n> ");
}

/* Called every time through the main loop while a move is running. */
static void update_move(void)
{
    /* How far did the shaft go since last time? Angle jumps from 180 to
     * -180 when it wraps, so bring the step back into -180..180. */
    int32_t now = mw_read_milli(angle_pin);
    int32_t step = now - last_angle;
    if (step > 180000) step -= 360000;
    if (step < -180000) step += 360000;
    last_angle = now;
    if (step < 0) step = -step;
    turned += step;
    if (step) last_progress = mw_millis();

    int32_t left_to_go = target - turned;
    if (left_to_go <= 0) { finish_move("done"); return; }

    /* Slow down over the last 30 degrees so small moves don't overshoot. */
    int32_t pct = speed_pct;
    if (left_to_go < 30000) {
        int32_t slow = speed_pct * left_to_go / 30000;
        pct = slow < 1 ? 1 : slow;
    }
    drive(moving * pct);

    if (mw_millis() - last_progress > 3000)
        finish_move("the motor isn't turning (blocked, or Speed is 0?)");
}

/* ---- commands ----------------------------------------------------------- */

static void help(void)
{
    mw_puts("commands:\n"
            "  move right <degrees>   e.g. move right 90\n"
            "  move left <degrees>    e.g. move left 1\n"
            "  speed <1-100>          % of the Motor's Speed setting (now ");
    print_int(speed_pct);
    mw_puts(")\n"
            "  stop, status, help, quit\n");
}

static void status(void)
{
    mw_puts("speed "); print_int(speed_pct);
    mw_puts(", angle "); print_milli(mw_read_milli(angle_pin));
    mw_puts(moving ? ", moving\n" : ", stopped\n");
}

/* Returns 0 to keep going, 1 to quit. */
static int run_command(char *line)
{
    char *w[3];
    int n = split(line, w);
    if (n == 0) return 0;

    if (same(w[0], "move") && n == 3) {
        int dir = same(w[1], "right") ? -1 : same(w[1], "left") ? 1 : 0;
        int32_t deg = parse_milli(w[2]);
        if (!dir || deg <= 0) { mw_puts("usage: move right|left <degrees>\n"); return 0; }
        start_move(dir, deg);
        mw_puts("moving "); mw_puts(w[1]); mw_putc(' '); print_milli(deg); mw_puts(" degrees\n");
        return 0;
    }
    if (same(w[0], "speed") && n == 2) {
        int32_t s = parse_milli(w[1]);
        if (s < 1000 || s > 100000 || s % 1000) { mw_puts("speed is a whole number, 1 to 100\n"); return 0; }
        speed_pct = s / 1000;
        mw_puts("speed "); print_int(speed_pct); mw_puts("\n");
        return 0;
    }
    if (same(w[0], "stop"))   { if (moving) { finish_move("stopped"); return 2; } drive(0); return 0; }
    if (same(w[0], "status")) { status(); return 0; }
    if (same(w[0], "help"))   { help(); return 0; }
    if (same(w[0], "quit") || same(w[0], "exit")) return 1;

    mw_puts("unknown command, try: help\n");
    return 0;
}

/* ---- typing ------------------------------------------------------------- */

static char line[64];
static int len;

/* Feed one typed character into line[]. Returns 1 when Enter finishes a line.
 * On Linux the terminal shows what you type; bare metal has no terminal
 * driver, so there the program echoes it itself. */
static int type_char(int c)
{
    if (c == '\r' || c == '\n') {
#ifndef MW_LINUX
        mw_putc('\n');
#endif
        line[len] = 0; len = 0;
        return 1;
    }
    if (c == 8 || c == 127) {         /* Backspace (either code) */
        if (len) {
            len--;
#ifndef MW_LINUX
            mw_puts("\b \b");
#endif
        }
    } else if (len < (int)sizeof line - 1 && c >= ' ') {
        line[len++] = (char)c;
#ifndef MW_LINUX
        mw_putc(c);
#endif
    }
    return 0;
}

static void read_line(void)           /* wait for a whole line */
{
    for (;;) {
        int c = mw_getc();
        if (c >= 0 && type_char(c)) return;
    }
}

/* Is there a Motor (a block with Speed and Angle) on this pin? */
static int has_motor(int pin)
{
    return mw_find(pin, 0, "Speed") >= 0 && mw_find(pin, 0, "Angle") >= 0;
}

/* Ask which of the computer's pins (1-6) the Motor is linked to. */
static int ask_pin(void)
{
    int first = 0;
    mw_puts("Motors found on pin:");
    for (int pin = 1; pin <= MW_SLOTS; pin++)
        if (has_motor(pin)) { mw_putc(' '); print_int(pin); if (!first) first = pin; }
    mw_puts(first ? "\n" : " none (link one and try again)\n");

    for (;;) {
        mw_puts("Which pin is the Motor on (1-6)");
        if (first) { mw_puts(" ["); print_int(first); mw_putc(']'); }
        mw_puts("? ");
        read_line();

        char *w[3];
        int32_t v = split(line, w) ? parse_milli(w[0]) : (int32_t)first * 1000;
        int pin = v % 1000 ? 0 : v / 1000;
        if (pin < 1 || pin > MW_SLOTS) mw_puts("type a number from 1 to 6\n");
        else if (!has_motor(pin)) { mw_puts("no Motor on pin "); print_int(pin); mw_puts("\n"); }
        else return pin;
    }
}

int main(void)
{
    if (mw_init() != 0) { mw_puts("no MotionWorks bridge (on Linux, run as root)\n"); return 1; }

    mw_puts("Motor control.\n");
    int pin = ask_pin();
    speed_pin = mw_find(pin, 0, "Speed");
    angle_pin = mw_find(pin, 0, "Angle");

    mw_puts("Using the Motor on pin "); print_int(pin); mw_puts(". Type help for commands.\n");
    status();
    mw_puts("> ");

    for (;;) {
        if (moving) update_move();

        int c = mw_getc();
        if (c < 0 || !type_char(c)) continue;
        int r = run_command(line);
        if (r == 1) break;
        if (r == 0 && !moving) mw_puts("> ");
    }

    drive(0);
    mw_release(speed_pin);            /* hand the pin back to normal wiring */
    mw_puts("bye\n");
    return 0;
}
