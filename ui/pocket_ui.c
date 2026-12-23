#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/reboot.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#include "agy_logo.h"
#include "hd_font.h"
#include "hd_icons.h"

#define LLAMA_BIN   "/usr/bin/llama-cli"
#define MAX_EVENTS  16
#define MAX_MODELS  16
#define MAX_FILES   24

typedef struct {
    int fd;
    uint8_t *mem;
    uint8_t *hw_mem;
    struct fb_var_screeninfo vinfo;
    int width;
    int height;
    int phys_height;
    int y_off;
    int bpp;
    int line_len;
    size_t size;
    int headless;
    uint32_t ro, go, bo, ao;
} Framebuffer;

typedef struct {
    const char *name;
    uint8_t bg[3];
    uint8_t rail[3];
    uint8_t panel[3];
    uint8_t card[3];
    uint8_t card_hi[3];
    uint8_t border[3];
    uint8_t accent[3];
    uint8_t accent2[3];
    uint8_t status_bg[3];
    uint8_t ok[3];
    uint8_t warn[3];
    uint8_t text[3];
    uint8_t dim[3];
} Theme;

static const Theme THEMES[3] = {
    {
        "Antigravity Dark",
        { 13,  15,  21 },
        { 18,  21,  29 },
        { 22,  26,  36 },
        { 28,  33,  46 },
        { 36,  43,  61 },
        { 48,  57,  79 },
        { 76, 154, 255 },
        {138, 194, 255 },
        { 22,  54, 108 },
        { 58, 214, 140 },
        {246, 184,  76 },
        {235, 240, 250 },
        {138, 151, 180 }
    },
    {
        "Hacker Green",
        {  8,  14,   8 },
        { 11,  20,  11 },
        { 14,  26,  14 },
        { 19,  35,  19 },
        { 26,  48,  26 },
        { 48,  92,  34 },
        {136, 255,  60 },
        {182, 255, 128 },
        { 22,  62,  18 },
        {136, 255,  60 },
        {255, 196,  72 },
        {232, 255, 218 },
        { 98, 172,  68 }
    },
    {
        "Amber CRT",
        { 15,  11,   6 },
        { 21,  15,   8 },
        { 27,  20,  10 },
        { 35,  26,  13 },
        { 48,  35,  18 },
        { 92,  62,  20 },
        {255, 176,  46 },
        {255, 214, 120 },
        { 84,  50,  14 },
        {255, 176,  46 },
        {255,  96,  64 },
        {255, 238, 196 },
        {176, 122,  46 }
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
    RAIL_AI = 0,
    RAIL_MODELS,
    RAIL_FILES,
    RAIL_APPS,
    RAIL_SYS,
    RAIL_COUNT
} RailTab;

typedef enum {
    SUB_NONE = 0,
    SUB_AI_OSK,
    SUB_GOL,
    SUB_INPUT_TEST
} SubView;

static const char *RAIL_TITLES[RAIL_COUNT] = { "Home", "Models", "Files", "Apps", "System" };

static const char *PROMPT_LABELS[] = {
    "How a CPU works",
    "3 Focus tips",
    "Pocket AI haiku",
    "Linux boot primer"
};
static const char *PRESET_PROMPTS[] = {
    "Explain how an ARM CPU executes instructions in 3 concise bullet points.",
    "Give me 3 sharp productivity tips for deep focus today.",
    "Write a short haiku about an offline pocket AI computer.",
    "Explain how Linux initramfs and switch_root work in 3 short sentences."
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

typedef struct {
    char name[128];
    char path[256];
    char loc[16];
    long size_mb;
} ModelInfo;

static ModelInfo g_models[MAX_MODELS];
static int g_model_count = 0;
static int g_selected_model = 0;

typedef struct {
    char name[96];
    char path[256];
    long size_kb;
} FileInfo;

static FileInfo g_files[MAX_FILES];
static int g_file_count = 0;
static int g_file_cursor = 0;
static char g_file_preview[2048] = "Select a file from the Explorer sidebar to inspect its contents.";

static char g_last_prompt[256] = "Ready for your prompt";
static char g_chat_output[4096] = "Offline Agent Workspace ready.\n\nChoose a prompt from the sidebar and press A to run locally, or press X to type a custom prompt.";
static int g_chat_scroll = 0;
static double g_last_tps = 0.0;
static int g_is_thinking = 0;
static int g_think_frame = 0;
static double g_think_elapsed = 0.0;

static uint16_t g_last_raw_code = 0;
static const char *g_last_btn_name = "NONE";

#define GOL_W 44
#define GOL_H 28
static uint8_t g_gol[GOL_H][GOL_W];
static uint8_t g_gol_next[GOL_H][GOL_W];
static int g_gol_cx = GOL_W / 2;
static int g_gol_cy = GOL_H / 2;
static int g_gol_running = 1;
static int g_gol_gen = 0;
static int g_gol_delay_ms = 100;

#define HIST_N 24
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

static inline uint32_t pack_rgb(const Framebuffer *fb, uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)0xFF << fb->ao) | ((uint32_t)r << fb->ro) | ((uint32_t)g << fb->go) | ((uint32_t)b << fb->bo);
}

static inline void fb_blend_pixel(Framebuffer *fb, int x, int y, uint8_t sr, uint8_t sg, uint8_t sb, uint8_t sa) {
    if (fb->headless || !fb->mem || sa == 0) return;
    if (x < 0 || y < 0 || x >= fb->width || y >= fb->height) return;
    int py = y + fb->y_off;
    if (py < 0 || py >= fb->phys_height) return;
    uint32_t *p = (uint32_t *)(fb->mem + py * fb->line_len + x * 4);
    if (sa == 255) {
        *p = pack_rgb(fb, sr, sg, sb);
        return;
    }
    uint32_t dst = *p;
    uint32_t dr = (dst >> fb->ro) & 0xFFu;
    uint32_t dg = (dst >> fb->go) & 0xFFu;
    uint32_t db = (dst >> fb->bo) & 0xFFu;
    uint32_t inv = 255u - sa;
    uint8_t r = (uint8_t)((sr * sa + dr * inv) / 255u);
    uint8_t g = (uint8_t)((sg * sa + dg * inv) / 255u);
    uint8_t b = (uint8_t)((sb * sa + db * inv) / 255u);
    *p = pack_rgb(fb, r, g, b);
}

static void fb_fill_rect_rgb(Framebuffer *fb, int x, int y, int w, int h, const uint8_t rgb[3]) {
    if (fb->headless || !fb->mem) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > fb->width) w = fb->width - x;
    if (y + h > fb->height) h = fb->height - y;
    if (w <= 0 || h <= 0) return;
    uint32_t col = pack_rgb(fb, rgb[0], rgb[1], rgb[2]);
    for (int row = 0; row < h; row++) {
        int py = y + row + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        uint32_t *p = (uint32_t *)(fb->mem + py * fb->line_len + x * 4);
        for (int i = 0; i < w; i++) p[i] = col;
    }
}

