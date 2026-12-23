#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/reboot.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#include "font8x8.h"

#define MODELS_DIR "/mnt/sd/rp2os/models"
#define LLAMA_BIN  "/usr/bin/llama-cli"
#define MAX_MODELS 32
#define MAX_EVENTS 16

typedef struct {
    int fd;
    uint8_t *mem;
    uint8_t *hw_mem;
    size_t size;
    int width;
    int height;
    int phys_height;
    int y_off;
    int bpp;
    int line_len;
    int headless;
    struct fb_var_screeninfo vinfo;
} Framebuffer;

typedef struct {
    const char *name;
    uint8_t bg[3];
    uint8_t panel[3];
    uint8_t border[3];
    uint8_t bright[3];
    uint8_t dim[3];
    uint8_t text[3];
    uint8_t warn[3];
} Theme;

static const Theme THEMES[2] = {
    {
        "GREEN",
        {  8,  14,   8 },
        { 14,  26,  14 },
        { 48,  88,  32 },
        {136, 255,  60 },
        { 96, 168,  64 },
        {232, 255, 218 },
        {255, 196,  72 }
    },
    {
        "AMBER",
        { 15,  11,   6 },
        { 26,  19,   9 },
        { 92,  60,  18 },
        {255, 176,  46 },
        {172, 118,  40 },
        {255, 236, 190 },
        {255,  96,  64 }
    }
};
static int g_theme_idx = 0;

typedef enum {
    UI_NONE = 0,
    UI_UP,
    UI_DOWN,
    UI_LEFT,
    UI_RIGHT,
    UI_A,
    UI_B,
    UI_X,
    UI_Y,
    UI_START,
    UI_SELECT,
    UI_L1,
    UI_R1,
    UI_L2,
    UI_R2,
    UI_HOME,
    UI_VOL_UP,
    UI_VOL_DOWN,
    UI_POWER
} UiButton;

typedef enum {
    TAB_AI = 0,
    TAB_APPS,
    TAB_MODELS,
    TAB_SYS,
    TAB_COUNT
} TopTab;

typedef enum {
    SUB_NONE = 0,
    SUB_AI_OUTPUT,
    SUB_AI_OSK,
    SUB_GOL,
    SUB_INPUT_TEST
} SubView;

static const char *TAB_NAMES[TAB_COUNT] = { "AI", "APP", "MOD", "SYS" };

static const char *PROMPT_LABELS[] = {
    "Productivity tips",
    "How a CPU works",
    "Pocket PC haiku",
    "Breathe exercise"
};
static const char *PRESET_PROMPTS[] = {
    "Give me 3 quick productivity tips for today.",
    "Explain how a CPU works in 2 simple sentences.",
    "Write a short haiku about a pocket computer.",
    "Give me a 1-minute breathing exercise."
};
static const int NUM_PROMPTS = 4;

static const char *OSK_ROWS[4] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM,.?"
};
static int g_osk_r = 1;
static int g_osk_c = 0;
static char g_custom_prompt[128] = "";

static char g_models[MAX_MODELS][256];
static long g_model_mb[MAX_MODELS];
static int g_model_count = 0;
static int g_selected_model = 0;

static uint16_t g_last_raw_code = 0;
static const char *g_last_btn_name = "NONE";

#define GOL_W 62
#define GOL_H 31
static uint8_t g_gol[GOL_H][GOL_W];
static uint8_t g_gol_next[GOL_H][GOL_W];
static int g_gol_cx = GOL_W / 2;
static int g_gol_cy = GOL_H / 2;
static int g_gol_running = 1;
static int g_gol_gen = 0;
static int g_gol_delay_ms = 100;

#define HIST_N 26
static int g_load_hist[HIST_N];
static int g_load_pos = 0;

static const char *button_name(UiButton b) {
    switch (b) {
        case UI_UP:       return "UP";
        case UI_DOWN:     return "DOWN";
        case UI_LEFT:     return "LEFT";
        case UI_RIGHT:    return "RIGHT";
        case UI_A:        return "A";
        case UI_B:        return "B";
        case UI_X:        return "X";
        case UI_Y:        return "Y";
        case UI_START:    return "START";
        case UI_SELECT:   return "SELECT";
        case UI_L1:       return "L1";
        case UI_R1:       return "R1";
        case UI_L2:       return "L2";
        case UI_R2:       return "R2";
        case UI_HOME:     return "HOME";
        case UI_VOL_UP:   return "VOL+";
        case UI_VOL_DOWN: return "VOL-";
        case UI_POWER:    return "POWER";
        default:          return "NONE";
    }
}

