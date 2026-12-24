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
#include <time.h>
#include <unistd.h>

#include "agy_logo.h"
#include "circus_screens.h"
#include "contra_screens.h"
#include "emerald_screens.h"
#include "google_logo.h"
#include "hd_font.h"
#include "hd_icons.h"
#include "kage_screens.h"
#include "tetris_screens.h"
#include "yt_logo.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_FAILURE_STRINGS
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include "stb_image.h"
#pragma GCC diagnostic pop

#define LLAMA_BIN   "/usr/bin/llama-cli"
#define RP2LLM_BIN  "/usr/bin/rp2-llm"
#define MAX_EVENTS  16
#define MAX_MODELS  16
#define MAX_FILES   24
#define NUM_PROMPTS 5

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

static const Theme THEMES[2] = {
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
        "Antigravity Light",
        {247, 249, 252 },
        {236, 240, 247 },
        {242, 245, 250 },
        {255, 255, 255 },
        {230, 238, 250 },
        {206, 215, 230 },
        { 26, 115, 232 },
        { 25, 103, 210 },
        {226, 234, 246 },
        { 24, 128,  56 },
        {217, 119,   6 },
        { 26,  32,  44 },
        { 95, 107, 126 }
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
    RAIL_GAMES,
    RAIL_APPS,
    RAIL_SYS,
    RAIL_COUNT
} RailTab;

typedef enum {
    SUB_NONE = 0,
    SUB_AI_OSK,
    SUB_GOL,
    SUB_INPUT_TEST,
    SUB_WIFI,
    SUB_BT,
    SUB_YOUTUBE,
    SUB_GOOGLE,
    SUB_FILES
} SubView;

typedef enum {
    OSK_CHAT = 0,
    OSK_WIFI_PASS,
    OSK_YT_SEARCH,
    OSK_GOOGLE
} OskMode;

static OskMode g_osk_mode = OSK_CHAT;

#define MAX_SSIDS 12
static char g_wifi_status[96] = "OFFLINE";
static char g_ssids[MAX_SSIDS][64];
static int g_ssid_count = 0;
static int g_ssid_cursor = 0;

#define MAX_YT 12
typedef struct {
    char id[20];
    char title[128];
    char channel[64];
    char duration[16];
    char views[32];
} YtVideo;

static YtVideo g_yt[MAX_YT];
static int g_yt_count = 0;
static int g_yt_cursor = 0;
static int g_yt_autoloaded = 0;
static char g_yt_query[96] = "top tech news today";
static char g_yt_status[96] = "Press Y to load videos";
static const char *YT_PRESETS[8] = {
    "top tech news today",
    "popular videos USA",
    "retroid pocket 2",
    "nature wildlife 4k",
    "retro gaming",
    "space nasa",
    "lofi hip hop",
    "local ai llm"
};
#define YT_PRESET_COUNT 8
static int g_yt_preset_idx = 0;
static int g_audio_vol = 10;

static const char *RAIL_TITLES[RAIL_COUNT] = { "Home", "Models", "Games", "Apps", "System" };

static const char *FALLBACK_PROMPTS[] = {
    "Explain how an ARM CPU executes instructions.",
    "Give 3 sharp tips for deep focus today.",
    "Write a haiku about a pocket AI computer.",
    "How does Linux initramfs boot a handheld?",
    "Suggest a 15-minute offline creative project.",
    "Explain how quantization shrinks neural networks.",
    "Write a 3-line sci-fi story set on Mars.",
    "Give 3 mental math tricks for daily life.",
    "Explain how an eMMC flash chip stores bits.",
    "Create a short morning routine for engineers."
};
#define FALLBACK_COUNT ((int)(sizeof(FALLBACK_PROMPTS) / sizeof(FALLBACK_PROMPTS[0])))

static char g_home_prompts[NUM_PROMPTS][128];
static pid_t g_pgen_pid = -1;
static int g_pgen_fd = -1;
static char g_pgen_buf[1024];
static size_t g_pgen_len = 0;

static const char *OSK_ROWS[4] = {
    "1234567890",
    "QWERTYUIOP",
    "ASDFGHJKL-",
    "ZXCVBNM,.?"
};
static int g_osk_r = 1;
static int g_osk_c = 0;
static int g_osk_sug_idx = 0;
static char g_custom_prompt[128] = "";

static const char *OSK_DICT[] = {
    "HOW", "WHY", "WHAT", "EXPLAIN", "GIVE", "WRITE", "LIST", "COMPARE", "SUMMARIZE",
    "EXAMPLE", "SIMPLE", "CODE", "LINUX", "CPU", "MEMORY", "FAST", "SHORT", "STEPS",
    "MORE", "DETAIL", "ABOUT", "BEST", "BUILD", "FIX", "CREATE", "DESIGN", "HELP",
    "TELL", "ME", "THE", "FOR", "WITH", "WITHOUT", "PROS", "CONS", "DIFFERENCE"
};
#define OSK_DICT_COUNT ((int)(sizeof(OSK_DICT) / sizeof(OSK_DICT[0])))

static void get_osk_suggestions(const char *prompt, const char *out[3]) {
    const char *last_sp = strrchr(prompt, ' ');
    const char *prefix = last_sp ? (last_sp + 1) : prompt;
    size_t plen = strlen(prefix);
    int found = 0;
    if (plen > 0) {
        for (int i = 0; i < OSK_DICT_COUNT && found < 3; i++) {
            if (strncmp(OSK_DICT[i], prefix, plen) == 0) out[found++] = OSK_DICT[i];
        }
    }
    const char *defaults[3] = { "EXPLAIN", "EXAMPLE", "SUMMARIZE" };
    if (prompt[0] == '\0') {
        defaults[0] = "HOW"; defaults[1] = "EXPLAIN"; defaults[2] = "WRITE";
    }
    for (int i = 0; found < 3 && i < 3; i++) {
        int dup = 0;
        for (int j = 0; j < found; j++) if (strcmp(out[j], defaults[i]) == 0) dup = 1;
        if (!dup) out[found++] = defaults[i];
    }
    for (int i = 0; found < 3 && i < OSK_DICT_COUNT; i++) {
        int dup = 0;
        for (int j = 0; j < found; j++) if (strcmp(out[j], OSK_DICT[i]) == 0) dup = 1;
        if (!dup) out[found++] = OSK_DICT[i];
    }
}

static void apply_osk_suggestion(const char *word) {
    char *last_sp = strrchr(g_custom_prompt, ' ');
    size_t keep = last_sp ? (size_t)(last_sp - g_custom_prompt + 1) : 0;
    size_t wlen = strlen(word);
    if (keep + wlen + 2 < sizeof(g_custom_prompt)) {
        memcpy(g_custom_prompt + keep, word, wlen);
        g_custom_prompt[keep + wlen] = ' ';
        g_custom_prompt[keep + wlen + 1] = '\0';
    }
}