static void fb_fill_rrect(Framebuffer *fb, int x, int y, int w, int h, int rad, const uint8_t rgb[3]) {
    if (w <= 0 || h <= 0) return;
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    fb_fill_rect_rgb(fb, x + rad, y, w - 2 * rad, h, rgb);
    fb_fill_rect_rgb(fb, x, y + rad, rad, h - 2 * rad, rgb);
    fb_fill_rect_rgb(fb, x + w - rad, y + rad, rad, h - 2 * rad, rgb);
    float rf = (float)rad;
    for (int dy = 0; dy < rad; dy++) {
        for (int dx = 0; dx < rad; dx++) {
            float fx = rf - (float)dx - 0.5f;
            float fy = rf - (float)dy - 0.5f;
            float d = sqrtf(fx * fx + fy * fy);
            if (d <= rf + 0.5f) {
                uint8_t a = (d <= rf - 0.5f) ? 255 : (uint8_t)((rf + 0.5f - d) * 255.0f);
                fb_blend_pixel(fb, x + dx, y + dy, rgb[0], rgb[1], rgb[2], a);
                fb_blend_pixel(fb, x + w - 1 - dx, y + dy, rgb[0], rgb[1], rgb[2], a);
                fb_blend_pixel(fb, x + dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], a);
                fb_blend_pixel(fb, x + w - 1 - dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], a);
            }
        }
    }
}

static void fb_draw_rrect(Framebuffer *fb, int x, int y, int w, int h, int rad, const uint8_t rgb[3]) {
    if (w <= 2 || h <= 2) return;
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    fb_fill_rect_rgb(fb, x + rad, y, w - 2 * rad, 1, rgb);
    fb_fill_rect_rgb(fb, x + rad, y + h - 1, w - 2 * rad, 1, rgb);
    fb_fill_rect_rgb(fb, x, y + rad, 1, h - 2 * rad, rgb);
    fb_fill_rect_rgb(fb, x + w - 1, y + rad, 1, h - 2 * rad, rgb);
    float rf = (float)rad;
    for (int dy = 0; dy < rad; dy++) {
        for (int dx = 0; dx < rad; dx++) {
            float fx = rf - (float)dx - 0.5f;
            float fy = rf - (float)dy - 0.5f;
            float d = fabsf(sqrtf(fx * fx + fy * fy) - (rf - 0.5f));
            if (d < 1.0f) {
                uint8_t a = (uint8_t)((1.0f - d) * 255.0f);
                fb_blend_pixel(fb, x + dx, y + dy, rgb[0], rgb[1], rgb[2], a);
                fb_blend_pixel(fb, x + w - 1 - dx, y + dy, rgb[0], rgb[1], rgb[2], a);
                fb_blend_pixel(fb, x + dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], a);
                fb_blend_pixel(fb, x + w - 1 - dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], a);
            }
        }
    }
}

static void fb_fill_circle(Framebuffer *fb, int cx, int cy, int rad, const uint8_t rgb[3]) {
    float rf = (float)rad;
    for (int dy = -rad; dy <= rad; dy++) {
        for (int dx = -rad; dx <= rad; dx++) {
            float d = sqrtf((float)(dx * dx + dy * dy));
            if (d <= rf + 0.5f) {
                uint8_t a = (d <= rf - 0.5f) ? 255 : (uint8_t)((rf + 0.5f - d) * 255.0f);
                fb_blend_pixel(fb, cx + dx, cy + dy, rgb[0], rgb[1], rgb[2], a);
            }
        }
    }
}

static void fb_blit_rgba(Framebuffer *fb, int x, int y, int w, int h, const uint8_t *rgba) {
    for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
            const uint8_t *p = rgba + (row * w + col) * 4;
            if (p[3] > 0) fb_blend_pixel(fb, x + col, y + row, p[0], p[1], p[2], p[3]);
        }
    }
}

static void fb_blit_alpha(Framebuffer *fb, int x, int y, int w, int h, const uint8_t *mask, const uint8_t rgb[3]) {
    for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
            uint8_t a = mask[row * w + col];
            if (a > 0) fb_blend_pixel(fb, x + col, y + row, rgb[0], rgb[1], rgb[2], a);
        }
    }
}

static int hd_text_width(const HdFont *font, const char *s) {
    int w = 0;
    while (*s && *s != '\n') {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 126) c = '?';
        w += font->glyphs[c - 32].adv;
    }
    return w;
}

static void fb_draw_hd_text(Framebuffer *fb, const HdFont *font, int x, int y, int max_w,
                            const char *s, const uint8_t rgb[3]) {
    int cx = x;
    while (*s && *s != '\n') {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 126) c = '?';
        const HdGlyph *g = &font->glyphs[c - 32];
        if (max_w > 0 && cx - x + g->adv > max_w) break;
        const uint8_t *bm = font->bitmap + g->off;
        for (int row = 0; row < g->h; row++) {
            for (int col = 0; col < g->w; col++) {
                uint8_t a = bm[row * g->w + col];
                if (a > 0) fb_blend_pixel(fb, cx + g->xoff + col, y + g->yoff + row, rgb[0], rgb[1], rgb[2], a);
            }
        }
        cx += g->adv;
    }
}