static uint32_t rgb_to_fb(const Framebuffer *fb, uint8_t r, uint8_t g, uint8_t b) {
    if (fb->bpp == 16) {
        return (uint32_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    }
    uint32_t ro = fb->vinfo.red.length   ? fb->vinfo.red.offset   : 16;
    uint32_t go = fb->vinfo.green.length ? fb->vinfo.green.offset : 8;
    uint32_t bo = fb->vinfo.blue.length  ? fb->vinfo.blue.offset  : 0;
    uint32_t ao = fb->vinfo.transp.length ? fb->vinfo.transp.offset : 24;
    return (0xFFu << ao) | ((uint32_t)r << ro) | ((uint32_t)g << go) | ((uint32_t)b << bo);
}

static uint32_t tc(const Framebuffer *fb, const uint8_t c[3]) {
    return rgb_to_fb(fb, c[0], c[1], c[2]);
}

static void fb_put_pixel(Framebuffer *fb, int x, int y, uint32_t color) {
    if (fb->headless || !fb->mem) return;
    if (x < 0 || y < 0 || x >= fb->width || y >= fb->height) return;
    int py = y + fb->y_off;
    if (py < 0 || py >= fb->phys_height) return;
    size_t off = (size_t)py * (size_t)fb->line_len + (size_t)x * (size_t)(fb->bpp / 8);
    if (fb->bpp == 32) {
        *(uint32_t *)(fb->mem + off) = color;
    } else if (fb->bpp == 16) {
        *(uint16_t *)(fb->mem + off) = (uint16_t)color;
    }
}

static void fb_fill_rect(Framebuffer *fb, int x, int y, int w, int h, uint32_t color) {
    if (fb->headless || !fb->mem) return;
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            fb_put_pixel(fb, i, j, color);
}

static void fb_draw_rect(Framebuffer *fb, int x, int y, int w, int h, uint32_t color) {
    fb_fill_rect(fb, x, y, w, 2, color);
    fb_fill_rect(fb, x, y + h - 2, w, 2, color);
    fb_fill_rect(fb, x, y, 2, h, color);
    fb_fill_rect(fb, x + w - 2, y, 2, h, color);
}

static void fb_clear(Framebuffer *fb, uint32_t color) {
    fb_fill_rect(fb, 0, 0, fb->width, fb->height, color);
}

static void fb_draw_char(Framebuffer *fb, int x, int y, char c, int scale, uint32_t fg) {
    if (fb->headless || !fb->mem) return;
    if (c < 32 || c > 126) c = '?';
    const uint8_t *glyph = FONT8X8[c - 32];
    for (int row = 0; row < 8; row++) {
        uint8_t bits = glyph[row];
        for (int col = 0; col < 8; col++) {
            if (bits & (1u << col)) {
                fb_fill_rect(fb, x + col * scale, y + row * scale, scale, scale, fg);
            }
        }
    }
}

static void fb_draw_text(Framebuffer *fb, int x, int y, const char *s, int scale, uint32_t fg) {
    int cx = x;
    while (*s) {
        if (*s == '\n') {
            cx = x;
            y += 10 * scale;
        } else {
            fb_draw_char(fb, cx, y, *s, scale, fg);
            cx += 8 * scale;
        }
        s++;
    }
}

static void fb_draw_wrapped(Framebuffer *fb, int x, int y, int max_w, int max_y,
                            const char *s, int scale, uint32_t fg) {
    int cw = 8 * scale;
    int lh = 10 * scale;
    int cx = x;
    int cy = y;
    while (*s && cy + 8 * scale <= max_y) {
        if (*s == '\n') {
            cx = x;
            cy += lh;
            s++;
            continue;
        }
        if (cx + cw > x + max_w) {
            cx = x;
            cy += lh;
            if (cy + 8 * scale > max_y) break;
        }
        fb_draw_char(fb, cx, cy, *s, scale, fg);
        cx += cw;
        s++;
    }
}

static void fb_draw_panel(Framebuffer *fb, int x, int y, int w, int h, const char *title) {
    const Theme *th = &THEMES[g_theme_idx];
    uint32_t br = tc(fb, th->bright);
    uint32_t bd = tc(fb, th->border);
    fb_fill_rect(fb, x, y, w, h, tc(fb, th->panel));
    fb_draw_rect(fb, x, y, w, h, bd);
    if (title && *title) {
        fb_fill_rect(fb, x + 2, y + 2, w - 4, 36, tc(fb, th->bg));
        fb_fill_rect(fb, x + 2, y + 38, w - 4, 2, bd);
        fb_draw_text(fb, x + 12, y + 8, title, 3, br);
    }
}

static void fb_present(Framebuffer *fb) {
    if (fb->headless || !fb->mem || fb->fd < 0) return;
    if (fb->hw_mem) memcpy(fb->hw_mem, fb->mem, fb->size);
    pwrite(fb->fd, fb->mem, fb->size, 0);
    fb->vinfo.yoffset = 0;
    fb->vinfo.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
    ioctl(fb->fd, FBIOPAN_DISPLAY, &fb->vinfo);
}

static int fb_init(Framebuffer *fb) {
    memset(fb, 0, sizeof(*fb));
    const char *paths[] = { "/dev/fb0", "/dev/graphics/fb0" };
    fb->fd = -1;
    for (int i = 0; i < 2; i++) {
        fb->fd = open(paths[i], O_RDWR);
        if (fb->fd >= 0) break;
    }
    if (fb->fd < 0) {
        fb->headless = 1; fb->width = 640; fb->height = 480;
        return 0;
    }
    struct fb_fix_screeninfo finfo;
    if (ioctl(fb->fd, FBIOGET_VSCREENINFO, &fb->vinfo) < 0 ||
        ioctl(fb->fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        close(fb->fd); fb->fd = -1; fb->headless = 1;
        return 0;
    }
    ioctl(fb->fd, FBIOBLANK, FB_BLANK_UNBLANK);
    fb->width = (int)fb->vinfo.xres;
    fb->phys_height = (int)fb->vinfo.yres;
    /* Retroid Pocket 2 mtkfb reports 640x800 with the physical 640x480 LCD centered at y=160 */
    if (fb->phys_height > 480) {
        fb->height = 480;
        fb->y_off = (fb->phys_height - 480) / 2;
    } else {
        fb->height = fb->phys_height;
        fb->y_off = 0;
    }
    fb->bpp = (int)fb->vinfo.bits_per_pixel;
    fb->line_len = (int)finfo.line_length;
    fb->size = (size_t)fb->line_len * (size_t)fb->phys_height;
    fb->mem = calloc(1, fb->size);
    if (!fb->mem) { fb->headless = 1; return 0; }
    void *m = mmap(NULL, (size_t)finfo.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb->fd, 0);
    if (m != MAP_FAILED) fb->hw_mem = (uint8_t *)m;
    fprintf(stderr, "[pocket-ui] fb0: %dx%d (logical %dx%d y_off=%d) %dbpp R=%u G=%u B=%u\n",
            fb->width, fb->phys_height, fb->width, fb->height, fb->y_off, fb->bpp,
            fb->vinfo.red.offset, fb->vinfo.green.offset, fb->vinfo.blue.offset);
    return 0;
}

#define RETROID_IOCTL_ADD_GPIO 0x40046b01u
#define RETROID_IOCTL_ADD_ADC  0x40046b02u

typedef struct {
    int gpio;
    UiButton btn;
} RetroidGpioMap;

static const RetroidGpioMap RP2_GPIOS[] = {
    { 11, UI_UP     }, /* BTN_DPAD_UP    */
    { 12, UI_DOWN   }, /* BTN_DPAD_DOWN  */
    { 73, UI_LEFT   }, /* BTN_DPAD_LEFT  */
    { 71, UI_RIGHT  }, /* BTN_DPAD_RIGHT */
    { 14, UI_A      }, /* BTN_SOUTH (A)  */
    { 15, UI_B      }, /* BTN_EAST  (B)  */
    { 17, UI_X      }, /* BTN_NORTH (X)  */
    { 18, UI_Y      }, /* BTN_WEST  (Y)  */
    { 75, UI_L1     }, /* BTN_TL    (L1) */
    { 21, UI_R1     }, /* BTN_TR    (R1) */
    { 67, UI_L2     }, /* BTN_TL2   (L2) */
    { 20, UI_R2     }, /* BTN_TR2   (R2) */
    { 60, UI_SELECT }, /* BTN_SELECT     */
    {  1, UI_START  }, /* BTN_START      */
    {  4, UI_HOME   }, /* KEY_HOME       */
    { 22, UI_UP     }, /* Right stick UP    */
    { 23, UI_DOWN   }, /* Right stick DOWN  */
    { 25, UI_LEFT   }, /* Right stick LEFT  */
    { 24, UI_RIGHT  }  /* Right stick RIGHT */
};
#define RP2_GPIO_COUNT ((int)(sizeof(RP2_GPIOS) / sizeof(RP2_GPIOS[0])))
#define RP2_ADC_COUNT  2
#define RP2_TOTAL_BYTES (RP2_GPIO_COUNT + RP2_ADC_COUNT)

static int g_retroid_fd = -1;
static uint8_t g_rp2_base[RP2_TOTAL_BYTES];
static uint8_t g_rp2_prev[RP2_TOTAL_BYTES];
static int g_adc_prev_dir[2] = { 0, 0 };
static int g_rp2_ready = 0;

static void open_retroid_input(void) {
    g_retroid_fd = open("/dev/retroid_input", O_RDONLY);
    if (g_retroid_fd < 0) return;
    for (int i = 0; i < RP2_GPIO_COUNT; i++) {
        ioctl(g_retroid_fd, RETROID_IOCTL_ADD_GPIO, RP2_GPIOS[i].gpio);
    }
    /* Left analog stick ADC channels (1 = Y/X, 12 = X/Y) */
    ioctl(g_retroid_fd, RETROID_IOCTL_ADD_ADC, 1);
    ioctl(g_retroid_fd, RETROID_IOCTL_ADD_ADC, 12);

    uint8_t init_buf[RP2_TOTAL_BYTES];
    ssize_t n = read(g_retroid_fd, init_buf, sizeof(init_buf));
    if (n == RP2_TOTAL_BYTES) {
        memcpy(g_rp2_base, init_buf, sizeof(init_buf));
        memcpy(g_rp2_prev, init_buf, sizeof(init_buf));
        g_rp2_ready = 1;
        fprintf(stderr, "[pocket-ui] /dev/retroid_input ready (%d GPIOs + 2 ADC: %u, %u)\n",
                RP2_GPIO_COUNT, init_buf[RP2_GPIO_COUNT], init_buf[RP2_GPIO_COUNT + 1]);
    } else {
        fprintf(stderr, "[pocket-ui] /dev/retroid_input init read=%d\n", (int)n);
    }
}

static UiButton poll_retroid_gpio(void) {
    if (g_retroid_fd < 0 || !g_rp2_ready) return UI_NONE;
    uint8_t cur[RP2_TOTAL_BYTES];
    ssize_t n = read(g_retroid_fd, cur, sizeof(cur));
    if (n != RP2_TOTAL_BYTES) return UI_NONE;
    UiButton pressed = UI_NONE;
    for (int i = 0; i < RP2_GPIO_COUNT; i++) {
        if (cur[i] != g_rp2_prev[i]) {
            if (cur[i] != g_rp2_base[i] && pressed == UI_NONE) {
                pressed = RP2_GPIOS[i].btn;
                g_last_raw_code = (uint16_t)RP2_GPIOS[i].gpio;
                g_last_btn_name = button_name(pressed);
            }
            g_rp2_prev[i] = cur[i];
        }
    }
    if (pressed != UI_NONE) return pressed;

    /* Left analog stick threshold check (center ~base, deadzone +/-40) */
    for (int a = 0; a < 2; a++) {
        int val = (int)cur[RP2_GPIO_COUNT + a];
        int ctr = (int)g_rp2_base[RP2_GPIO_COUNT + a];
        int dir = 0;
        if (val < ctr - 40) dir = -1;
        else if (val > ctr + 40) dir = 1;
        if (dir != g_adc_prev_dir[a]) {
            g_adc_prev_dir[a] = dir;
            if (dir != 0) {
                if (a == 0) pressed = (dir < 0) ? UI_RIGHT : UI_LEFT;
                else        pressed = (dir < 0) ? UI_DOWN  : UI_UP;
                g_last_raw_code = (uint16_t)(1000 + a);
                g_last_btn_name = button_name(pressed);
                return pressed;
            }
        }
    }
    return UI_NONE;
}

static int open_input_devices(int fds[MAX_EVENTS]) {
    int count = 0;
    for (int i = 0; i < MAX_EVENTS; i++) {
        char path[64];
        snprintf(path, sizeof(path), "/dev/input/event%d", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) fds[count++] = fd;
    }
    return count;
}

static UiButton poll_button(int fds[MAX_EVENTS], int count) {
    fd_set rfds;
    FD_ZERO(&rfds);
    int maxfd = -1;
    for (int i = 0; i < count; i++) {
        FD_SET(fds[i], &rfds);
        if (fds[i] > maxfd) maxfd = fds[i];
    }
    if (maxfd < 0) { usleep(50000); return UI_NONE; }

    struct timeval tv = { 0, 25000 };
    int r = select(maxfd + 1, &rfds, NULL, NULL, &tv);
    if (r <= 0) return UI_NONE;

    for (int i = 0; i < count; i++) {
        if (!FD_ISSET(fds[i], &rfds)) continue;
        struct input_event ev;
        while (read(fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_KEY && ev.value == 1) {
                g_last_raw_code = ev.code;
                UiButton mapped = UI_NONE;
                switch (ev.code) {
                    case KEY_UP:
                    case BTN_DPAD_UP:    mapped = UI_UP; break;
                    case KEY_DOWN:
                    case BTN_DPAD_DOWN:  mapped = UI_DOWN; break;
                    case KEY_LEFT:
                    case BTN_DPAD_LEFT:  mapped = UI_LEFT; break;
                    case KEY_RIGHT:
                    case BTN_DPAD_RIGHT: mapped = UI_RIGHT; break;
                    case KEY_Z:
                    case BTN_SOUTH:      mapped = UI_A; break;
                    case KEY_X:
                    case KEY_ESC:
                    case BTN_EAST:       mapped = UI_B; break;
                    case KEY_A:
                    case BTN_NORTH:      mapped = UI_X; break;
                    case KEY_S:
                    case BTN_WEST:       mapped = UI_Y; break;
                    case KEY_ENTER:
                    case BTN_START:      mapped = UI_START; break;
                    case KEY_LEFTSHIFT:
                    case KEY_RIGHTSHIFT:
                    case BTN_SELECT:     mapped = UI_SELECT; break;
                    case KEY_Q:
                    case BTN_TL:         mapped = UI_L1; break;
                    case KEY_W:
                    case BTN_TR:         mapped = UI_R1; break;
                    case KEY_1:
                    case BTN_TL2:        mapped = UI_L2; break;
                    case KEY_2:
                    case BTN_TR2:        mapped = UI_R2; break;
                    case KEY_H:
                    case KEY_HOME:
                    case BTN_MODE:       mapped = UI_HOME; break;
                    case KEY_EQUAL:
                    case KEY_VOLUMEUP:   mapped = UI_VOL_UP; break;
                    case KEY_MINUS:
                    case KEY_BACK:
                    case KEY_VOLUMEDOWN: mapped = UI_VOL_DOWN; break;
                    case KEY_POWER:      mapped = UI_POWER; break;
                    default: break;
                }
                if (mapped != UI_NONE) {
                    g_last_btn_name = button_name(mapped);
                    return mapped;
                }
            } else if (ev.type == EV_ABS) {
                if (ev.code == ABS_HAT0Y && ev.value < 0) { g_last_raw_code = ev.code; g_last_btn_name = "D-UP"; return UI_UP; }
                if (ev.code == ABS_HAT0Y && ev.value > 0) { g_last_raw_code = ev.code; g_last_btn_name = "D-DOWN"; return UI_DOWN; }
                if (ev.code == ABS_HAT0X && ev.value < 0) { g_last_raw_code = ev.code; g_last_btn_name = "D-LEFT"; return UI_LEFT; }
                if (ev.code == ABS_HAT0X && ev.value > 0) { g_last_raw_code = ev.code; g_last_btn_name = "D-RIGHT"; return UI_RIGHT; }
            }
        }
    }
    return UI_NONE;
}

static void write_sysfs(const char *path, const char *val) {
    int fd = open(path, O_WRONLY);
    if (fd >= 0) {
        (void)write(fd, val, strlen(val));
        close(fd);
    }
}

static void set_cpu_governor(const char *gov) {
    for (int i = 0; i < 4; i++) {
        char path[80];
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_governor", i);
        write_sysfs(path, gov);
    }
}

static void enter_sleep_mode(Framebuffer *fb, int in_fds[MAX_EVENTS], int in_cnt) {
    write_sysfs("/sys/class/leds/lcd-backlight/brightness", "0");
    if (fb->fd >= 0) ioctl(fb->fd, FBIOBLANK, FB_BLANK_POWERDOWN);
    set_cpu_governor("powersave");
    while (1) {
        UiButton b = poll_button(in_fds, in_cnt);
        if (b == UI_POWER) break;
        usleep(100000);
    }
    set_cpu_governor("performance");
    if (fb->fd >= 0) ioctl(fb->fd, FBIOBLANK, FB_BLANK_UNBLANK);
    write_sysfs("/sys/class/leds/lcd-backlight/brightness", "180");
}

static void scan_models(void) {
    g_model_count = 0;
    DIR *d = opendir(MODELS_DIR);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && g_model_count < MAX_MODELS) {
        size_t len = strlen(ent->d_name);
        if (len > 5 && strcmp(ent->d_name + len - 5, ".gguf") == 0) {
            snprintf(g_models[g_model_count], sizeof(g_models[0]), "%s", ent->d_name);
            char full[512];
            snprintf(full, sizeof(full), "%s/%s", MODELS_DIR, ent->d_name);
            struct stat st;
            g_model_mb[g_model_count] = (stat(full, &st) == 0) ? (long)(st.st_size / (1024 * 1024)) : 0;
            g_model_count++;
        }
    }
    closedir(d);
    if (g_selected_model >= g_model_count) g_selected_model = 0;
}

static void read_mem_mb(long *free_mb, long *total_mb) {
    *free_mb = 0; *total_mb = 1000;
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return;
    long total = 0, avail = 0, free_kb = 0;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "MemTotal: %ld kB", &total) == 1) continue;
        if (sscanf(line, "MemAvailable: %ld kB", &avail) == 1) continue;
        if (sscanf(line, "MemFree: %ld kB", &free_kb) == 1) continue;
    }
    fclose(f);
    if (avail == 0) avail = free_kb;
    *free_mb = avail / 1024;
    *total_mb = (total > 0) ? (total / 1024) : 1000;
}