typedef struct {
    char name[128];
    char path[256];
    char loc[16];
    long size_mb;
    int is_rp2m;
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
static char g_chat_output[8192] = "Offline Agent Workspace ready.\n\nChoose a prompt from the sidebar and press A to run locally, or press X to type a custom prompt.";
static char g_prev_context[512] = "";
static char g_followups[3][96] = { "Explain deeper", "Give an example", "Key takeaways" };
static int g_followup_idx = 0;
static int g_has_session = 0;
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

static int count_wrapped_lines(const HdFont *font, int max_w, const char *s) {
    int cx = 0;
    int lines = 1;
    while (*s) {
        if (*s == '\n') {
            cx = 0;
            lines++;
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
        if (cx > 0 && cx + word_w > max_w) {
            cx = 0;
            lines++;
        }
        while (s < word_end) {
            unsigned char c = (unsigned char)*s++;
            if (c < 32 || c > 126) c = '?';
            int adv = font->glyphs[c - 32].adv;
            if (cx + adv > max_w) {
                cx = 0;
                lines++;
            }
            cx += adv;
        }
        if (*s == ' ') {
            cx += font->glyphs[0].adv;
            s++;
        }
    }
    return lines;
}

static int max_chat_scroll(const Framebuffer *fb) {
    int mw = g_has_session ? (fb->width - 70) : (fb->width - 230);
    int top_y = g_has_session ? 80 : 180;
    int total = count_wrapped_lines(&FONT_MD, mw - 28, g_chat_output);
    int vis = (388 - top_y) / FONT_MD.line_h;
    if (vis < 1) vis = 1;
    return (total > vis) ? (total - vis) : 0;
}

static void update_followups(void) {
    static const char *POOL[] = {
        "Explain deeper", "Give an example", "Key takeaways",
        "Simplify this", "Pros and cons", "Next steps",
        "Show code/math", "Common pitfalls", "Quick quiz me"
    };
    int n = (int)(sizeof(POOL) / sizeof(POOL[0]));
    int base = rand() % n;
    for (int i = 0; i < 3; i++) {
        snprintf(g_followups[i], sizeof(g_followups[i]), "%s", POOL[(base + i * 3) % n]);
    }
    g_followup_idx = 0;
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
    else (void)pwrite(fb->fd, fb->mem, fb->size, 0);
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
static int g_rp2_base_init = 0;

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
        if (!g_rp2_base_init) {
            memcpy(g_rp2_base, init_buf, sizeof(init_buf));
            g_rp2_base_init = 1;
            FILE *bf = fopen("/tmp/rp2_base", "wb");
            if (bf) { fwrite(g_rp2_base, 1, sizeof(g_rp2_base), bf); fclose(bf); }
        }
        memcpy(g_rp2_prev, init_buf, sizeof(init_buf));
        g_rp2_ready = 1;
    }
}

static void drain_input_events(int fds[MAX_EVENTS], int count);

static void launch_retro_game(const char *core, const char *rom, int in_fds[MAX_EVENTS], int in_cnt) {
    if (access(core, R_OK) != 0 || access(rom, R_OK) != 0) return;
    if (g_retroid_fd >= 0) {
        close(g_retroid_fd);
        g_retroid_fd = -1;
        g_rp2_ready = 0;
    }
    pid_t pid = fork();
    if (pid == 0) {
        execl("/usr/bin/rp2-retro", "rp2-retro", core, rom, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) waitpid(pid, NULL, 0);
    FILE *vf = fopen("/tmp/rp2_vol", "r");
    if (vf) {
        int nv = g_audio_vol;
        if (fscanf(vf, "%d", &nv) == 1 && nv >= 0 && nv <= 15) g_audio_vol = nv;
        fclose(vf);
    }
    usleep(200000);
    open_retroid_input();
    drain_input_events(in_fds, in_cnt);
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

static int g_power_held = 0;
static double g_power_down_ts = 0.0;

static double mono_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static UiButton poll_button_timeout(int fds[MAX_EVENTS], int count, int timeout_us) {
    UiButton gb = poll_retroid_gpio();
    if (gb != UI_NONE) return gb;

    if (g_power_held && (mono_now() - g_power_down_ts) >= 8.0) {
        sync();
        reboot(RB_POWER_OFF);
        g_power_held = 0;
    }

    fd_set rfds;
    FD_ZERO(&rfds);
    int maxfd = -1;
    for (int i = 0; i < count; i++) {
        FD_SET(fds[i], &rfds);
        if (fds[i] > maxfd) maxfd = fds[i];
    }
    if (maxfd < 0) { if (timeout_us > 0) usleep((useconds_t)timeout_us); return UI_NONE; }

    struct timeval tv = { 0, timeout_us };
    if (select(maxfd + 1, &rfds, NULL, NULL, &tv) <= 0) return UI_NONE;

    for (int i = 0; i < count; i++) {
        if (!FD_ISSET(fds[i], &rfds)) continue;
        struct input_event ev;
        while (read(fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_KEY && ev.code == KEY_POWER) {
                g_last_raw_code = ev.code;
                if (ev.value == 1) {
                    g_power_held = 1;
                    g_power_down_ts = mono_now();
                } else if (ev.value == 0 && g_power_held) {
                    double held = mono_now() - g_power_down_ts;
                    g_power_held = 0;
                    if (held >= 8.0) {
                        sync();
                        reboot(RB_POWER_OFF);
                    }
                    g_last_btn_name = button_name(UI_POWER);
                    return UI_POWER;
                }
                continue;
            }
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

static UiButton poll_button(int fds[MAX_EVENTS], int count) {
    return poll_button_timeout(fds, count, 25000);
}

static UiButton poll_button_nowait(int fds[MAX_EVENTS], int count) {
    return poll_button_timeout(fds, count, 0);
}

static void read_sysfs_str(const char *path, char *buf, size_t sz) {
    buf[0] = '\0';
    int fd = open(path, O_RDONLY);
    if (fd >= 0) {
        ssize_t n = read(fd, buf, sz - 1);
        if (n > 0) buf[n] = '\0';
        close(fd);
    }
}

typedef struct {
    char path[128];
    char saved[16];
} SavedLed;

static SavedLed g_saved_leds[8];
static int g_saved_led_count = 0;

static void set_indicator_leds(int wake) {
    if (!wake) {
        g_saved_led_count = 0;
        DIR *d = opendir("/sys/class/leds");
        if (!d) return;
        struct dirent *ent;
        while ((ent = readdir(d)) != NULL && g_saved_led_count < 8) {
            if (ent->d_name[0] == '.' || strcmp(ent->d_name, "lcd-backlight") == 0) continue;
            SavedLed *sl = &g_saved_leds[g_saved_led_count];
            snprintf(sl->path, sizeof(sl->path), "/sys/class/leds/%s/brightness", ent->d_name);
            read_sysfs_str(sl->path, sl->saved, sizeof(sl->saved));
            write_sysfs(sl->path, "0");
            g_saved_led_count++;
        }
        closedir(d);
    } else {
        for (int i = 0; i < g_saved_led_count; i++) {
            if (g_saved_leds[i].saved[0] != '\0') {
                write_sysfs(g_saved_leds[i].path, g_saved_leds[i].saved);
            }
        }
    }
}

static void set_cpu_governor(const char *gov) {
    for (int i = 0; i < 4; i++) {
        char path[80];
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_governor", i);
        write_sysfs(path, gov);
    }
}

static void drain_input_events(int fds[MAX_EVENTS], int count) {
    struct input_event ev;
    for (int i = 0; i < count; i++) {
        while (read(fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
        }
    }
    g_power_held = 0;
}

static int poll_power_key_only(int in_fds[MAX_EVENTS], int in_cnt, int timeout_ms) {
    fd_set rfds;
    FD_ZERO(&rfds);
    int maxfd = -1;
    for (int i = 0; i < in_cnt; i++) {
        if (in_fds[i] >= 0) {
            FD_SET(in_fds[i], &rfds);
            if (in_fds[i] > maxfd) maxfd = in_fds[i];
        }
    }
    if (maxfd < 0) { usleep((useconds_t)timeout_ms * 1000u); return 0; }
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    if (select(maxfd + 1, &rfds, NULL, NULL, &tv) <= 0) return 0;
    int woke = 0;
    for (int i = 0; i < in_cnt; i++) {
        if (in_fds[i] >= 0 && FD_ISSET(in_fds[i], &rfds)) {
            struct input_event ev;
            while (read(in_fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                if (ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 1) woke = 1;
            }
        }
    }
    return woke;
}

#define MAX_BT_DEVS 20
typedef struct {
    char addr[24];
    char type[16];
    char name[48];
} BtDev;

static BtDev g_bt_devs[MAX_BT_DEVS];
static int g_bt_count = 0;
static int g_bt_cursor = 0;
static char g_bt_state[32] = "OFF";
static char g_bt_detail[64] = "Bluetooth not started";

static void bt_send_cmd(const char *cmd) {
    int fd = open("/tmp/rp2_bt_cmd", O_WRONLY | O_NONBLOCK);
    if (fd >= 0) {
        (void)write(fd, cmd, strlen(cmd));
        (void)write(fd, "\n", 1);
        close(fd);
    }
}

static void bt_refresh_state(void) {
    FILE *f = fopen("/tmp/rp2_bt_state", "r");
    if (f) {
        if (fgets(g_bt_state, sizeof(g_bt_state), f)) {
            char *nl = strpbrk(g_bt_state, "\r\n"); if (nl) *nl = '\0';
        }
        if (fgets(g_bt_detail, sizeof(g_bt_detail), f)) {
            char *nl = strpbrk(g_bt_detail, "\r\n"); if (nl) *nl = '\0';
        }
        fclose(f);
    }
    g_bt_count = 0;
    f = fopen("/tmp/rp2_bt_scan", "r");
    if (f) {
        char line[128];
        while (g_bt_count < MAX_BT_DEVS && fgets(line, sizeof(line), f)) {
            char *nl = strpbrk(line, "\r\n"); if (nl) *nl = '\0';
            char *p1 = strchr(line, '|');
            if (!p1) continue;
            *p1++ = '\0';
            char *p2 = strchr(p1, '|');
            if (!p2) continue;
            *p2++ = '\0';
            snprintf(g_bt_devs[g_bt_count].addr, sizeof(g_bt_devs[g_bt_count].addr), "%s", line);
            snprintf(g_bt_devs[g_bt_count].type, sizeof(g_bt_devs[g_bt_count].type), "%s", p1);
            snprintf(g_bt_devs[g_bt_count].name, sizeof(g_bt_devs[g_bt_count].name), "%s", p2);
            g_bt_count++;
        }
        fclose(f);
    }
    if (g_bt_cursor >= g_bt_count) g_bt_cursor = (g_bt_count > 0) ? (g_bt_count - 1) : 0;
}

#define MAX_WEB_LINKS  48
#define MAX_WEB_HIST   12
#define MAX_WEB_TEXT   24576
#define MAX_GOOG_ITEMS 16

typedef enum {
    GOOG_HOME = 0,
    GOOG_RESULTS = 1,
    GOOG_READER = 2
} GoogView;

typedef enum {
    GITEM_NEWS = 0,
    GITEM_WIKI = 1,
    GITEM_WEB = 2
} GoogItemKind;

typedef struct {
    char label[72];
    char url[256];
} WebLink;

typedef struct {
    GoogItemKind kind;
    char title[120];
    char source[56];
    char date[32];
    char snippet[220];
    char target[256];
    char related[640];
} GoogItem;

static GoogView g_goog_view = GOOG_HOME;
static GoogView g_goog_prev_view = GOOG_HOME;
static char g_goog_query[128] = "";
static int g_goog_topic_idx = 0;
static int g_goog_tab_idx = 0;
static int g_goog_loaded = 0;

static GoogItem g_goog_feed[MAX_GOOG_ITEMS];
static int g_goog_feed_cnt = 0;
static int g_goog_feed_sel = -1;

static GoogItem g_goog_wiki_res[MAX_GOOG_ITEMS];
static int g_goog_wiki_cnt = 0;
static GoogItem g_goog_news_res[MAX_GOOG_ITEMS];
static int g_goog_news_cnt = 0;
static GoogItem g_goog_res[MAX_GOOG_ITEMS];
static int g_goog_res_cnt = 0;
static int g_goog_res_sel = 0;

static int g_goog_kp_valid = 0;
static char g_goog_kp_title[96] = "";
static char g_goog_kp_sub[96] = "";
static char g_goog_kp_desc[420] = "";

static char g_web_url[256] = "";
static char g_web_title[96] = "Google";
static char g_web_sub[96] = "";
static char g_web_topic_query[96] = "";
static char g_web_text[MAX_WEB_TEXT];
static WebLink g_web_links[MAX_WEB_LINKS];
static int g_web_link_cnt = 0;
static int g_web_link_sel = 0;
static int g_web_scroll = 0;
static char g_web_hist[MAX_WEB_HIST][256];
static int g_web_hist_cnt = 0;

static const char *GOOG_TOPICS[5] = { "Discover", "Tech", "Science", "Sports", "Business" };
static const char *GOOG_TOPIC_URLS[5] = {
    "https://news.google.com/rss?hl=en-US&gl=US&ceid=US:en",
    "https://news.google.com/rss/headlines/section/topic/TECHNOLOGY?hl=en-US&gl=US&ceid=US:en",
    "https://news.google.com/rss/headlines/section/topic/SCIENCE?hl=en-US&gl=US&ceid=US:en",
    "https://news.google.com/rss/headlines/section/topic/SPORTS?hl=en-US&gl=US&ceid=US:en",
    "https://news.google.com/rss/headlines/section/topic/BUSINESS?hl=en-US&gl=US&ceid=US:en"
};
static const char *GOOG_TABS[3] = { "All", "News", "Wiki" };

static void goog_url_encode(const char *src, char *dst, size_t dst_sz) {
    size_t di = 0;
    for (size_t i = 0; src[i] && di + 4 < dst_sz; i++) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') {
            dst[di++] = (char)c;
        } else if (c == ' ') {
            dst[di++] = '+';
        } else {
            di += (size_t)snprintf(dst + di, dst_sz - di, "%%%02X", c);
        }
    }
    dst[di] = '\0';
}

static char *goog_curl_fetch(const char *url, size_t max_bytes) {
    char cmd[640];
    snprintf(cmd, sizeof(cmd),
             "/usr/bin/curl -fsSL --max-time 10 -A 'Mozilla/5.0 (Linux; Android 11; PocketOS)' '%s' 2>/dev/null", url);
    FILE *fp = popen(cmd, "r");
    char *buf = malloc(max_bytes);
    if (!fp || !buf) {
        if (fp) pclose(fp);
        free(buf);
        return NULL;
    }
    size_t got = 0;
    while (got + 1 < max_bytes) {
        size_t n = fread(buf + got, 1, max_bytes - 1 - got, fp);
        if (n == 0) break;
        got += n;
    }
    buf[got] = '\0';
    pclose(fp);
    if (got == 0) {
        free(buf);
        return NULL;
    }
    return buf;
}

static void web_resolve_url(const char *base, const char *href, char *out, size_t out_sz) {
    if (strncmp(href, "http://", 7) == 0 || strncmp(href, "https://", 8) == 0) {
        snprintf(out, out_sz, "%s", href);
        return;
    }
    if (strncmp(href, "//", 2) == 0) {
        snprintf(out, out_sz, "https:%s", href);
        return;
    }
    char origin[128] = "https://en.wikipedia.org";
    const char *p = strstr(base, "://");
    if (p) {
        const char *slash = strchr(p + 3, '/');
        size_t olen = slash ? (size_t)(slash - base) : strlen(base);
        if (olen >= sizeof(origin)) olen = sizeof(origin) - 1;
        memcpy(origin, base, olen);
        origin[olen] = '\0';
    }
    if (href[0] == '/') snprintf(out, out_sz, "%s%s", origin, href);
    else snprintf(out, out_sz, "%s/%s", origin, href);
}

static void web_decode_entity(const char **pp, char *out, size_t *oi, size_t max_o) {
    const char *p = *pp;
    char ch = 0;
    size_t skip = 0;
    if (strncmp(p, "&amp;", 5) == 0) { ch = '&'; skip = 5; }
    else if (strncmp(p, "&lt;", 4) == 0) { ch = '<'; skip = 4; }
    else if (strncmp(p, "&gt;", 4) == 0) { ch = '>'; skip = 4; }
    else if (strncmp(p, "&quot;", 6) == 0) { ch = '"'; skip = 6; }
    else if (strncmp(p, "&#39;", 5) == 0 || strncmp(p, "&apos;", 6) == 0) { ch = '\''; skip = (p[1] == '#') ? 5 : 6; }
    else if (strncmp(p, "&nbsp;", 6) == 0) { ch = ' '; skip = 6; }
    else if (strncmp(p, "&#x27;", 6) == 0) { ch = '\''; skip = 6; }
    else if (strncmp(p, "&mdash;", 7) == 0 || strncmp(p, "&ndash;", 7) == 0) { ch = '-'; skip = 7; }
    if (ch && *oi + 1 < max_o) {
        out[(*oi)++] = ch;
        *pp += skip;
    } else {
        if (*oi + 1 < max_o) out[(*oi)++] = *p;
        *pp += 1;
    }
}

static void goog_strip_and_decode(const char *src, const char *end, char *out, size_t out_sz) {
    size_t oi = 0;
    int in_tag = 0;
    int last_sp = 1;
    const char *p = src;
    while (p < end && *p && oi + 1 < out_sz) {
        if (*p == '<') { in_tag = 1; p++; continue; }
        if (*p == '>') { in_tag = 0; p++; continue; }
        if (in_tag) { p++; continue; }
        if (*p == '&') {
            web_decode_entity(&p, out, &oi, out_sz);
            last_sp = 0;
        } else if (*p == '\r' || *p == '\n' || *p == '\t' || *p == ' ') {
            if (!last_sp && oi > 0) { out[oi++] = ' '; last_sp = 1; }
            p++;
        } else if ((unsigned char)*p >= 32 && (unsigned char)*p < 127) {
            out[oi++] = *p++;
            last_sp = 0;
        } else {
            p++;
        }
    }
    while (oi > 0 && out[oi - 1] == ' ') oi--;
    out[oi] = '\0';
}

static const char *goog_json_read_str(const char *p, char *out, size_t out_sz, int strip_tags) {
    while (*p && *p != '"') p++;
    if (*p != '"') { out[0] = '\0'; return p; }
    p++;
    size_t oi = 0;
    int in_tag = 0;
    while (*p && *p != '"') {
        char ch = 0;
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'n') ch = '\n';
            else if (*p == 'r' || *p == 't') ch = ' ';
            else if (*p == '"' || *p == '\\' || *p == '/') ch = *p;
            else if (*p == 'u' && p[1] && p[2] && p[3] && p[4]) {
                unsigned int code = 0;
                sscanf(p + 1, "%4x", &code);
                if (code >= 32 && code < 127) ch = (char)code;
                else if (code == 0x2018 || code == 0x2019) ch = '\'';
                else if (code == 0x201C || code == 0x201D) ch = '"';
                else if (code == 0x2013 || code == 0x2014) ch = '-';
                else ch = ' ';
                p += 4;
            } else ch = *p;
            p++;
        } else {
            ch = *p++;
        }
        if (strip_tags) {
            if (ch == '<') { in_tag = 1; continue; }
            if (ch == '>') { in_tag = 0; continue; }
            if (in_tag) continue;
        }
        if (oi + 1 < out_sz) {
            if ((unsigned char)ch >= 32 && (unsigned char)ch < 127) out[oi++] = ch;
            else if (ch == '\n' && !strip_tags) out[oi++] = '\n';
            else if (ch == '\n' && strip_tags && oi > 0 && out[oi - 1] != ' ') out[oi++] = ' ';
        }
    }
    if (*p == '"') p++;
    out[oi] = '\0';
    return p;
}

static int goog_json_find_key(const char *json, const char *key, char *out, size_t out_sz, int strip_tags) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *p = strstr(json, pat);
    if (!p) { out[0] = '\0'; return 0; }
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '"') { out[0] = '\0'; return 0; }
    goog_json_read_str(p, out, out_sz, strip_tags);
    return out[0] != '\0';
}

static void goog_format_pubdate(const char *raw, char *out, size_t out_sz) {
    const char *comma = strchr(raw, ',');
    const char *p = comma ? comma + 1 : raw;
    while (*p == ' ') p++;
    char day[8] = "", mon[8] = "", yr[8] = "", tm[16] = "";
    if (sscanf(p, "%7s %7s %7s %15s", day, mon, yr, tm) >= 4) {
        tm[5] = '\0';
        snprintf(out, out_sz, "%s %s %s", mon, day, tm);
    } else {
        snprintf(out, out_sz, "%.16s", p);
    }
}

static int goog_parse_rss(const char *xml, GoogItem *out, int max_out) {
    int cnt = 0;
    const char *p = xml;
    while (cnt < max_out) {
        const char *is = strstr(p, "<item>");
        if (!is) break;
        const char *ie = strstr(is + 6, "</item>");
        if (!ie) break;
        p = ie + 7;

        GoogItem *it = &out[cnt];
        memset(it, 0, sizeof(*it));
        it->kind = GITEM_NEWS;

        const char *ts = strstr(is, "<title>");
        const char *te = ts ? strstr(ts + 7, "</title>") : NULL;
        if (ts && te && te < ie) {
            goog_strip_and_decode(ts + 7, te, it->title, sizeof(it->title));
        }

        const char *ss = strstr(is, "<source");
        const char *se = ss ? strstr(ss, "</source>") : NULL;
        if (ss && se && se < ie) {
            const char *urlp = strstr(ss, "url=\"");
            if (urlp && urlp < se) {
                urlp += 5;
                const char *urle = strchr(urlp, '"');
                if (urle && urle < se) {
                    size_t ulen = (size_t)(urle - urlp);
                    if (ulen >= sizeof(it->target)) ulen = sizeof(it->target) - 1;
                    memcpy(it->target, urlp, ulen);
                    it->target[ulen] = '\0';
                }
            }
            const char *sgt = strchr(ss, '>');
            if (sgt && sgt < se) goog_strip_and_decode(sgt + 1, se, it->source, sizeof(it->source));
        }

        char *dash = strrchr(it->title, '-');
        if (dash && dash > it->title + 8 && dash[-1] == ' ' && dash[1] == ' ') {
            if (!it->source[0]) snprintf(it->source, sizeof(it->source), "%s", dash + 2);
            dash[-1] = '\0';
        }
        if (!it->source[0]) snprintf(it->source, sizeof(it->source), "Google News");

        const char *ps = strstr(is, "<pubDate>");
        const char *pe = ps ? strstr(ps + 9, "</pubDate>") : NULL;
        if (ps && pe && pe < ie) {
            char rawd[64];
            goog_strip_and_decode(ps + 9, pe, rawd, sizeof(rawd));
            goog_format_pubdate(rawd, it->date, sizeof(it->date));
        }

        const char *ds = strstr(is, "<description>");
        const char *de = ds ? strstr(ds + 13, "</description>") : NULL;
        if (ds && de && de < ie) {
            char dec[2048];
            size_t di = 0;
            const char *dp = ds + 13;
            while (dp < de && di + 2 < sizeof(dec)) {
                if (*dp == '&') web_decode_entity(&dp, dec, &di, sizeof(dec));
                else dec[di++] = *dp++;
            }
            dec[di] = '\0';
            size_t ri = 0;
            const char *li = dec;
            int rcnt = 0;
            while (rcnt < 5 && ri + 4 < sizeof(it->related)) {
                const char *a1 = strstr(li, "<a ");
                if (!a1) break;
                const char *gt = strchr(a1, '>');
                const char *a2 = gt ? strstr(gt + 1, "</a>") : NULL;
                if (!gt || !a2) break;
                char hline[140];
                goog_strip_and_decode(gt + 1, a2, hline, sizeof(hline));
                char pub[48] = "";
                const char *f1 = strstr(a2, "<font");
                const char *fgt = f1 ? strchr(f1, '>') : NULL;
                const char *f2 = fgt ? strstr(fgt + 1, "</font>") : NULL;
                if (fgt && f2 && f2 - a2 < 160) goog_strip_and_decode(fgt + 1, f2, pub, sizeof(pub));
                if (hline[0] && strcmp(hline, it->title) != 0) {
                    if (pub[0]) ri += (size_t)snprintf(it->related + ri, sizeof(it->related) - ri, "- %s (%s)\n", hline, pub);
                    else ri += (size_t)snprintf(it->related + ri, sizeof(it->related) - ri, "- %s\n", hline);
                    rcnt++;
                }
                li = a2 + 4;
            }
        }
        snprintf(it->snippet, sizeof(it->snippet), "%s%s%s", it->source, it->date[0] ? "  |  " : "", it->date);
        if (it->title[0]) cnt++;
    }
    return cnt;
}

static void goog_draw_loading(Framebuffer *fb, const char *title, const char *sub) {
    const Theme *th = &THEMES[g_theme_idx];
    fb_fill_rrect(fb, 140, 184, 360, 92, 12, th->card);
    fb_draw_rrect(fb, 140, 184, 360, 92, 12, th->accent);
    fb_blit_rgba(fb, 158, 214, GOOGLE_LOGO_28_W, GOOGLE_LOGO_28_H, GOOGLE_LOGO_28_RGBA);
    fb_draw_hd_text(fb, &FONT_MD, 198, 200, 286, title, th->text);
    fb_draw_hd_text(fb, &FONT_XS, 198, 232, 286, sub, th->accent2);
    fb_present(fb);
}

static void goog_load_discover(Framebuffer *fb, int topic_idx) {
    g_goog_topic_idx = topic_idx;
    g_goog_loaded = 1;
    char msg[64];
    snprintf(msg, sizeof(msg), "Loading Google %s...", GOOG_TOPICS[topic_idx]);
    goog_draw_loading(fb, msg, "Fetching live stories over HTTPS");

    char *xml = goog_curl_fetch(GOOG_TOPIC_URLS[topic_idx], 196608);
    if (xml) {
        g_goog_feed_cnt = goog_parse_rss(xml, g_goog_feed, MAX_GOOG_ITEMS);
        free(xml);
    } else {
        g_goog_feed_cnt = 0;
    }
    g_goog_feed_sel = (g_goog_feed_cnt > 0) ? -1 : -1;
}

static void goog_rebuild_results_tab(void) {
    g_goog_res_cnt = 0;
    if (g_goog_tab_idx == 0) {
        int wi = 0, ni = 0;
        while (g_goog_res_cnt < MAX_GOOG_ITEMS && (wi < g_goog_wiki_cnt || ni < g_goog_news_cnt)) {
            if (wi < g_goog_wiki_cnt && g_goog_res_cnt < MAX_GOOG_ITEMS) g_goog_res[g_goog_res_cnt++] = g_goog_wiki_res[wi++];
            if (ni < g_goog_news_cnt && g_goog_res_cnt < MAX_GOOG_ITEMS) g_goog_res[g_goog_res_cnt++] = g_goog_news_res[ni++];
        }
    } else if (g_goog_tab_idx == 1) {
        for (int i = 0; i < g_goog_news_cnt && g_goog_res_cnt < MAX_GOOG_ITEMS; i++) {
            g_goog_res[g_goog_res_cnt++] = g_goog_news_res[i];
        }
    } else {
        for (int i = 0; i < g_goog_wiki_cnt && g_goog_res_cnt < MAX_GOOG_ITEMS; i++) {
            g_goog_res[g_goog_res_cnt++] = g_goog_wiki_res[i];
        }
    }
    g_goog_res_sel = (g_goog_kp_valid && g_goog_tab_idx != 1) ? -1 : 0;
}

static void web_parse_html(const char *html, const char *base_url) {
    g_web_title[0] = '\0';
    g_web_text[0] = '\0';
    g_web_link_cnt = 0;
    g_web_link_sel = 0;
    g_web_scroll = 0;

    const char *ts = strcasestr(html, "<title");
    if (ts) {
        ts = strchr(ts, '>');
        if (ts) {
            ts++;
            const char *te = strcasestr(ts, "</title>");
            if (te && te > ts) goog_strip_and_decode(ts, te, g_web_title, sizeof(g_web_title));
        }
    }
    if (!g_web_title[0]) snprintf(g_web_title, sizeof(g_web_title), "%s", base_url);
    snprintf(g_web_sub, sizeof(g_web_sub), "%s", base_url);

    size_t oi = 0;
    int in_skip = 0;
    int last_sp = 1;
    const char *p = html;
    while (*p && oi + 4 < MAX_WEB_TEXT) {
        if (*p == '<') {
            if (strncasecmp(p, "<script", 7) == 0 || strncasecmp(p, "<style", 6) == 0 || strncasecmp(p, "<noscript", 9) == 0) {
                in_skip = 1;
            } else if (strncasecmp(p, "</script", 8) == 0 || strncasecmp(p, "</style", 7) == 0 || strncasecmp(p, "</noscript", 10) == 0) {
                in_skip = 0;
            } else if (!in_skip && strncasecmp(p, "<a ", 3) == 0 && g_web_link_cnt < MAX_WEB_LINKS) {
                const char *gt = strchr(p, '>');
                const char *hr = strcasestr(p, "href=");
                if (gt && hr && hr < gt) {
                    hr += 5;
                    char q = (*hr == '"' || *hr == '\'') ? *hr++ : 0;
                    const char *he = q ? strchr(hr, q) : strpbrk(hr, " >");
                    if (he && he < gt && he > hr) {
                        char raw_href[220];
                        size_t hlen = (size_t)(he - hr);
                        if (hlen >= sizeof(raw_href)) hlen = sizeof(raw_href) - 1;
                        memcpy(raw_href, hr, hlen);
                        raw_href[hlen] = '\0';
                        if (raw_href[0] != '#' && strncasecmp(raw_href, "javascript:", 11) != 0 && strncasecmp(raw_href, "mailto:", 7) != 0) {
                            const char *ae = strcasestr(gt + 1, "</a>");
                            if (ae && ae > gt + 1) {
                                char lbl[72];
                                goog_strip_and_decode(gt + 1, ae, lbl, sizeof(lbl));
                                if (strlen(lbl) >= 2) {
                                    snprintf(g_web_links[g_web_link_cnt].label, sizeof(g_web_links[0].label), "%s", lbl);
                                    web_resolve_url(base_url, raw_href, g_web_links[g_web_link_cnt].url, sizeof(g_web_links[0].url));
                                    g_web_link_cnt++;
                                }
                            }
                        }
                    }
                }
            } else if (!in_skip && (strncasecmp(p, "<p", 2) == 0 || strncasecmp(p, "<br", 3) == 0 || strncasecmp(p, "<li", 3) == 0 || strncasecmp(p, "<h1", 3) == 0 || strncasecmp(p, "<h2", 3) == 0 || strncasecmp(p, "<h3", 3) == 0 || strncasecmp(p, "<div", 4) == 0 || strncasecmp(p, "<tr", 3) == 0)) {
                if (oi > 0 && g_web_text[oi - 1] != '\n') { g_web_text[oi++] = '\n'; last_sp = 1; }
            }
            const char *gt = strchr(p, '>');
            if (!gt) break;
            p = gt + 1;
            continue;
        }
        if (in_skip) { p++; continue; }
        if (*p == '&') {
            web_decode_entity(&p, g_web_text, &oi, MAX_WEB_TEXT);
            last_sp = 0;
        } else if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            if (!last_sp && oi > 0 && g_web_text[oi - 1] != '\n') { g_web_text[oi++] = ' '; last_sp = 1; }
            p++;
        } else if ((unsigned char)*p >= 32 && (unsigned char)*p < 127) {
            g_web_text[oi++] = *p++;
            last_sp = 0;
        } else {
            p++;
        }
    }
    g_web_text[oi] = '\0';
    if (oi == 0) snprintf(g_web_text, sizeof(g_web_text), "Page loaded with no readable text.");
}

static void web_open_url(Framebuffer *fb, const char *url, int push_hist) {
    if (g_goog_view != GOOG_READER) g_goog_prev_view = g_goog_view;
    if (push_hist && g_goog_view == GOOG_READER && g_web_url[0] && g_web_hist_cnt < MAX_WEB_HIST) {
        snprintf(g_web_hist[g_web_hist_cnt++], sizeof(g_web_hist[0]), "%s", g_web_url);
    }
    snprintf(g_web_url, sizeof(g_web_url), "%s", url);
    g_web_topic_query[0] = '\0';
    g_goog_view = GOOG_READER;

    goog_draw_loading(fb, "Opening Page...", url);
    char *raw = goog_curl_fetch(url, 262144);
    if (!raw) {
        snprintf(g_web_title, sizeof(g_web_title), "Unable to Load Page");
        snprintf(g_web_sub, sizeof(g_web_sub), "%s", url);
        snprintf(g_web_text, sizeof(g_web_text), "No response from %s.\nCheck Wi-Fi connection in System -> Wi-Fi.", url);
        g_web_link_cnt = 0;
        g_web_scroll = 0;
        return;
    }
    web_parse_html(raw, url);
    free(raw);
}

static void goog_open_wiki(Framebuffer *fb, const char *title) {
    if (g_goog_view != GOOG_READER) g_goog_prev_view = g_goog_view;
    g_goog_view = GOOG_READER;
    g_web_url[0] = '\0';
    g_web_link_cnt = 0;
    g_web_scroll = 0;
    snprintf(g_web_title, sizeof(g_web_title), "%s", title);
    snprintf(g_web_sub, sizeof(g_web_sub), "Wikipedia  |  Clean Reader");
    snprintf(g_web_topic_query, sizeof(g_web_topic_query), "%s", title);

    goog_draw_loading(fb, "Loading Article...", title);
    char enc[200], url[384];
    goog_url_encode(title, enc, sizeof(enc));
    snprintf(url, sizeof(url),
             "https://en.wikipedia.org/w/api.php?action=query&prop=extracts&explaintext=1&exchars=16000&redirects=1&titles=%s&format=json", enc);
    char *json = goog_curl_fetch(url, 131072);
    if (!json || !goog_json_find_key(json, "extract", g_web_text, sizeof(g_web_text), 0)) {
        snprintf(g_web_text, sizeof(g_web_text), "Unable to load article for \"%s\". Check Wi-Fi connection.", title);
    }
    free(json);
}

static void goog_open_news(const GoogItem *it) {
    if (g_goog_view != GOOG_READER) g_goog_prev_view = g_goog_view;
    g_goog_view = GOOG_READER;
    g_web_url[0] = '\0';
    g_web_scroll = 0;
    g_web_link_cnt = 0;
    g_web_link_sel = 0;
    snprintf(g_web_title, sizeof(g_web_title), "%s", it->title);
    snprintf(g_web_sub, sizeof(g_web_sub), "%s%s%s", it->source, it->date[0] ? "  |  " : "", it->date);
    snprintf(g_web_topic_query, sizeof(g_web_topic_query), "%.64s", it->title);

    size_t n = (size_t)snprintf(g_web_text, sizeof(g_web_text), "%s\n\nSource: %s%s%s\n",
                                it->title, it->source, it->date[0] ? "\nPublished: " : "", it->date);
    if (it->related[0] && n + 32 < sizeof(g_web_text)) {
        n += (size_t)snprintf(g_web_text + n, sizeof(g_web_text) - n, "\nRelated Coverage:\n%s", it->related);
    }
    if (n + 80 < sizeof(g_web_text)) {
        snprintf(g_web_text + n, sizeof(g_web_text) - n, "\nPress Y to search Google for this story.");
    }
    if (it->target[0]) {
        snprintf(g_web_links[0].label, sizeof(g_web_links[0].label), "Open %s Homepage", it->source);
        snprintf(g_web_links[0].url, sizeof(g_web_links[0].url), "%s", it->target);
        g_web_link_cnt = 1;
    }
}

static void goog_launch_netsurf(Framebuffer *fb, const char *url, int in_fds[MAX_EVENTS], int in_cnt) {
    if (access("/usr/bin/netsurf-fb", X_OK) != 0) {
        web_open_url(fb, url, 1);
        return;
    }
    goog_draw_loading(fb, "Launching Browser...", url);
    mkdir("/tmp/.netsurf", 0755);
    FILE *cf = fopen("/tmp/.netsurf/Choices", "w");
    if (cf) {
        fprintf(cf, "ca_bundle:/etc/ssl/certs/ca-certificates.crt\n");
        fprintf(cf, "window_width:640\n");
        fprintf(cf, "window_height:480\n");
        fprintf(cf, "fb_toolbar_layout:blfrcu\n");
        fprintf(cf, "http_proxy:0\n");
        fclose(cf);
    }
    pid_t pid = fork();
    if (pid == 0) {
        setenv("HOME", "/tmp", 1);
        setenv("NETSURFRES", "/usr/share/netsurf", 1);
        execl("/usr/bin/netsurf-fb", "netsurf-fb",
              "-f", "linux", "-w", "640", "-h", "480", "-b", "32",
              url, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) {
        int st = 0;
        waitpid(pid, &st, 0);
    }
    usleep(120000);
    drain_input_events(in_fds, in_cnt);
}

static void goog_open_wiki_browser(Framebuffer *fb, const char *title, int in_fds[MAX_EVENTS], int in_cnt) {
    if (access("/usr/bin/netsurf-fb", X_OK) != 0) {
        goog_open_wiki(fb, title);
        return;
    }
    char enc[200], url[320];
    goog_url_encode(title, enc, sizeof(enc));
    for (size_t i = 0; enc[i]; i++) if (enc[i] == '+') enc[i] = '_';
    snprintf(url, sizeof(url), "https://en.m.wikipedia.org/wiki/%s", enc);
    goog_launch_netsurf(fb, url, in_fds, in_cnt);
}

static void goog_search(Framebuffer *fb, const char *input, int in_fds[MAX_EVENTS], int in_cnt) {
    if (strstr(input, "://") != NULL) {
        goog_launch_netsurf(fb, input, in_fds, in_cnt);
        return;
    }
    if (strchr(input, '.') != NULL && strchr(input, ' ') == NULL) {
        char full[256];
        snprintf(full, sizeof(full), "https://%s", input);
        goog_launch_netsurf(fb, full, in_fds, in_cnt);
        return;
    }

    snprintf(g_goog_query, sizeof(g_goog_query), "%s", input);
    g_goog_view = GOOG_RESULTS;
    g_goog_tab_idx = 0;
    g_goog_wiki_cnt = 0;
    g_goog_news_cnt = 0;
    g_goog_kp_valid = 0;
    g_goog_kp_title[0] = '\0';
    g_goog_kp_sub[0] = '\0';
    g_goog_kp_desc[0] = '\0';

    goog_draw_loading(fb, "Searching Google...", input);

    char enc[200], url[384];
    goog_url_encode(input, enc, sizeof(enc));

    snprintf(url, sizeof(url),
             "https://en.wikipedia.org/w/api.php?action=query&list=search&srsearch=%s&srlimit=8&format=json", enc);
    char *wjson = goog_curl_fetch(url, 65536);
    if (wjson) {
        const char *p = strstr(wjson, "\"search\":[");
        if (p) {
            while (g_goog_wiki_cnt < 8) {
                const char *tp = strstr(p, "\"title\":");
                if (!tp) break;
                GoogItem *it = &g_goog_wiki_res[g_goog_wiki_cnt];
                memset(it, 0, sizeof(*it));
                it->kind = GITEM_WIKI;
                p = goog_json_read_str(tp + 8, it->title, sizeof(it->title), 1);
                snprintf(it->source, sizeof(it->source), "en.wikipedia.org");
                snprintf(it->target, sizeof(it->target), "%s", it->title);
                const char *sp = strstr(p, "\"snippet\":");
                const char *next_tp = strstr(p, "\"title\":");
                if (sp && (!next_tp || sp < next_tp)) {
                    p = goog_json_read_str(sp + 10, it->snippet, sizeof(it->snippet), 1);
                }
                if (it->title[0]) g_goog_wiki_cnt++;
            }
        }
        free(wjson);
    }

    if (g_goog_wiki_cnt > 0) {
        char kenc[200];
        goog_url_encode(g_goog_wiki_res[0].title, kenc, sizeof(kenc));
        for (size_t i = 0; kenc[i]; i++) if (kenc[i] == '+') kenc[i] = '_';
        snprintf(url, sizeof(url), "https://en.wikipedia.org/api/rest_v1/page/summary/%s", kenc);
        char *kjson = goog_curl_fetch(url, 32768);
        if (kjson) {
            if (goog_json_find_key(kjson, "extract", g_goog_kp_desc, sizeof(g_goog_kp_desc), 1)) {
                goog_json_find_key(kjson, "title", g_goog_kp_title, sizeof(g_goog_kp_title), 1);
                goog_json_find_key(kjson, "description", g_goog_kp_sub, sizeof(g_goog_kp_sub), 1);
                if (!g_goog_kp_title[0]) snprintf(g_goog_kp_title, sizeof(g_goog_kp_title), "%s", g_goog_wiki_res[0].title);
                if (!g_goog_kp_sub[0]) snprintf(g_goog_kp_sub, sizeof(g_goog_kp_sub), "Wikipedia Knowledge Panel");
                g_goog_kp_valid = 1;
            }
            free(kjson);
        }
    }

    snprintf(url, sizeof(url), "https://news.google.com/rss/search?q=%s&hl=en-US&gl=US&ceid=US:en", enc);
    char *nxml = goog_curl_fetch(url, 131072);
    if (nxml) {
        g_goog_news_cnt = goog_parse_rss(nxml, g_goog_news_res, 10);
        free(nxml);
    }

    goog_rebuild_results_tab();
}

static void read_battery_status(int *pct_out, int *charging_out);

static void enter_sleep_mode(Framebuffer *fb, int in_fds[MAX_EVENTS], int in_cnt) {
    write_sysfs("/sys/class/leds/lcd-backlight/brightness", "1");
    write_sysfs("/sys/class/leds/lcd-backlight/brightness", "0");
    set_indicator_leds(0);
    if (fb->fd >= 0) ioctl(fb->fd, FBIOBLANK, FB_BLANK_POWERDOWN);
    set_cpu_governor("powersave");
    usleep(200000);
    drain_input_events(in_fds, in_cnt);

    int bpct = 0, bchg = 0;
    read_battery_status(&bpct, &bchg);
    int allow_mem = !bchg;
    int did_mem = 0;
    while (1) {
        if (allow_mem) {
            int pfd = open("/sys/power/state", O_WRONLY);
            if (pfd >= 0) {
                double t0 = mono_now();
                ssize_t r = write(pfd, "mem", 3);
                close(pfd);
                if (r == 3 && (mono_now() - t0) > 0.3) {
                    did_mem = 1;
                    if (poll_power_key_only(in_fds, in_cnt, 180)) break;
                    read_battery_status(&bpct, &bchg);
                    if (bchg) allow_mem = 0;
                    continue;
                }
            }
            allow_mem = 0;
        }
        if (poll_power_key_only(in_fds, in_cnt, 1000)) break;
    }

    usleep(150000);
    drain_input_events(in_fds, in_cnt);
    set_cpu_governor("interactive");
    if (fb->fd >= 0) ioctl(fb->fd, FBIOBLANK, FB_BLANK_UNBLANK);
    write_sysfs("/sys/class/leds/lcd-backlight/brightness", "180");
    set_indicator_leds(1);
    if (did_mem) {
        write_sysfs("/sys/class/android_usb/android0/enable", "0");
        usleep(120000);
        write_sysfs("/sys/class/android_usb/android0/enable", "1");
        (void)system("/usr/bin/rp2-audio init >/dev/null 2>&1 &");
        (void)system("/usr/bin/rp2-wifi init >/dev/null 2>&1 &");
    }
}

static void scan_models_in(const char *dir_path, const char *loc_tag, int want_rp2m) {
    DIR *d = opendir(dir_path);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL && g_model_count < MAX_MODELS) {
        size_t len = strlen(ent->d_name);
        int match = want_rp2m
            ? (len > 5 && strcmp(ent->d_name + len - 5, ".rp2m") == 0)
            : (len > 5 && strcmp(ent->d_name + len - 5, ".gguf") == 0);
        if (match) {
            ModelInfo *m = &g_models[g_model_count];
            snprintf(m->name, sizeof(m->name), "%s", ent->d_name);
            snprintf(m->path, sizeof(m->path), "%s/%s", dir_path, ent->d_name);
            snprintf(m->loc, sizeof(m->loc), "%s", loc_tag);
            m->is_rp2m = want_rp2m;
            struct stat st;
            m->size_mb = (stat(m->path, &st) == 0) ? (long)(st.st_size / (1024 * 1024)) : 0;
            g_model_count++;
        }
    }
    closedir(d);
}

static void scan_models(void) {
    g_model_count = 0;
    scan_models_in("/mnt/internal/models", "Internal eMMC", 1);
    scan_models_in("/mnt/sd/rp2os/models", "MicroSD", 1);
    scan_models_in("/mnt/internal/models", "Internal eMMC", 0);
    scan_models_in("/mnt/sd/rp2os/models", "MicroSD", 0);
    g_selected_model = 0;
    for (int i = 0; i < g_model_count; i++) {
        if (strstr(g_models[i].name, "qwen") || strstr(g_models[i].name, "Qwen")) {
            g_selected_model = i;
            break;
        }
    }
}

static void shuffle_fallback_prompts(void) {
    int idx[FALLBACK_COUNT];
    for (int i = 0; i < FALLBACK_COUNT; i++) idx[i] = i;
    for (int i = FALLBACK_COUNT - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int t = idx[i]; idx[i] = idx[j]; idx[j] = t;
    }
    for (int i = 0; i < NUM_PROMPTS; i++) {
        snprintf(g_home_prompts[i], sizeof(g_home_prompts[i]), "%s", FALLBACK_PROMPTS[idx[i]]);
    }
}

static void stop_prompt_gen(void) {
    if (g_pgen_fd >= 0) { close(g_pgen_fd); g_pgen_fd = -1; }
    if (g_pgen_pid > 0) { kill(g_pgen_pid, SIGTERM); waitpid(g_pgen_pid, NULL, 0); g_pgen_pid = -1; }
}

static pid_t g_daemon_pid = -1;
static int g_daemon_in = -1;
static int g_daemon_out = -1;
static int g_daemon_model = -1;

static void stop_llm_daemon(void) {
    if (g_daemon_in >= 0) { close(g_daemon_in); g_daemon_in = -1; }
    if (g_daemon_out >= 0) { close(g_daemon_out); g_daemon_out = -1; }
    if (g_daemon_pid > 0) { kill(g_daemon_pid, SIGTERM); waitpid(g_daemon_pid, NULL, 0); g_daemon_pid = -1; }
    g_daemon_model = -1;
}

static int ensure_llm_daemon(int model_idx) {
    if (g_daemon_pid > 0 && g_daemon_model == model_idx) return 0;
    stop_llm_daemon();
    if (model_idx < 0 || model_idx >= g_model_count || !g_models[model_idx].is_rp2m) return -1;

    int in_p[2], out_p[2];
    if (pipe(in_p) < 0) return -1;
    if (pipe(out_p) < 0) { close(in_p[0]); close(in_p[1]); return -1; }

    pid_t pid = fork();
    if (pid < 0) {
        close(in_p[0]); close(in_p[1]); close(out_p[0]); close(out_p[1]);
        return -1;
    }
    if (pid == 0) {
        close(in_p[1]);
        close(out_p[0]);
        dup2(in_p[0], STDIN_FILENO);
        dup2(out_p[1], STDOUT_FILENO);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, STDERR_FILENO); close(dn); }
        close(in_p[0]);
        close(out_p[1]);
        execl(RP2LLM_BIN, RP2LLM_BIN, "--interactive",
              "-m", g_models[model_idx].path,
              "-t", "4", "-n", "128", "--temp", "0.6", (char *)NULL);
        _exit(127);
    }
    close(in_p[0]);
    close(out_p[1]);
    fcntl(out_p[0], F_SETFL, O_NONBLOCK);
    g_daemon_pid = pid;
    g_daemon_in = in_p[1];
    g_daemon_out = out_p[0];
    g_daemon_model = model_idx;
    return 1;
}