static void fb_draw_hd_wrapped(Framebuffer *fb, const HdFont *font, int x, int y, int max_w, int max_y,
                               const char *s, const uint8_t rgb[3], int skip_lines) {
    int cx = x;
    int cy = y;
    int line_no = 0;
    while (*s && cy + font->line_h <= max_y) {
        if (*s == '\n') {
            cx = x;
            line_no++;
            if (line_no > skip_lines) cy += font->line_h;
            s++;
            continue;
        }
        const char *word_end = s;
        int word_w = 0;
        while (*word_end && *word_end != ' ' && *word_end != '\n') {
            unsigned char c = (unsigned char)*word_end++;
            if (c < 32 || c > 126) c = '?';
            word_w += font->glyphs[c - 32].adv;
        }
        if (cx > x && cx - x + word_w > max_w) {
            cx = x;
            line_no++;
            if (line_no > skip_lines) cy += font->line_h;
            if (cy + font->line_h > max_y) break;
        }
        while (s < word_end) {
            unsigned char c = (unsigned char)*s++;
            if (c < 32 || c > 126) c = '?';
            const HdGlyph *g = &font->glyphs[c - 32];
            if (cx - x + g->adv > max_w) {
                cx = x;
                line_no++;
                if (line_no > skip_lines) cy += font->line_h;
                if (cy + font->line_h > max_y) return;
            }
            if (line_no >= skip_lines) {
                const uint8_t *bm = font->bitmap + g->off;
                for (int row = 0; row < g->h; row++) {
                    for (int col = 0; col < g->w; col++) {
                        uint8_t a = bm[row * g->w + col];
                        if (a > 0) fb_blend_pixel(fb, cx + g->xoff + col, cy + g->yoff + row, rgb[0], rgb[1], rgb[2], a);
                    }
                }
            }
            cx += g->adv;
        }
        if (*s == ' ') {
            cx += font->glyphs[0].adv;
            s++;
        }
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
    fb->ro = fb->vinfo.red.length   ? fb->vinfo.red.offset   : 16;
    fb->go = fb->vinfo.green.length ? fb->vinfo.green.offset : 8;
    fb->bo = fb->vinfo.blue.length  ? fb->vinfo.blue.offset  : 0;
    fb->ao = fb->vinfo.transp.length ? fb->vinfo.transp.offset : 24;
    fb->mem = calloc(1, fb->size);
    if (!fb->mem) { fb->headless = 1; return 0; }
    void *m = mmap(NULL, (size_t)finfo.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb->fd, 0);
    if (m != MAP_FAILED) fb->hw_mem = (uint8_t *)m;
    return 0;
}

#define RETROID_IOCTL_ADD_GPIO 0x40046b01u
#define RETROID_IOCTL_ADD_ADC  0x40046b02u

typedef struct {
    int gpio;
    UiButton btn;
} RetroidGpioMap;

static const RetroidGpioMap RP2_GPIOS[] = {
    { 11, UI_UP     },
    { 12, UI_DOWN   },
    { 73, UI_LEFT   },
    { 71, UI_RIGHT  },
    { 14, UI_A      },
    { 15, UI_B      },
    { 17, UI_X      },
    { 18, UI_Y      },
    { 75, UI_L1     },
    { 21, UI_R1     },
    { 67, UI_L2     },
    { 20, UI_R2     },
    { 60, UI_SELECT },
    {  1, UI_START  },
    {  4, UI_HOME   },
    { 22, UI_UP     },
    { 23, UI_DOWN   },
    { 25, UI_LEFT   },
    { 24, UI_RIGHT  }
};
#define RP2_GPIO_COUNT  ((int)(sizeof(RP2_GPIOS) / sizeof(RP2_GPIOS[0])))
#define RP2_ADC_COUNT   2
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
    ioctl(g_retroid_fd, RETROID_IOCTL_ADD_ADC, 1);
    ioctl(g_retroid_fd, RETROID_IOCTL_ADD_ADC, 12);
    uint8_t init_buf[RP2_TOTAL_BYTES];
    if (read(g_retroid_fd, init_buf, sizeof(init_buf)) == RP2_TOTAL_BYTES) {
        memcpy(g_rp2_base, init_buf, sizeof(init_buf));
        memcpy(g_rp2_prev, init_buf, sizeof(init_buf));
        g_rp2_ready = 1;
    }
}

static UiButton poll_retroid_gpio(void) {
    if (g_retroid_fd < 0 || !g_rp2_ready) return UI_NONE;
    uint8_t cur[RP2_TOTAL_BYTES];
    if (read(g_retroid_fd, cur, sizeof(cur)) != RP2_TOTAL_BYTES) return UI_NONE;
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
    if (select(maxfd + 1, &rfds, NULL, NULL, &tv) <= 0) return UI_NONE;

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

static void scan_models_in(const char *dir_path, const char *loc_tag) {
    DIR *d = opendir(dir_path);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && g_model_count < MAX_MODELS) {
        size_t len = strlen(ent->d_name);
        if (len > 5 && strcmp(ent->d_name + len - 5, ".gguf") == 0) {
            ModelInfo *m = &g_models[g_model_count];
            snprintf(m->name, sizeof(m->name), "%s", ent->d_name);
            snprintf(m->path, sizeof(m->path), "%s/%s", dir_path, ent->d_name);
            snprintf(m->loc, sizeof(m->loc), "%s", loc_tag);
            struct stat st;
            m->size_mb = (stat(m->path, &st) == 0) ? (long)(st.st_size / (1024 * 1024)) : 0;
            g_model_count++;
        }
    }
    closedir(d);
}

static void scan_models(void) {
    g_model_count = 0;
    scan_models_in("/mnt/internal/models", "Internal eMMC");
    scan_models_in("/mnt/sd/rp2os/models", "MicroSD");
    if (g_selected_model >= g_model_count) g_selected_model = 0;
}

static void scan_files_in(const char *dir_path) {
    DIR *d = opendir(dir_path);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && g_file_count < MAX_FILES) {
        if (ent->d_name[0] == '.') continue;
        FileInfo *f = &g_files[g_file_count];
        snprintf(f->name, sizeof(f->name), "%s", ent->d_name);
        snprintf(f->path, sizeof(f->path), "%s/%s", dir_path, ent->d_name);
        struct stat st;
        if (stat(f->path, &st) == 0 && S_ISREG(st.st_mode)) {
            f->size_kb = (long)((st.st_size + 1023) / 1024);
            g_file_count++;
        }
    }
    closedir(d);
}

static void load_file_preview(int idx) {
    if (idx < 0 || idx >= g_file_count) {
        snprintf(g_file_preview, sizeof(g_file_preview), "No file selected.");
        return;
    }
    FILE *fp = fopen(g_files[idx].path, "r");
    if (!fp) {
        snprintf(g_file_preview, sizeof(g_file_preview), "Cannot read %s", g_files[idx].path);
        return;
    }
    size_t n = fread(g_file_preview, 1, sizeof(g_file_preview) - 1, fp);
    g_file_preview[n] = '\0';
    fclose(fp);
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)g_file_preview[i];
        if (c != '\n' && (c < 32 || c > 126)) g_file_preview[i] = '.';
    }
}

static void scan_files(void) {
    g_file_count = 0;
    scan_files_in("/mnt/sd/rp2os");
    scan_files_in("/mnt/internal");
    if (g_file_cursor >= g_file_count) g_file_cursor = 0;
    if (g_file_count > 0) load_file_preview(g_file_cursor);
}

static void read_mem_mb(long *free_mb, long *total_mb) {
    *free_mb = 0; *total_mb = 1000;
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return;
    char line[128];
    long avail = 0, memfree = 0;
    while (fgets(line, sizeof(line), f)) {
        long val = 0;
        if (sscanf(line, "MemTotal: %ld kB", &val) == 1) *total_mb = val / 1024;
        else if (sscanf(line, "MemAvailable: %ld kB", &val) == 1) avail = val / 1024;
        else if (sscanf(line, "MemFree: %ld kB", &val) == 1) memfree = val / 1024;
    }
    fclose(f);
    *free_mb = avail > 0 ? avail : memfree;
}

static void read_disk_mb(const char *path, long *free_mb, long *total_mb) {
    struct statvfs st;
    if (statvfs(path, &st) == 0 && st.f_blocks > 0) {
        *total_mb = (long)(((uint64_t)st.f_blocks * st.f_frsize) / (1024u * 1024u));
        *free_mb  = (long)(((uint64_t)st.f_bavail * st.f_frsize) / (1024u * 1024u));
    } else {
        *total_mb = 0;
        *free_mb = 0;
    }
}