static void sample_load(void) {
    FILE *f = fopen("/proc/loadavg", "r");
    if (!f) return;
    float l1 = 0.0f;
    if (fscanf(f, "%f", &l1) == 1) {
        int pct = (int)(l1 * 25.0f);
        if (pct < 8) pct = 8;
        if (pct > 100) pct = 100;
        g_load_hist[g_load_pos] = pct;
        g_load_pos = (g_load_pos + 1) % HIST_N;
    }
    fclose(f);
}

static void gol_clear(void) { memset(g_gol, 0, sizeof(g_gol)); g_gol_gen = 0; }
static void gol_randomize(void) {
    g_gol_gen = 0;
    for (int y = 0; y < GOL_H; y++)
        for (int x = 0; x < GOL_W; x++)
            g_gol[y][x] = (uint8_t)((rand() % 4) == 0 ? 1 : 0);
}
static void gol_set(int x, int y) {
    g_gol[(y % GOL_H + GOL_H) % GOL_H][(x % GOL_W + GOL_W) % GOL_W] = 1;
}
static void gol_spawn_glider(int ox, int oy) {
    gol_set(ox + 1, oy + 0); gol_set(ox + 2, oy + 1);
    gol_set(ox + 0, oy + 2); gol_set(ox + 1, oy + 2); gol_set(ox + 2, oy + 2);
}
static void gol_spawn_gun(int ox, int oy) {
    static const int pts[][2] = {
        {1,5},{1,6},{2,5},{2,6},
        {11,5},{11,6},{11,7},{12,4},{12,8},{13,3},{13,9},{14,3},{14,9},
        {15,6},{16,4},{16,8},{17,5},{17,6},{17,7},{18,6},
        {21,3},{21,4},{21,5},{22,3},{22,4},{22,5},{23,2},{23,6},
        {25,1},{25,2},{25,6},{25,7},
        {35,3},{35,4},{36,3},{36,4}
    };
    for (int i = 0; i < (int)(sizeof(pts) / sizeof(pts[0])); i++)
        gol_set(ox + pts[i][0], oy + pts[i][1]);
}
static int gol_step(void) {
    int pop = 0;
    for (int y = 0; y < GOL_H; y++) {
        for (int x = 0; x < GOL_W; x++) {
            int nb = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    if (dx || dy) nb += g_gol[(y + dy + GOL_H) % GOL_H][(x + dx + GOL_W) % GOL_W];
            g_gol_next[y][x] = g_gol[y][x] ? ((nb == 2 || nb == 3) ? 1 : 0) : ((nb == 3) ? 1 : 0);
            pop += g_gol_next[y][x];
        }
    }
    memcpy(g_gol, g_gol_next, sizeof(g_gol));
    g_gol_gen++;
    return pop;
}
static int gol_population(void) {
    int pop = 0;
    for (int y = 0; y < GOL_H; y++)
        for (int x = 0; x < GOL_W; x++)
            pop += g_gol[y][x];
    return pop;
}