static void start_prompt_gen(void) {
    stop_prompt_gen();
    shuffle_fallback_prompts();
}

static void poll_prompt_gen(void) {
    if (g_pgen_fd < 0) return;
    char tmp[128];
    ssize_t n = read(g_pgen_fd, tmp, sizeof(tmp));
    if (n > 0) {
        size_t take = (size_t)n;
        if (g_pgen_len + take >= sizeof(g_pgen_buf) - 1) take = sizeof(g_pgen_buf) - 1 - g_pgen_len;
        if (take > 0) {
            memcpy(g_pgen_buf + g_pgen_len, tmp, take);
            g_pgen_len += take;
            g_pgen_buf[g_pgen_len] = '\0';
        }
        return;
    }
    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return;

    close(g_pgen_fd);
    g_pgen_fd = -1;
    if (g_pgen_pid > 0) { waitpid(g_pgen_pid, NULL, 0); g_pgen_pid = -1; }

    int count = 0;
    char *line = g_pgen_buf;
    while (line && *line && count < NUM_PROMPTS) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        while (*line == ' ' || *line == '-' || *line == '*' || *line == '\t' || (*line >= '0' && *line <= '9') || *line == '.') line++;
        if (strlen(line) >= 8 && strstr(line, "<think>") == NULL && strstr(line, "</think>") == NULL) {
            snprintf(g_home_prompts[count], sizeof(g_home_prompts[count]), "%s", line);
            count++;
        }
        line = nl ? nl + 1 : NULL;
    }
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

static void wifi_refresh_status(void) {
    FILE *fp = popen("/usr/bin/rp2-wifi status 2>/dev/null", "r");
    if (!fp) { snprintf(g_wifi_status, sizeof(g_wifi_status), "OFFLINE"); return; }
    if (!fgets(g_wifi_status, sizeof(g_wifi_status), fp)) snprintf(g_wifi_status, sizeof(g_wifi_status), "OFFLINE");
    pclose(fp);
    size_t l = strlen(g_wifi_status);
    while (l > 0 && (g_wifi_status[l - 1] == '\n' || g_wifi_status[l - 1] == '\r')) g_wifi_status[--l] = '\0';
}

static void wifi_scan_networks(void) {
    wifi_refresh_status();
    g_ssid_count = 0;
    FILE *fp = popen("/usr/bin/rp2-wifi scan 2>/dev/null", "r");
    if (!fp) return;
    char line[80];
    while (fgets(line, sizeof(line), fp) && g_ssid_count < MAX_SSIDS) {
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = '\0';
        if (l > 0) snprintf(g_ssids[g_ssid_count++], sizeof(g_ssids[0]), "%s", line);
    }
    pclose(fp);
    if (g_ssid_cursor >= g_ssid_count) g_ssid_cursor = 0;
}

static void draw_thinking_dots(Framebuffer *fb, int x, int y, int frame, const uint8_t on[3], const uint8_t off[3]);

static void wifi_connect_ssid(Framebuffer *fb, int in_fds[MAX_EVENTS], int in_cnt, const char *ssid, const char *pass) {
    const Theme *th = &THEMES[g_theme_idx];
    FILE *sf = fopen("/tmp/wifi_state", "w");
    if (sf) { fprintf(sf, "Starting Wi-Fi..."); fclose(sf); }

    pid_t pid = fork();
    if (pid == 0) {
        setpgid(0, 0);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, STDOUT_FILENO); dup2(devnull, STDERR_FILENO); close(devnull); }
        execl("/usr/bin/rp2-wifi", "rp2-wifi", "connect", ssid, pass, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) return;

    int spin = 0;
    int status = 0;
    int cancelled = 0;
    struct timespec t0;
    clock_gettime(CLOCK_MONOTONIC, &t0);

    while (1) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) break;

        UiButton b = poll_button(in_fds, in_cnt);
        if (b == UI_B || b == UI_HOME) {
            cancelled = 1;
            kill(-pid, SIGTERM);
            usleep(50000);
            kill(-pid, SIGKILL);
            waitpid(pid, NULL, 0);
            break;
        }

        if ((spin % 4) == 0) {
            char step[96] = "Connecting...";
            FILE *f = fopen("/tmp/wifi_state", "r");
            if (f) {
                if (fgets(step, sizeof(step), f)) {
                    size_t l = strlen(step);
                    while (l > 0 && (step[l - 1] == '\n' || step[l - 1] == '\r')) step[--l] = '\0';
                }
                fclose(f);
            }
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            int secs = (int)(now.tv_sec - t0.tv_sec);

            int mx = 110, my = 152, mw = fb->width - 220, mh = 176;
            fb_fill_rrect(fb, mx, my, mw, mh, 12, th->card);
            fb_draw_rrect(fb, mx, my, mw, mh, 12, th->accent);
            char hdr[128];
            snprintf(hdr, sizeof(hdr), "Connecting to %s", ssid);
            fb_draw_hd_text(fb, &FONT_MD, mx + 20, my + 22, mw - 40, hdr, th->text);
            draw_thinking_dots(fb, mx + 20, my + 68, spin / 4, th->accent, th->border);
            fb_draw_hd_text(fb, &FONT_SM, mx + 44, my + 66, mw - 64, step, th->accent2);
            char tm[48];
            snprintf(tm, sizeof(tm), "Elapsed: %ds", secs);
            fb_draw_hd_text(fb, &FONT_XS, mx + 20, my + 104, mw - 40, tm, th->dim);
            fb_draw_hd_text(fb, &FONT_XS, mx + 20, my + 138, mw - 40, "Press B to cancel", th->warn);
            fb_present(fb);
        }
        spin++;
        usleep(30000);
    }

    wifi_refresh_status();
    if (cancelled) {
        snprintf(g_wifi_status, sizeof(g_wifi_status), "Cancelled");
    } else if (strncmp(g_wifi_status, "ONLINE", 6) != 0) {
        char reason[96] = "Connection failed";
        FILE *f = fopen("/tmp/wifi_state", "r");
        if (f) {
            if (fgets(reason, sizeof(reason), f)) {
                size_t l = strlen(reason);
                while (l > 0 && (reason[l - 1] == '\n' || reason[l - 1] == '\r')) reason[--l] = '\0';
            }
            fclose(f);
        }
        snprintf(g_wifi_status, sizeof(g_wifi_status), "OFFLINE (%s)", reason);
    }
}

static int extract_json_field(const char *src, const char *key, char *dst, size_t dst_sz) {
    const char *p = strstr(src, key);
    if (!p) return 0;
    p += strlen(key);
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < dst_sz) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'u' && p[1] && p[2] && p[3] && p[4]) { p += 4; dst[i++] = ' '; }
            else dst[i++] = *p;
        } else {
            unsigned char c = (unsigned char)*p;
            dst[i++] = (c >= 32 && c <= 126) ? (char)c : ' ';
        }
        p++;
    }
    dst[i] = '\0';
    return i > 0;
}

#define YT_THUMB_W 272
#define YT_THUMB_H 153
static uint8_t g_yt_thumb_rgba[YT_THUMB_W * YT_THUMB_H * 4];
static char g_yt_thumb_id[20] = "";
static int g_yt_thumb_ready = 0;