static void sample_load(void) {
    FILE *f = fopen("/proc/loadavg", "r");
    float l1 = 0.2f;
    if (f) {
        if (fscanf(f, "%f", &l1) != 1) l1 = 0.2f;
        fclose(f);
    }
    int pct = (int)(l1 * 25.0f);
    if (pct < 8) pct = 8;
    if (pct > 100) pct = 100;
    g_load_hist[g_load_pos] = pct;
    g_load_pos = (g_load_pos + 1) % HIST_N;
}

static void gol_clear(void) {
    memset(g_gol, 0, sizeof(g_gol));
    g_gol_gen = 0;
}

static void gol_spawn_glider(int x, int y) {
    static const int pts[5][2] = { {1,0}, {2,1}, {0,2}, {1,2}, {2,2} };
    for (int i = 0; i < 5; i++) {
        g_gol[(y + pts[i][1] + GOL_H) % GOL_H][(x + pts[i][0] + GOL_W) % GOL_W] = 1;
    }
}

static void gol_spawn_gun(int ox, int oy) {
    static const int gun[][2] = {
        {0,4},{0,5},{1,4},{1,5},
        {10,4},{10,5},{10,6},{11,3},{11,7},{12,2},{12,8},{13,2},{13,8},
        {14,5},{15,3},{15,7},{16,4},{16,5},{16,6},{17,5},
        {20,2},{20,3},{20,4},{21,2},{21,3},{21,4},{22,1},{22,5},
        {24,0},{24,1},{24,5},{24,6},
        {34,2},{34,3},{35,2},{35,3}
    };
    int n = (int)(sizeof(gun) / sizeof(gun[0]));
    for (int i = 0; i < n; i++) {
        g_gol[(oy + gun[i][1]) % GOL_H][(ox + gun[i][0]) % GOL_W] = 1;
    }
}

static void gol_randomize(void) {
    for (int y = 0; y < GOL_H; y++)
        for (int x = 0; x < GOL_W; x++)
            g_gol[y][x] = (uint8_t)((rand() % 4) == 0);
    g_gol_gen = 0;
}

static int gol_population(void) {
    int p = 0;
    for (int y = 0; y < GOL_H; y++)
        for (int x = 0; x < GOL_W; x++) p += g_gol[y][x];
    return p;
}

static void gol_step(void) {
    for (int y = 0; y < GOL_H; y++) {
        for (int x = 0; x < GOL_W; x++) {
            int n = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    if (dx == 0 && dy == 0) continue;
                    n += g_gol[(y + dy + GOL_H) % GOL_H][(x + dx + GOL_W) % GOL_W];
                }
            }
            g_gol_next[y][x] = g_gol[y][x] ? (uint8_t)(n == 2 || n == 3) : (uint8_t)(n == 3);
        }
    }
    memcpy(g_gol, g_gol_next, sizeof(g_gol));
    g_gol_gen++;
}

static void draw_thinking_dots(Framebuffer *fb, int x, int y, int frame, const uint8_t on[3], const uint8_t off[3]) {
    static const int seq[8][2] = {
        {0,0}, {1,0}, {2,0}, {2,1}, {2,2}, {1,2}, {0,2}, {0,1}
    };
    int head = frame % 8;
    int tail1 = (head + 7) % 8;
    int tail2 = (head + 6) % 8;
    uint8_t mid[3] = {
        (uint8_t)((on[0] * 2 + off[0]) / 3),
        (uint8_t)((on[1] * 2 + off[1]) / 3),
        (uint8_t)((on[2] * 2 + off[2]) / 3)
    };
    uint8_t soft[3] = {
        (uint8_t)((on[0] + off[0] * 2) / 3),
        (uint8_t)((on[1] + off[1] * 2) / 3),
        (uint8_t)((on[2] + off[2] * 2) / 3)
    };
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) {
            const uint8_t *col = off;
            if (r == 1 && c == 1) col = (frame & 2) ? soft : off;
            else if (seq[head][0] == c && seq[head][1] == r) col = on;
            else if (seq[tail1][0] == c && seq[tail1][1] == r) col = mid;
            else if (seq[tail2][0] == c && seq[tail2][1] == r) col = soft;
            fb_fill_rect_rgb(fb, x + c * 4, y + r * 4, 3, 3, col);
        }
    }
}

static void draw_ide_chrome(Framebuffer *fb, RailTab active_rail, const char *tab_title,
                            const char *footer_hint, int focus_main) {
    const Theme *th = &THEMES[g_theme_idx];

    fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, th->bg);

    fb_fill_rect_rgb(fb, 0, 0, fb->width, 38, th->rail);
    fb_fill_rect_rgb(fb, 0, 37, fb->width, 1, th->border);

    fb_blit_rgba(fb, 11, 7, AGY_LOGO_24_W, AGY_LOGO_24_H, AGY_LOGO_24_RGBA);
    fb_draw_hd_text(fb, &FONT_MD, 42, 10, 160, "Antigravity", th->text);

    char badge[36];
    if (g_model_count > 0) snprintf(badge, sizeof(badge), "%s", g_models[g_selected_model].name);
    else snprintf(badge, sizeof(badge), "No model loaded");
    fb_fill_rrect(fb, 290, 7, 250, 24, 8, th->card);
    fb_draw_rrect(fb, 290, 7, 250, 24, 8, th->border);
    fb_draw_hd_text(fb, &FONT_SM, 302, 12, 226, badge, th->accent2);

    fb_fill_rrect(fb, 550, 7, 78, 24, 10, th->card);
    fb_draw_rrect(fb, 550, 7, 78, 24, 10, th->border);
    if (g_is_thinking) {
        draw_thinking_dots(fb, 558, 13, g_think_frame, th->accent, th->border);
        fb_draw_hd_text(fb, &FONT_SM, 576, 12, 48, "Think", th->accent2);
    } else {
        fb_fill_circle(fb, 564, 19, 4, th->ok);
        fb_draw_hd_text(fb, &FONT_SM, 575, 12, 48, "Ready", th->ok);
    }

    fb_fill_rect_rgb(fb, 0, 38, 48, 412, th->rail);
    fb_fill_rect_rgb(fb, 47, 38, 1, 412, th->border);
    for (int i = 0; i < RAIL_COUNT; i++) {
        int ry = 48 + i * 74;
        if (i == (int)active_rail) {
            fb_fill_rrect(fb, 0, ry + 8, 3, 36, 1, th->accent);
            fb_fill_rrect(fb, 7, ry + 4, 34, 44, 8, th->card_hi);
            fb_draw_rrect(fb, 7, ry + 4, 34, 44, 8, th->border);
            fb_blit_alpha(fb, 13, ry + 15, HD_ICON_SZ, HD_ICON_SZ, HD_RAIL_ICONS[i], th->accent);
        } else {
            fb_blit_alpha(fb, 13, ry + 15, HD_ICON_SZ, HD_ICON_SZ, HD_RAIL_ICONS[i], th->dim);
        }
    }

    fb_fill_rect_rgb(fb, 48, 38, 158, 412, th->panel);
    fb_fill_rect_rgb(fb, 205, 38, 1, 412, focus_main ? th->border : th->accent);
    fb_draw_hd_text(fb, &FONT_SM, 60, 48, 136, RAIL_TITLES[active_rail], th->dim);
    fb_fill_rect_rgb(fb, 56, 68, 142, 1, th->border);

    fb_fill_rect_rgb(fb, 206, 38, fb->width - 206, 31, th->rail);
    fb_fill_rect_rgb(fb, 206, 68, fb->width - 206, 1, th->border);
    fb_fill_rrect(fb, 212, 42, 190, 26, 6, th->bg);
    fb_fill_rect_rgb(fb, 218, 42, 178, 2, focus_main ? th->accent : th->border);
    fb_draw_hd_text(fb, &FONT_SM, 224, 48, 168, tab_title, th->text);

    if (g_last_tps > 0.05) {
        char tps[24];
        snprintf(tps, sizeof(tps), "%.1f tok/s", g_last_tps);
        fb_fill_rrect(fb, 540, 44, 88, 20, 8, th->card);
        fb_draw_hd_text(fb, &FONT_SM, 550, 47, 74, tps, th->ok);
    }

    fb_fill_rect_rgb(fb, 0, 450, fb->width, 30, th->status_bg);
    fb_fill_rect_rgb(fb, 0, 450, fb->width, 1, th->border);
    fb_draw_hd_text(fb, &FONT_SM, 12, 458, 490, footer_hint, th->text);
    long free_mb = 0, total_mb = 1000;
    read_mem_mb(&free_mb, &total_mb);
    char mem[24];
    snprintf(mem, sizeof(mem), "RAM %ld MB", free_mb);
    int mw = hd_text_width(&FONT_SM, mem);
    fb_draw_hd_text(fb, &FONT_SM, fb->width - mw - 12, 458, 130, mem, th->accent2);
}