static void draw_cyber_hud(Framebuffer *fb, TopTab active_tab, const char *ctx_hint) {
    const Theme *th = &THEMES[g_theme_idx];
    uint32_t bg = tc(fb, th->bg);
    uint32_t panel = tc(fb, th->panel);
    uint32_t border = tc(fb, th->border);
    uint32_t bright = tc(fb, th->bright);
    uint32_t dim = tc(fb, th->dim);

    fb_clear(fb, bg);

    /* Top HUD strip (y = 0..56), big scale=3 (24px) */
    fb_fill_rect(fb, 0, 0, fb->width, 56, panel);
    fb_fill_rect(fb, 0, 56, fb->width, 2, border);

    fb_draw_text(fb, 10, 16, "PKT", 3, bright);

    long free_mb = 0, total_mb = 1000;
    read_mem_mb(&free_mb, &total_mb);
    char ram_str[16];
    snprintf(ram_str, sizeof(ram_str), "%ldM", free_mb);
    fb_draw_text(fb, 96, 16, ram_str, 3, dim);

    /* 4 large scale=3 tabs: [AI] [APP] [MOD] [SYS] */
    int tx = 250;
    for (int i = 0; i < TAB_COUNT; i++) {
        int tw = (int)strlen(TAB_NAMES[i]) * 24 + 20;
        if (i == (int)active_tab) {
            fb_fill_rect(fb, tx, 8, tw, 40, bright);
            fb_draw_text(fb, tx + 10, 16, TAB_NAMES[i], 3, bg);
        } else {
            fb_draw_rect(fb, tx, 8, tw, 40, border);
            fb_draw_text(fb, tx + 10, 16, TAB_NAMES[i], 3, dim);
        }
        tx += tw + 10;
    }

    /* Bottom Footer (y = 432..480), big scale=3 (24px) */
    int y0 = fb->height - 48;
    fb_fill_rect(fb, 0, y0, fb->width, 48, panel);
    fb_fill_rect(fb, 0, y0, fb->width, 2, border);
    if (ctx_hint && *ctx_hint) {
        fb_draw_text(fb, 12, y0 + 13, ctx_hint, 3, bright);
    }
}