static void yt_load_thumb(const char *video_id) {
    if (!video_id || video_id[0] == '\0') { g_yt_thumb_ready = 0; return; }
    if (g_yt_thumb_ready && strcmp(g_yt_thumb_id, video_id) == 0) return;
    snprintf(g_yt_thumb_id, sizeof(g_yt_thumb_id), "%s", video_id);
    g_yt_thumb_ready = 0;

    char path[64];
    snprintf(path, sizeof(path), "/tmp/yt_%s.jpg", video_id);
    struct stat st;
    if (stat(path, &st) != 0 || st.st_size < 1024) {
        char cmd[256];
        snprintf(cmd, sizeof(cmd),
                 "/usr/bin/curl -fsSL --max-time 5 'https://i.ytimg.com/vi/%s/mqdefault.jpg' -o '%s' 2>/dev/null",
                 video_id, path);
        (void)system(cmd);
    }
    int w = 0, h = 0, comp = 0;
    unsigned char *img = stbi_load(path, &w, &h, &comp, 4);
    if (!img || w <= 0 || h <= 0) {
        if (img) stbi_image_free(img);
        return;
    }
    for (int dy = 0; dy < YT_THUMB_H; dy++) {
        float sy = ((float)dy + 0.5f) * (float)h / (float)YT_THUMB_H - 0.5f;
        int y0 = (int)floorf(sy);
        int y1 = y0 + 1;
        float fy = sy - (float)y0;
        if (y0 < 0) y0 = 0;
        if (y1 >= h) y1 = h - 1;
        for (int dx = 0; dx < YT_THUMB_W; dx++) {
            float sx = ((float)dx + 0.5f) * (float)w / (float)YT_THUMB_W - 0.5f;
            int x0 = (int)floorf(sx);
            int x1 = x0 + 1;
            float fx = sx - (float)x0;
            if (x0 < 0) x0 = 0;
            if (x1 >= w) x1 = w - 1;
            const unsigned char *p00 = img + ((size_t)y0 * (size_t)w + (size_t)x0) * 4;
            const unsigned char *p10 = img + ((size_t)y0 * (size_t)w + (size_t)x1) * 4;
            const unsigned char *p01 = img + ((size_t)y1 * (size_t)w + (size_t)x0) * 4;
            const unsigned char *p11 = img + ((size_t)y1 * (size_t)w + (size_t)x1) * 4;
            uint8_t *dst = g_yt_thumb_rgba + ((size_t)dy * YT_THUMB_W + (size_t)dx) * 4;
            for (int c = 0; c < 3; c++) {
                float top = p00[c] * (1.0f - fx) + p10[c] * fx;
                float bot = p01[c] * (1.0f - fx) + p11[c] * fx;
                float v = top * (1.0f - fy) + bot * fy;
                dst[c] = (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
            }
            dst[3] = 255;
        }
    }
    stbi_image_free(img);
    g_yt_thumb_ready = 1;
}

static void yt_search(Framebuffer *fb, int in_fds[MAX_EVENTS], int in_cnt, const char *query) {
    const Theme *th = &THEMES[g_theme_idx];
    if (query != g_yt_query) snprintf(g_yt_query, sizeof(g_yt_query), "%s", query);
    query = g_yt_query;
    g_yt_count = 0;
    g_yt_cursor = 0;
    g_yt_thumb_ready = 0;
    snprintf(g_yt_status, sizeof(g_yt_status), "Searching...");

    char qsafe[256];
    size_t qi = 0;
    for (const char *p = query; *p && qi + 2 < sizeof(qsafe); p++) {
        if (*p == '"' || *p == '\\') qsafe[qi++] = ' ';
        else qsafe[qi++] = *p;
    }
    qsafe[qi] = '\0';

    char body[512];
    snprintf(body, sizeof(body),
             "{\"query\":\"%s\",\"context\":{\"client\":{\"clientName\":\"WEB\",\"clientVersion\":\"2.20250213.05.00\",\"hl\":\"en\",\"gl\":\"US\",\"timeZone\":\"America/Los_Angeles\"}}}",
             qsafe);
    unlink("/tmp/yt_search.html");

    pid_t pid = fork();
    if (pid == 0) {
        setpgid(0, 0);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, STDOUT_FILENO); dup2(devnull, STDERR_FILENO); close(devnull); }
        execl("/usr/bin/curl", "curl", "-fsSL", "--max-time", "12",
              "-X", "POST", "-H", "Content-Type: application/json",
              "-H", "Accept-Language: en-US,en;q=0.9",
              "-d", body, "-o", "/tmp/yt_search.html",
              "https://www.youtube.com/youtubei/v1/search?prettyPrint=false", (char *)NULL);
        _exit(127);
    }
    if (pid < 0) { snprintf(g_yt_status, sizeof(g_yt_status), "Search failed"); return; }

    int spin = 0;
    int cancelled = 0;
    int st = 0;
    while (1) {
        pid_t w = waitpid(pid, &st, WNOHANG);
        if (w == pid) break;
        UiButton b = poll_button(in_fds, in_cnt);
        if (b == UI_B || b == UI_HOME) {
            cancelled = 1;
            kill(-pid, SIGTERM);
            usleep(40000);
            kill(-pid, SIGKILL);
            waitpid(pid, NULL, 0);
            break;
        }
        if (fb && (spin % 4) == 0) {
            int mx = 120, my = 166, mw = fb->width - 240, mh = 148;
            fb_fill_rrect(fb, mx, my, mw, mh, 12, th->card);
            fb_draw_rrect(fb, mx, my, mw, mh, 12, th->accent);
            fb_blit_rgba(fb, mx + 20, my + 22, YT_LOGO_28_W, YT_LOGO_28_H, YT_LOGO_28_RGBA);
            fb_draw_hd_text(fb, &FONT_MD, mx + 58, my + 22, mw - 78, "Searching YouTube", th->text);
            draw_thinking_dots(fb, mx + 20, my + 66, spin / 4, th->accent, th->border);
            fb_draw_hd_text(fb, &FONT_SM, mx + 44, my + 64, mw - 64, query, th->accent2);
            fb_draw_hd_text(fb, &FONT_XS, mx + 20, my + 110, mw - 40, "Loading results...   (B: Cancel)", th->dim);
            fb_present(fb);
        }
        spin++;
        usleep(25000);
    }

    if (cancelled) {
        snprintf(g_yt_status, sizeof(g_yt_status), "Search cancelled");
        return;
    }

    FILE *fp = fopen("/tmp/yt_search.html", "rb");
    if (!fp) { snprintf(g_yt_status, sizeof(g_yt_status), "Offline or no response"); return; }

    size_t cap = 3 * 1024 * 1024;
    char *html = malloc(cap);
    if (!html) { fclose(fp); return; }
    size_t len = fread(html, 1, cap - 1, fp);
    html[len] = '\0';
    fclose(fp);

    if (len < 1000) {
        snprintf(g_yt_status, sizeof(g_yt_status), "Offline or no response (open System -> Wi-Fi)");
        free(html);
        return;
    }

    const char *cur = html;
    while (g_yt_count < MAX_YT) {
        const char *vr = strstr(cur, "\"videoRenderer\":{");
        if (!vr) break;
        cur = vr + 17;
        YtVideo *v = &g_yt[g_yt_count];
        memset(v, 0, sizeof(*v));
        if (!extract_json_field(cur, "\"videoId\":\"", v->id, sizeof(v->id))) continue;
        int dup = 0;
        for (int j = 0; j < g_yt_count; j++) if (strcmp(g_yt[j].id, v->id) == 0) dup = 1;
        if (dup) continue;
        if (!extract_json_field(cur, "\"title\":{\"runs\":[{\"text\":\"", v->title, sizeof(v->title))) continue;
        if (!extract_json_field(cur, "\"ownerText\":{\"runs\":[{\"text\":\"", v->channel, sizeof(v->channel))) {
            snprintf(v->channel, sizeof(v->channel), "YouTube");
        }
        if (!extract_json_field(cur, "\"lengthText\":{", v->duration, sizeof(v->duration))) {
            snprintf(v->duration, sizeof(v->duration), "LIVE");
        } else {
            const char *lt = strstr(cur, "\"lengthText\":");
            if (lt && lt - cur < 4000) extract_json_field(lt, "\"simpleText\":\"", v->duration, sizeof(v->duration));
        }
        const char *vt = strstr(cur, "\"shortViewCountText\":");
        if (vt && vt - cur < 4500) extract_json_field(vt, "\"simpleText\":\"", v->views, sizeof(v->views));
        if (v->views[0] == '\0') snprintf(v->views, sizeof(v->views), "Video");
        g_yt_count++;
    }
    free(html);
    if (g_yt_count > 0) {
        g_yt_autoloaded = 1;
        snprintf(g_yt_status, sizeof(g_yt_status), "%d videos", g_yt_count);
        yt_load_thumb(g_yt[0].id);
    } else {
        g_yt_thumb_ready = 0;
        snprintf(g_yt_status, sizeof(g_yt_status), "No videos parsed for '%s'", query);
    }
}

static int extract_url_after(const char *pos, char *dst, size_t dst_sz) {
    const char *u = strstr(pos, "\"url\":\"");
    if (!u || (u - pos) > 512) return 0;
    u += 7;
    size_t i = 0;
    while (*u && *u != '"' && i + 1 < dst_sz) {
        if (*u == '\\' && u[1] == 'u' && u[2] == '0' && u[3] == '0' && u[4] == '2' && u[5] == '6') {
            dst[i++] = '&';
            u += 6;
        } else if (*u == '\\' && u[1] == '/') {
            dst[i++] = '/';
            u += 2;
        } else if (*u == '\\' && u[1]) {
            u++;
            dst[i++] = *u++;
        } else {
            dst[i++] = *u++;
        }
    }
    dst[i] = '\0';
    return (i > 16 && strncmp(dst, "https://", 8) == 0);
}

static void set_system_vol(int vol) {
    if (vol < 0) vol = 0;
    if (vol > 15) vol = 15;
    g_audio_vol = vol;
    FILE *vf = fopen("/tmp/rp2_vol", "w");
    if (vf) { fprintf(vf, "%d\n", vol); fclose(vf); }
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "/usr/bin/rp2-audio vol %d >/dev/null 2>&1 &", vol);
    (void)system(cmd);
}

static int yt_resolve_stream_urls(const char *video_id, char *vid_url, size_t vid_sz, char *aud_url, size_t aud_sz) {
    vid_url[0] = '\0';
    aud_url[0] = '\0';
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "/usr/bin/curl -fsSL --max-time 12 -X POST -H 'Content-Type: application/json' "
             "-A 'com.google.ios.youtube/20.10.4 (iPhone16,2; U; CPU iOS 18_3_2 like Mac OS X;)' "
             "-d '{\"videoId\":\"%s\",\"context\":{\"client\":{\"clientName\":\"IOS\",\"clientVersion\":\"20.10.4\","
             "\"deviceMake\":\"Apple\",\"deviceModel\":\"iPhone16,2\",\"osName\":\"iPhone\",\"osVersion\":\"18.3.2.22D82\","
             "\"hl\":\"en\",\"gl\":\"US\"}},\"contentCheckOk\":true,\"racyCheckOk\":true}' "
             "'https://www.youtube.com/youtubei/v1/player?prettyPrint=false' 2>/dev/null",
             video_id);
    FILE *fp = popen(cmd, "r");
    if (!fp) return 0;

    size_t cap = 1024 * 1024;
    char *json = malloc(cap);
    if (!json) { pclose(fp); return 0; }
    size_t len = 0;
    while (len + 4096 < cap) {
        size_t n = fread(json + len, 1, 4096, fp);
        if (n == 0) break;
        len += n;
    }
    json[len] = '\0';
    pclose(fp);

    if (len < 200) { free(json); return 0; }

    static const char *PREF_ITAGS[] = {
        "\"itag\":18,",
        "\"itag\":134,",
        "\"itag\":133,",
        "\"itag\":135,",
        "\"itag\":160,"
    };
    int found = 0;
    int is_muxed = 0;
    for (size_t k = 0; k < sizeof(PREF_ITAGS) / sizeof(PREF_ITAGS[0]) && !found; k++) {
        const char *p = strstr(json, PREF_ITAGS[k]);
        if (p && extract_url_after(p, vid_url, vid_sz)) {
            found = 1;
            if (k == 0) is_muxed = 1;
        }
    }
    if (!found) {
        const char *p = json;
        while ((p = strstr(p, "\"url\":\"https://")) != NULL) {
            if (extract_url_after(p, vid_url, vid_sz)) { found = 1; break; }
            p += 15;
        }
    }
    if (found && !is_muxed) {
        static const char *AUD_ITAGS[] = { "\"itag\":140,", "\"itag\":139," };
        for (size_t k = 0; k < 2; k++) {
            const char *p = strstr(json, AUD_ITAGS[k]);
            if (p && extract_url_after(p, aud_url, aud_sz)) break;
        }
    }
    free(json);
    return found;
}

static int yt_play_video(Framebuffer *fb, int in_fds[MAX_EVENTS], int in_cnt, const YtVideo *v) {
    const Theme *th = &THEMES[g_theme_idx];
    uint8_t black[3] = { 8, 10, 14 };
    uint8_t hud_bg[3] = { 14, 17, 24 };
    uint8_t white[3] = { 240, 244, 252 };

    fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, black);
    fb_draw_hd_text(fb, &FONT_MD, 32, 180, fb->width - 64, v->title, white);
    fb_draw_hd_text(fb, &FONT_SM, 32, 214, fb->width - 64, v->channel, th->accent2);
    fb_draw_hd_text(fb, &FONT_SM, 56, 254, fb->width - 88, "Resolving YouTube stream...", th->dim);
    draw_thinking_dots(fb, 32, 256, 0, th->accent, th->border);
    fb_draw_hd_text(fb, &FONT_XS, 32, fb->height - 32, fb->width - 64, "B: Cancel   |   L2 / R2: Prev / Next Video", th->dim);
    fb_present(fb);

    char vid_url[4096];
    char aud_url[4096];
    if (!yt_resolve_stream_urls(v->id, vid_url, sizeof(vid_url), aud_url, sizeof(aud_url))) {
        fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, black);
        fb_draw_hd_text(fb, &FONT_MD, 32, 190, fb->width - 64, "Could not resolve stream", th->warn);
        fb_draw_hd_text(fb, &FONT_SM, 32, 224, fb->width - 64, v->title, white);
        fb_draw_hd_text(fb, &FONT_XS, 32, 260, fb->width - 64, "Press B to go back or L2 / R2 for Prev / Next video.", th->dim);
        fb_present(fb);
        for (int wait = 0; wait < 120; wait++) {
            UiButton b = poll_button(in_fds, in_cnt);
            if (b == UI_B || b == UI_HOME) return 0;
            if (b == UI_L2) return -1;
            if (b == UI_R2) return 1;
            usleep(25000);
        }
        return 0;
    }

    pid_t fpid = fork();
    if (fpid == 0) {
        setpgid(0, 0);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, STDOUT_FILENO); dup2(devnull, STDERR_FILENO); close(devnull); }
        execl("/usr/bin/rp2-yt-play", "rp2-yt-play", "fetch", vid_url, aud_url, (char *)NULL);
        _exit(127);
    }
    if (fpid < 0) return 0;

    int fspin = 0;
    int fst = 0;
    while (1) {
        pid_t w = waitpid(fpid, &fst, WNOHANG);
        if (w == fpid) break;
        UiButton b = poll_button_nowait(in_fds, in_cnt);
        if (b == UI_B || b == UI_HOME || b == UI_SELECT) {
            kill(-fpid, SIGTERM); usleep(40000); kill(-fpid, SIGKILL); waitpid(fpid, NULL, 0);
            return 0;
        }
        if (b == UI_L2 || b == UI_R2) {
            kill(-fpid, SIGTERM); usleep(40000); kill(-fpid, SIGKILL); waitpid(fpid, NULL, 0);
            return (b == UI_L2) ? -1 : 1;
        }
        if ((fspin % 4) == 0) {
            fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, black);
            fb_draw_hd_text(fb, &FONT_MD, 32, 180, fb->width - 64, v->title, white);
            fb_draw_hd_text(fb, &FONT_SM, 32, 214, fb->width - 64, v->channel, th->accent2);
            fb_draw_hd_text(fb, &FONT_SM, 56, 254, fb->width - 88, "Buffering video & audio...", th->accent2);
            draw_thinking_dots(fb, 32, 256, fspin / 4, th->accent, th->border);
            fb_draw_hd_text(fb, &FONT_XS, 32, fb->height - 32, fb->width - 64, "B: Cancel   |   L2 / R2: Prev / Next Video", th->dim);
            fb_present(fb);
        }
        fspin++;
        usleep(25000);
    }

    const size_t frame_bytes = (size_t)fb->width * (size_t)fb->height * 4;
    uint8_t *frame_buf = malloc(frame_bytes);
    if (!frame_buf) return 0;

    int seek_sec = 0;
    int action = 0;
    int playing_video = 1;

    while (playing_video) {
        int pipefd[2];
        if (pipe(pipefd) != 0) break;

        char seek_str[16];
        snprintf(seek_str, sizeof(seek_str), "%d", seek_sec);

        pid_t pid = fork();
        if (pid == 0) {
            setpgid(0, 0);
            close(pipefd[0]);
            dup2(pipefd[1], STDOUT_FILENO);
            close(pipefd[1]);
            int devnull = open("/dev/null", O_WRONLY);
            if (devnull >= 0) { dup2(devnull, STDERR_FILENO); close(devnull); }
            execl("/usr/bin/rp2-yt-play", "rp2-yt-play", "play", seek_str, (char *)NULL);
            _exit(127);
        }
        close(pipefd[1]);
        if (pid < 0) { close(pipefd[0]); break; }

        int flags = fcntl(pipefd[0], F_GETFL, 0);
        fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);

        size_t got = 0;
        int frames = 0;
        int show_hud = 72;
        int do_seek = 0;
        int running = 1;
        struct timespec last_ft;
        clock_gettime(CLOCK_MONOTONIC, &last_ft);

        while (running) {
            UiButton b = poll_button_nowait(in_fds, in_cnt);
            if (b == UI_B || b == UI_HOME || b == UI_SELECT) { action = 0; running = 0; playing_video = 0; break; }
            if (b == UI_L2) { action = -1; running = 0; playing_video = 0; break; }
            if (b == UI_R2) { action = 1; running = 0; playing_video = 0; break; }
            if (b == UI_L1 || b == UI_LEFT) {
                int cur = seek_sec + frames / 24;
                seek_sec = (cur > 10) ? (cur - 10) : 0;
                do_seek = 1;
                running = 0;
                break;
            }
            if (b == UI_R1 || b == UI_RIGHT) {
                seek_sec = seek_sec + frames / 24 + 10;
                do_seek = 1;
                running = 0;
                break;
            }
            if (b == UI_VOL_UP) { set_system_vol(g_audio_vol + 2); show_hud = 60; }
            if (b == UI_VOL_DOWN) { set_system_vol(g_audio_vol - 2); show_hud = 60; }
            if (b == UI_A || b == UI_X) show_hud = (show_hud > 0) ? 0 : 72;

            for (int tries = 0; tries < 64; tries++) {
                ssize_t n = read(pipefd[0], frame_buf + got, frame_bytes - got);
                if (n > 0) {
                    got += (size_t)n;
                    if (got >= frame_bytes) break;
                } else if (n == 0) {
                    running = 0;
                    playing_video = 0;
                    break;
                } else {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                    running = 0;
                    playing_video = 0;
                    break;
                }
            }

            if (got >= frame_bytes) {
                got = 0;
                frames++;
                if (fb->bpp == 32 && fb->mem) {
                    if (fb->ro == 0 && fb->go == 8 && fb->bo == 16) {
                        for (int y = 0; y < fb->height; y++) {
                            memcpy(fb->mem + (size_t)(y + fb->y_off) * (size_t)fb->line_len,
                                   frame_buf + (size_t)y * (size_t)fb->width * 4,
                                   (size_t)fb->width * 4);
                        }
                    } else {
                        for (int y = 0; y < fb->height; y++) {
                            uint32_t *dst = (uint32_t *)(fb->mem + (size_t)(y + fb->y_off) * (size_t)fb->line_len);
                            const uint8_t *src = frame_buf + (size_t)y * (size_t)fb->width * 4;
                            for (int x = 0; x < fb->width; x++) {
                                uint32_t r = src[x * 4 + 0];
                                uint32_t g = src[x * 4 + 1];
                                uint32_t bl = src[x * 4 + 2];
                                dst[x] = (r << fb->ro) | (g << fb->go) | (bl << fb->bo) | (0xFFu << fb->ao);
                            }
                        }
                    }
                }
                if (show_hud > 0) {
                    show_hud--;
                    int cur_s = seek_sec + frames / 24;
                    char hud_l[96];
                    snprintf(hud_l, sizeof(hud_l), "%02d:%02d  Vol %d  |  %s", cur_s / 60, cur_s % 60, g_audio_vol, v->title);
                    fb_fill_rect_rgb(fb, 0, fb->height - 34, fb->width, 34, hud_bg);
                    fb_draw_hd_text(fb, &FONT_SM, 12, fb->height - 26, fb->width - 270, hud_l, white);
                    fb_draw_hd_text(fb, &FONT_XS, fb->width - 252, fb->height - 23, 242, "L1/R1: Seek  L2/R2: Video  B: Stop", th->accent2);
                }
                fb_present(fb);
                while (running) {
                    UiButton pb = poll_button_nowait(in_fds, in_cnt);
                    if (pb == UI_B || pb == UI_HOME || pb == UI_SELECT) { action = 0; running = 0; playing_video = 0; break; }
                    if (pb == UI_L2) { action = -1; running = 0; playing_video = 0; break; }
                    if (pb == UI_R2) { action = 1; running = 0; playing_video = 0; break; }
                    if (pb == UI_L1 || pb == UI_LEFT) {
                        int cur = seek_sec + frames / 24;
                        seek_sec = (cur > 10) ? (cur - 10) : 0;
                        do_seek = 1;
                        running = 0;
                        break;
                    }
                    if (pb == UI_R1 || pb == UI_RIGHT) {
                        seek_sec = seek_sec + frames / 24 + 10;
                        do_seek = 1;
                        running = 0;
                        break;
                    }
                    if (pb == UI_VOL_UP) { set_system_vol(g_audio_vol + 2); show_hud = 60; }
                    if (pb == UI_VOL_DOWN) { set_system_vol(g_audio_vol - 2); show_hud = 60; }
                    if (pb == UI_A || pb == UI_X) show_hud = (show_hud > 0) ? 0 : 72;
                    struct timespec now_ft;
                    clock_gettime(CLOCK_MONOTONIC, &now_ft);
                    long el_us = (now_ft.tv_sec - last_ft.tv_sec) * 1000000L + (now_ft.tv_nsec - last_ft.tv_nsec) / 1000L;
                    if (el_us >= 41000L) break;
                    usleep(4000);
                }
                clock_gettime(CLOCK_MONOTONIC, &last_ft);
            } else {
                usleep(1000);
            }
        }

        close(pipefd[0]);
        kill(-pid, SIGTERM);
        usleep(40000);
        kill(-pid, SIGKILL);
        waitpid(pid, NULL, 0);
        if (!do_seek) break;
    }

    free(frame_buf);
    return action;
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

static int net_link_state(void) {
    static time_t last_chk = 0;
    static int cached = 0;
    time_t now = time(NULL);
    if (now - last_chk < 2) return cached;
    last_chk = now;
    cached = 0;
    FILE *f = fopen("/proc/net/route", "r");
    if (!f) return 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char iface[32];
        unsigned int dest = 1, flags = 0;
        if (sscanf(line, "%31s %x %*x %x", iface, &dest, &flags) == 3) {
            if (dest == 0 && (flags & 1)) {
                if (strncmp(iface, "wlan", 4) == 0) { cached = 1; break; }
                if (strncmp(iface, "eth", 3) == 0) { cached = 2; break; }
            }
        }
    }
    fclose(f);
    return cached;
}