static void draw_agent_pane(Framebuffer *fb, int cursor, int focus_main) {
    const Theme *th = &THEMES[g_theme_idx];

    for (int i = 0; i < NUM_PROMPTS; i++) {
        int y = 78 + i * 44;
        if (i == cursor && !focus_main) {
            fb_fill_rrect(fb, 56, y, 142, 36, 8, th->card_hi);
            fb_fill_rrect(fb, 56, y + 6, 3, 24, 1, th->accent);
            fb_draw_rrect(fb, 56, y, 142, 36, 8, th->border);
            fb_draw_hd_text(fb, &FONT_SM, 66, y + 11, 126, PROMPT_LABELS[i], th->text);
        } else {
            fb_draw_hd_text(fb, &FONT_SM, 66, y + 11, 126, PROMPT_LABELS[i], th->dim);
        }
    }

    fb_fill_rrect(fb, 56, 384, 142, 52, 10, th->card);
    fb_draw_rrect(fb, 56, 384, 142, 52, 10, th->border);
    fb_draw_hd_text(fb, &FONT_SM, 68, 394, 120, "X: Custom Prompt", th->accent);
    fb_draw_hd_text(fb, &FONT_SM, 68, 413, 120, "A: Run Selected", th->dim);

    int mx = 218, mw = fb->width - 230;
    fb_fill_rrect(fb, mx, 78, mw, 52, 10, th->card);
    fb_fill_rrect(fb, mx, 84, 3, 40, 1, th->accent);
    fb_draw_rrect(fb, mx, 78, mw, 52, 10, th->border);
    fb_draw_hd_text(fb, &FONT_SM, mx + 14, 85, 80, "YOU", th->accent);
    fb_draw_hd_text(fb, &FONT_MD, mx + 14, 103, mw - 24, g_last_prompt, th->text);

    fb_fill_rrect(fb, mx, 138, mw, 250, 10, th->card);
    fb_fill_rrect(fb, mx, 144, 3, 238, 1, g_is_thinking ? th->accent : th->ok);
    fb_draw_rrect(fb, mx, 138, mw, 250, 10, focus_main ? th->accent : th->border);
    if (g_is_thinking) {
        draw_thinking_dots(fb, mx + 14, 146, g_think_frame, th->accent, th->border);
        char thdr[64];
        snprintf(thdr, sizeof(thdr), "Thinking  %.1fs", g_think_elapsed);
        fb_draw_hd_text(fb, &FONT_SM, mx + 32, 146, 260, thdr, th->accent2);
    } else {
        fb_draw_hd_text(fb, &FONT_SM, mx + 14, 146, 200, "ANTIGRAVITY AGENT", th->ok);
    }
    fb_draw_hd_wrapped(fb, &FONT_MD, mx + 14, 170, mw - 28, 378, g_chat_output, th->text, g_chat_scroll);

    fb_fill_rrect(fb, mx, 396, mw, 42, 10, th->panel);
    fb_draw_rrect(fb, mx, 396, mw, 42, 10, th->border);
    fb_draw_hd_text(fb, &FONT_SM, mx + 14, 410, mw - 28, "Ask Antigravity anything...   (A: Run  |  X: Type  |  Right: Scroll)", th->dim);
}