static void run_llm_prompt(Framebuffer *fb, const char *prompt, char *out_buf, size_t out_sz) {
    const Theme *th = &THEMES[g_theme_idx];
    if (g_model_count == 0) {
        snprintf(out_buf, out_sz, "No .gguf models in %s", MODELS_DIR);
        return;
    }
    char safe_prompt[256];
    size_t j = 0;
    for (size_t i = 0; prompt[i] && j + 1 < sizeof(safe_prompt); i++)
        safe_prompt[j++] = (prompt[i] == '\'' || prompt[i] == '`') ? ' ' : prompt[i];
    safe_prompt[j] = '\0';

    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "%s -m '%s/%s' -c 256 -b 32 -n 96 -t 4 -no-cnv --no-display-prompt -p 'User: %s\nAssistant:' 2>/dev/null",
             LLAMA_BIN, MODELS_DIR, g_models[g_selected_model], safe_prompt);

    /* Instant visual feedback before model finishes loading (~1s) */
    draw_cyber_hud(fb, TAB_AI, "THINKING... LOADING LLM");
    fb_draw_panel(fb, 10, 64, fb->width - 20, 360, "THINKING...");
    fb_draw_text(fb, 26, 126, "LOADING MODEL...", 3, tc(fb, th->bright));
    fb_draw_wrapped(fb, 26, 180, fb->width - 52, 400, prompt, 3, tc(fb, th->dim));
    fb_present(fb);

    FILE *fp = popen(cmd, "r");
    if (!fp) { snprintf(out_buf, out_sz, "Failed to run llama-cli"); return; }

    size_t pos = 0;
    out_buf[0] = '\0';
    char chunk[64];
    while (fgets(chunk, sizeof(chunk), fp) != NULL && pos + 1 < out_sz) {
        size_t len = strlen(chunk);
        if (pos + len >= out_sz) len = out_sz - pos - 1;
        memcpy(out_buf + pos, chunk, len);
        pos += len;
        out_buf[pos] = '\0';

        draw_cyber_hud(fb, TAB_AI, "RUNNING LOCAL LLM...");
        fb_draw_panel(fb, 10, 64, fb->width - 20, 360, "LLM STREAM");
        fb_draw_wrapped(fb, 22, 114, fb->width - 44, 416, out_buf, 3, tc(fb, th->text));
        fb_present(fb);
    }
    pclose(fp);
    if (pos == 0) snprintf(out_buf, out_sz, "(No model output)");
}

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        printf("pocket-ui 0.4.0 (PocketOS XL Handheld Fonts)\n");
        return 0;
    }

    Framebuffer fb;
    fb_init(&fb);
    scan_models();

    if (argc > 2 && strcmp(argv[1], "--render-demo") == 0) {
        Framebuffer sim;
        memset(&sim, 0, sizeof(sim));
        sim.width = 640; sim.height = 480; sim.bpp = 32;
        sim.line_len = 640 * 4;
        sim.size = (size_t)sim.line_len * (size_t)sim.height;
        sim.mem = calloc(1, sim.size);
        if (!sim.mem) return 1;
        const Theme *th = &THEMES[0];
        draw_cyber_hud(&sim, TAB_AI, "A:Run  X:Type  L1/R1:Tab");
        fb_draw_panel(&sim, 10, 64, sim.width - 20, 360, "AI: SmolLM2-135M");
        for (int i = 0; i < NUM_PROMPTS; i++) {
            int y = 114 + i * 74;
            if (i == 0) {
                fb_fill_rect(&sim, 20, y, sim.width - 40, 62, tc(&sim, th->border));
                fb_draw_rect(&sim, 20, y, sim.width - 40, 62, tc(&sim, th->bright));
                fb_draw_text(&sim, 32, y + 15, PROMPT_LABELS[i], 4, tc(&sim, th->bright));
            } else {
                fb_draw_rect(&sim, 20, y, sim.width - 40, 62, tc(&sim, th->border));
                fb_draw_text(&sim, 32, y + 15, PROMPT_LABELS[i], 4, tc(&sim, th->text));
            }
        }
        FILE *out = fopen(argv[2], "wb");
        if (!out) { free(sim.mem); return 1; }
        fprintf(out, "P6\n%d %d\n255\n", sim.width, sim.height);
        for (int y = 0; y < sim.height; y++) {
            for (int x = 0; x < sim.width; x++) {
                uint32_t px = *(uint32_t *)(sim.mem + (size_t)y * (size_t)sim.line_len + (size_t)x * 4);
                uint8_t rgb[3] = { (uint8_t)((px >> 16) & 0xFF), (uint8_t)((px >> 8) & 0xFF), (uint8_t)(px & 0xFF) };
                fwrite(rgb, 1, 3, out);
            }
        }
        fclose(out);
        free(sim.mem);
        return 0;
    }

    if (fb.headless) {
        long f = 0, t = 0;
        read_mem_mb(&f, &t);
        printf("[pocket-ui] Headless OK. RAM: %ld/%ld MB. Models: %d\n", f, t, g_model_count);
        return 0;
    }

    int in_fds[MAX_EVENTS];
    int in_cnt = open_input_devices(in_fds);
    open_retroid_input();

    TopTab tab = TAB_AI;
    SubView sub = SUB_NONE;
    int cursor = 0;
    int sys_cursor = 0;
    char chat_output[2048] = "Pick a prompt & press A.";
    int tick = 0;

    while (1) {
        const Theme *th = &THEMES[g_theme_idx];
        uint32_t bright = tc(&fb, th->bright);
        uint32_t dim = tc(&fb, th->dim);
        uint32_t text = tc(&fb, th->text);
        uint32_t border = tc(&fb, th->border);
        uint32_t warn = tc(&fb, th->warn);

        if ((tick++ % 5) == 0) sample_load();

        if (sub == SUB_AI_OUTPUT) {
            draw_cyber_hud(&fb, TAB_AI, "B:Back  X:Type  Home");
            fb_draw_panel(&fb, 10, 64, fb.width - 20, 360, "LLM OUTPUT");
            fb_draw_wrapped(&fb, 22, 114, fb.width - 44, 416, chat_output, 3, text);
        } else if (sub == SUB_AI_OSK) {
            draw_cyber_hud(&fb, TAB_AI, "A:Key B:Del X:Spc St:Go");
            fb_draw_panel(&fb, 10, 64, fb.width - 20, 92, "TYPE PROMPT");
            char pdisp[140];
            snprintf(pdisp, sizeof(pdisp), "> %s_", g_custom_prompt);
            fb_draw_wrapped(&fb, 22, 112, fb.width - 44, 150, pdisp, 3, bright);

            fb_draw_panel(&fb, 10, 162, fb.width - 20, 262, "KEYBOARD");
            int kw = 58, kh = 52, ox = 32, oy = 208;
            for (int r = 0; r < 4; r++) {
                for (int c = 0; c < 10; c++) {
                    int kx = ox + c * kw;
                    int ky = oy + r * kh;
                    if (r == g_osk_r && c == g_osk_c) {
                        fb_fill_rect(&fb, kx, ky, kw - 6, kh - 6, bright);
                        fb_draw_char(&fb, kx + 14, ky + 11, OSK_ROWS[r][c], 3, tc(&fb, th->bg));
                    } else {
                        fb_draw_rect(&fb, kx, ky, kw - 6, kh - 6, border);
                        fb_draw_char(&fb, kx + 14, ky + 11, OSK_ROWS[r][c], 3, text);
                    }
                }
            }
        } else if (sub == SUB_GOL) {
            char title[32];
            snprintf(title, sizeof(title), "GOL [%s] G:%d P:%d",
                     g_gol_running ? "RUN" : "PAU", g_gol_gen, gol_population());
            draw_cyber_hud(&fb, TAB_APPS, "St:Go A:Dot R1:Gun B:Bk");
            fb_draw_panel(&fb, 8, 62, fb.width - 16, 364, title);
            int cell = 10, ox = 10, oy = 108;
            uint32_t dead_col = tc(&fb, th->bg);
            for (int y = 0; y < GOL_H; y++) {
                for (int x = 0; x < GOL_W; x++) {
                    fb_fill_rect(&fb, ox + x * cell + 1, oy + y * cell + 1, cell - 1, cell - 1,
                                 g_gol[y][x] ? bright : dead_col);
                }
            }
            int cx = ox + g_gol_cx * cell;
            int cy = oy + g_gol_cy * cell;
            fb_draw_rect(&fb, cx, cy, cell + 1, cell + 1, warn);
        } else if (sub == SUB_INPUT_TEST) {
            draw_cyber_hud(&fb, TAB_APPS, "Press any | Home:Exit");
            fb_draw_panel(&fb, 10, 64, fb.width - 20, 360, "INPUT TESTER");
            char buf[48];
            snprintf(buf, sizeof(buf), "BTN: %s", g_last_btn_name);
            fb_draw_text(&fb, 26, 126, buf, 4, bright);
            snprintf(buf, sizeof(buf), "GPIO/ID: %u", g_last_raw_code);
            fb_draw_text(&fb, 26, 188, buf, 4, text);
            fb_draw_text(&fb, 26, 268, "D-PAD & STICKS", 3, dim);
            fb_draw_text(&fb, 26, 316, "A B X Y  L1 R1 L2 R2", 3, dim);
            fb_draw_text(&fb, 26, 364, "START SELECT HOME", 3, dim);
        } else if (tab == TAB_AI) {
            draw_cyber_hud(&fb, TAB_AI, "A:Run  X:Type  L1/R1:Tab");
            char title[32];
            if (g_model_count > 0) {
                char short_m[18];
                snprintf(short_m, sizeof(short_m), "%.16s", g_models[g_selected_model]);
                snprintf(title, sizeof(title), "AI: %s", short_m);
            } else {
                snprintf(title, sizeof(title), "AI: NO MODEL");
            }
            fb_draw_panel(&fb, 10, 64, fb.width - 20, 360, title);
            for (int i = 0; i < NUM_PROMPTS; i++) {
                int y = 114 + i * 74;
                if (i == cursor) {
                    fb_fill_rect(&fb, 20, y, fb.width - 40, 62, border);
                    fb_draw_rect(&fb, 20, y, fb.width - 40, 62, bright);
                    fb_draw_text(&fb, 32, y + 15, PROMPT_LABELS[i], 4, bright);
                } else {
                    fb_draw_rect(&fb, 20, y, fb.width - 40, 62, border);
                    fb_draw_text(&fb, 32, y + 15, PROMPT_LABELS[i], 4, text);
                }
            }
        } else if (tab == TAB_APPS) {
            draw_cyber_hud(&fb, TAB_APPS, "A:Open  L1/R1:Tabs");
            fb_draw_panel(&fb, 10, 64, fb.width - 20, 360, "APPS");
            const char *apps[2] = { "1. GAME OF LIFE", "2. INPUT TEST" };
            const char *subt[2] = { "Cellular sim + Gun", "Test RP2 buttons" };
            for (int i = 0; i < 2; i++) {
                int y = 122 + i * 136;
                if (i == cursor) {
                    fb_fill_rect(&fb, 22, y, fb.width - 44, 114, border);
                    fb_draw_rect(&fb, 22, y, fb.width - 44, 114, bright);
                    fb_draw_text(&fb, 36, y + 18, apps[i], 4, bright);
                    fb_draw_text(&fb, 36, y + 68, subt[i], 3, text);
                } else {
                    fb_draw_rect(&fb, 22, y, fb.width - 44, 114, border);
                    fb_draw_text(&fb, 36, y + 18, apps[i], 4, text);
                    fb_draw_text(&fb, 36, y + 68, subt[i], 3, dim);
                }
            }
        } else if (tab == TAB_MODELS) {
            draw_cyber_hud(&fb, TAB_MODELS, "A:Use  Y:Scan  L1/R1:Tab");
            fb_draw_panel(&fb, 10, 64, fb.width - 20, 360, "MODELS (SD)");
            if (g_model_count == 0) {
                fb_draw_text(&fb, 26, 136, "No .gguf found", 4, warn);
            } else {
                for (int i = 0; i < g_model_count && i < 4; i++) {
                    int y = 118 + i * 72;
                    char line[32];
                    snprintf(line, sizeof(line), "%s%.14s %ldM",
                             (i == g_selected_model) ? "*" : " ", g_models[i], g_model_mb[i]);
                    if (i == cursor) {
                        fb_fill_rect(&fb, 20, y, fb.width - 40, 60, border);
                        fb_draw_rect(&fb, 20, y, fb.width - 40, 60, bright);
                        fb_draw_text(&fb, 28, y + 18, line, 3, bright);
                    } else {
                        fb_draw_rect(&fb, 20, y, fb.width - 40, 60, border);
                        fb_draw_text(&fb, 28, y + 18, line, 3, text);
                    }
                }
            }
        } else if (tab == TAB_SYS) {
            draw_cyber_hud(&fb, TAB_SYS, "A:Run  Y:Theme  L1/R1");
            fb_draw_panel(&fb, 10, 64, fb.width - 20, 148, "TELEMETRY");
            long free_mb = 0, total_mb = 1000;
            read_mem_mb(&free_mb, &total_mb);
            char buf[32];
            snprintf(buf, sizeof(buf), "RAM %ld/%ldM", free_mb, total_mb);
            fb_draw_text(&fb, 24, 114, buf, 3, bright);

            fb_draw_rect(&fb, 24, 154, 280, 36, border);
            int uw = (int)(((total_mb - free_mb) * 272) / (total_mb > 0 ? total_mb : 1));
            if (uw < 8) uw = 8;
            if (uw > 272) uw = 272;
            fb_fill_rect(&fb, 28, 158, uw, 28, bright);

            fb_draw_rect(&fb, 326, 114, 280, 76, border);
            for (int i = 0; i < HIST_N; i++) {
                int idx = (g_load_pos + i) % HIST_N;
                int h = (g_load_hist[idx] * 68) / 100;
                if (h < 4) h = 4;
                fb_fill_rect(&fb, 332 + i * 10, 186 - h, 7, h, bright);
            }

            fb_draw_panel(&fb, 10, 220, fb.width - 20, 204, "SYSTEM");
            char tlabel[32];
            snprintf(tlabel, sizeof(tlabel), "1. THEME: %s", th->name);
            const char *sys_items[3] = { tlabel, "2. REBOOT", "3. POWER OFF" };
            for (int i = 0; i < 3; i++) {
                int y = 268 + i * 50;
                if (i == sys_cursor) {
                    fb_fill_rect(&fb, 22, y, fb.width - 44, 42, border);
                    fb_draw_rect(&fb, 22, y, fb.width - 44, 42, bright);
                    fb_draw_text(&fb, 34, y + 9, sys_items[i], 3, bright);
                } else {
                    fb_draw_text(&fb, 34, y + 9, sys_items[i], 3, text);
                }
            }
        }

        fb_present(&fb);

        UiButton b = poll_retroid_gpio();
        if (b == UI_NONE) b = poll_button(in_fds, in_cnt);
        if (sub == SUB_GOL && g_gol_running && b == UI_NONE) {
            gol_step();
            if (g_gol_delay_ms > 100) usleep((useconds_t)(g_gol_delay_ms - 100) * 1000u);
            continue;
        }
        if (b == UI_NONE) continue;

        if (b == UI_POWER && sub != SUB_INPUT_TEST) {
            enter_sleep_mode(&fb, in_fds, in_cnt);
            continue;
        }
        if (b == UI_HOME) { sub = SUB_NONE; tab = TAB_AI; cursor = 0; continue; }

        if (sub == SUB_NONE) {
            if (b == UI_L1) { tab = (TopTab)((tab + TAB_COUNT - 1) % TAB_COUNT); cursor = 0; continue; }
            if (b == UI_R1) { tab = (TopTab)((tab + 1) % TAB_COUNT); cursor = 0; continue; }
        }

        if (sub == SUB_AI_OUTPUT) {
            if (b == UI_B) sub = SUB_NONE;
            else if (b == UI_X) { sub = SUB_AI_OSK; g_custom_prompt[0] = '\0'; }
        } else if (sub == SUB_AI_OSK) {
            if (b == UI_UP) g_osk_r = (g_osk_r + 3) % 4;
            else if (b == UI_DOWN) g_osk_r = (g_osk_r + 1) % 4;
            else if (b == UI_LEFT) g_osk_c = (g_osk_c + 9) % 10;
            else if (b == UI_RIGHT) g_osk_c = (g_osk_c + 1) % 10;
            else if (b == UI_A) {
                size_t len = strlen(g_custom_prompt);
                if (len + 1 < sizeof(g_custom_prompt)) {
                    g_custom_prompt[len] = OSK_ROWS[g_osk_r][g_osk_c];
                    g_custom_prompt[len + 1] = '\0';
                }
            } else if (b == UI_X) {
                size_t len = strlen(g_custom_prompt);
                if (len + 1 < sizeof(g_custom_prompt)) {
                    g_custom_prompt[len] = ' ';
                    g_custom_prompt[len + 1] = '\0';
                }
            } else if (b == UI_B) {
                size_t len = strlen(g_custom_prompt);
                if (len > 0) g_custom_prompt[len - 1] = '\0';
                else sub = SUB_NONE;
            } else if (b == UI_SELECT) {
                sub = SUB_NONE;
            } else if (b == UI_START && g_custom_prompt[0] != '\0') {
                sub = SUB_AI_OUTPUT;
                run_llm_prompt(&fb, g_custom_prompt, chat_output, sizeof(chat_output));
            }
        } else if (sub == SUB_GOL) {
            if (b == UI_B) sub = SUB_NONE;
            else if (b == UI_UP) g_gol_cy = (g_gol_cy + GOL_H - 1) % GOL_H;
            else if (b == UI_DOWN) g_gol_cy = (g_gol_cy + 1) % GOL_H;
            else if (b == UI_LEFT) g_gol_cx = (g_gol_cx + GOL_W - 1) % GOL_W;
            else if (b == UI_RIGHT) g_gol_cx = (g_gol_cx + 1) % GOL_W;
            else if (b == UI_A) g_gol[g_gol_cy][g_gol_cx] ^= 1;
            else if (b == UI_START) g_gol_running = !g_gol_running;
            else if (b == UI_X) { g_gol_running = 0; gol_step(); }
            else if (b == UI_Y) gol_randomize();
            else if (b == UI_L1) gol_spawn_glider(g_gol_cx, g_gol_cy);
            else if (b == UI_R1) { gol_clear(); gol_spawn_gun(4, 4); }
            else if (b == UI_SELECT) { gol_clear(); g_gol_running = 0; }
            else if (b == UI_VOL_UP && g_gol_delay_ms > 50) g_gol_delay_ms -= 50;
            else if (b == UI_VOL_DOWN && g_gol_delay_ms < 500) g_gol_delay_ms += 50;
        } else if (sub == SUB_INPUT_TEST) {
            (void)b;
        } else if (tab == TAB_AI) {
            if (b == UI_UP) cursor = (cursor + NUM_PROMPTS - 1) % NUM_PROMPTS;
            else if (b == UI_DOWN) cursor = (cursor + 1) % NUM_PROMPTS;
            else if (b == UI_X) { sub = SUB_AI_OSK; g_custom_prompt[0] = '\0'; }
            else if (b == UI_A || b == UI_START) {
                sub = SUB_AI_OUTPUT;
                run_llm_prompt(&fb, PRESET_PROMPTS[cursor], chat_output, sizeof(chat_output));
            }
        } else if (tab == TAB_APPS) {
            if (b == UI_UP || b == UI_DOWN) cursor = 1 - cursor;
            else if (b == UI_A || b == UI_START) {
                if (cursor == 0) {
                    if (gol_population() == 0) { gol_clear(); gol_spawn_gun(4, 4); }
                    g_gol_running = 1;
                    sub = SUB_GOL;
                } else {
                    sub = SUB_INPUT_TEST;
                }
            }
        } else if (tab == TAB_MODELS) {
            if (b == UI_Y) scan_models();
            else if (g_model_count > 0) {
                if (b == UI_UP) cursor = (cursor + g_model_count - 1) % g_model_count;
                else if (b == UI_DOWN) cursor = (cursor + 1) % g_model_count;
                else if (b == UI_A || b == UI_START) { g_selected_model = cursor; tab = TAB_AI; cursor = 0; }
            }
        } else if (tab == TAB_SYS) {
            if (b == UI_Y) g_theme_idx = 1 - g_theme_idx;
            else if (b == UI_UP) sys_cursor = (sys_cursor + 2) % 3;
            else if (b == UI_DOWN) sys_cursor = (sys_cursor + 1) % 3;
            else if (b == UI_A || b == UI_START) {
                if (sys_cursor == 0) g_theme_idx = 1 - g_theme_idx;
                else if (sys_cursor == 1) { sync(); reboot(RB_AUTOBOOT); }
                else if (sys_cursor == 2) { sync(); reboot(RB_POWER_OFF); }
            }
        }
    }
    return 0;
}