static void draw_footer_wifi_icon(Framebuffer *fb, int cx, int by, int online, const uint8_t col[3], const uint8_t slash_col[3]) {
    fb_fill_circle(fb, cx, by, 1, col);
    for (int r = 4; r <= 10; r += 3) {
        for (int a = -48; a <= 48; a += 6) {
            float rad = (float)a * 3.14159265f / 180.0f;
            int px = cx + (int)roundf(sinf(rad) * (float)r);
            int py = by - (int)roundf(cosf(rad) * (float)r);
            fb_blend_pixel(fb, px, py, col[0], col[1], col[2], 235);
            fb_blend_pixel(fb, px, py - 1, col[0], col[1], col[2], 140);
        }
    }
    if (!online) {
        for (int i = -6; i <= 6; i++) {
            fb_blend_pixel(fb, cx + i, by - 5 + i, slash_col[0], slash_col[1], slash_col[2], 255);
            fb_blend_pixel(fb, cx + i + 1, by - 5 + i, slash_col[0], slash_col[1], slash_col[2], 200);
        }
    }
}

static void draw_footer_vol_icon(Framebuffer *fb, int x, int cy, int vol, const uint8_t col[3], const uint8_t mute_col[3]) {
    fb_fill_rect_rgb(fb, x, cy - 2, 3, 5, col);
    for (int i = 0; i < 4; i++) {
        fb_fill_rect_rgb(fb, x + 3 + i, cy - 2 - i, 1, 5 + i * 2, col);
    }
    if (vol <= 0) {
        for (int i = 0; i < 5; i++) {
            fb_blend_pixel(fb, x + 9 + i, cy - 2 + i, mute_col[0], mute_col[1], mute_col[2], 255);
            fb_blend_pixel(fb, x + 13 - i, cy - 2 + i, mute_col[0], mute_col[1], mute_col[2], 255);
        }
    } else {
        int waves = (vol >= 10) ? 2 : 1;
        for (int w = 0; w < waves; w++) {
            int r = 3 + w * 3;
            for (int a = -45; a <= 45; a += 15) {
                float rad = (float)a * 3.14159265f / 180.0f;
                int px = x + 7 + (int)roundf(cosf(rad) * (float)r);
                int py = cy + (int)roundf(sinf(rad) * (float)r);
                fb_blend_pixel(fb, px, py, col[0], col[1], col[2], 235);
            }
        }
    }
}

static int mv_to_pct(int mv) {
    static const int mv_tbl[9]  = { 3300, 3450, 3600, 3700, 3770, 3840, 3950, 4080, 4180 };
    static const int pct_tbl[9] = {    0,    5,   15,   25,   40,   55,   75,   92,  100 };
    if (mv <= mv_tbl[0]) return 0;
    if (mv >= mv_tbl[8]) return 100;
    for (int i = 0; i < 8; i++) {
        if (mv <= mv_tbl[i + 1]) {
            int span = mv_tbl[i + 1] - mv_tbl[i];
            int pos = mv - mv_tbl[i];
            return pct_tbl[i] + (pos * (pct_tbl[i + 1] - pct_tbl[i])) / span;
        }
    }
    return 100;
}

static void read_battery_status(int *pct_out, int *charging_out) {
    *pct_out = -1;
    *charging_out = 0;
    FILE *f = fopen("/sys/class/power_supply/battery/status", "r");
    if (f) {
        char st[32] = { 0 };
        if (fgets(st, sizeof(st), f)) {
            if (strncmp(st, "Charging", 8) == 0) *charging_out = 1;
        }
        fclose(f);
    }
    f = fopen("/sys/class/power_supply/battery/batt_vol", "r");
    if (f) {
        int mv = 0;
        if (fscanf(f, "%d", &mv) == 1 && mv > 2500 && mv < 5000) {
            *pct_out = mv_to_pct(mv);
        }
        fclose(f);
    }
    if (*pct_out < 0) {
        f = fopen("/sys/class/power_supply/battery/capacity", "r");
        if (f) {
            int v = -1;
            if (fscanf(f, "%d", &v) == 1) {
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                *pct_out = v;
            }
            fclose(f);
        }
    }
}

static void draw_footer_batt_icon(Framebuffer *fb, int x, int cy, int pct, int charging,
                                  const uint8_t frame_col[3], const uint8_t fill_col[3]) {
    int y = cy - 4;
    fb_draw_rrect(fb, x, y, 16, 9, 2, frame_col);
    fb_fill_rect_rgb(fb, x + 16, y + 2, 2, 5, frame_col);
    int fill_w = (pct > 0) ? (pct * 12 + 50) / 100 : 0;
    if (pct > 0 && fill_w < 1) fill_w = 1;
    if (fill_w > 12) fill_w = 12;
    if (fill_w > 0) fb_fill_rect_rgb(fb, x + 2, y + 2, fill_w, 5, fill_col);
    if (charging) {
        fb_fill_rect_rgb(fb, x + 7, y + 2, 2, 5, frame_col);
        fb_fill_rect_rgb(fb, x + 5, y + 4, 6, 1, frame_col);
    }
}

static void draw_ide_chrome(Framebuffer *fb, RailTab active_rail,
                            const char *footer_hint, int focus_main, int show_sidebar) {
    const Theme *th = &THEMES[g_theme_idx];

    fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, th->bg);

    fb_fill_rect_rgb(fb, 0, 0, fb->width, 38, th->rail);
    fb_fill_rect_rgb(fb, 0, 37, fb->width, 1, th->border);

    fb_blit_rgba(fb, 11, 7, AGY_LOGO_24_W, AGY_LOGO_24_H, AGY_LOGO_24_RGBA);
    fb_draw_hd_text(fb, &FONT_MD, 42, 10, 140, "Antigravity", th->text);

    char badge[36];
    if (g_model_count > 0) snprintf(badge, sizeof(badge), "%s", g_models[g_selected_model].name);
    else snprintf(badge, sizeof(badge), "No model loaded");
    fb_fill_rrect(fb, 186, 7, 232, 24, 8, th->card);
    fb_draw_rrect(fb, 186, 7, 232, 24, 8, th->border);
    fb_draw_hd_text(fb, &FONT_SM, 198, 12, 208, badge, th->accent2);

    fb_fill_rrect(fb, 428, 7, 200, 24, 10, th->card);
    fb_draw_rrect(fb, 428, 7, 200, 24, 10, th->border);
    if (g_is_thinking) {
        draw_thinking_dots(fb, 437, 13, g_think_frame, th->accent, th->border);
        fb_draw_hd_text(fb, &FONT_SM, 455, 12, 54, "Think", th->accent2);
    } else {
        fb_fill_circle(fb, 443, 19, 4, th->ok);
        fb_draw_hd_text(fb, &FONT_SM, 454, 12, 56, "Online", th->ok);
    }
    fb_fill_rect_rgb(fb, 514, 11, 1, 16, th->border);
    char tps[24];
    if (g_last_tps > 0.05) snprintf(tps, sizeof(tps), "%.1f tok/s", g_last_tps);
    else snprintf(tps, sizeof(tps), "-- tok/s");
    fb_draw_hd_text(fb, &FONT_SM, 524, 12, 96, tps, g_last_tps > 0.05 ? th->ok : th->dim);

    fb_fill_rect_rgb(fb, 0, 38, 48, 420, th->rail);
    fb_fill_rect_rgb(fb, 47, 38, 1, 420, th->border);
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

    if (show_sidebar) {
        fb_fill_rect_rgb(fb, 48, 38, 158, 420, th->panel);
        fb_fill_rect_rgb(fb, 205, 38, 1, 420, focus_main ? th->border : th->accent);
        fb_draw_hd_text(fb, &FONT_SM, 60, 48, 136, RAIL_TITLES[active_rail], th->dim);
        fb_fill_rect_rgb(fb, 56, 68, 142, 1, th->border);
    }

    fb_fill_rect_rgb(fb, 0, 458, fb->width, 22, th->status_bg);
    fb_fill_rect_rgb(fb, 0, 458, fb->width, 1, th->border);
    int sy = 458 + (22 - FONT_XS.line_h) / 2 + 1;
    int bpct = -1, bchg = 0;
    read_battery_status(&bpct, &bchg);
    char bat[16];
    if (bpct >= 0) snprintf(bat, sizeof(bat), "%d%%", bpct);
    else snprintf(bat, sizeof(bat), "--%%");
    int bw = hd_text_width(&FONT_XS, bat);
    int bat_x = fb->width - bw - 12;
    const uint8_t *bcol = (bpct < 0) ? th->dim : (bpct <= 15 && !bchg ? th->warn : (bchg ? th->accent2 : th->ok));
    fb_draw_hd_text(fb, &FONT_XS, bat_x, sy, 48, bat, bcol);
    draw_footer_batt_icon(fb, bat_x - 22, 469, bpct, bchg, th->dim, bcol);
    int bat_left = bat_x - 24;
    fb_fill_rect_rgb(fb, bat_left - 8, 463, 1, 12, th->border);

    int net = net_link_state();
    const char *wlbl = (net == 1) ? "Wi-Fi" : (net == 2 ? "ETH" : "Off");
    int ww = hd_text_width(&FONT_XS, wlbl);
    int wlbl_x = bat_left - 16 - ww;
    fb_draw_hd_text(fb, &FONT_XS, wlbl_x, sy, 48, wlbl, net ? th->ok : th->dim);
    draw_footer_wifi_icon(fb, wlbl_x - 11, 474, net > 0, net ? th->ok : th->dim, th->warn);

    int wifi_left = wlbl_x - 22;
    fb_fill_rect_rgb(fb, wifi_left - 6, 463, 1, 12, th->border);
    char vlbl[16];
    int vpct = (g_audio_vol * 100) / 15;
    snprintf(vlbl, sizeof(vlbl), "%d%%", vpct);
    int vw = hd_text_width(&FONT_XS, vlbl);
    int vlbl_x = wifi_left - 14 - vw;
    fb_draw_hd_text(fb, &FONT_XS, vlbl_x, sy, 36, vlbl, g_audio_vol > 0 ? th->text : th->dim);
    draw_footer_vol_icon(fb, vlbl_x - 17, 469, g_audio_vol, g_audio_vol > 0 ? th->accent2 : th->dim, th->warn);

    int hint_max = vlbl_x - 32;
    if (hint_max > 80) fb_draw_hd_text(fb, &FONT_XS, 12, sy, hint_max, footer_hint, th->text);
}

static void draw_agent_pane(Framebuffer *fb, int cursor, int focus_main) {
    const Theme *th = &THEMES[g_theme_idx];
    (void)focus_main;

    if (!g_has_session) {
        for (int i = 0; i < NUM_PROMPTS; i++) {
            int y = 76 + i * 44;
            if (i == cursor) {
                fb_fill_rrect(fb, 56, y, 142, 36, 8, th->card_hi);
                fb_fill_rrect(fb, 56, y + 6, 3, 24, 1, th->accent);
                fb_draw_rrect(fb, 56, y, 142, 36, 8, th->border);
                fb_draw_hd_text(fb, &FONT_SM, 66, y + 11, 126, g_home_prompts[i], th->text);
            } else {
                fb_draw_hd_text(fb, &FONT_SM, 66, y + 11, 126, g_home_prompts[i], th->dim);
            }
        }

        fb_fill_rrect(fb, 56, 392, 142, 54, 10, th->card);
        fb_draw_rrect(fb, 56, 392, 142, 54, 10, th->border);
        fb_draw_hd_text(fb, &FONT_SM, 66, 402, 124, "X: Type Prompt", th->accent);
        fb_draw_hd_text(fb, &FONT_SM, 66, 421, 124, "Y: New Prompts", th->dim);

        int mx = 218, mw = fb->width - 230;
        fb_fill_rrect(fb, mx, 50, mw, 118, 10, th->card);
        fb_fill_rrect(fb, mx, 56, 3, 106, 1, th->accent);
        fb_draw_rrect(fb, mx, 50, mw, 118, 10, th->accent);
        fb_draw_hd_text(fb, &FONT_SM, mx + 14, 58, 180, "SELECTED PROMPT", th->accent);
        fb_draw_hd_wrapped(fb, &FONT_MD, mx + 14, 80, mw - 28, 162, g_home_prompts[cursor], th->text, 0);

        fb_fill_rrect(fb, mx, 180, mw, 266, 10, th->panel);
        fb_draw_rrect(fb, mx, 180, mw, 266, 10, th->border);
        fb_blit_rgba(fb, mx + (mw - AGY_LOGO_44_W) / 2, 214, AGY_LOGO_44_W, AGY_LOGO_44_H, AGY_LOGO_44_RGBA);
        const char *h1 = "Start an Offline Agent Session";
        int w1 = hd_text_width(&FONT_MD, h1);
        fb_draw_hd_text(fb, &FONT_MD, mx + (mw - w1) / 2, 278, mw - 24, h1, th->text);
        const char *h2 = "Press A to run the selected prompt";
        int w2 = hd_text_width(&FONT_SM, h2);
        fb_draw_hd_text(fb, &FONT_SM, mx + (mw - w2) / 2, 310, mw - 24, h2, th->dim);
        const char *h3 = "Press X to type   |   Y to refresh 5 prompts";
        int w3 = hd_text_width(&FONT_SM, h3);
        fb_draw_hd_text(fb, &FONT_SM, mx + (mw - w3) / 2, 334, mw - 24, h3, th->accent2);
        return;
    }

    int mx = 58, mw = fb->width - 70;
    fb_fill_rrect(fb, mx, 48, mw, 346, 10, th->card);
    fb_fill_rrect(fb, mx, 54, 3, 334, 1, g_is_thinking ? th->accent : th->ok);
    fb_draw_rrect(fb, mx, 48, mw, 346, 10, th->border);
    if (g_is_thinking) {
        draw_thinking_dots(fb, mx + 14, 56, g_think_frame, th->accent, th->border);
        char thdr[64];
        snprintf(thdr, sizeof(thdr), "Thinking  %.1fs", g_think_elapsed);
        fb_draw_hd_text(fb, &FONT_SM, mx + 32, 56, 260, thdr, th->accent2);
    } else {
        fb_draw_hd_text(fb, &FONT_SM, mx + 14, 56, 220, "ANTIGRAVITY SESSION", th->ok);
        fb_draw_hd_text(fb, &FONT_XS, mx + mw - 148, 58, 140, "Y: New Session", th->dim);
    }
    fb_fill_rect_rgb(fb, mx + 12, 74, mw - 24, 1, th->border);
    fb_draw_hd_wrapped(fb, &FONT_MD, mx + 14, 80, mw - 28, 388, g_chat_output, th->text, g_chat_scroll);

    fb_draw_hd_text(fb, &FONT_XS, mx + 2, 400, mw, "Left/Right: Select   |   A: Send / Type   |   Up/Down: Scroll   |   Y: New Session", th->dim);
    int gap = 6;
    int cw = (mw - gap * 3) / 4;
    for (int i = 0; i < 4; i++) {
        int cx = mx + i * (cw + gap);
        int sel = (i == g_followup_idx);
        const char *label = (i < 3) ? g_followups[i] : "Type...";
        fb_fill_rrect(fb, cx, 416, cw, 32, 8, sel ? th->card_hi : th->panel);
        fb_draw_rrect(fb, cx, 416, cw, 32, 8, sel ? th->accent : th->border);
        fb_draw_hd_text(fb, &FONT_XS, cx + 8, 426, cw - 14, label, sel ? (i == 3 ? th->accent2 : th->text) : th->dim);
    }
}

static void run_llm_prompt(Framebuffer *fb, const char *prompt, int cursor, int in_fds[MAX_EVENTS], int in_cnt, int is_followup) {
    if (g_model_count == 0) {
        snprintf(g_chat_output, sizeof(g_chat_output), "No models found in /mnt/internal/models or /mnt/sd/rp2os/models.");
        return;
    }

    int use_daemon = g_models[g_selected_model].is_rp2m && access(RP2LLM_BIN, X_OK) == 0;
    pid_t oneshot_pid = -1;
    int read_fd = -1;
    int wait_ready = 0;

    if (use_daemon) {
        int st = ensure_llm_daemon(g_selected_model);
        if (st < 0) return;
        wait_ready = (st == 1);
        read_fd = g_daemon_out;
    } else {
        stop_llm_daemon();
        char full_prompt[1024];
        if (is_followup && g_prev_context[0] != '\0') {
            snprintf(full_prompt, sizeof(full_prompt), "Context: %s\nFollow-up: %s", g_prev_context, prompt);
        } else {
            snprintf(full_prompt, sizeof(full_prompt), "%s", prompt);
        }
        int pfd[2];
        if (pipe(pfd) < 0) return;
        oneshot_pid = fork();
        if (oneshot_pid < 0) { close(pfd[0]); close(pfd[1]); return; }
        if (oneshot_pid == 0) {
            close(pfd[0]);
            dup2(pfd[1], STDOUT_FILENO);
            int dn = open("/dev/null", O_WRONLY);
            if (dn >= 0) { dup2(dn, STDERR_FILENO); close(dn); }
            close(pfd[1]);
            execl(LLAMA_BIN, LLAMA_BIN,
                  "-m", g_models[g_selected_model].path,
                  "-t", "4", "-c", "512", "-n", "128",
                  "--temp", "0.6", "--no-display-prompt", "--single-turn",
                  "-p", full_prompt, (char *)NULL);
            _exit(127);
        }
        close(pfd[1]);
        fcntl(pfd[0], F_SETFL, O_NONBLOCK);
        read_fd = pfd[0];
    }

    snprintf(g_last_prompt, sizeof(g_last_prompt), "%s", prompt);
    g_is_thinking = 1;
    g_think_frame = 0;
    g_think_elapsed = 0.0;

    size_t base_pos = 0;
    if (is_followup && g_has_session) {
        size_t cur_len = strlen(g_chat_output);
        if (cur_len > sizeof(g_chat_output) - 1024) {
            cur_len = 0;
            g_chat_output[0] = '\0';
        }
        base_pos = cur_len + (size_t)snprintf(g_chat_output + cur_len, sizeof(g_chat_output) - cur_len,
                                              "\n\n> %s\n", prompt);
    } else {
        base_pos = (size_t)snprintf(g_chat_output, sizeof(g_chat_output), "> %s\n", prompt);
        g_has_session = 1;
    }
    snprintf(g_chat_output + base_pos, sizeof(g_chat_output) - base_pos,
             wait_ready ? "Loading %s..." : "Thinking...", g_models[g_selected_model].name);
    g_chat_scroll = max_chat_scroll(fb);

    int sent_prompt = !use_daemon;
    int sent_reset = !use_daemon || is_followup;

    struct timeval t0, t1;
    gettimeofday(&t0, NULL);
    size_t pos = base_pos;
    int got_first = 0;
    int chars_rx = 0;
    int stopped = 0;

    while (1) {
        if (use_daemon && !wait_ready && !sent_reset) {
            (void)write(g_daemon_in, "/reset\n", 7);
            sent_reset = 1;
            wait_ready = 1;
        }
        if (use_daemon && !wait_ready && sent_reset && !sent_prompt) {
            char line[512];
            size_t li = 0;
            for (const char *p = prompt; *p && li + 2 < sizeof(line); p++) {
                line[li++] = (*p == '\n' || *p == '\r') ? ' ' : *p;
            }
            line[li++] = '\n';
            (void)write(g_daemon_in, line, li);
            sent_prompt = 1;
            gettimeofday(&t0, NULL);
        }

        gettimeofday(&t1, NULL);
        g_think_elapsed = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_usec - t0.tv_usec) * 1e-6;
        g_think_frame++;
        g_chat_scroll = max_chat_scroll(fb);
        draw_ide_chrome(fb, RAIL_AI, "B: Stop   |   Streaming response...", 1, 0);
        draw_agent_pane(fb, cursor, 1);
        fb_present(fb);

        UiButton b = poll_retroid_gpio();
        if (b == UI_B || b == UI_HOME) {
            stopped = 1;
            break;
        }

        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(read_fd, &rfds);
        int maxfd = read_fd;
        for (int i = 0; i < in_cnt; i++) {
            FD_SET(in_fds[i], &rfds);
            if (in_fds[i] > maxfd) maxfd = in_fds[i];
        }
        struct timeval tv = { 0, 80000 };
        int sel = select(maxfd + 1, &rfds, NULL, NULL, &tv);
        if (sel > 0) {
            for (int i = 0; i < in_cnt; i++) {
                if (!FD_ISSET(in_fds[i], &rfds)) continue;
                struct input_event ev;
                while (read(in_fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                    if (ev.type == EV_KEY && ev.value == 1 &&
                        (ev.code == KEY_X || ev.code == KEY_ESC || ev.code == BTN_EAST || ev.code == KEY_H)) {
                        stopped = 1;
                    }
                }
            }
            if (stopped) break;
            if (FD_ISSET(read_fd, &rfds)) {
                char buf[128];
                ssize_t n = read(read_fd, buf, sizeof(buf));
                if (n <= 0) {
                    if (use_daemon) stop_llm_daemon();
                    break;
                }
                int turn_done = 0;
                for (ssize_t k = 0; k < n; k++) {
                    if (buf[k] == 4) {
                        if (wait_ready) {
                            wait_ready = 0;
                        } else {
                            turn_done = 1;
                        }
                        continue;
                    }
                    if (!sent_prompt) continue;
                    if (!got_first) {
                        got_first = 1;
                        pos = base_pos;
                        g_chat_output[pos] = '\0';
                    }
                    if (pos + 1 < sizeof(g_chat_output) - 1) {
                        g_chat_output[pos++] = buf[k];
                        g_chat_output[pos] = '\0';
                        chars_rx++;
                    }
                }
                if (g_think_elapsed > 0.2 && chars_rx > 0) g_last_tps = ((double)chars_rx / 4.0) / g_think_elapsed;
                if (turn_done) break;
            }
        }
    }

    if (stopped) {
        if (use_daemon) stop_llm_daemon();
        else if (oneshot_pid > 0) kill(oneshot_pid, SIGTERM);
    }
    if (!use_daemon) {
        close(read_fd);
        if (oneshot_pid > 0) waitpid(oneshot_pid, NULL, 0);
    }

    g_is_thinking = 0;
    if (!got_first) {
        snprintf(g_chat_output + base_pos, sizeof(g_chat_output) - base_pos, "(Stopped or empty response)");
    } else {
        snprintf(g_prev_context, sizeof(g_prev_context), "%.120s -> %.240s", prompt, g_chat_output + base_pos);
        update_followups();
    }
    g_chat_scroll = max_chat_scroll(fb);
}