static void run_llm_prompt(Framebuffer *fb, const char *prompt, int cursor, int in_fds[MAX_EVENTS], int in_cnt) {
    if (g_model_count == 0) {
        snprintf(g_chat_output, sizeof(g_chat_output), "No .gguf models found in /mnt/internal/models or /mnt/sd/rp2os/models.");
        return;
    }

    int pfd[2];
    if (pipe(pfd) < 0) return;

    pid_t pid = fork();
    if (pid < 0) {
        close(pfd[0]);
        close(pfd[1]);
        return;
    }
    if (pid == 0) {
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, STDERR_FILENO); close(dn); }
        close(pfd[1]);
        execl(LLAMA_BIN, LLAMA_BIN,
              "-m", g_models[g_selected_model].path,
              "-t", "4", "-c", "512", "-n", "96",
              "--temp", "0.6", "--no-display-prompt", "--single-turn",
              "-p", prompt, (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);

    snprintf(g_last_prompt, sizeof(g_last_prompt), "%s", prompt);
    g_chat_scroll = 0;
    g_is_thinking = 1;
    g_think_frame = 0;
    g_think_elapsed = 0.0;
    snprintf(g_chat_output, sizeof(g_chat_output), "Loading %s...", g_models[g_selected_model].name);

    struct timeval t0, t1;
    gettimeofday(&t0, NULL);
    size_t pos = 0;
    int got_first = 0;
    int chars_rx = 0;

    while (1) {
        gettimeofday(&t1, NULL);
        g_think_elapsed = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_usec - t0.tv_usec) * 1e-6;
        g_think_frame++;
        draw_ide_chrome(fb, RAIL_AI, "agent.chat", "B: Stop   |   Running locally on Cortex-A7", 1);
        draw_agent_pane(fb, cursor, 1);
        fb_present(fb);

        UiButton b = poll_retroid_gpio();
        if (b == UI_B || b == UI_HOME) {
            kill(pid, SIGTERM);
            break;
        }

        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(pfd[0], &rfds);
        int maxfd = pfd[0];
        for (int i = 0; i < in_cnt; i++) {
            FD_SET(in_fds[i], &rfds);
            if (in_fds[i] > maxfd) maxfd = in_fds[i];
        }
        struct timeval tv = { 0, 80000 };
        int sel = select(maxfd + 1, &rfds, NULL, NULL, &tv);
        if (sel > 0) {
            int stop_req = 0;
            for (int i = 0; i < in_cnt; i++) {
                if (!FD_ISSET(in_fds[i], &rfds)) continue;
                struct input_event ev;
                while (read(in_fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                    if (ev.type == EV_KEY && ev.value == 1 &&
                        (ev.code == KEY_X || ev.code == KEY_ESC || ev.code == BTN_EAST || ev.code == KEY_H)) {
                        stop_req = 1;
                    }
                }
            }
            if (stop_req) {
                kill(pid, SIGTERM);
                break;
            }
            if (FD_ISSET(pfd[0], &rfds)) {
                char buf[128];
                ssize_t n = read(pfd[0], buf, sizeof(buf));
                if (n <= 0) break;
                if (!got_first) {
                    got_first = 1;
                    pos = 0;
                    g_chat_output[0] = '\0';
                }
                if (pos + (size_t)n < sizeof(g_chat_output) - 1) {
                    memcpy(g_chat_output + pos, buf, (size_t)n);
                    pos += (size_t)n;
                    g_chat_output[pos] = '\0';
                    chars_rx += (int)n;
                }
                if (g_think_elapsed > 0.2) g_last_tps = ((double)chars_rx / 4.0) / g_think_elapsed;
            }
        }
    }

    close(pfd[0]);
    waitpid(pid, NULL, 0);
    g_is_thinking = 0;
    if (!got_first) snprintf(g_chat_output, sizeof(g_chat_output), "(Stopped or empty response)");
}

int main(void) {
    Framebuffer fb;
    fb_init(&fb);
    open_retroid_input();
    int in_fds[MAX_EVENTS];
    int in_cnt = open_input_devices(in_fds);

    scan_models();
    scan_files();
    gol_clear();
    gol_spawn_gun(2, 2);

    RailTab rail = RAIL_AI;
    SubView sub = SUB_NONE;
    int cursor = 0;
    int focus_main = 0;
    int sys_cursor = 0;
    int tick = 0;

    while (1) {
        const Theme *th = &THEMES[g_theme_idx];
        if ((tick++ % 5) == 0) sample_load();

        if (sub == SUB_AI_OSK) {
            draw_ide_chrome(&fb, RAIL_AI, "composer.osk", "A: Key   B: Delete   X: Space   Start: Send", 1);
            int mx = 218, mw = fb.width - 230;
            fb_fill_rrect(&fb, mx, 80, mw, 76, 10, th->card);
            fb_draw_rrect(&fb, mx, 80, mw, 76, 10, th->accent);
            char pdisp[144];
            snprintf(pdisp, sizeof(pdisp), "> %s_", g_custom_prompt);
            fb_draw_hd_wrapped(&fb, &FONT_MD, mx + 14, 92, mw - 28, 150, pdisp, th->text, 0);

            int kw = 40, kh = 54, ox = mx + 6, oy = 176;
            for (int r = 0; r < 4; r++) {
                for (int c = 0; c < 10; c++) {
                    int kx = ox + c * kw;
                    int ky = oy + r * kh;
                    char s[2] = { OSK_ROWS[r][c], '\0' };
                    int tw = hd_text_width(&FONT_MD, s);
                    if (r == g_osk_r && c == g_osk_c) {
                        fb_fill_rrect(&fb, kx, ky, kw - 5, kh - 6, 8, th->accent);
                        fb_draw_hd_text(&fb, &FONT_MD, kx + (kw - 5 - tw) / 2, ky + 15, kw, s, th->bg);
                    } else {
                        fb_fill_rrect(&fb, kx, ky, kw - 5, kh - 6, 8, th->card);
                        fb_draw_rrect(&fb, kx, ky, kw - 5, kh - 6, 8, th->border);
                        fb_draw_hd_text(&fb, &FONT_MD, kx + (kw - 5 - tw) / 2, ky + 15, kw, s, th->text);
                    }
                }
            }
        } else if (sub == SUB_GOL) {
            char title[36];
            snprintf(title, sizeof(title), "life.sim  (%s G:%d)", g_gol_running ? "RUN" : "PAU", g_gol_gen);
            draw_ide_chrome(&fb, RAIL_APPS, title, "Start: Play/Pause   A: Cell   R1: Gun   B: Back", 1);
            int cell = 9, ox = 220, oy = 82;
            fb_fill_rrect(&fb, ox - 6, oy - 6, GOL_W * cell + 12, GOL_H * cell + 12, 8, th->card);
            fb_draw_rrect(&fb, ox - 6, oy - 6, GOL_W * cell + 12, GOL_H * cell + 12, 8, th->border);
            for (int y = 0; y < GOL_H; y++) {
                for (int x = 0; x < GOL_W; x++) {
                    fb_fill_rect_rgb(&fb, ox + x * cell + 1, oy + y * cell + 1, cell - 1, cell - 1,
                                     g_gol[y][x] ? th->accent : th->bg);
                }
            }
            fb_draw_rrect(&fb, ox + g_gol_cx * cell, oy + g_gol_cy * cell, cell + 1, cell + 1, 2, th->warn);
        } else if (sub == SUB_INPUT_TEST) {
            draw_ide_chrome(&fb, RAIL_APPS, "input.test", "Press any button to test   |   Home: Exit", 1);
            int mx = 218, mw = fb.width - 230;
            fb_fill_rrect(&fb, mx, 80, mw, 162, 12, th->card);
            fb_draw_rrect(&fb, mx, 80, mw, 162, 12, th->accent);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 18, 94, 200, "LAST HARDWARE EVENT", th->dim);
            char buf[64];
            snprintf(buf, sizeof(buf), "Button:  %s", g_last_btn_name);
            fb_draw_hd_text(&fb, &FONT_LG, mx + 18, 122, mw - 36, buf, th->accent);
            snprintf(buf, sizeof(buf), "GPIO / Code:  %u", g_last_raw_code);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 166, mw - 36, buf, th->text);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 18, 206, mw - 36, "Press HOME to exit Input Tester", th->ok);

            fb_fill_rrect(&fb, mx, 258, mw, 174, 12, th->panel);
            fb_draw_rrect(&fb, mx, 258, mw, 174, 12, th->border);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 18, 274, 240, "SUPPORTED INPUTS", th->dim);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 304, mw - 36, "D-Pad, Left Analog, Right Slider", th->text);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 336, mw - 36, "A  B  X  Y   |   L1  R1  L2  R2", th->text);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 368, mw - 36, "START  SELECT  VOL+  VOL-  POWER", th->text);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 18, 404, mw - 36, "Native /dev/retroid_input + mtk-kpd", th->dim);
        } else if (rail == RAIL_AI) {
            draw_ide_chrome(&fb, RAIL_AI, "agent.chat",
                            focus_main ? "Up/Down: Scroll   Left: Prompts   X: Type" : "A: Run   X: Type   L1/R1: Switch View",
                            focus_main);
            draw_agent_pane(&fb, cursor, focus_main);
        } else if (rail == RAIL_MODELS) {
            draw_ide_chrome(&fb, RAIL_MODELS, "models.gguf", "A: Activate Model   Y: Rescan   L1/R1: View", 0);
            if (g_model_count == 0) {
                fb_draw_hd_text(&fb, &FONT_SM, 60, 84, 130, "No .gguf found", th->warn);
            } else {
                for (int i = 0; i < g_model_count && i < 7; i++) {
                    int y = 78 + i * 44;
                    if (i == cursor) {
                        fb_fill_rrect(&fb, 56, y, 142, 36, 8, th->card_hi);
                        fb_fill_rrect(&fb, 56, y + 6, 3, 24, 1, th->accent);
                        fb_draw_rrect(&fb, 56, y, 142, 36, 8, th->border);
                    }
                    char item[24];
                    snprintf(item, sizeof(item), "%s%s", (i == g_selected_model) ? "* " : "", g_models[i].name);
                    fb_draw_hd_text(&fb, &FONT_SM, 66, y + 11, 126, item, (i == cursor) ? th->text : th->dim);
                }
                ModelInfo *m = &g_models[cursor < g_model_count ? cursor : 0];
                int mx = 218, mw = fb.width - 230;
                fb_fill_rrect(&fb, mx, 80, mw, 286, 12, th->card);
                fb_draw_rrect(&fb, mx, 80, mw, 286, 12, th->border);
                fb_blit_rgba(&fb, mx + 18, 96, AGY_LOGO_44_W, AGY_LOGO_44_H, AGY_LOGO_44_RGBA);
                fb_draw_hd_text(&fb, &FONT_SM, mx + 74, 102, 200, "LOCAL MODEL INSPECTOR", th->dim);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 74, 122, mw - 92, m->name, th->text);
                fb_fill_rect_rgb(&fb, mx + 18, 156, mw - 36, 1, th->border);

                char info[96];
                snprintf(info, sizeof(info), "Weight Size:   %ld MB", m->size_mb);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 174, mw - 36, info, th->ok);
                snprintf(info, sizeof(info), "Storage:       %s", m->loc);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 206, mw - 36, info, th->text);
                snprintf(info, sizeof(info), "Status:        %s", (cursor == g_selected_model) ? "Active in Agent" : "Ready to load");
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 238, mw - 36, info, (cursor == g_selected_model) ? th->ok : th->dim);

                fb_fill_rrect(&fb, mx + 18, 294, 210, 38, 10, th->accent);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 36, 304, 180, "A: Use This Model", th->bg);
            }
        } else if (rail == RAIL_FILES) {
            draw_ide_chrome(&fb, RAIL_FILES, g_file_count > 0 ? g_files[g_file_cursor].name : "explorer",
                            "Up/Down: Select File   Y: Refresh   L1/R1: View", 0);
            for (int i = 0; i < g_file_count && i < 8; i++) {
                int y = 78 + i * 42;
                if (i == g_file_cursor) {
                    fb_fill_rrect(&fb, 56, y, 142, 34, 8, th->card_hi);
                    fb_fill_rrect(&fb, 56, y + 6, 3, 22, 1, th->accent);
                    fb_draw_rrect(&fb, 56, y, 142, 34, 8, th->border);
                }
                fb_draw_hd_text(&fb, &FONT_SM, 66, y + 10, 126, g_files[i].name, (i == g_file_cursor) ? th->text : th->dim);
            }
            int mx = 218, mw = fb.width - 230;
            fb_fill_rrect(&fb, mx, 80, mw, 356, 12, th->card);
            fb_draw_rrect(&fb, mx, 80, mw, 356, 12, th->border);
            fb_draw_hd_wrapped(&fb, &FONT_SM, mx + 14, 92, mw - 28, 426, g_file_preview, th->text, 0);
        } else if (rail == RAIL_APPS) {
            draw_ide_chrome(&fb, RAIL_APPS, "apps.launcher", "A: Launch App   L1/R1: Switch View", 0);
            const char *apps[2] = { "Game of Life", "Input Tester" };
            const char *desc[2] = {
                "Conway's Game of Life cellular automaton running natively on /dev/fb0 with Gosper Glider Gun.",
                "Verify every Retroid Pocket 2 hardware button, both analog sticks, volume keys, and power key."
            };
            for (int i = 0; i < 2; i++) {
                int y = 78 + i * 46;
                if (i == cursor) {
                    fb_fill_rrect(&fb, 56, y, 142, 38, 8, th->card_hi);
                    fb_fill_rrect(&fb, 56, y + 6, 3, 26, 1, th->accent);
                    fb_draw_rrect(&fb, 56, y, 142, 38, 8, th->border);
                }
                fb_draw_hd_text(&fb, &FONT_SM, 66, y + 12, 126, apps[i], (i == cursor) ? th->text : th->dim);
            }
            int mx = 218, mw = fb.width - 230;
            fb_fill_rrect(&fb, mx, 80, mw, 236, 12, th->card);
            fb_draw_rrect(&fb, mx, 80, mw, 236, 12, th->border);
            fb_draw_hd_text(&fb, &FONT_LG, mx + 20, 98, mw - 40, apps[cursor], th->accent);
            fb_draw_hd_wrapped(&fb, &FONT_MD, mx + 20, 140, mw - 40, 240, desc[cursor], th->text, 0);
            fb_fill_rrect(&fb, mx + 20, 256, 168, 38, 10, th->accent);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 38, 266, 140, "A: Launch App", th->bg);
        } else if (rail == RAIL_SYS) {
            draw_ide_chrome(&fb, RAIL_SYS, "system.monitor", "A: Execute   Y: Cycle Theme   L1/R1: View", 0);
            const char *sys_items[3] = { "Switch Theme", "Reboot RP2", "Power Off" };
            for (int i = 0; i < 3; i++) {
                int y = 78 + i * 46;
                if (i == sys_cursor) {
                    fb_fill_rrect(&fb, 56, y, 142, 38, 8, th->card_hi);
                    fb_fill_rrect(&fb, 56, y + 6, 3, 26, 1, th->accent);
                    fb_draw_rrect(&fb, 56, y, 142, 38, 8, th->border);
                }
                fb_draw_hd_text(&fb, &FONT_SM, 66, y + 12, 126, sys_items[i], (i == sys_cursor) ? th->text : th->dim);
            }
            int mx = 218, mw = fb.width - 230;
            fb_fill_rrect(&fb, mx, 80, mw, 162, 12, th->card);
            fb_draw_rrect(&fb, mx, 80, mw, 162, 12, th->border);
            long free_mb = 0, total_mb = 1000;
            read_mem_mb(&free_mb, &total_mb);
            char buf[64];
            snprintf(buf, sizeof(buf), "Memory Available:  %ld / %ld MB", free_mb, total_mb);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 16, 94, mw - 32, buf, th->text);

            int bar_w = mw - 32;
            fb_fill_rrect(&fb, mx + 16, 122, bar_w, 14, 6, th->bg);
            int uw = (int)(((total_mb - free_mb) * bar_w) / (total_mb > 0 ? total_mb : 1));
            if (uw < 14) uw = 14;
            if (uw > bar_w) uw = bar_w;
            fb_fill_rrect(&fb, mx + 16, 122, uw, 14, 6, th->accent);

            fb_fill_rrect(&fb, mx + 16, 148, bar_w, 78, 8, th->bg);
            fb_draw_rrect(&fb, mx + 16, 148, bar_w, 78, 8, th->border);
            for (int i = 0; i < HIST_N; i++) {
                int idx = (g_load_pos + i) % HIST_N;
                int h = (g_load_hist[idx] * 64) / 100;
                if (h < 4) h = 4;
                fb_fill_rrect(&fb, mx + 24 + i * 15, 220 - h, 10, h, 3, th->ok);
            }

            fb_fill_rrect(&fb, mx, 254, mw, 182, 12, th->card);
            fb_draw_rrect(&fb, mx, 254, mw, 182, 12, th->border);
            long emmc_f = 0, emmc_t = 0, sd_f = 0, sd_t = 0;
            read_disk_mb("/mnt/internal", &emmc_f, &emmc_t);
            read_disk_mb("/mnt/sd", &sd_f, &sd_t);
            snprintf(buf, sizeof(buf), "Theme:      %s", th->name);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 16, 272, mw - 32, buf, th->accent2);
            snprintf(buf, sizeof(buf), "Internal:   %ld / %ld MB free", emmc_f, emmc_t);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 16, 306, mw - 32, buf, th->ok);
            snprintf(buf, sizeof(buf), "MicroSD:    %ld / %ld MB free", sd_f, sd_t);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 16, 340, mw - 32, buf, th->ok);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 16, 384, mw - 32, "MT6580 Quad Cortex-A7 NEON  |  Linux 3.18.19", th->dim);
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
        if (b == UI_HOME) {
            sub = SUB_NONE;
            rail = RAIL_AI;
            cursor = 0;
            focus_main = 0;
            continue;
        }

        if (sub == SUB_NONE) {
            if (b == UI_L1) { rail = (RailTab)((rail + RAIL_COUNT - 1) % RAIL_COUNT); cursor = 0; focus_main = 0; continue; }
            if (b == UI_R1) { rail = (RailTab)((rail + 1) % RAIL_COUNT); cursor = 0; focus_main = 0; continue; }
        }

        if (sub == SUB_AI_OSK) {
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
            } else if (b == UI_START && g_custom_prompt[0] != '\0') {
                sub = SUB_NONE;
                focus_main = 1;
                run_llm_prompt(&fb, g_custom_prompt, cursor, in_fds, in_cnt);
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
            else if (b == UI_R1) { gol_clear(); gol_spawn_gun(2, 2); }
            else if (b == UI_SELECT) { gol_clear(); g_gol_running = 0; }
            else if (b == UI_VOL_UP && g_gol_delay_ms > 50) g_gol_delay_ms -= 50;
            else if (b == UI_VOL_DOWN && g_gol_delay_ms < 500) g_gol_delay_ms += 50;
        } else if (sub == SUB_INPUT_TEST) {
            (void)b;
        } else if (rail == RAIL_AI) {
            if (b == UI_X) { sub = SUB_AI_OSK; g_custom_prompt[0] = '\0'; }
            else if (b == UI_RIGHT) focus_main = 1;
            else if (b == UI_LEFT || b == UI_B) focus_main = 0;
            else if (focus_main) {
                if (b == UI_UP && g_chat_scroll > 0) g_chat_scroll--;
                else if (b == UI_DOWN) g_chat_scroll++;
            } else {
                if (b == UI_UP) cursor = (cursor + NUM_PROMPTS - 1) % NUM_PROMPTS;
                else if (b == UI_DOWN) cursor = (cursor + 1) % NUM_PROMPTS;
                else if (b == UI_A || b == UI_START) {
                    focus_main = 1;
                    run_llm_prompt(&fb, PRESET_PROMPTS[cursor], cursor, in_fds, in_cnt);
                }
            }
        } else if (rail == RAIL_MODELS) {
            if (b == UI_Y) scan_models();
            else if (g_model_count > 0) {
                if (b == UI_UP) cursor = (cursor + g_model_count - 1) % g_model_count;
                else if (b == UI_DOWN) cursor = (cursor + 1) % g_model_count;
                else if (b == UI_A || b == UI_START) { g_selected_model = cursor; rail = RAIL_AI; cursor = 0; }
            }
        } else if (rail == RAIL_FILES) {
            if (b == UI_Y) scan_files();
            else if (g_file_count > 0) {
                if (b == UI_UP) { g_file_cursor = (g_file_cursor + g_file_count - 1) % g_file_count; load_file_preview(g_file_cursor); }
                else if (b == UI_DOWN) { g_file_cursor = (g_file_cursor + 1) % g_file_count; load_file_preview(g_file_cursor); }
            }
        } else if (rail == RAIL_APPS) {
            if (b == UI_UP || b == UI_DOWN) cursor = 1 - cursor;
            else if (b == UI_A || b == UI_START) {
                if (cursor == 0) {
                    if (gol_population() == 0) { gol_clear(); gol_spawn_gun(2, 2); }
                    g_gol_running = 1;
                    sub = SUB_GOL;
                } else {
                    sub = SUB_INPUT_TEST;
                }
            }
        } else if (rail == RAIL_SYS) {
            if (b == UI_Y) g_theme_idx = (g_theme_idx + 1) % 3;
            else if (b == UI_UP) sys_cursor = (sys_cursor + 2) % 3;
            else if (b == UI_DOWN) sys_cursor = (sys_cursor + 1) % 3;
            else if (b == UI_A || b == UI_START) {
                if (sys_cursor == 0) g_theme_idx = (g_theme_idx + 1) % 3;
                else if (sys_cursor == 1) { sync(); reboot(RB_AUTOBOOT); }
                else if (sys_cursor == 2) { sync(); reboot(RB_POWER_OFF); }
            }
        }
    }
    return 0;
}