static void play_boot_splash(Framebuffer *fb) {
    const Theme *th = &THEMES[g_theme_idx];
    const int bar_w = 180;
    const int bx = (fb->width - bar_w) / 2;
    const int by = 326;

    for (int f = 0; f <= 24; f++) {
        fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, th->bg);
        fb_blit_rgba(fb, (fb->width - AGY_LOGO_44_W) / 2, 198, AGY_LOGO_44_W, AGY_LOGO_44_H, AGY_LOGO_44_RGBA);
        draw_thinking_dots(fb, (fb->width - 12) / 2, 276, f / 2, th->accent, th->border);
        fb_fill_rrect(fb, bx, by, bar_w, 6, 3, th->card);
        int fill = (bar_w * f) / 24;
        if (fill < 8) fill = 8;
        fb_fill_rrect(fb, bx, by, fill, 6, 3, th->accent);
        fb_present(fb);
        usleep(35000);
    }
}

int main(void) {
    srand((unsigned int)time(NULL) ^ (unsigned int)getpid());
    Framebuffer fb;
    fb_init(&fb);
    write_sysfs("/sys/class/leds/lcd-backlight/brightness", "180");
    play_boot_splash(&fb);
    open_retroid_input();
    int in_fds[MAX_EVENTS];
    int in_cnt = open_input_devices(in_fds);

    scan_models();
    scan_files();
    start_prompt_gen();
    gol_clear();
    gol_spawn_gun(2, 2);

    RailTab rail = RAIL_AI;
    SubView sub = SUB_NONE;
    int cursor = 0;
    int focus_main = 0;
    int sys_cursor = 0;
    int tick = 0;
    int need_redraw = 1;
    double last_draw = 0.0;

    while (1) {
        const Theme *th = &THEMES[g_theme_idx];
        double now = mono_now();
        if (g_pgen_fd >= 0) {
            poll_prompt_gen();
            g_think_frame++;
            need_redraw = 1;
        }
        if (sub == SUB_INPUT_TEST || sub == SUB_BT || (sub == SUB_GOL && g_gol_running)) need_redraw = 1;
        if (now - last_draw >= 5.0) need_redraw = 1;

        if (need_redraw) {
        if ((tick++ % 5) == 0) sample_load();

        if (sub == SUB_AI_OSK) {
            draw_ide_chrome(&fb, RAIL_AI, "Arrows: Move   A: Insert/Word   B: Del   X: Space   Start: Send", 1, 0);
            int mx = 58, mw = fb.width - 70;
            fb_fill_rrect(&fb, mx, 50, mw, 74, 10, th->card);
            fb_draw_rrect(&fb, mx, 50, mw, 74, 10, th->accent);
            char pdisp[144];
            snprintf(pdisp, sizeof(pdisp), "> %s_", g_custom_prompt);
            fb_draw_hd_wrapped(&fb, &FONT_MD, mx + 14, 62, mw - 28, 118, pdisp, th->text, 0);

            const char *sugs[3];
            get_osk_suggestions(g_custom_prompt, sugs);
            int sgap = 8;
            int sw = (mw - sgap * 2) / 3;
            for (int i = 0; i < 3; i++) {
                int sx = mx + i * (sw + sgap);
                int sel = (g_osk_r == -1 && g_osk_sug_idx == i);
                fb_fill_rrect(&fb, sx, 134, sw, 34, 8, sel ? th->accent : th->card);
                fb_draw_rrect(&fb, sx, 134, sw, 34, 8, sel ? th->accent : th->border);
                int tw = hd_text_width(&FONT_SM, sugs[i]);
                fb_draw_hd_text(&fb, &FONT_SM, sx + (sw - tw) / 2, 144, sw - 12, sugs[i], sel ? th->bg : th->accent2);
            }

            int kw = 56, kh = 64, ox = mx + 6, oy = 180;
            for (int r = 0; r < 4; r++) {
                for (int c = 0; c < 10; c++) {
                    int kx = ox + c * kw;
                    int ky = oy + r * kh;
                    char s[2] = { OSK_ROWS[r][c], '\0' };
                    int tw = hd_text_width(&FONT_MD, s);
                    if (r == g_osk_r && c == g_osk_c) {
                        fb_fill_rrect(&fb, kx, ky, kw - 6, kh - 8, 8, th->accent);
                        fb_draw_hd_text(&fb, &FONT_MD, kx + (kw - 6 - tw) / 2, ky + 19, kw, s, th->bg);
                    } else {
                        fb_fill_rrect(&fb, kx, ky, kw - 6, kh - 8, 8, th->card);
                        fb_draw_rrect(&fb, kx, ky, kw - 6, kh - 8, 8, th->border);
                        fb_draw_hd_text(&fb, &FONT_MD, kx + (kw - 6 - tw) / 2, ky + 19, kw, s, th->text);
                    }
                }
            }
        } else if (sub == SUB_GOL) {
            draw_ide_chrome(&fb, RAIL_APPS, "Start: Play/Pause   A: Cell   R1: Gun   HOME: Exit", 1, 0);
            int cell = 11, ox = 98, oy = 84;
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
            draw_ide_chrome(&fb, RAIL_APPS, "Press any button to test   |   Home: Exit", 1, 0);
            int mx = 68, mw = fb.width - 88;
            fb_fill_rrect(&fb, mx, 84, mw, 166, 12, th->card);
            fb_draw_rrect(&fb, mx, 84, mw, 166, 12, th->accent);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 22, 98, 240, "LAST HARDWARE EVENT", th->dim);
            char buf[64];
            snprintf(buf, sizeof(buf), "Button:  %s", g_last_btn_name);
            fb_draw_hd_text(&fb, &FONT_LG, mx + 22, 128, mw - 44, buf, th->accent);
            snprintf(buf, sizeof(buf), "GPIO / Code:  %u", g_last_raw_code);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 22, 172, mw - 44, buf, th->text);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 22, 212, mw - 44, "Press HOME to exit Input Tester", th->ok);

            fb_fill_rrect(&fb, mx, 266, mw, 174, 12, th->panel);
            fb_draw_rrect(&fb, mx, 266, mw, 174, 12, th->border);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 22, 282, 240, "SUPPORTED INPUTS", th->dim);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 22, 312, mw - 44, "D-Pad, Left Analog, Right Slider", th->text);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 22, 344, mw - 44, "A  B  X  Y   |   L1  R1  L2  R2", th->text);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 22, 376, mw - 44, "START  SELECT  VOL+  VOL-  POWER", th->text);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 22, 412, mw - 44, "Native /dev/retroid_input + mtk-kpd", th->dim);
        } else if (sub == SUB_WIFI) {
            draw_ide_chrome(&fb, RAIL_SYS, "Up/Down: Network   A: Connect   Y: Rescan   HOME: Exit", 1, 0);
            int mx = 60, mw = fb.width - 72;
            fb_fill_rrect(&fb, mx, 50, mw, 52, 10, th->card);
            fb_draw_rrect(&fb, mx, 50, mw, 52, 10, strncmp(g_wifi_status, "ONLINE", 6) == 0 ? th->ok : th->border);
            fb_draw_hd_text(&fb, &FONT_XS, mx + 14, 57, 160, "NETWORK STATUS", th->dim);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 14, 73, mw - 28, g_wifi_status,
                            strncmp(g_wifi_status, "ONLINE", 6) == 0 ? th->ok : th->warn);

            fb_fill_rrect(&fb, mx, 112, mw, 336, 10, th->panel);
            fb_draw_rrect(&fb, mx, 112, mw, 336, 10, th->border);
            fb_draw_hd_text(&fb, &FONT_XS, mx + 14, 122, 300, "AVAILABLE NETWORKS  (Y: Rescan  |  A: Connect)", th->dim);
            if (g_ssid_count == 0) {
                fb_draw_hd_text(&fb, &FONT_MD, mx + 14, 158, mw - 28, "No Wi-Fi networks found. Press Y to scan.", th->dim);
            } else {
                for (int i = 0; i < g_ssid_count && i < 7; i++) {
                    int y = 144 + i * 42;
                    int sel = (i == g_ssid_cursor);
                    fb_fill_rrect(&fb, mx + 12, y, mw - 24, 34, 8, sel ? th->card_hi : th->card);
                    fb_draw_rrect(&fb, mx + 12, y, mw - 24, 34, 8, sel ? th->accent : th->border);
                    fb_draw_hd_text(&fb, &FONT_SM, mx + 24, y + 10, mw - 50, g_ssids[i], sel ? th->text : th->dim);
                }
            }
        } else if (sub == SUB_BT) {
            bt_refresh_state();
            draw_ide_chrome(&fb, RAIL_SYS, "U/D: Select   A: Connect   Y: Scan   X: Disconnect   HOME: Back", 1, 0);
            int mx = 58, mw = fb.width - 70;
            fb_fill_rrect(&fb, mx, 50, mw, 52, 10, th->card);
            fb_draw_rrect(&fb, mx, 50, mw, 52, 10, th->border);
            char stline[96];
            snprintf(stline, sizeof(stline), "Bluetooth: %s", g_bt_state);
            const uint8_t *scol = (strcmp(g_bt_state, "CONNECTED") == 0) ? th->ok
                                : (strcmp(g_bt_state, "SCANNING") == 0 || strcmp(g_bt_state, "CONNECTING") == 0) ? th->accent2
                                : th->text;
            fb_draw_hd_text(&fb, &FONT_MD, mx + 14, 57, mw - 28, stline, scol);
            fb_draw_hd_text(&fb, &FONT_XS, mx + 14, 80, mw - 28, g_bt_detail, th->dim);

            fb_fill_rrect(&fb, mx, 112, mw, 336, 10, th->panel);
            fb_draw_rrect(&fb, mx, 112, mw, 336, 10, th->border);
            if (g_bt_count == 0) {
                const char *empty = (strcmp(g_bt_state, "SCANNING") == 0)
                    ? "Scanning for nearby Bluetooth controllers and headphones..."
                    : "No devices found. Put your controller or AirPods in pairing mode and press Y to scan.";
                fb_draw_hd_wrapped(&fb, &FONT_SM, mx + 18, 134, mw - 36, 220, empty, th->dim, 0);
            } else {
                int vis = 7;
                int start = (g_bt_cursor >= vis) ? (g_bt_cursor - vis + 1) : 0;
                for (int i = 0; i < vis && (start + i) < g_bt_count; i++) {
                    int idx = start + i;
                    int ry = 122 + i * 45;
                    int sel = (idx == g_bt_cursor);
                    fb_fill_rrect(&fb, mx + 10, ry, mw - 20, 39, 8, sel ? th->card_hi : th->card);
                    fb_draw_rrect(&fb, mx + 10, ry, mw - 20, 39, 8, sel ? th->accent : th->border);
                    fb_draw_hd_text(&fb, &FONT_SM, mx + 22, ry + 5, mw - 140, g_bt_devs[idx].name, sel ? th->text : th->dim);
                    fb_draw_hd_text(&fb, &FONT_XS, mx + 22, ry + 22, mw - 140, g_bt_devs[idx].addr, th->dim);
                    fb_fill_rrect(&fb, mx + mw - 96, ry + 9, 76, 21, 6, th->bg);
                    fb_draw_hd_text(&fb, &FONT_XS, mx + mw - 86, ry + 13, 62, g_bt_devs[idx].type,
                                    strcmp(g_bt_devs[idx].type, "AUDIO") == 0 ? th->ok : th->accent2);
                }
            }
        } else if (sub == SUB_YOUTUBE) {
            draw_ide_chrome(&fb, RAIL_APPS, "A: Play   X: Search   L2/R2: Topic   Y: Reload   HOME: Exit", 1, 0);
            int mx = 58, mw = fb.width - 70;
            fb_fill_rrect(&fb, mx, 48, mw, 38, 10, th->card);
            fb_draw_rrect(&fb, mx, 48, mw, 38, 10, th->accent);
            char hdr[128];
            snprintf(hdr, sizeof(hdr), "%s", g_yt_query);
            fb_blit_rgba(&fb, mx + 12, 57, YT_LOGO_28_W, YT_LOGO_28_H, YT_LOGO_28_RGBA);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 48, 59, mw - 230, hdr, th->text);
            fb_draw_hd_text(&fb, &FONT_XS, mx + mw - 178, 61, 76, g_yt_status, th->dim);
            fb_fill_rrect(&fb, mx + mw - 96, 54, 88, 26, 7, th->accent);
            fb_draw_hd_text(&fb, &FONT_XS, mx + mw - 84, 61, 70, "X: Search", th->bg);

            int lw = 250;
            fb_fill_rrect(&fb, mx, 96, lw, 352, 10, th->panel);
            fb_draw_rrect(&fb, mx, 96, lw, 352, 10, th->border);
            if (g_yt_count == 0) {
                fb_draw_hd_wrapped(&fb, &FONT_SM, mx + 12, 114, lw - 24, 430, g_yt_status, th->warn, 0);
            } else {
                int start = (g_yt_cursor >= 7) ? (g_yt_cursor - 6) : 0;
                for (int i = 0; i < 7 && (start + i) < g_yt_count; i++) {
                    int idx = start + i;
                    int y = 104 + i * 48;
                    int sel = (idx == g_yt_cursor);
                    fb_fill_rrect(&fb, mx + 8, y, lw - 16, 42, 8, sel ? th->card_hi : th->card);
                    fb_draw_rrect(&fb, mx + 8, y, lw - 16, 42, 8, sel ? th->accent : th->border);
                    fb_draw_hd_text(&fb, &FONT_SM, mx + 16, y + 6, lw - 32, g_yt[idx].title, sel ? th->text : th->dim);
                    char meta[64];
                    snprintf(meta, sizeof(meta), "%s  |  %s", g_yt[idx].duration, g_yt[idx].channel);
                    fb_draw_hd_text(&fb, &FONT_XS, mx + 16, y + 25, lw - 32, meta, sel ? th->accent2 : th->dim);
                }
            }

            int rx = mx + lw + 10;
            int rw = mw - lw - 10;
            fb_fill_rrect(&fb, rx, 96, rw, 352, 10, th->card);
            fb_draw_rrect(&fb, rx, 96, rw, 352, 10, th->border);
            if (g_yt_count > 0) {
                YtVideo *v = &g_yt[g_yt_cursor];
                int tx = rx + (rw - YT_THUMB_W) / 2;
                int ty = 106;
                fb_fill_rrect(&fb, tx - 2, ty - 2, YT_THUMB_W + 4, YT_THUMB_H + 4, 8, th->bg);
                if (g_yt_thumb_ready && strcmp(g_yt_thumb_id, v->id) == 0) {
                    fb_blit_rgba(&fb, tx, ty, YT_THUMB_W, YT_THUMB_H, g_yt_thumb_rgba);
                    fb_blit_rgba(&fb, tx + YT_THUMB_W - YT_LOGO_28_W - 8, ty + YT_THUMB_H - YT_LOGO_28_H - 8, YT_LOGO_28_W, YT_LOGO_28_H, YT_LOGO_28_RGBA);
                } else {
                    fb_blit_rgba(&fb, rx + (rw - YT_LOGO_64_W) / 2, ty + 54, YT_LOGO_64_W, YT_LOGO_64_H, YT_LOGO_64_RGBA);
                }
                fb_draw_rrect(&fb, tx - 2, ty - 2, YT_THUMB_W + 4, YT_THUMB_H + 4, 8, th->border);
                fb_draw_hd_wrapped(&fb, &FONT_MD, rx + 14, 270, rw - 28, 336, v->title, th->text, 0);
                char line[128];
                snprintf(line, sizeof(line), "Channel:   %s", v->channel);
                fb_draw_hd_text(&fb, &FONT_SM, rx + 14, 344, rw - 28, line, th->accent2);
                snprintf(line, sizeof(line), "Duration:  %s   |   %s", v->duration, v->views);
                fb_draw_hd_text(&fb, &FONT_SM, rx + 14, 368, rw - 28, line, th->ok);
                snprintf(line, sizeof(line), "https://youtu.be/%s", v->id);
                fb_draw_hd_text(&fb, &FONT_XS, rx + 14, 394, rw - 28, line, th->dim);
                fb_draw_hd_text(&fb, &FONT_XS, rx + 14, 420, rw - 28, "A: Play   |   L1/R1: Seek   |   L2/R2: Prev/Next", th->accent2);
            } else {
                fb_draw_hd_text(&fb, &FONT_MD, rx + 18, 130, rw - 36, "YouTube Browser", th->accent);
                fb_draw_hd_wrapped(&fb, &FONT_SM, rx + 18, 166, rw - 36, 360, "Connect to Wi-Fi in System -> Wi-Fi (or use QEMU Ethernet), then press Y to load videos or X to search.", th->dim, 0);
            }
        } else if (sub == SUB_GOOGLE) {
            int mx = 58, mw = fb.width - 70;
            const uint8_t gblue[3] = { 66, 133, 244 };
            const uint8_t ggreen[3] = { 52, 168, 83 };

            if (g_goog_view == GOOG_HOME) {
                draw_ide_chrome(&fb, RAIL_APPS, "A/X: Search   U/D: Discover   L/R: Topic   Y: Refresh   HOME: Exit", 1, 0);
                fb_blit_rgba(&fb, mx + (mw - GOOGLE_WORDMARK_W) / 2, 50, GOOGLE_WORDMARK_W, GOOGLE_WORDMARK_H, GOOGLE_WORDMARK_RGBA);

                int bar_sel = (g_goog_feed_sel < 0);
                fb_fill_rrect(&fb, mx + 24, 106, mw - 48, 38, 19, bar_sel ? th->card_hi : th->card);
                fb_draw_rrect(&fb, mx + 24, 106, mw - 48, 38, 19, bar_sel ? gblue : th->border);
                fb_blit_rgba(&fb, mx + 34, 111, GOOGLE_LOGO_28_W, GOOGLE_LOGO_28_H, GOOGLE_LOGO_28_RGBA);
                fb_draw_hd_text(&fb, &FONT_SM, mx + 72, 117, mw - 180,
                                g_goog_query[0] ? g_goog_query : "Search Google or type a URL...",
                                bar_sel ? th->text : th->dim);
                fb_draw_hd_text(&fb, &FONT_XS, mx + mw - 102, 119, 72, "A / X: Type", gblue);

                int chip_x = mx;
                for (int i = 0; i < 5; i++) {
                    int cw = 108;
                    int active = (i == g_goog_topic_idx);
                    fb_fill_rrect(&fb, chip_x, 154, cw, 26, 13, active ? gblue : th->card);
                    fb_draw_rrect(&fb, chip_x, 154, cw, 26, 13, active ? gblue : th->border);
                    int tw = hd_text_width(&FONT_XS, GOOG_TOPICS[i]);
                    fb_draw_hd_text(&fb, &FONT_XS, chip_x + (cw - tw) / 2, 161, cw - 8, GOOG_TOPICS[i], active ? th->bg : th->dim);
                    chip_x += cw + 8;
                }

                if (g_goog_feed_cnt > 0) {
                    int vis = 3;
                    int start = (g_goog_feed_sel >= vis) ? (g_goog_feed_sel - vis + 1) : 0;
                    for (int i = 0; i < vis && (start + i) < g_goog_feed_cnt; i++) {
                        int idx = start + i;
                        int cy = 190 + i * 86;
                        int sel = (idx == g_goog_feed_sel);
                        fb_fill_rrect(&fb, mx, cy, mw, 80, 10, sel ? th->card_hi : th->card);
                        fb_draw_rrect(&fb, mx, cy, mw, 80, 10, sel ? gblue : th->border);
                        if (sel) fb_fill_rrect(&fb, mx, cy + 10, 4, 60, 2, gblue);
                        fb_draw_hd_text(&fb, &FONT_XS, mx + 14, cy + 8, mw - 140, g_goog_feed[idx].source, ggreen);
                        if (g_goog_feed[idx].date[0]) {
                            int dw = hd_text_width(&FONT_XS, g_goog_feed[idx].date);
                            fb_draw_hd_text(&fb, &FONT_XS, mx + mw - dw - 14, cy + 8, dw + 4, g_goog_feed[idx].date, th->dim);
                        }
                        fb_draw_hd_wrapped(&fb, &FONT_SM, mx + 14, cy + 28, mw - 28, cy + 74, g_goog_feed[idx].title, sel ? th->text : th->dim, 0);
                    }
                } else {
                    fb_fill_rrect(&fb, mx, 194, mw, 120, 10, th->card);
                    fb_draw_rrect(&fb, mx, 194, mw, 120, 10, th->border);
                    fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 214, mw - 36, "Google Discover", th->text);
                    fb_draw_hd_wrapped(&fb, &FONT_SM, mx + 18, 246, mw - 36, 304,
                                       "Connect to Wi-Fi in System -> Wi-Fi, then press Y to load live Discover stories or X to search.", th->dim, 0);
                }
            } else if (g_goog_view == GOOG_RESULTS) {
                draw_ide_chrome(&fb, RAIL_APPS, "U/D: Select   A: Open   B: Home   X: Search   L2/R2: Filter", 1, 0);
                fb_fill_rrect(&fb, mx, 48, mw, 34, 17, th->card);
                fb_draw_rrect(&fb, mx, 48, mw, 34, 17, gblue);
                fb_blit_rgba(&fb, mx + 6, 51, GOOGLE_LOGO_28_W, GOOGLE_LOGO_28_H, GOOGLE_LOGO_28_RGBA);
                fb_draw_hd_text(&fb, &FONT_SM, mx + 42, 57, mw - 130, g_goog_query, th->text);
                fb_draw_hd_text(&fb, &FONT_XS, mx + mw - 78, 59, 68, "X: Edit", gblue);

                for (int i = 0; i < 3; i++) {
                    int tx = mx + i * 86;
                    int act = (i == g_goog_tab_idx);
                    fb_draw_hd_text(&fb, &FONT_SM, tx + 10, 88, 72, GOOG_TABS[i], act ? gblue : th->dim);
                    if (act) fb_fill_rrect(&fb, tx + 6, 108, 60, 3, 1, gblue);
                }
                fb_fill_rect_rgb(&fb, mx, 111, mw, 1, th->border);

                int show_kp = (g_goog_kp_valid && g_goog_tab_idx != 1);
                int list_y = 118;
                if (show_kp) {
                    int ksel = (g_goog_res_sel < 0);
                    fb_fill_rrect(&fb, mx, 118, mw, 106, 10, ksel ? th->card_hi : th->card);
                    fb_draw_rrect(&fb, mx, 118, mw, 106, 10, ksel ? gblue : th->border);
                    if (ksel) fb_fill_rrect(&fb, mx, 128, 4, 86, 2, gblue);
                    fb_draw_hd_text(&fb, &FONT_MD, mx + 14, 126, mw - 156, g_goog_kp_title, th->text);
                    fb_draw_hd_text(&fb, &FONT_XS, mx + mw - 136, 130, 124, ksel ? "A: Full Article" : "Knowledge Card", gblue);
                    fb_draw_hd_text(&fb, &FONT_XS, mx + 14, 150, mw - 28, g_goog_kp_sub, ggreen);
                    fb_draw_hd_wrapped(&fb, &FONT_XS, mx + 14, 168, mw - 28, 218, g_goog_kp_desc, th->dim, 0);
                    list_y = 232;
                }

                if (g_goog_res_cnt > 0) {
                    int vis = show_kp ? 3 : 4;
                    int rh = show_kp ? 70 : 80;
                    int cur_idx = (g_goog_res_sel < 0) ? 0 : g_goog_res_sel;
                    int start = (cur_idx >= vis) ? (cur_idx - vis + 1) : 0;
                    for (int i = 0; i < vis && (start + i) < g_goog_res_cnt; i++) {
                        int idx = start + i;
                        int cy = list_y + i * (rh + 4);
                        int sel = (idx == g_goog_res_sel);
                        fb_fill_rrect(&fb, mx, cy, mw, rh, 8, sel ? th->card_hi : th->card);
                        fb_draw_rrect(&fb, mx, cy, mw, rh, 8, sel ? gblue : th->border);
                        if (sel) fb_fill_rrect(&fb, mx, cy + 8, 4, rh - 16, 2, gblue);
                        const char *badge = (g_goog_res[idx].kind == GITEM_WIKI) ? "WIKI" : "NEWS";
                        fb_fill_rrect(&fb, mx + 12, cy + 7, 42, 16, 4, (g_goog_res[idx].kind == GITEM_WIKI) ? gblue : ggreen);
                        fb_draw_hd_text(&fb, &FONT_XS, mx + 17, cy + 8, 36, badge, th->bg);
                        fb_draw_hd_text(&fb, &FONT_XS, mx + 60, cy + 8, mw - 140, g_goog_res[idx].source, th->dim);
                        fb_draw_hd_text(&fb, &FONT_SM, mx + 12, cy + 27, mw - 24, g_goog_res[idx].title, sel ? gblue : th->text);
                        fb_draw_hd_text(&fb, &FONT_XS, mx + 12, cy + 48, mw - 24, g_goog_res[idx].snippet, th->dim);
                    }
                } else {
                    fb_draw_hd_text(&fb, &FONT_SM, mx + 14, list_y + 16, mw - 28, "No results found. Press X to search again.", th->dim);
                }
            } else {
                draw_ide_chrome(&fb, RAIL_APPS, "U/D: Scroll   B: Back   X: Search   Y: Search Topic   L/R: Link", 1, 0);
                fb_fill_rrect(&fb, mx, 48, mw, 44, 8, th->card);
                fb_draw_rrect(&fb, mx, 48, mw, 44, 8, th->border);
                fb_draw_hd_text(&fb, &FONT_SM, mx + 12, 54, mw - 24, g_web_title, th->text);
                fb_draw_hd_text(&fb, &FONT_XS, mx + 12, 74, mw - 24, g_web_sub, ggreen);

                int body_h = (g_web_link_cnt > 0) ? 286 : 338;
                fb_fill_rrect(&fb, mx, 98, mw, body_h, 8, th->panel);
                fb_draw_rrect(&fb, mx, 98, mw, body_h, 8, th->border);
                fb_draw_hd_wrapped(&fb, &FONT_SM, mx + 12, 106, mw - 24, 98 + body_h - 8, g_web_text, th->text, g_web_scroll);

                if (g_web_link_cnt > 0) {
                    fb_fill_rrect(&fb, mx, 390, mw, 58, 8, th->card);
                    fb_draw_rrect(&fb, mx, 390, mw, 58, 8, gblue);
                    char lhdr[48];
                    snprintf(lhdr, sizeof(lhdr), "LINK %d / %d  (A: Open)", g_web_link_sel + 1, g_web_link_cnt);
                    fb_draw_hd_text(&fb, &FONT_XS, mx + 12, 395, mw - 24, lhdr, gblue);
                    fb_draw_hd_text(&fb, &FONT_SM, mx + 12, 412, mw - 24, g_web_links[g_web_link_sel].label, th->text);
                    fb_draw_hd_text(&fb, &FONT_XS, mx + 12, 430, mw - 24, g_web_links[g_web_link_sel].url, th->dim);
                }
            }
        } else if (sub == SUB_FILES) {
            draw_ide_chrome(&fb, RAIL_SYS,
                            "Up/Down: Select File   Y: Refresh   HOME: Exit", 0, 1);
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
            fb_fill_rrect(&fb, mx, 80, mw, 362, 12, th->card);
            fb_draw_rrect(&fb, mx, 80, mw, 362, 12, th->border);
            fb_draw_hd_wrapped(&fb, &FONT_SM, mx + 14, 92, mw - 28, 432, g_file_preview, th->text, 0);
        } else if (rail == RAIL_AI) {
            draw_ide_chrome(&fb, RAIL_AI,
                            g_has_session
                                ? "U/D: Scroll   L2/R2: Follow-up   A: Ask   X: Type   Y: New Session"
                                : "U/D: Prompt   A: Start Session   X: Type   Y: Refresh   L1/R1: View",
                            g_has_session, !g_has_session);
            draw_agent_pane(&fb, cursor, focus_main);
        } else if (rail == RAIL_MODELS) {
            draw_ide_chrome(&fb, RAIL_MODELS, "A: Activate Model   Y: Rescan   L1/R1: View", 0, 1);
            if (g_model_count == 0) {
                fb_draw_hd_text(&fb, &FONT_SM, 60, 84, 130, "No models found", th->warn);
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
                fb_fill_rrect(&fb, mx, 80, mw, 326, 12, th->card);
                fb_draw_rrect(&fb, mx, 80, mw, 326, 12, th->border);
                fb_blit_rgba(&fb, mx + 18, 96, AGY_LOGO_44_W, AGY_LOGO_44_H, AGY_LOGO_44_RGBA);
                fb_draw_hd_text(&fb, &FONT_SM, mx + 74, 102, 220, "LOCAL MODEL INSPECTOR", th->dim);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 74, 122, mw - 92, m->name, th->text);
                fb_fill_rect_rgb(&fb, mx + 18, 156, mw - 36, 1, th->border);

                double est_tps = 1.0;
                if (m->size_mb > 0) {
                    if (m->is_rp2m) est_tps = (m->size_mb <= 40) ? 20.0 : (1200.0 / (double)m->size_mb);
                    else est_tps = 480.0 / (double)m->size_mb;
                }
                char info[96];
                snprintf(info, sizeof(info), "Engine:        %s", m->is_rp2m ? "RP2 Bare-Metal NEON" : "llama.cpp GGUF");
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 172, mw - 36, info, m->is_rp2m ? th->accent2 : th->dim);
                snprintf(info, sizeof(info), "Weight Size:   %ld MB", m->size_mb);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 202, mw - 36, info, th->text);
                snprintf(info, sizeof(info), "Est. Speed:    ~%.1f tok/s", est_tps);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 232, mw - 36, info, th->ok);
                snprintf(info, sizeof(info), "Storage:       %s", m->loc);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 262, mw - 36, info, th->text);
                snprintf(info, sizeof(info), "Status:        %s", (cursor == g_selected_model) ? "Active in Agent" : "Ready to load");
                fb_draw_hd_text(&fb, &FONT_MD, mx + 18, 292, mw - 36, info, (cursor == g_selected_model) ? th->ok : th->dim);

                fb_fill_rrect(&fb, mx + 18, 342, 210, 38, 10, th->accent);
                fb_draw_hd_text(&fb, &FONT_MD, mx + 36, 352, 180, "A: Use This Model", th->bg);
            }
        } else if (rail == RAIL_GAMES) {
            draw_ide_chrome(&fb, RAIL_GAMES, "Up/Down: Select Game   A: Play   L1/R1: View", 1, 0);
            const char *games[5] = { "Tetris", "Contra", "Legend of Kage", "Circus Charlie", "Pokemon Emerald" };
            const char *gtags[5] = { "NES Puzzle", "NES Action", "NES Ninja", "NES Arcade", "GBA RPG" };
            const char *gdesc[5] = {
                "Tengen's classic NES Tetris with 1-player, 2-player, and co-op modes. A/B: Rotate, R2/L2: Speed, HOME: Save/Load Menu.",
                "Konami's 1988 run-and-gun classic on NES. B: Shoot, Y: Turbo, A: Jump, R2/L2: Speed Up/Down, HOME: Menu.",
                "Taito's 1986 ninja action classic on NES. B: Sword, A: Shuriken, Up: Leap, R2/L2: Speed, HOME: Save/Load Menu.",
                "Konami's 1986 circus arcade classic on NES. Jump flaming rings, walk tightropes, and bounce on balls. HOME: Menu.",
                "Hoenn Pokemon RPG on Game Boy Advance with auto battery saves. R2/L2: Speed Up/Down (1x-8x), HOME: Save/Load Menu."
            };
            const char *gbtn[5] = { "A: Play Tetris", "A: Play Contra", "A: Play Kage", "A: Play Circus", "A: Play Emerald" };
            const uint8_t *gshot1[5] = { TETRIS_SHOT_1_RGBA, CONTRA_SHOT_1_RGBA, KAGE_SHOT_1_RGBA, CIRCUS_SHOT_1_RGBA, EMERALD_SHOT_1_RGBA };
            const uint8_t *gshot2[5] = { TETRIS_SHOT_2_RGBA, CONTRA_SHOT_2_RGBA, KAGE_SHOT_2_RGBA, CIRCUS_SHOT_2_RGBA, EMERALD_SHOT_2_RGBA };
            const int game_count = 5;
            if (cursor < 0 || cursor >= game_count) cursor = 0;
            int lx = 58, lw = 218, ly = 50, lh = 398;
            fb_fill_rrect(&fb, lx, ly, lw, lh, 10, th->panel);
            fb_draw_rrect(&fb, lx, ly, lw, lh, 10, th->border);
            int vis = 6;
            int start = (cursor >= vis) ? (cursor - vis + 1) : 0;
            for (int i = 0; i < vis && (start + i) < game_count; i++) {
                int idx = start + i;
                int ry = ly + 10 + i * 54;
                int sel = (idx == cursor);
                fb_fill_rrect(&fb, lx + 8, ry, lw - 16, 46, 8, sel ? th->card_hi : th->card);
                fb_draw_rrect(&fb, lx + 8, ry, lw - 16, 46, 8, sel ? th->accent : th->border);
                fb_fill_rrect(&fb, lx + 15, ry + 8, 30, 30, 7, sel ? th->accent : th->panel);
                fb_blit_alpha(&fb, lx + 19, ry + 12, HD_ICON_SZ, HD_ICON_SZ, ICON_GAMEPAD, sel ? th->bg : th->text);
                fb_draw_hd_text(&fb, &FONT_SM, lx + 54, ry + 9, lw - 70, games[idx], sel ? th->text : th->dim);
                fb_draw_hd_text(&fb, &FONT_XS, lx + 54, ry + 27, lw - 70, gtags[idx], sel ? th->accent2 : th->dim);
            }
            fb_draw_hd_text(&fb, &FONT_XS, lx + 14, ly + lh - 26, lw - 28, "4 Built-in NES + GBA", th->dim);

            int rx = lx + lw + 12, rw = fb.width - rx - 12;
            fb_fill_rrect(&fb, rx, ly, rw, lh, 10, th->card);
            fb_draw_rrect(&fb, rx, ly, rw, lh, 10, th->border);
            fb_fill_rrect(&fb, rx + 12, ly + 12, rw - 24, 132, 10, th->bg);
            fb_draw_rrect(&fb, rx + 12, ly + 12, rw - 24, 132, 10, th->border);
            int sx1 = rx + 20;
            int sx2 = sx1 + CONTRA_SHOT_W + 8;
            int sy = ly + 18;
            fb_blit_rgba(&fb, sx1, sy, CONTRA_SHOT_W, CONTRA_SHOT_H, gshot1[cursor]);
            fb_blit_rgba(&fb, sx2, sy, CONTRA_SHOT_W, CONTRA_SHOT_H, gshot2[cursor]);
            fb_draw_rrect(&fb, sx1 - 1, sy - 1, CONTRA_SHOT_W + 2, CONTRA_SHOT_H + 2, 3, th->border);
            fb_draw_rrect(&fb, sx2 - 1, sy - 1, CONTRA_SHOT_W + 2, CONTRA_SHOT_H + 2, 3, th->border);
            fb_draw_hd_text(&fb, &FONT_LG, rx + 18, ly + 158, rw - 36, games[cursor], th->text);
            char hs[64];
            if (cursor < 4) snprintf(hs, sizeof(hs), "%s   |   Built-in 60 FPS", gtags[cursor]);
            else snprintf(hs, sizeof(hs), "%s   |   R2/L2 Fast-Forward", gtags[cursor]);
            fb_draw_hd_text(&fb, &FONT_XS, rx + 18, ly + 186, rw - 36, hs, th->accent2);
            fb_draw_hd_wrapped(&fb, &FONT_SM, rx + 18, ly + 212, rw - 36, ly + 338, gdesc[cursor], th->dim, 0);
            fb_fill_rrect(&fb, rx + 18, ly + lh - 48, 164, 32, 8, th->accent);
            fb_draw_hd_text(&fb, &FONT_SM, rx + 32, ly + lh - 40, 144, gbtn[cursor], th->bg);
        } else if (rail == RAIL_APPS) {
            draw_ide_chrome(&fb, RAIL_APPS, "Up/Down: Select App   A: Open App   L1/R1: View", 1, 0);
            const char *apps[4] = { "Google", "YouTube", "Input Tester", "Game of Life" };
            const char *tags[4] = { "Search & Discover", "Video & Media", "Hardware", "Simulation" };
            const char *desc[4] = {
                "Native Google Search, live Discover news feed, Knowledge Panels, and clean article reader over Wi-Fi.",
                "Search and play live YouTube videos directly on PocketOS over Wi-Fi or QEMU Ethernet.",
                "Verify every Retroid Pocket 2 hardware button, both analog sticks, volume keys, and power key.",
                "Conway's Game of Life cellular automaton running natively on /dev/fb0 with Gosper Glider Gun."
            };
            const uint8_t *aicons[4] = { HD_SYS_ICONS[0], HD_APP_ICONS[2], HD_APP_ICONS[1], HD_APP_ICONS[0] };
            const int app_count = 4;
            if (cursor < 0 || cursor >= app_count) cursor = 0;
            int lx = 58, lw = 218, ly = 50, lh = 398;
            fb_fill_rrect(&fb, lx, ly, lw, lh, 10, th->panel);
            fb_draw_rrect(&fb, lx, ly, lw, lh, 10, th->border);
            int vis = 7;
            int start = (cursor >= vis) ? (cursor - vis + 1) : 0;
            for (int i = 0; i < vis && (start + i) < app_count; i++) {
                int idx = start + i;
                int ry = ly + 10 + i * 54;
                int sel = (idx == cursor);
                fb_fill_rrect(&fb, lx + 8, ry, lw - 16, 46, 8, sel ? th->card_hi : th->card);
                fb_draw_rrect(&fb, lx + 8, ry, lw - 16, 46, 8, sel ? th->accent : th->border);
                if (idx == 0) {
                    fb_blit_rgba(&fb, lx + 16, ry + 9, GOOGLE_LOGO_28_W, GOOGLE_LOGO_28_H, GOOGLE_LOGO_28_RGBA);
                } else if (idx == 1) {
                    fb_blit_rgba(&fb, lx + 16, ry + 13, YT_LOGO_28_W, YT_LOGO_28_H, YT_LOGO_28_RGBA);
                } else {
                    fb_fill_rrect(&fb, lx + 15, ry + 8, 30, 30, 7, sel ? th->accent : th->panel);
                    fb_blit_alpha(&fb, lx + 19, ry + 12, HD_ICON_SZ, HD_ICON_SZ, aicons[idx], sel ? th->bg : th->text);
                }
                fb_draw_hd_text(&fb, &FONT_SM, lx + 54, ry + 9, lw - 70, apps[idx], sel ? th->text : th->dim);
                fb_draw_hd_text(&fb, &FONT_XS, lx + 54, ry + 27, lw - 70, tags[idx], sel ? th->accent2 : th->dim);
            }

            int rx = lx + lw + 12, rw = fb.width - rx - 12;
            fb_fill_rrect(&fb, rx, ly, rw, lh, 10, th->card);
            fb_draw_rrect(&fb, rx, ly, rw, lh, 10, th->border);
            fb_fill_rrect(&fb, rx + 16, ly + 16, rw - 32, 118, 10, th->bg);
            fb_draw_rrect(&fb, rx + 16, ly + 16, rw - 32, 118, 10, th->border);
            if (cursor == 0) {
                fb_blit_rgba(&fb, rx + (rw - GOOGLE_LOGO_58_W) / 2, ly + 46, GOOGLE_LOGO_58_W, GOOGLE_LOGO_58_H, GOOGLE_LOGO_58_RGBA);
            } else if (cursor == 1) {
                fb_blit_rgba(&fb, rx + (rw - YT_LOGO_64_W) / 2, ly + 52, YT_LOGO_64_W, YT_LOGO_64_H, YT_LOGO_64_RGBA);
            } else {
                fb_fill_rrect(&fb, rx + (rw - 58) / 2, ly + 46, 58, 58, 14, th->accent);
                fb_blit_alpha(&fb, rx + (rw - HD_ICON_SZ) / 2, ly + 64, HD_ICON_SZ, HD_ICON_SZ, aicons[cursor], th->bg);
            }
            fb_draw_hd_text(&fb, &FONT_LG, rx + 18, ly + 152, rw - 36, apps[cursor], th->text);
            fb_draw_hd_text(&fb, &FONT_XS, rx + 18, ly + 180, rw - 36, tags[cursor], th->accent2);
            fb_draw_hd_wrapped(&fb, &FONT_SM, rx + 18, ly + 206, rw - 36, ly + 332, desc[cursor], th->dim, 0);
            fb_fill_rrect(&fb, rx + 18, ly + lh - 48, 152, 32, 8, th->accent);
            fb_draw_hd_text(&fb, &FONT_SM, rx + 36, ly + lh - 40, 128, "A: Open App", th->bg);
        } else if (rail == RAIL_SYS) {
            draw_ide_chrome(&fb, RAIL_SYS, "Left/Right: Select Tile   A: Execute   L1/R1: View", 1, 0);
            const char *sys_items[6] = { "Wi-Fi", "Bluetooth", "Files", "Theme", "Reboot", "Power Off" };
            const uint8_t *sys_icons[6] = { HD_SYS_ICONS[0], ICON_GAMEPAD, HD_SYS_ICONS[1], HD_SYS_ICONS[2], HD_SYS_ICONS[3], HD_SYS_ICONS[4] };
            for (int i = 0; i < 6; i++) {
                int tx = 56 + i * 96;
                int ty = 80;
                int tw = 90, thh = 104;
                int sel = (i == sys_cursor);
                fb_fill_rrect(&fb, tx, ty, tw, thh, 12, sel ? th->card_hi : th->card);
                fb_draw_rrect(&fb, tx, ty, tw, thh, 12, sel ? th->accent : th->border);
                fb_fill_rrect(&fb, tx + 21, ty + 16, 48, 48, 12, sel ? th->accent : th->panel);
                fb_blit_alpha(&fb, tx + 34, ty + 29, HD_ICON_SZ, HD_ICON_SZ, sys_icons[i], sel ? th->bg : th->text);
                int lw = hd_text_width(&FONT_XS, sys_items[i]);
                fb_draw_hd_text(&fb, &FONT_XS, tx + (tw - lw) / 2, ty + 76, tw - 6, sys_items[i], sel ? th->text : th->dim);
            }

            int mx = 72, mw = fb.width - 96;
            fb_fill_rrect(&fb, mx, 208, mw, 114, 12, th->card);
            fb_draw_rrect(&fb, mx, 208, mw, 114, 12, th->border);
            long free_mb = 0, total_mb = 1000;
            read_mem_mb(&free_mb, &total_mb);
            char buf[64];
            snprintf(buf, sizeof(buf), "RAM Available: %ld / %ld MB", free_mb, total_mb);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 16, 222, 260, buf, th->text);
            int bar_w = 240;
            fb_fill_rrect(&fb, mx + 16, 246, bar_w, 12, 5, th->bg);
            int uw = (int)(((total_mb - free_mb) * bar_w) / (total_mb > 0 ? total_mb : 1));
            if (uw < 12) uw = 12;
            if (uw > bar_w) uw = bar_w;
            fb_fill_rrect(&fb, mx + 16, 246, uw, 12, 5, th->accent);
            snprintf(buf, sizeof(buf), "Theme: %s", th->name);
            fb_draw_hd_text(&fb, &FONT_SM, mx + 16, 274, 260, buf, th->accent2);
            fb_draw_hd_text(&fb, &FONT_XS, mx + 16, 298, 260, "MT6580 Quad Cortex-A7 NEON", th->dim);

            fb_fill_rrect(&fb, mx + 276, 222, mw - 292, 86, 8, th->bg);
            fb_draw_rrect(&fb, mx + 276, 222, mw - 292, 86, 8, th->border);
            for (int i = 0; i < HIST_N; i++) {
                int idx = (g_load_pos + i) % HIST_N;
                int h = (g_load_hist[idx] * 70) / 100;
                if (h < 4) h = 4;
                fb_fill_rrect(&fb, mx + 284 + i * 10, 302 - h, 7, h, 2, th->ok);
            }

            fb_fill_rrect(&fb, mx, 336, mw, 104, 12, th->card);
            fb_draw_rrect(&fb, mx, 336, mw, 104, 12, th->border);
            long emmc_f = 0, emmc_t = 0, sd_f = 0, sd_t = 0;
            read_disk_mb("/mnt/internal", &emmc_f, &emmc_t);
            read_disk_mb("/mnt/sd", &sd_f, &sd_t);
            snprintf(buf, sizeof(buf), "Internal eMMC:   %ld / %ld MB free", emmc_f, emmc_t);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 16, 356, mw - 32, buf, th->ok);
            snprintf(buf, sizeof(buf), "MicroSD Card:    %ld / %ld MB free", sd_f, sd_t);
            fb_draw_hd_text(&fb, &FONT_MD, mx + 16, 392, mw - 32, buf, th->ok);
        }

        fb_present(&fb);
        need_redraw = 0;
        last_draw = mono_now();
        }

        UiButton b = poll_retroid_gpio();
        if (b == UI_NONE) b = poll_button(in_fds, in_cnt);
        if (sub == SUB_GOL && g_gol_running && b == UI_NONE) {
            gol_step();
            need_redraw = 1;
            if (g_gol_delay_ms > 100) usleep((useconds_t)(g_gol_delay_ms - 100) * 1000u);
            continue;
        }
        if (sub == SUB_YOUTUBE && g_yt_count == 0 && !g_yt_autoloaded && net_link_state() > 0) {
            g_yt_autoloaded = 1;
            yt_search(&fb, in_fds, in_cnt, g_yt_query);
            need_redraw = 1;
        }

        if (b == UI_NONE) continue;
        need_redraw = 1;

        if (b == UI_POWER && sub != SUB_INPUT_TEST) {
            enter_sleep_mode(&fb, in_fds, in_cnt);
            continue;
        }
        if (b == UI_HOME) {
            if (sub != SUB_NONE) {
                sub = SUB_NONE;
            } else {
                rail = RAIL_AI;
                cursor = 0;
                focus_main = 0;
                g_has_session = 0;
                g_prev_context[0] = '\0';
                start_prompt_gen();
            }
            continue;
        }

        if (sub != SUB_INPUT_TEST && sub != SUB_GOL) {
            if (b == UI_VOL_UP) { set_system_vol(g_audio_vol + 2); continue; }
            if (b == UI_VOL_DOWN) { set_system_vol(g_audio_vol - 2); continue; }
        }

        if (sub == SUB_NONE) {
            if (b == UI_L1) {
                rail = (RailTab)((rail + RAIL_COUNT - 1) % RAIL_COUNT);
                cursor = 0; focus_main = 0;
                if (rail == RAIL_AI) start_prompt_gen();
                continue;
            }
            if (b == UI_R1) {
                rail = (RailTab)((rail + 1) % RAIL_COUNT);
                cursor = 0; focus_main = 0;
                if (rail == RAIL_AI) start_prompt_gen();
                continue;
            }
        }

        if (sub == SUB_AI_OSK) {
            if (b == UI_UP) {
                if (g_osk_r == 0) { g_osk_r = -1; g_osk_sug_idx = g_osk_c / 4; if (g_osk_sug_idx > 2) g_osk_sug_idx = 2; }
                else if (g_osk_r == -1) g_osk_r = 3;
                else g_osk_r--;
            } else if (b == UI_DOWN) {
                if (g_osk_r == -1) g_osk_r = 0;
                else if (g_osk_r == 3) g_osk_r = -1;
                else g_osk_r++;
            } else if (b == UI_LEFT) {
                if (g_osk_r == -1) g_osk_sug_idx = (g_osk_sug_idx + 2) % 3;
                else g_osk_c = (g_osk_c + 9) % 10;
            } else if (b == UI_RIGHT) {
                if (g_osk_r == -1) g_osk_sug_idx = (g_osk_sug_idx + 1) % 3;
                else g_osk_c = (g_osk_c + 1) % 10;
            } else if (b == UI_A) {
                if (g_osk_r == -1) {
                    const char *sugs[3];
                    get_osk_suggestions(g_custom_prompt, sugs);
                    apply_osk_suggestion(sugs[g_osk_sug_idx]);
                } else {
                    size_t len = strlen(g_custom_prompt);
                    if (len + 1 < sizeof(g_custom_prompt)) {
                        g_custom_prompt[len] = OSK_ROWS[g_osk_r][g_osk_c];
                        g_custom_prompt[len + 1] = '\0';
                    }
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
                else sub = (g_osk_mode == OSK_WIFI_PASS) ? SUB_WIFI : (g_osk_mode == OSK_YT_SEARCH ? SUB_YOUTUBE : (g_osk_mode == OSK_GOOGLE ? SUB_GOOGLE : SUB_NONE));
            } else if (b == UI_START && g_custom_prompt[0] != '\0') {
                if (g_osk_mode == OSK_WIFI_PASS) {
                    sub = SUB_WIFI;
                    if (g_ssid_cursor < g_ssid_count) wifi_connect_ssid(&fb, in_fds, in_cnt, g_ssids[g_ssid_cursor], g_custom_prompt);
                } else if (g_osk_mode == OSK_YT_SEARCH) {
                    sub = SUB_YOUTUBE;
                    yt_search(&fb, in_fds, in_cnt, g_custom_prompt);
                } else if (g_osk_mode == OSK_GOOGLE) {
                    sub = SUB_GOOGLE;
                    goog_search(&fb, g_custom_prompt, in_fds, in_cnt);
                } else {
                    sub = SUB_NONE;
                    focus_main = 1;
                    stop_prompt_gen();
                    run_llm_prompt(&fb, g_custom_prompt, cursor, in_fds, in_cnt, g_has_session);
                }
            }
        } else if (sub == SUB_WIFI) {
            if (b == UI_Y) wifi_scan_networks();
            else if (g_ssid_count > 0) {
                if (b == UI_UP) g_ssid_cursor = (g_ssid_cursor + g_ssid_count - 1) % g_ssid_count;
                else if (b == UI_DOWN) g_ssid_cursor = (g_ssid_cursor + 1) % g_ssid_count;
                else if (b == UI_A || b == UI_START) {
                    if (strcmp(g_ssids[g_ssid_cursor], "QEMU-Ethernet") == 0) {
                        wifi_connect_ssid(&fb, in_fds, in_cnt, "QEMU-Ethernet", "");
                    } else {
                        g_osk_mode = OSK_WIFI_PASS;
                        g_custom_prompt[0] = '\0';
                        g_osk_r = 1; g_osk_c = 0;
                        sub = SUB_AI_OSK;
                    }
                }
            }
        } else if (sub == SUB_BT) {
            if (b == UI_Y) {
                bt_send_cmd("scan");
            } else if (b == UI_X) {
                bt_send_cmd("disconnect");
            } else if (g_bt_count > 0) {
                if (b == UI_UP) g_bt_cursor = (g_bt_cursor + g_bt_count - 1) % g_bt_count;
                else if (b == UI_DOWN) g_bt_cursor = (g_bt_cursor + 1) % g_bt_count;
                else if (b == UI_A || b == UI_START) {
                    char cmd[128];
                    snprintf(cmd, sizeof(cmd), "connect %s %s %s",
                             g_bt_devs[g_bt_cursor].addr,
                             g_bt_devs[g_bt_cursor].type,
                             g_bt_devs[g_bt_cursor].name);
                    bt_send_cmd(cmd);
                }
            }
        } else if (sub == SUB_YOUTUBE) {
            if (b == UI_Y) yt_search(&fb, in_fds, in_cnt, g_yt_query);
            else if (b == UI_X || b == UI_SELECT) {
                g_osk_mode = OSK_YT_SEARCH;
                g_custom_prompt[0] = '\0';
                g_osk_r = 1; g_osk_c = 0;
                sub = SUB_AI_OSK;
            } else if (b == UI_L2) {
                g_yt_preset_idx = (g_yt_preset_idx + YT_PRESET_COUNT - 1) % YT_PRESET_COUNT;
                yt_search(&fb, in_fds, in_cnt, YT_PRESETS[g_yt_preset_idx]);
            } else if (b == UI_R2) {
                g_yt_preset_idx = (g_yt_preset_idx + 1) % YT_PRESET_COUNT;
                yt_search(&fb, in_fds, in_cnt, YT_PRESETS[g_yt_preset_idx]);
            } else if (g_yt_count > 0) {
                if (b == UI_UP) {
                    g_yt_cursor = (g_yt_cursor + g_yt_count - 1) % g_yt_count;
                    yt_load_thumb(g_yt[g_yt_cursor].id);
                } else if (b == UI_DOWN) {
                    g_yt_cursor = (g_yt_cursor + 1) % g_yt_count;
                    yt_load_thumb(g_yt[g_yt_cursor].id);
                } else if (b == UI_A || b == UI_START) {
                    while (1) {
                        int act = yt_play_video(&fb, in_fds, in_cnt, &g_yt[g_yt_cursor]);
                        if (act == 0) break;
                        if (act < 0) g_yt_cursor = (g_yt_cursor + g_yt_count - 1) % g_yt_count;
                        else g_yt_cursor = (g_yt_cursor + 1) % g_yt_count;
                        yt_load_thumb(g_yt[g_yt_cursor].id);
                    }
                }
            }
        } else if (sub == SUB_GOOGLE) {
            if (b == UI_X || b == UI_SELECT) {
                g_osk_mode = OSK_GOOGLE;
                snprintf(g_custom_prompt, sizeof(g_custom_prompt), "%s", g_goog_query);
                g_osk_r = 1; g_osk_c = 0;
                sub = SUB_AI_OSK;
            } else if (g_goog_view == GOOG_HOME) {
                if (b == UI_UP) {
                    if (g_goog_feed_sel > -1) g_goog_feed_sel--;
                } else if (b == UI_DOWN) {
                    if (g_goog_feed_cnt > 0 && g_goog_feed_sel < g_goog_feed_cnt - 1) g_goog_feed_sel++;
                } else if (b == UI_LEFT || b == UI_L2) {
                    goog_load_discover(&fb, (g_goog_topic_idx + 4) % 5);
                } else if (b == UI_RIGHT || b == UI_R2) {
                    goog_load_discover(&fb, (g_goog_topic_idx + 1) % 5);
                } else if (b == UI_Y) {
                    goog_load_discover(&fb, g_goog_topic_idx);
                } else if (b == UI_A || b == UI_START) {
                    if (g_goog_feed_sel < 0) {
                        g_osk_mode = OSK_GOOGLE;
                        g_custom_prompt[0] = '\0';
                        g_osk_r = 1; g_osk_c = 0;
                        sub = SUB_AI_OSK;
                    } else if (g_goog_feed_sel < g_goog_feed_cnt) {
                        goog_open_news(&g_goog_feed[g_goog_feed_sel]);
                    }
                }
            } else if (g_goog_view == GOOG_RESULTS) {
                int min_sel = (g_goog_kp_valid && g_goog_tab_idx != 1) ? -1 : 0;
                if (b == UI_UP) {
                    if (g_goog_res_sel > min_sel) g_goog_res_sel--;
                } else if (b == UI_DOWN) {
                    if (g_goog_res_cnt > 0 && g_goog_res_sel < g_goog_res_cnt - 1) g_goog_res_sel++;
                } else if (b == UI_LEFT || b == UI_L2) {
                    g_goog_tab_idx = (g_goog_tab_idx + 2) % 3;
                    goog_rebuild_results_tab();
                } else if (b == UI_RIGHT || b == UI_R2) {
                    g_goog_tab_idx = (g_goog_tab_idx + 1) % 3;
                    goog_rebuild_results_tab();
                } else if (b == UI_B) {
                    g_goog_view = GOOG_HOME;
                } else if (b == UI_Y && g_goog_query[0]) {
                    goog_search(&fb, g_goog_query, in_fds, in_cnt);
                } else if (b == UI_A || b == UI_START) {
                    if (g_goog_res_sel < 0 && g_goog_kp_valid) {
                        goog_open_wiki_browser(&fb, g_goog_kp_title, in_fds, in_cnt);
                    } else if (g_goog_res_sel >= 0 && g_goog_res_sel < g_goog_res_cnt) {
                        GoogItem *it = &g_goog_res[g_goog_res_sel];
                        if (it->kind == GITEM_WIKI) goog_open_wiki_browser(&fb, it->target, in_fds, in_cnt);
                        else goog_open_news(it);
                    }
                }
            } else {
                if (b == UI_UP && g_web_scroll > 0) g_web_scroll--;
                else if (b == UI_DOWN) g_web_scroll++;
                else if (b == UI_LEFT && g_web_link_cnt > 0) g_web_link_sel = (g_web_link_sel + g_web_link_cnt - 1) % g_web_link_cnt;
                else if (b == UI_RIGHT && g_web_link_cnt > 0) g_web_link_sel = (g_web_link_sel + 1) % g_web_link_cnt;
                else if (b == UI_A && g_web_link_cnt > 0) goog_launch_netsurf(&fb, g_web_links[g_web_link_sel].url, in_fds, in_cnt);
                else if (b == UI_Y && g_web_topic_query[0]) goog_search(&fb, g_web_topic_query, in_fds, in_cnt);
                else if (b == UI_B) {
                    if (g_web_hist_cnt > 0) web_open_url(&fb, g_web_hist[--g_web_hist_cnt], 0);
                    else g_goog_view = g_goog_prev_view;
                }
            }
        } else if (sub == SUB_FILES) {
            if (b == UI_Y) scan_files();
            else if (g_file_count > 0) {
                if (b == UI_UP) { g_file_cursor = (g_file_cursor + g_file_count - 1) % g_file_count; load_file_preview(g_file_cursor); }
                else if (b == UI_DOWN) { g_file_cursor = (g_file_cursor + 1) % g_file_count; load_file_preview(g_file_cursor); }
            }
        } else if (sub == SUB_GOL) {
            if (b == UI_UP) g_gol_cy = (g_gol_cy + GOL_H - 1) % GOL_H;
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
            if (b == UI_X) { g_osk_mode = OSK_CHAT; sub = SUB_AI_OSK; g_custom_prompt[0] = '\0'; g_osk_r = -1; g_osk_sug_idx = 0; }
            else if (g_has_session) {
                if (b == UI_Y) {
                    g_has_session = 0;
                    g_prev_context[0] = '\0';
                    focus_main = 0;
                    start_prompt_gen();
                } else if (b == UI_LEFT || b == UI_L2) {
                    g_followup_idx = (g_followup_idx + 3) % 4;
                } else if (b == UI_RIGHT || b == UI_R2) {
                    g_followup_idx = (g_followup_idx + 1) % 4;
                } else if (b == UI_UP && g_chat_scroll > 0) {
                    g_chat_scroll--;
                } else if (b == UI_DOWN && g_chat_scroll < max_chat_scroll(&fb)) {
                    g_chat_scroll++;
                } else if (b == UI_A || b == UI_START) {
                    if (g_followup_idx == 3) {
                        g_osk_mode = OSK_CHAT;
                        sub = SUB_AI_OSK;
                        g_custom_prompt[0] = '\0';
                        g_osk_r = -1;
                        g_osk_sug_idx = 0;
                    } else {
                        stop_prompt_gen();
                        run_llm_prompt(&fb, g_followups[g_followup_idx], cursor, in_fds, in_cnt, 1);
                    }
                }
            } else {
                if (b == UI_Y) start_prompt_gen();
                else if (b == UI_UP) cursor = (cursor + NUM_PROMPTS - 1) % NUM_PROMPTS;
                else if (b == UI_DOWN) cursor = (cursor + 1) % NUM_PROMPTS;
                else if (b == UI_A || b == UI_START) {
                    focus_main = 1;
                    stop_prompt_gen();
                    run_llm_prompt(&fb, g_home_prompts[cursor], cursor, in_fds, in_cnt, 0);
                }
            }
        } else if (rail == RAIL_MODELS) {
            if (b == UI_Y) scan_models();
            else if (g_model_count > 0) {
                if (b == UI_UP) cursor = (cursor + g_model_count - 1) % g_model_count;
                else if (b == UI_DOWN) cursor = (cursor + 1) % g_model_count;
                else if (b == UI_A || b == UI_START) {
                    if (g_selected_model != cursor) stop_llm_daemon();
                    g_selected_model = cursor;
                    g_has_session = 0;
                    rail = RAIL_AI;
                    cursor = 0;
                    start_prompt_gen();
                }
            }
        } else if (rail == RAIL_GAMES) {
            if (b == UI_LEFT || b == UI_UP) cursor = (cursor + 4) % 5;
            else if (b == UI_RIGHT || b == UI_DOWN) cursor = (cursor + 1) % 5;
            else if (b == UI_A || b == UI_START) {
                if (cursor == 0) {
                    launch_retro_game("/usr/lib/libretro/fceumm_libretro.so", "/usr/share/roms/nes/Tetris.nes", in_fds, in_cnt);
                } else if (cursor == 1) {
                    launch_retro_game("/usr/lib/libretro/fceumm_libretro.so", "/usr/share/roms/nes/Contra.nes", in_fds, in_cnt);
                } else if (cursor == 2) {
                    launch_retro_game("/usr/lib/libretro/fceumm_libretro.so", "/usr/share/roms/nes/LegendOfKage.nes", in_fds, in_cnt);
                } else if (cursor == 3) {
                    launch_retro_game("/usr/lib/libretro/fceumm_libretro.so", "/usr/share/roms/nes/CircusCharlie.nes", in_fds, in_cnt);
                } else if (cursor == 4) {
                    launch_retro_game("/usr/lib/libretro/gpsp_libretro.so", "/mnt/internal/roms/gba/PokemonEmerald.gba", in_fds, in_cnt);
                }
            }
        } else if (rail == RAIL_APPS) {
            if (b == UI_LEFT || b == UI_UP) cursor = (cursor + 3) % 4;
            else if (b == UI_RIGHT || b == UI_DOWN) cursor = (cursor + 1) % 4;
            else if (b == UI_A || b == UI_START) {
                if (cursor == 0) {
                    sub = SUB_GOOGLE;
                    g_goog_view = GOOG_HOME;
                    if (!g_goog_loaded) goog_load_discover(&fb, g_goog_topic_idx);
                } else if (cursor == 1) {
                    sub = SUB_YOUTUBE;
                    if (g_yt_count == 0) yt_search(&fb, in_fds, in_cnt, g_yt_query);
                } else if (cursor == 2) {
                    sub = SUB_INPUT_TEST;
                } else {
                    if (gol_population() == 0) { gol_clear(); gol_spawn_gun(2, 2); }
                    g_gol_running = 1;
                    sub = SUB_GOL;
                }
            }
        } else if (rail == RAIL_SYS) {
            if (b == UI_Y) g_theme_idx = 1 - g_theme_idx;
            else if (b == UI_LEFT || b == UI_UP) sys_cursor = (sys_cursor + 5) % 6;
            else if (b == UI_RIGHT || b == UI_DOWN) sys_cursor = (sys_cursor + 1) % 6;
            else if (b == UI_A || b == UI_START) {
                if (sys_cursor == 0) { wifi_scan_networks(); sub = SUB_WIFI; }
                else if (sys_cursor == 1) { bt_refresh_state(); bt_send_cmd("scan"); sub = SUB_BT; }
                else if (sys_cursor == 2) { scan_files(); sub = SUB_FILES; }
                else if (sys_cursor == 3) g_theme_idx = 1 - g_theme_idx;
                else if (sys_cursor == 4) { sync(); reboot(RB_AUTOBOOT); }
                else if (sys_cursor == 5) { sync(); reboot(RB_POWER_OFF); }
            }
        }
    }
    return 0;
}
