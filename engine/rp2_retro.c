#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../ui/hd_font.h"

#define RETRO_ENVIRONMENT_GET_CAN_DUPE 3
#define RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY 9
#define RETRO_ENVIRONMENT_SET_PIXEL_FORMAT 10
#define RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE 13
#define RETRO_ENVIRONMENT_GET_VARIABLE 15
#define RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE 17
#define RETRO_ENVIRONMENT_GET_LOG_INTERFACE 27
#define RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY 31
#define RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO 32
#define RETRO_ENVIRONMENT_SET_GEOMETRY 37
#define RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION 57
#define RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE 58

typedef void (*retro_log_printf_t)(int level, const char *fmt, ...);
typedef struct {
    retro_log_printf_t log;
} RetroLogCallback;

typedef struct {
    const char *library_name;
    const char *library_version;
    const char *valid_extensions;
    bool need_fullpath;
    bool block_extract;
} RetroSystemInfo;

typedef struct {
    const char *key;
    const char *value;
} RetroVariable;

#define RETRO_PIXEL_FORMAT_0RGB1555 0
#define RETRO_PIXEL_FORMAT_XRGB8888 1
#define RETRO_PIXEL_FORMAT_RGB565   2

#define RETRO_MEMORY_SAVE_RAM 0

#define RETRO_DEVICE_JOYPAD 1
#define RETRO_DEVICE_ID_JOYPAD_B      0
#define RETRO_DEVICE_ID_JOYPAD_Y      1
#define RETRO_DEVICE_ID_JOYPAD_SELECT 2
#define RETRO_DEVICE_ID_JOYPAD_START  3
#define RETRO_DEVICE_ID_JOYPAD_UP     4
#define RETRO_DEVICE_ID_JOYPAD_DOWN   5
#define RETRO_DEVICE_ID_JOYPAD_LEFT   6
#define RETRO_DEVICE_ID_JOYPAD_RIGHT  7
#define RETRO_DEVICE_ID_JOYPAD_A      8
#define RETRO_DEVICE_ID_JOYPAD_X      9
#define RETRO_DEVICE_ID_JOYPAD_L      10
#define RETRO_DEVICE_ID_JOYPAD_R      11

#define SPECIAL_HOME     -1
#define SPECIAL_FF_DOWN  -2
#define SPECIAL_FF_UP    -3

typedef struct {
    const char *path;
    const void *data;
    size_t size;
    const char *meta;
} RetroGameInfo;

typedef struct {
    bool (*set_eject_state)(bool ejected);
    bool (*get_eject_state)(void);
    unsigned (*get_image_index)(void);
    bool (*set_image_index)(unsigned index);
    unsigned (*get_num_images)(void);
    bool (*replace_image_index)(unsigned index, const RetroGameInfo *info);
    bool (*add_image_index)(void);
} RetroDiskControl;

typedef struct {
    bool (*set_eject_state)(bool ejected);
    bool (*get_eject_state)(void);
    unsigned (*get_image_index)(void);
    bool (*set_image_index)(unsigned index);
    unsigned (*get_num_images)(void);
    bool (*replace_image_index)(unsigned index, const RetroGameInfo *info);
    bool (*add_image_index)(void);
    bool (*set_initial_image)(unsigned index, const char *path);
    bool (*get_image_path)(unsigned index, char *path, size_t len);
    bool (*get_image_label)(unsigned index, char *label, size_t len);
} RetroDiskControlExt;

typedef struct {
    unsigned base_width;
    unsigned base_height;
    unsigned max_width;
    unsigned max_height;
    float aspect_ratio;
} RetroGameGeometry;

typedef struct {
    double fps;
    double sample_rate;
} RetroSystemTiming;

typedef struct {
    RetroGameGeometry geometry;
    RetroSystemTiming timing;
} RetroSystemAvInfo;

typedef bool (*retro_env_t)(unsigned cmd, void *data);
typedef void (*retro_video_cb_t)(const void *data, unsigned width, unsigned height, size_t pitch);
typedef void (*retro_audio_sample_t)(int16_t left, int16_t right);
typedef size_t (*retro_audio_batch_t)(const int16_t *data, size_t frames);
typedef void (*retro_input_poll_t)(void);
typedef int16_t (*retro_input_state_t)(unsigned port, unsigned device, unsigned index, unsigned id);

#define RETROID_IOCTL_ADD_GPIO 0x40046b01u
#define RETROID_IOCTL_ADD_ADC  0x40046b02u

typedef struct {
    int gpio;
    int joy_id;
} GpioJoy;

static const GpioJoy RP2_MAP[] = {
    { 11, RETRO_DEVICE_ID_JOYPAD_UP     },
    { 12, RETRO_DEVICE_ID_JOYPAD_DOWN   },
    { 73, RETRO_DEVICE_ID_JOYPAD_LEFT   },
    { 71, RETRO_DEVICE_ID_JOYPAD_RIGHT  },
    { 14, RETRO_DEVICE_ID_JOYPAD_A      },
    { 15, RETRO_DEVICE_ID_JOYPAD_B      },
    { 17, RETRO_DEVICE_ID_JOYPAD_X      },
    { 18, RETRO_DEVICE_ID_JOYPAD_Y      },
    { 75, RETRO_DEVICE_ID_JOYPAD_L      },
    { 21, RETRO_DEVICE_ID_JOYPAD_R      },
    { 67, SPECIAL_FF_DOWN               },
    { 20, SPECIAL_FF_UP                 },
    { 60, RETRO_DEVICE_ID_JOYPAD_SELECT },
    {  1, RETRO_DEVICE_ID_JOYPAD_START  },
    {  4, SPECIAL_HOME                  },
    { 22, RETRO_DEVICE_ID_JOYPAD_UP     },
    { 23, RETRO_DEVICE_ID_JOYPAD_DOWN   },
    { 25, RETRO_DEVICE_ID_JOYPAD_LEFT   },
    { 24, RETRO_DEVICE_ID_JOYPAD_RIGHT  }
};
#define RP2_GPIO_N ((int)(sizeof(RP2_MAP) / sizeof(RP2_MAP[0])))
#define RP2_TOTAL_N (RP2_GPIO_N + 2)

static int g_fb_fd = -1;
static uint8_t *g_fb_mem = NULL;
static uint8_t *g_fb_hw = NULL;
static struct fb_var_screeninfo g_vinfo;
static int g_fb_w = 640, g_fb_h = 480, g_y_off = 0, g_line_len = 640 * 4;
static size_t g_fb_sz = 0;
static uint32_t g_ro = 0, g_go = 8, g_bo = 16, g_ao = 24;
static uint32_t g_lut565[65536];
static uint32_t g_lut1555[32768];

static int g_pix_fmt = RETRO_PIXEL_FORMAT_0RGB1555;
static float g_aspect = 0.0f;
static int g_prev_dst_w = 0, g_prev_dst_h = 0;
static int g_rp2_fd = -1;
static uint8_t g_rp2_base[RP2_TOTAL_N];
static int g_rp2_ready = 0;
static int g_ev_fds[8];
static int g_ev_cnt = 0;
static int16_t g_joy[16];
static int16_t g_ev_joy[16];
static int g_quit = 0;
static int g_open_menu = 0;
static int g_home_prev = 0;
static int g_vol = 5;
static double g_vol_osd_until = 0.0;
static char g_toast_msg[48] = "";
static double g_toast_until = 0.0;
static int g_frame_no = 0;

static int g_ff_idx = 0;
static const int FF_LEVELS[4] = { 1, 2, 4, 8 };
static int g_ff_prev_up = 0;
static int g_ff_prev_dn = 0;
static int g_skip_av = 0;

static int g_aud_fd = -1;
static void *g_alsa_lib = NULL;
static void *g_alsa_pcm = NULL;
static int (*g_snd_open)(void **, const char *, int, int) = NULL;
static int (*g_snd_set_params)(void *, int, int, unsigned int, unsigned int, int, unsigned int) = NULL;
static long (*g_snd_writei)(void *, const void *, unsigned long) = NULL;
static int (*g_snd_recover)(void *, int, int) = NULL;
static int (*g_snd_drop)(void *) = NULL;
static int (*g_snd_prepare)(void *) = NULL;
static int (*g_snd_close)(void *) = NULL;
static int g_in_rate = 44100;
static int g_out_rate = 48000;
static double g_resamp_pos = 0.0;
static int16_t g_prev_l = 0;
static int16_t g_prev_r = 0;

static int g_shot_mode = 0;
static int g_shot_target = 0;
static int g_shot_start_at = -1;
static const char *g_shot_path = NULL;
static uint8_t *g_shot_rgba = NULL;
static int g_shot_w = 0, g_shot_h = 0;
static RetroDiskControlExt g_disk;
static int g_has_disk = 0;

static double mono_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static uint32_t pack_rgb(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)r << g_ro) | ((uint32_t)g << g_go) | ((uint32_t)b << g_bo) | (0xFFu << g_ao);
}

static void draw_rect(int x, int y, int w, int h, uint32_t col) {
    if (!g_fb_mem) return;
    for (int dy = 0; dy < h; dy++) {
        int py = y + dy;
        if (py < 0 || py >= g_fb_h) continue;
        uint32_t *row = (uint32_t *)(g_fb_mem + (size_t)(py + g_y_off) * (size_t)g_line_len);
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            if (px >= 0 && px < g_fb_w) row[px] = col;
        }
    }
}

static void blend_px(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (!g_fb_mem || x < 0 || x >= g_fb_w || y < 0 || y >= g_fb_h || a == 0) return;
    uint32_t *row = (uint32_t *)(g_fb_mem + (size_t)(y + g_y_off) * (size_t)g_line_len);
    uint32_t dst = row[x];
    uint8_t dr = (uint8_t)((dst >> g_ro) & 0xFF);
    uint8_t dg = (uint8_t)((dst >> g_go) & 0xFF);
    uint8_t db = (uint8_t)((dst >> g_bo) & 0xFF);
    uint32_t ia = 255u - a;
    uint8_t nr = (uint8_t)((r * a + dr * ia) / 255u);
    uint8_t ng = (uint8_t)((g * a + dg * ia) / 255u);
    uint8_t nb = (uint8_t)((b * a + db * ia) / 255u);
    row[x] = pack_rgb(nr, ng, nb);
}

static void draw_text(const HdFont *font, int x, int y, const char *s, uint8_t r, uint8_t g, uint8_t b) {
    int cx = x;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 32 || *p > 126) continue;
        const HdGlyph *gl = &font->glyphs[*p - 32];
        const uint8_t *bm = font->bitmap + gl->off;
        for (int gy = 0; gy < gl->h; gy++) {
            for (int gx = 0; gx < gl->w; gx++) {
                uint8_t a = bm[gy * gl->w + gx];
                if (a) blend_px(cx + gl->xoff + gx, y + gl->yoff + gy, r, g, b, a);
            }
        }
        cx += gl->adv;
    }
}

static void draw_toast_osd(void) {
    if (!g_toast_msg[0] || mono_now() > g_toast_until) return;
    int bw = 180, bh = 26;
    int bx = (g_fb_w - bw) / 2;
    int by = g_fb_h - 42;
    draw_rect(bx, by, bw, bh, pack_rgb(18, 22, 32));
    draw_rect(bx, by, bw, 1, pack_rgb(99, 179, 237));
    draw_rect(bx, by + bh - 1, bw, 1, pack_rgb(99, 179, 237));
    draw_rect(bx, by, 1, bh, pack_rgb(99, 179, 237));
    draw_rect(bx + bw - 1, by, 1, bh, pack_rgb(99, 179, 237));
    draw_text(&FONT_SM, bx + 16, by + 5, g_toast_msg, 235, 240, 248);
}

static void draw_ff_badge(int mult) {
    if (mult <= 1) return;
    uint32_t bg = pack_rgb(20, 24, 34);
    uint32_t fg = pack_rgb(90, 230, 140);
    int bx = g_fb_w - 64;
    int by = 10;
    draw_rect(bx, by, 54, 22, bg);
    draw_rect(bx, by, 54, 2, fg);
    draw_rect(bx, by + 20, 54, 2, fg);
    draw_rect(bx, by, 2, 22, fg);
    draw_rect(bx + 52, by, 2, 22, fg);
    int cx = bx + 8;
    int cy = by + 5;
    for (int t = 0; t < 2; t++) {
        int ox = cx + t * 9;
        for (int i = 0; i < 6; i++) {
            draw_rect(ox + i, cy + i, 2, 12 - 2 * i, fg);
        }
    }
    int nx = bx + 32;
    if (mult == 2) {
        draw_rect(nx, cy, 8, 2, fg);
        draw_rect(nx + 6, cy, 2, 6, fg);
        draw_rect(nx, cy + 5, 8, 2, fg);
        draw_rect(nx, cy + 5, 2, 6, fg);
        draw_rect(nx, cy + 10, 8, 2, fg);
    } else if (mult == 4) {
        draw_rect(nx, cy, 2, 7, fg);
        draw_rect(nx + 6, cy, 2, 12, fg);
        draw_rect(nx, cy + 5, 8, 2, fg);
    } else {
        draw_rect(nx, cy, 8, 2, fg);
        draw_rect(nx, cy + 5, 8, 2, fg);
        draw_rect(nx, cy + 10, 8, 2, fg);
        draw_rect(nx, cy, 2, 12, fg);
        draw_rect(nx + 6, cy, 2, 12, fg);
    }
    int xx = bx + 42;
    for (int i = 0; i < 6; i++) {
        draw_rect(xx + i, cy + 4 + i, 2, 2, fg);
        draw_rect(xx + 5 - i, cy + 4 + i, 2, 2, fg);
    }
}

static void draw_vol_osd(void) {
    if (mono_now() > g_vol_osd_until) return;
    uint32_t bg = pack_rgb(20, 24, 34);
    uint32_t bd = pack_rgb(90, 100, 120);
    uint32_t fg = (g_vol == 0) ? pack_rgb(230, 80, 80) : pack_rgb(100, 190, 255);
    int bx = 12, by = 10, bw = 110, bh = 18;
    draw_rect(bx, by, bw, bh, bg);
    draw_rect(bx, by, bw, 1, bd);
    draw_rect(bx, by + bh - 1, bw, 1, bd);
    draw_rect(bx, by, 1, bh, bd);
    draw_rect(bx + bw - 1, by, 1, bh, bd);
    int fill = (g_vol * (bw - 8)) / 15;
    if (fill > 0) draw_rect(bx + 4, by + 5, fill, bh - 10, fg);
}

static void save_vol_state(void) {
    FILE *f = fopen("/tmp/rp2_vol", "w");
    if (f) { fprintf(f, "%d\n", g_vol); fclose(f); }
    char c[64];
    snprintf(c, sizeof(c), "/usr/bin/rp2-audio vol %d >/dev/null 2>&1 &", g_vol);
    (void)system(c);
    g_vol_osd_until = mono_now() + 1.5;
}

static void load_vol_state(void) {
    FILE *f = fopen("/tmp/rp2_vol", "r");
    if (f) {
        int v = 5;
        if (fscanf(f, "%d", &v) == 1) {
            if (v < 0) v = 0;
            if (v > 15) v = 15;
            g_vol = v;
        }
        fclose(f);
    }
}

static int init_fb(void) {
    const char *paths[2] = { "/dev/fb0", "/dev/graphics/fb0" };
    for (int i = 0; i < 2; i++) {
        g_fb_fd = open(paths[i], O_RDWR | O_CLOEXEC);
        if (g_fb_fd >= 0) break;
    }
    if (g_fb_fd < 0) return -1;
    struct fb_fix_screeninfo finfo;
    if (ioctl(g_fb_fd, FBIOGET_FSCREENINFO, &finfo) != 0) return -1;
    if (ioctl(g_fb_fd, FBIOGET_VSCREENINFO, &g_vinfo) != 0) return -1;
    g_line_len = (int)finfo.line_length;
    int phys_h = (int)g_vinfo.yres;
    g_fb_w = (int)g_vinfo.xres;
    if (g_fb_w == 640 && phys_h == 800) {
        g_fb_h = 480;
        g_y_off = 160;
    } else {
        g_fb_h = phys_h;
        g_y_off = 0;
    }
    g_ro = g_vinfo.red.offset;
    g_go = g_vinfo.green.offset;
    g_bo = g_vinfo.blue.offset;
    g_ao = g_vinfo.transp.length ? g_vinfo.transp.offset : 24;
    g_fb_sz = (size_t)g_line_len * (size_t)phys_h;
    g_fb_mem = calloc(1, g_fb_sz);
    void *m = mmap(NULL, g_fb_sz, PROT_READ | PROT_WRITE, MAP_SHARED, g_fb_fd, 0);
    if (m != MAP_FAILED) {
        g_fb_hw = (uint8_t *)m;
        memset(g_fb_hw, 0, g_fb_sz);
    }
    for (int i = 0; i < 65536; i++) {
        uint8_t r = (uint8_t)(((i >> 11) & 0x1F) * 255 / 31);
        uint8_t g = (uint8_t)(((i >> 5) & 0x3F) * 255 / 63);
        uint8_t b = (uint8_t)((i & 0x1F) * 255 / 31);
        g_lut565[i] = pack_rgb(r, g, b);
    }
    for (int i = 0; i < 32768; i++) {
        uint8_t r = (uint8_t)(((i >> 10) & 0x1F) * 255 / 31);
        uint8_t g = (uint8_t)(((i >> 5) & 0x1F) * 255 / 31);
        uint8_t b = (uint8_t)((i & 0x1F) * 255 / 31);
        g_lut1555[i] = pack_rgb(r, g, b);
    }
    return 0;
}

static void present_fb(void) {
    if (!g_fb_mem || g_fb_fd < 0) return;
    size_t vis_off = (size_t)g_y_off * (size_t)g_line_len;
    size_t vis_sz = (size_t)g_fb_h * (size_t)g_line_len;
    if (g_fb_hw) memcpy(g_fb_hw + vis_off, g_fb_mem + vis_off, vis_sz);
    else (void)pwrite(g_fb_fd, g_fb_mem + vis_off, vis_sz, (off_t)vis_off);
    g_vinfo.yoffset = 0;
    g_vinfo.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
    ioctl(g_fb_fd, FBIOPAN_DISPLAY, &g_vinfo);
}

static int open_rp2_input(int retries) {
    if (g_rp2_fd >= 0) {
        close(g_rp2_fd);
        g_rp2_fd = -1;
        g_rp2_ready = 0;
    }
    int attempts = retries > 0 ? retries : 1;
    for (int i = 0; i < attempts; i++) {
        g_rp2_fd = open("/dev/retroid_input", O_RDONLY | O_CLOEXEC);
        if (g_rp2_fd >= 0) break;
        if (errno != EBUSY && errno != EINTR) break;
        if (i + 1 < attempts) usleep(10000);
    }
    if (g_rp2_fd < 0) return -1;
    for (int i = 0; i < RP2_GPIO_N; i++) {
        ioctl(g_rp2_fd, RETROID_IOCTL_ADD_GPIO, RP2_MAP[i].gpio);
    }
    ioctl(g_rp2_fd, RETROID_IOCTL_ADD_ADC, 1);
    ioctl(g_rp2_fd, RETROID_IOCTL_ADD_ADC, 12);
    FILE *bf = fopen("/tmp/rp2_base", "rb");
    if (bf && fread(g_rp2_base, 1, sizeof(g_rp2_base), bf) == sizeof(g_rp2_base)) {
        g_rp2_ready = 1;
    } else {
        uint8_t buf[RP2_TOTAL_N];
        if (read(g_rp2_fd, buf, sizeof(buf)) == RP2_TOTAL_N) {
            memcpy(g_rp2_base, buf, sizeof(buf));
            g_rp2_ready = 1;
        }
    }
    if (bf) fclose(bf);
    return g_rp2_ready ? 0 : -1;
}

static void init_input(void) {
    open_rp2_input(50);
    for (int i = 0; i < 8; i++) {
        char p[48];
        snprintf(p, sizeof(p), "/dev/input/event%d", i);
        int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) g_ev_fds[g_ev_cnt++] = fd;
    }
}

static void start_audio(int rate) {
    if (g_shot_mode || rate <= 0) return;
    g_in_rate = rate;
    g_resamp_pos = 0.0;
    if (access("/tmp/rp2_bt_audio", W_OK) == 0) {
        int bfd = open("/tmp/rp2_bt_audio", O_WRONLY | O_NONBLOCK);
        if (bfd >= 0) {
            g_aud_fd = bfd;
            return;
        }
    }
    if (access("/dev/snd/pcmC0D0p", F_OK) != 0) return;
    (void)system("/usr/bin/rp2-audio init >/dev/null 2>&1");
    char vcmd[64];
    snprintf(vcmd, sizeof(vcmd), "/usr/bin/rp2-audio vol %d >/dev/null 2>&1", g_vol);
    (void)system(vcmd);

    g_alsa_lib = dlopen("/usr/lib/libasound.so.2", RTLD_LAZY);
    if (!g_alsa_lib) g_alsa_lib = dlopen("libasound.so.2", RTLD_LAZY);
    if (!g_alsa_lib) return;
    g_snd_open = dlsym(g_alsa_lib, "snd_pcm_open");
    g_snd_set_params = dlsym(g_alsa_lib, "snd_pcm_set_params");
    g_snd_writei = dlsym(g_alsa_lib, "snd_pcm_writei");
    g_snd_recover = dlsym(g_alsa_lib, "snd_pcm_recover");
    g_snd_drop = dlsym(g_alsa_lib, "snd_pcm_drop");
    g_snd_prepare = dlsym(g_alsa_lib, "snd_pcm_prepare");
    g_snd_close = dlsym(g_alsa_lib, "snd_pcm_close");
    if (!g_snd_open || !g_snd_set_params || !g_snd_writei || !g_snd_recover || !g_snd_close) return;

    if (g_snd_open(&g_alsa_pcm, "hw:0,0", 0, 0) != 0) {
        g_alsa_pcm = NULL;
        return;
    }
    g_out_rate = 48000;
    if (g_snd_set_params(g_alsa_pcm, 2, 3, 2, (unsigned int)g_out_rate, 1, 60000) != 0) {
        g_snd_close(g_alsa_pcm);
        g_alsa_pcm = NULL;
    }
}

static void stop_audio(void) {
    if (g_aud_fd >= 0) { close(g_aud_fd); g_aud_fd = -1; }
    if (g_alsa_pcm) {
        if (g_snd_drop) g_snd_drop(g_alsa_pcm);
        if (g_snd_close) g_snd_close(g_alsa_pcm);
        g_alsa_pcm = NULL;
    }
    if (g_alsa_lib) { dlclose(g_alsa_lib); g_alsa_lib = NULL; }
}

static void log_cb(int level, const char *fmt, ...) {
    if (!g_shot_mode && level < 3) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

static char g_sys_dir[128] = "/mnt/sd/Games/BIOS";
static char g_save_dir[128] = "/mnt/sd/Games/Saves";
static char g_state_dir[128] = "/mnt/sd/Games/States";

static void ensure_dir_tree(const char *path) {
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0777);
            *p = '/';
        }
    }
    mkdir(tmp, 0777);
}

static void init_storage_dirs(void) {
    const char *bios_dirs[3] = { "/mnt/sd/Games/BIOS", "/mnt/sd/roms", "/mnt/internal/roms" };
    const char *bios_names[4] = { "scph5501.bin", "scph5500.bin", "scph5502.bin", "gba_bios.bin" };
    int found_bios = 0;
    for (int d = 0; d < 3 && !found_bios; d++) {
        for (int b = 0; b < 4; b++) {
            char p[256];
            snprintf(p, sizeof(p), "%s/%s", bios_dirs[d], bios_names[b]);
            if (access(p, R_OK) == 0) {
                snprintf(g_sys_dir, sizeof(g_sys_dir), "%s", bios_dirs[d]);
                found_bios = 1;
                break;
            }
        }
    }
    if (!found_bios) {
        if (access("/mnt/sd/Games", W_OK) == 0 || access("/mnt/sd", W_OK) == 0) {
            snprintf(g_sys_dir, sizeof(g_sys_dir), "/mnt/sd/Games/BIOS");
        } else {
            snprintf(g_sys_dir, sizeof(g_sys_dir), "/mnt/internal/roms");
        }
    }
    if (access("/mnt/sd", W_OK) == 0) {
        snprintf(g_save_dir, sizeof(g_save_dir), "/mnt/sd/Games/Saves");
        snprintf(g_state_dir, sizeof(g_state_dir), "/mnt/sd/Games/States");
    } else {
        snprintf(g_save_dir, sizeof(g_save_dir), "/mnt/internal/roms/saves");
        snprintf(g_state_dir, sizeof(g_state_dir), "/mnt/internal/roms/states");
    }
}

static bool env_cb(unsigned cmd, void *data) {
    switch (cmd) {
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
            g_pix_fmt = *(const int *)data;
            return true;
        case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION:
            if (data) *(unsigned *)data = 1;
            return true;
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE:
            memset(&g_disk, 0, sizeof(g_disk));
            if (data) {
                memcpy(&g_disk, data, sizeof(g_disk));
                g_has_disk = 1;
            } else {
                g_has_disk = 0;
            }
            return true;
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE:
            memset(&g_disk, 0, sizeof(g_disk));
            if (data) {
                const RetroDiskControl *dc = (const RetroDiskControl *)data;
                g_disk.set_eject_state = dc->set_eject_state;
                g_disk.get_eject_state = dc->get_eject_state;
                g_disk.get_image_index = dc->get_image_index;
                g_disk.set_image_index = dc->set_image_index;
                g_disk.get_num_images = dc->get_num_images;
                g_disk.replace_image_index = dc->replace_image_index;
                g_disk.add_image_index = dc->add_image_index;
                g_has_disk = 1;
            } else {
                g_has_disk = 0;
            }
            return true;
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            *(const char **)data = g_sys_dir;
            return true;
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            *(const char **)data = g_save_dir;
            return true;
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            *(bool *)data = true;
            return true;
        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
            *(bool *)data = false;
            return true;
        case RETRO_ENVIRONMENT_GET_VARIABLE: {
            RetroVariable *v = (RetroVariable *)data;
            if (!v || !v->key) return false;
            if (strcmp(v->key, "fceumm_turbo_enable") == 0) { v->value = "Player 1"; return true; }
            if (strcmp(v->key, "fceumm_turbo_delay") == 0) { v->value = "3"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_drc") == 0) { v->value = "enabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_frameskip_type") == 0) { v->value = "disabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_frameskip") == 0) { v->value = "0"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_bios") == 0) { v->value = "auto"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_show_bios_bootlogo") == 0) { v->value = "enabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_spu_reverb") == 0) { v->value = "enabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_spu_interpolation") == 0) { v->value = "simple"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_spu_thread") == 0) { v->value = "disabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_noxadecoding") == 0) { v->value = "enabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_nocdaudio") == 0) { v->value = "enabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_neon_interlace_enable") == 0) { v->value = "disabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_neon_enhancement_enable") == 0) { v->value = "disabled"; return true; }
            if (strcmp(v->key, "pcsx_rearmed_duping_enable") == 0) { v->value = "enabled"; return true; }
            v->value = NULL;
            return false;
        }
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
            RetroLogCallback *cb = (RetroLogCallback *)data;
            if (cb) cb->log = log_cb;
            return true;
        }
        case RETRO_ENVIRONMENT_SET_GEOMETRY: {
            const RetroGameGeometry *geo = (const RetroGameGeometry *)data;
            if (geo && geo->aspect_ratio > 0.5f) g_aspect = geo->aspect_ratio;
            return true;
        }
        case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: {
            const RetroSystemAvInfo *av = (const RetroSystemAvInfo *)data;
            if (av && av->timing.sample_rate > 8000.0) {
                g_in_rate = (int)av->timing.sample_rate;
            }
            if (av && av->geometry.aspect_ratio > 0.5f) {
                g_aspect = av->geometry.aspect_ratio;
            }
            return true;
        }
        default:
            return false;
    }
}

static inline uint32_t unpack_pix(const uint8_t *row, int x, uint8_t *or_, uint8_t *og_, uint8_t *ob_) {
    uint8_t r, g, b;
    if (g_pix_fmt == RETRO_PIXEL_FORMAT_RGB565) {
        uint16_t p = ((const uint16_t *)row)[x];
        r = (uint8_t)(((p >> 11) & 0x1F) * 255 / 31);
        g = (uint8_t)(((p >> 5) & 0x3F) * 255 / 63);
        b = (uint8_t)((p & 0x1F) * 255 / 31);
    } else if (g_pix_fmt == RETRO_PIXEL_FORMAT_XRGB8888) {
        uint32_t p = ((const uint32_t *)row)[x];
        r = (uint8_t)((p >> 16) & 0xFF);
        g = (uint8_t)((p >> 8) & 0xFF);
        b = (uint8_t)(p & 0xFF);
    } else {
        uint16_t p = ((const uint16_t *)row)[x];
        r = (uint8_t)(((p >> 10) & 0x1F) * 255 / 31);
        g = (uint8_t)(((p >> 5) & 0x1F) * 255 / 31);
        b = (uint8_t)((p & 0x1F) * 255 / 31);
    }
    if (or_) { *or_ = r; *og_ = g; *ob_ = b; }
    return ((uint32_t)r << g_ro) | ((uint32_t)g << g_go) | ((uint32_t)b << g_bo) | (0xFFu << g_ao);
}

static int current_ff(void) {
    return FF_LEVELS[g_ff_idx];
}

static void video_cb(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (!data || width == 0 || height == 0) return;
    if (g_shot_mode) {
        if (g_frame_no >= g_shot_target) {
            g_shot_w = (int)width;
            g_shot_h = (int)height;
            g_shot_rgba = malloc((size_t)width * (size_t)height * 4);
            if (g_shot_rgba) {
                for (unsigned y = 0; y < height; y++) {
                    const uint8_t *row = (const uint8_t *)data + y * pitch;
                    uint8_t *dst = g_shot_rgba + (size_t)y * width * 4;
                    for (unsigned x = 0; x < width; x++) {
                        uint8_t r, g, b;
                        unpack_pix(row, (int)x, &r, &g, &b);
                        dst[x * 4 + 0] = r;
                        dst[x * 4 + 1] = g;
                        dst[x * 4 + 2] = b;
                        dst[x * 4 + 3] = 255;
                    }
                }
            }
            g_quit = 1;
        }
        return;
    }
    if (g_skip_av || !g_fb_mem) return;

    float ar = (g_aspect > 0.5f && g_aspect < 3.0f) ? g_aspect : ((float)width / (float)height);
    if (ar >= 1.10f && ar <= 1.40f) ar = 4.0f / 3.0f;
    int dst_h = g_fb_h;
    int dst_w = (int)((float)dst_h * ar + 0.5f);
    if (dst_w > g_fb_w) {
        dst_w = g_fb_w;
        dst_h = (int)((float)dst_w / ar + 0.5f);
    }
    if (dst_w > g_fb_w) dst_w = g_fb_w;
    if (dst_h > g_fb_h) dst_h = g_fb_h;
    if (dst_w != g_prev_dst_w || dst_h != g_prev_dst_h) {
        size_t vis_off = (size_t)g_y_off * (size_t)g_line_len;
        size_t vis_sz = (size_t)g_fb_h * (size_t)g_line_len;
        memset(g_fb_mem + vis_off, 0, vis_sz);
        g_prev_dst_w = dst_w;
        g_prev_dst_h = dst_h;
    }
    int x0 = (g_fb_w - dst_w) / 2;
    int y0 = (g_fb_h - dst_h) / 2;

    int xmap[640];
    for (int dx = 0; dx < dst_w; dx++) {
        xmap[dx] = (dx * (int)width) / dst_w;
    }

    int exact2x = (dst_w == (int)width * 2 && dst_h == (int)height * 2);
    int prev_sy = -1;
    uint32_t *prev_dst = NULL;

    for (int dy = 0; dy < dst_h; dy++) {
        int sy = (dy * (int)height) / dst_h;
        uint32_t *dst = (uint32_t *)(g_fb_mem + (size_t)(y0 + dy + g_y_off) * (size_t)g_line_len) + x0;
        if (sy == prev_sy && prev_dst) {
            memcpy(dst, prev_dst, (size_t)dst_w * 4);
            continue;
        }
        const uint8_t *src = (const uint8_t *)data + (size_t)sy * pitch;
        if (g_pix_fmt == RETRO_PIXEL_FORMAT_RGB565) {
            const uint16_t *s16 = (const uint16_t *)src;
            if (exact2x) {
                for (unsigned x = 0; x < width; x++) {
                    uint32_t c = g_lut565[s16[x]];
                    dst[x * 2] = c;
                    dst[x * 2 + 1] = c;
                }
            } else {
                for (int dx = 0; dx < dst_w; dx++) dst[dx] = g_lut565[s16[xmap[dx]]];
            }
        } else if (g_pix_fmt == RETRO_PIXEL_FORMAT_XRGB8888) {
            const uint32_t *s32 = (const uint32_t *)src;
            if (g_ro == 0 && g_go == 8 && g_bo == 16) {
                if (exact2x) {
                    for (unsigned x = 0; x < width; x++) {
                        uint32_t p = s32[x];
                        uint32_t c = ((p & 0xFFu) << 16) | (p & 0xFF00u) | ((p >> 16) & 0xFFu) | 0xFF000000u;
                        dst[x * 2] = c;
                        dst[x * 2 + 1] = c;
                    }
                } else {
                    for (int dx = 0; dx < dst_w; dx++) {
                        uint32_t p = s32[xmap[dx]];
                        dst[dx] = ((p & 0xFFu) << 16) | (p & 0xFF00u) | ((p >> 16) & 0xFFu) | 0xFF000000u;
                    }
                }
            } else {
                for (int dx = 0; dx < dst_w; dx++) dst[dx] = unpack_pix(src, xmap[dx], NULL, NULL, NULL);
            }
        } else {
            const uint16_t *s16 = (const uint16_t *)src;
            for (int dx = 0; dx < dst_w; dx++) dst[dx] = g_lut1555[s16[xmap[dx]] & 0x7FFFu];
        }
        prev_sy = sy;
        prev_dst = dst;
    }
    draw_ff_badge(current_ff());
    draw_vol_osd();
    draw_toast_osd();
    present_fb();
}

static inline int16_t scale_sample(int16_t s) {
    if (g_vol <= 0) return 0;
    if (g_vol >= 15) return s;
    int32_t gain = (g_vol * g_vol * 256) / 225;
    return (int16_t)(((int32_t)s * gain) >> 8);
}

static void write_alsa_frames(const int16_t *buf, size_t frames) {
    if (!g_alsa_pcm || !g_snd_writei || frames == 0) return;
    size_t off = 0;
    int errs = 0;
    while (off < frames) {
        long w = g_snd_writei(g_alsa_pcm, buf + off * 2, (unsigned long)(frames - off));
        if (w < 0) {
            if (++errs > 4 || g_snd_recover(g_alsa_pcm, (int)w, 1) < 0) break;
        } else if (w == 0) {
            break;
        } else {
            errs = 0;
            off += (size_t)w;
        }
    }
}

static void audio_sample_cb(int16_t left, int16_t right) {
    if (g_skip_av) return;
    int16_t s[2] = { scale_sample(left), scale_sample(right) };
    if (g_alsa_pcm) {
        write_alsa_frames(s, 1);
    } else if (g_aud_fd >= 0) {
        ssize_t w = write(g_aud_fd, s, sizeof(s));
        (void)w;
    }
}

static size_t audio_batch_cb(const int16_t *data, size_t frames) {
    if (g_skip_av || !data || frames == 0) return frames;
    if (g_alsa_pcm) {
        int16_t buf[2048];
        if (g_in_rate == g_out_rate) {
            size_t off = 0;
            while (off < frames) {
                size_t chunk = frames - off;
                if (chunk > 1024) chunk = 1024;
                for (size_t i = 0; i < chunk * 2; i++) {
                    buf[i] = scale_sample(data[off * 2 + i]);
                }
                write_alsa_frames(buf, chunk);
                off += chunk;
            }
        } else {
            double step = (double)g_in_rate / (double)g_out_rate;
            size_t out_n = 0;
            while (g_resamp_pos < (double)frames) {
                int i0 = (int)g_resamp_pos;
                double frac = g_resamp_pos - (double)i0;
                int16_t l0 = (i0 < 0) ? g_prev_l : data[i0 * 2 + 0];
                int16_t r0 = (i0 < 0) ? g_prev_r : data[i0 * 2 + 1];
                int i1 = i0 + 1;
                if (i1 >= (int)frames) i1 = (int)frames - 1;
                int16_t l1 = data[i1 * 2 + 0];
                int16_t r1 = data[i1 * 2 + 1];
                int32_t sl = (int32_t)((double)l0 + ((double)l1 - (double)l0) * frac);
                int32_t sr = (int32_t)((double)r0 + ((double)r1 - (double)r0) * frac);
                buf[out_n * 2 + 0] = scale_sample((int16_t)sl);
                buf[out_n * 2 + 1] = scale_sample((int16_t)sr);
                out_n++;
                g_resamp_pos += step;
                if (out_n == 1024) {
                    write_alsa_frames(buf, out_n);
                    out_n = 0;
                }
            }
            g_resamp_pos -= (double)frames;
            g_prev_l = data[(frames - 1) * 2 + 0];
            g_prev_r = data[(frames - 1) * 2 + 1];
            if (out_n > 0) write_alsa_frames(buf, out_n);
        }
        return frames;
    }
    if (g_aud_fd >= 0) {
        int16_t buf[2048];
        if (g_in_rate == 44100) {
            size_t off = 0;
            while (off < frames) {
                size_t chunk = frames - off;
                if (chunk > 1024) chunk = 1024;
                for (size_t i = 0; i < chunk * 2; i++) {
                    buf[i] = scale_sample(data[off * 2 + i]);
                }
                ssize_t w = write(g_aud_fd, buf, chunk * 4);
                (void)w;
                off += chunk;
            }
        } else {
            double step = (double)g_in_rate / 44100.0;
            size_t out_n = 0;
            while (g_resamp_pos < (double)frames) {
                size_t idx = (size_t)g_resamp_pos;
                if (idx >= frames) idx = frames - 1;
                buf[out_n * 2 + 0] = scale_sample(data[idx * 2 + 0]);
                buf[out_n * 2 + 1] = scale_sample(data[idx * 2 + 1]);
                out_n++;
                g_resamp_pos += step;
                if (out_n == 1024) {
                    ssize_t w = write(g_aud_fd, buf, out_n * 4);
                    (void)w;
                    out_n = 0;
                }
            }
            g_resamp_pos -= (double)frames;
            if (out_n > 0) {
                ssize_t w = write(g_aud_fd, buf, out_n * 4);
                (void)w;
            }
        }
    }
    return frames;
}

static void input_poll_cb(void) {
    memset(g_joy, 0, sizeof(g_joy));
    if (g_shot_mode) {
        if (g_shot_start_at > 0 && g_frame_no >= g_shot_start_at && g_frame_no < g_shot_start_at + 10) {
            g_joy[RETRO_DEVICE_ID_JOYPAD_START] = 1;
        }
        return;
    }
    int up_down = 0;
    int dn_down = 0;
    int home_down = 0;
    if (g_rp2_fd < 0 && (g_frame_no % 30) == 0 && access("/dev/retroid_input", R_OK) == 0) {
        open_rp2_input(1);
    }
    if (g_rp2_fd >= 0 && g_rp2_ready) {
        uint8_t cur[RP2_TOTAL_N];
        if (read(g_rp2_fd, cur, sizeof(cur)) == RP2_TOTAL_N) {
            for (int i = 0; i < RP2_GPIO_N; i++) {
                if (cur[i] != g_rp2_base[i]) {
                    int j = RP2_MAP[i].joy_id;
                    if (j == SPECIAL_HOME) home_down = 1;
                    else if (j == SPECIAL_FF_DOWN) dn_down = 1;
                    else if (j == SPECIAL_FF_UP) up_down = 1;
                    else g_joy[j] = 1;
                }
            }
            int ax = (int)cur[RP2_GPIO_N + 0] - (int)g_rp2_base[RP2_GPIO_N + 0];
            int ay = (int)cur[RP2_GPIO_N + 1] - (int)g_rp2_base[RP2_GPIO_N + 1];
            if (ax < -30) g_joy[RETRO_DEVICE_ID_JOYPAD_RIGHT] = 1;
            else if (ax > 30) g_joy[RETRO_DEVICE_ID_JOYPAD_LEFT] = 1;
            if (ay < -30) g_joy[RETRO_DEVICE_ID_JOYPAD_DOWN] = 1;
            else if (ay > 30) g_joy[RETRO_DEVICE_ID_JOYPAD_UP] = 1;
        }
    }
    if (home_down && !g_home_prev) g_open_menu = 1;
    g_home_prev = home_down;
    if (up_down && !g_ff_prev_up && g_ff_idx < 3) g_ff_idx++;
    if (dn_down && !g_ff_prev_dn && g_ff_idx > 0) g_ff_idx--;
    g_ff_prev_up = up_down;
    g_ff_prev_dn = dn_down;

    for (int i = 0; i < g_ev_cnt; i++) {
        struct input_event ev;
        while (read(g_ev_fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_KEY) {
                int16_t v = (ev.value != 0) ? 1 : 0;
                if (ev.code == BTN_EAST || ev.code == KEY_Z) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_A] = v;
                else if (ev.code == BTN_SOUTH || ev.code == KEY_X) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_B] = v;
                else if (ev.code == BTN_NORTH || ev.code == KEY_A) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_X] = v;
                else if (ev.code == BTN_WEST || ev.code == KEY_S) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_Y] = v;
                else if (ev.code == BTN_TL || ev.code == KEY_Q) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_L] = v;
                else if (ev.code == BTN_TR || ev.code == KEY_W) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_R] = v;
                else if (ev.code == BTN_SELECT || ev.code == KEY_LEFTSHIFT || ev.code == KEY_RIGHTSHIFT) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_SELECT] = v;
                else if (ev.code == BTN_START || ev.code == KEY_ENTER) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_START] = v;
                else if (ev.code == BTN_DPAD_UP || ev.code == KEY_UP) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_UP] = v;
                else if (ev.code == BTN_DPAD_DOWN || ev.code == KEY_DOWN) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_DOWN] = v;
                else if (ev.code == BTN_DPAD_LEFT || ev.code == KEY_LEFT) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_LEFT] = v;
                else if (ev.code == BTN_DPAD_RIGHT || ev.code == KEY_RIGHT) g_ev_joy[RETRO_DEVICE_ID_JOYPAD_RIGHT] = v;
                else if (ev.value == 1) {
                    if (ev.code == KEY_HOME || ev.code == KEY_ESC || ev.code == KEY_H || ev.code == BTN_MODE) g_open_menu = 1;
                    else if ((ev.code == BTN_TR2 || ev.code == KEY_2) && g_ff_idx < 3) g_ff_idx++;
                    else if ((ev.code == BTN_TL2 || ev.code == KEY_1) && g_ff_idx > 0) g_ff_idx--;
                    else if (ev.code == KEY_VOLUMEUP || ev.code == KEY_EQUAL) {
                        if (g_vol < 15) g_vol++;
                        save_vol_state();
                    } else if (ev.code == KEY_VOLUMEDOWN || ev.code == KEY_BACK || ev.code == KEY_MINUS) {
                        if (g_vol > 0) g_vol--;
                        save_vol_state();
                    }
                } else if (ev.value == 2) {
                    if (ev.code == KEY_VOLUMEUP || ev.code == KEY_EQUAL) { if (g_vol < 15) g_vol++; save_vol_state(); }
                    else if (ev.code == KEY_VOLUMEDOWN || ev.code == KEY_BACK || ev.code == KEY_MINUS) { if (g_vol > 0) g_vol--; save_vol_state(); }
                }
            } else if (ev.type == EV_ABS) {
                if (ev.code == ABS_HAT0X) {
                    g_ev_joy[RETRO_DEVICE_ID_JOYPAD_LEFT] = (ev.value < 0) ? 1 : 0;
                    g_ev_joy[RETRO_DEVICE_ID_JOYPAD_RIGHT] = (ev.value > 0) ? 1 : 0;
                } else if (ev.code == ABS_HAT0Y) {
                    g_ev_joy[RETRO_DEVICE_ID_JOYPAD_UP] = (ev.value < 0) ? 1 : 0;
                    g_ev_joy[RETRO_DEVICE_ID_JOYPAD_DOWN] = (ev.value > 0) ? 1 : 0;
                }
            }
        }
    }
    for (int i = 0; i < 16; i++) {
        if (g_ev_joy[i]) g_joy[i] = 1;
    }
}

static int16_t input_state_cb(unsigned port, unsigned device, unsigned index, unsigned id) {
    (void)index;
    if (port != 0 || (device & 0xFFu) != RETRO_DEVICE_JOYPAD || id >= 16) return 0;
    return g_joy[id];
}

static void build_save_path(const char *rom_path, char *out, size_t out_sz) {
    const char *base = strrchr(rom_path, '/');
    base = base ? (base + 1) : rom_path;
    char sd_p[256], legacy_p[256];
    snprintf(sd_p, sizeof(sd_p), "%s/%s.srm", g_save_dir, base);
    snprintf(legacy_p, sizeof(legacy_p), "/mnt/internal/roms/saves/%s.srm", base);
    if (access(sd_p, R_OK) == 0) snprintf(out, out_sz, "%s", sd_p);
    else if (access(legacy_p, R_OK) == 0) snprintf(out, out_sz, "%s", legacy_p);
    else snprintf(out, out_sz, "%s", sd_p);
}

static void load_sram(const char *srm_path, void *(*get_mem)(unsigned), size_t (*get_sz)(unsigned)) {
    if (!get_mem || !get_sz) return;
    size_t sz = get_sz(RETRO_MEMORY_SAVE_RAM);
    void *ptr = get_mem(RETRO_MEMORY_SAVE_RAM);
    if (!ptr || sz == 0) return;
    FILE *f = fopen(srm_path, "rb");
    if (!f) return;
    (void)fread(ptr, 1, sz, f);
    fclose(f);
}

static void save_sram(const char *srm_path, void *(*get_mem)(unsigned), size_t (*get_sz)(unsigned)) {
    if (!get_mem || !get_sz) return;
    size_t sz = get_sz(RETRO_MEMORY_SAVE_RAM);
    void *ptr = get_mem(RETRO_MEMORY_SAVE_RAM);
    if (!ptr || sz == 0) return;
    char dir[256];
    snprintf(dir, sizeof(dir), "%s", srm_path);
    char *sl = strrchr(dir, '/');
    if (sl) { *sl = '\0'; ensure_dir_tree(dir); }
    FILE *f = fopen(srm_path, "wb");
    if (!f) return;
    fwrite(ptr, 1, sz, f);
    fflush(f);
    fsync(fileno(f));
    fclose(f);
}

static void build_state_path(const char *rom_path, char *out, size_t out_sz) {
    const char *base = strrchr(rom_path, '/');
    base = base ? (base + 1) : rom_path;
    char sd_p[256], legacy_p[256];
    snprintf(sd_p, sizeof(sd_p), "%s/%s.state", g_state_dir, base);
    snprintf(legacy_p, sizeof(legacy_p), "/mnt/internal/roms/states/%s.state", base);
    if (access(sd_p, R_OK) == 0) snprintf(out, out_sz, "%s", sd_p);
    else if (access(legacy_p, R_OK) == 0) snprintf(out, out_sz, "%s", legacy_p);
    else snprintf(out, out_sz, "%s", sd_p);
}

static int do_save_state(const char *state_path, size_t (*r_ser_sz)(void), bool (*r_ser)(void *, size_t)) {
    if (!r_ser_sz || !r_ser) return 0;
    size_t sz = r_ser_sz();
    if (sz == 0) return 0;
    void *buf = malloc(sz);
    if (!buf) return 0;
    int ok = 0;
    if (r_ser(buf, sz)) {
        char dir[256];
        snprintf(dir, sizeof(dir), "%s", state_path);
        char *sl = strrchr(dir, '/');
        if (sl) { *sl = '\0'; ensure_dir_tree(dir); }
        FILE *f = fopen(state_path, "wb");
        if (f) {
            if (fwrite(buf, 1, sz, f) == sz) {
                fflush(f);
                fsync(fileno(f));
                ok = 1;
            }
            fclose(f);
        }
    }
    free(buf);
    return ok;
}

static int do_load_state(const char *state_path, bool (*r_unser)(const void *, size_t)) {
    if (!r_unser) return 0;
    FILE *f = fopen(state_path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return 0; }
    void *buf = malloc((size_t)sz);
    if (!buf) { fclose(f); return 0; }
    int ok = 0;
    if (fread(buf, 1, (size_t)sz, f) == (size_t)sz) {
        ok = r_unser(buf, (size_t)sz) ? 1 : 0;
    }
    fclose(f);
    free(buf);
    return ok;
}

static void wait_buttons_release(void) {
    if (g_rp2_fd < 0 || !g_rp2_ready) return;
    for (int t = 0; t < 25; t++) {
        uint8_t cur[RP2_TOTAL_N];
        if (read(g_rp2_fd, cur, sizeof(cur)) != RP2_TOTAL_N) break;
        int any = 0;
        for (int i = 0; i < RP2_GPIO_N; i++) {
            if (cur[i] != g_rp2_base[i]) { any = 1; break; }
        }
        if (!any) break;
        usleep(12000);
    }
}

static void build_disc_path(const char *rom_path, char *out, size_t out_sz) {
    const char *base = strrchr(rom_path, '/');
    base = base ? (base + 1) : rom_path;
    char sd_p[256], legacy_p[256];
    snprintf(sd_p, sizeof(sd_p), "%s/%s.disc", g_save_dir, base);
    snprintf(legacy_p, sizeof(legacy_p), "/mnt/internal/roms/saves/%s.disc", base);
    if (access(sd_p, R_OK) == 0) snprintf(out, out_sz, "%s", sd_p);
    else if (access(legacy_p, R_OK) == 0) snprintf(out, out_sz, "%s", legacy_p);
    else snprintf(out, out_sz, "%s", sd_p);
}

static void save_active_disc(const char *disc_path) {
    if (!g_has_disk || !g_disk.get_num_images || !g_disk.get_image_index) return;
    unsigned n = g_disk.get_num_images();
    if (n <= 1) return;
    unsigned idx = g_disk.get_image_index();
    char img_path[512] = "";
    if (g_disk.get_image_path) g_disk.get_image_path(idx, img_path, sizeof(img_path));
    char dir[256];
    snprintf(dir, sizeof(dir), "%s", disc_path);
    char *sl = strrchr(dir, '/');
    if (sl) { *sl = '\0'; ensure_dir_tree(dir); }
    FILE *f = fopen(disc_path, "w");
    if (!f) return;
    fprintf(f, "%u\n%s\n", idx, img_path);
    fclose(f);
}

static void load_initial_disc(const char *disc_path) {
    if (!g_has_disk || !g_disk.set_initial_image) return;
    FILE *f = fopen(disc_path, "r");
    if (!f) return;
    unsigned idx = 0;
    char img_path[512] = "";
    if (fscanf(f, "%u\n", &idx) == 1 && fgets(img_path, sizeof(img_path), f)) {
        size_t len = strlen(img_path);
        while (len > 0 && (img_path[len - 1] == '\n' || img_path[len - 1] == '\r')) img_path[--len] = '\0';
        if (img_path[0]) g_disk.set_initial_image(idx, img_path);
    }
    fclose(f);
}

static int switch_disc_to(unsigned target, const char *disc_path) {
    if (!g_has_disk || !g_disk.set_eject_state || !g_disk.set_image_index || !g_disk.get_num_images) return 0;
    if (target >= g_disk.get_num_images()) return 0;
    g_disk.set_eject_state(true);
    bool ok = g_disk.set_image_index(target);
    g_disk.set_eject_state(false);
    if (ok) save_active_disc(disc_path);
    return ok ? 1 : 0;
}

static int run_home_menu(const char *state_path,
                         const char *disc_path,
                         size_t (*r_ser_sz)(void),
                         bool (*r_ser)(void *, size_t),
                         bool (*r_unser)(const void *, size_t)) {
    if (!g_fb_mem) return 0;
    size_t vis_off = (size_t)g_y_off * (size_t)g_line_len;
    size_t vis_sz = (size_t)g_fb_h * (size_t)g_line_len;
    uint8_t *snap = malloc(vis_sz);
    if (!snap) return 0;
    memcpy(snap, g_fb_mem + vis_off, vis_sz);

    for (size_t i = 0; i < vis_sz; i += 4) {
        snap[i + 0] = (uint8_t)(snap[i + 0] >> 1);
        snap[i + 1] = (uint8_t)(snap[i + 1] >> 1);
        snap[i + 2] = (uint8_t)(snap[i + 2] >> 1);
    }

    unsigned num_discs = (g_has_disk && g_disk.get_num_images) ? g_disk.get_num_images() : 0;
    unsigned cur_disc = (num_discs > 1 && g_disk.get_image_index) ? g_disk.get_image_index() : 0;
    unsigned next_disc = (num_discs > 1) ? ((cur_disc + 1) % num_discs) : 0;
    int multi_disc = (num_discs > 1);
    int item_cnt = multi_disc ? 5 : 4;
    int sel = 0;
    int has_state = (access(state_path, R_OK) == 0);
    int prev_u = 0, prev_d = 0, prev_l = 0, prev_r = 0, prev_a = 0, prev_b = 0, prev_h = 1;
    int action = 0;

    wait_buttons_release();
    prev_h = 0;

    while (1) {
        memcpy(g_fb_mem + vis_off, snap, vis_sz);
        int cw = 296, ch = multi_disc ? 286 : 248;
        int cx = (g_fb_w - cw) / 2;
        int cy = (g_fb_h - ch) / 2;
        draw_rect(cx, cy, cw, ch, pack_rgb(18, 22, 31));
        draw_rect(cx, cy, cw, 2, pack_rgb(66, 80, 108));
        draw_rect(cx, cy + ch - 2, cw, 2, pack_rgb(66, 80, 108));
        draw_rect(cx, cy, 2, ch, pack_rgb(66, 80, 108));
        draw_rect(cx + cw - 2, cy, 2, ch, pack_rgb(66, 80, 108));

        draw_text(&FONT_MD, cx + 20, cy + 16, "GAME MENU", 238, 243, 250);
        char hdr_r[32];
        if (multi_disc) snprintf(hdr_r, sizeof(hdr_r), "Disc %u / %u", cur_disc + 1, num_discs);
        else snprintf(hdr_r, sizeof(hdr_r), "%s", has_state ? "State Saved" : "No State");
        draw_text(&FONT_XS, cx + cw - 96, cy + 20, hdr_r,
                  (multi_disc || has_state) ? 90 : 120,
                  (multi_disc || has_state) ? 220 : 132,
                  (multi_disc || has_state) ? 140 : 152);
        draw_rect(cx + 16, cy + 44, cw - 32, 1, pack_rgb(44, 54, 74));

        char disc_lbl[48];
        snprintf(disc_lbl, sizeof(disc_lbl), "Switch Disc (%u -> %u)", cur_disc + 1, next_disc + 1);
        const char *items[5] = {
            "Resume Game",
            "Save State",
            "Load State",
            multi_disc ? disc_lbl : "Exit Game",
            "Exit Game"
        };

        for (int i = 0; i < item_cnt; i++) {
            int ry = cy + 56 + i * 38;
            if (i == sel) {
                draw_rect(cx + 16, ry, cw - 32, 32, pack_rgb(38, 52, 78));
                draw_rect(cx + 16, ry, 4, 32, pack_rgb(99, 179, 237));
                draw_text(&FONT_SM, cx + 32, ry + 8, items[i], 242, 246, 252);
            } else {
                draw_rect(cx + 16, ry, cw - 32, 32, pack_rgb(24, 29, 41));
                draw_text(&FONT_SM, cx + 32, ry + 8, items[i], 150, 162, 184);
            }
        }
        draw_rect(cx + 16, cy + ch - 34, cw - 32, 1, pack_rgb(44, 54, 74));
        draw_text(&FONT_XS, cx + 20, cy + ch - 24,
                  multi_disc ? "A: Select   L/R: Disc   B: Resume" : "A: Select   B / HOME: Resume",
                  136, 148, 170);
        present_fb();

        int u = 0, d = 0, l = 0, r = 0, a = 0, b = 0, h = 0;
        if (g_rp2_fd >= 0 && g_rp2_ready) {
            uint8_t cur[RP2_TOTAL_N];
            if (read(g_rp2_fd, cur, sizeof(cur)) == RP2_TOTAL_N) {
                for (int i = 0; i < RP2_GPIO_N; i++) {
                    if (cur[i] != g_rp2_base[i]) {
                        int j = RP2_MAP[i].joy_id;
                        if (j == RETRO_DEVICE_ID_JOYPAD_UP) u = 1;
                        else if (j == RETRO_DEVICE_ID_JOYPAD_DOWN) d = 1;
                        else if (j == RETRO_DEVICE_ID_JOYPAD_LEFT) l = 1;
                        else if (j == RETRO_DEVICE_ID_JOYPAD_RIGHT) r = 1;
                        else if (j == RETRO_DEVICE_ID_JOYPAD_A) a = 1;
                        else if (j == RETRO_DEVICE_ID_JOYPAD_B) b = 1;
                        else if (j == SPECIAL_HOME) h = 1;
                    }
                }
                int ax = (int)cur[RP2_GPIO_N + 0] - (int)g_rp2_base[RP2_GPIO_N + 0];
                int ay = (int)cur[RP2_GPIO_N + 1] - (int)g_rp2_base[RP2_GPIO_N + 1];
                if (ax < -30) r = 1;
                else if (ax > 30) l = 1;
                if (ay < -30) d = 1;
                else if (ay > 30) u = 1;
            }
        }
        for (int i = 0; i < g_ev_cnt; i++) {
            struct input_event ev;
            while (read(g_ev_fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                if (ev.type == EV_KEY && (ev.value == 1 || ev.value == 2)) {
                    if (ev.code == KEY_VOLUMEUP || ev.code == KEY_EQUAL) { if (g_vol < 15) g_vol++; save_vol_state(); }
                    else if (ev.code == KEY_VOLUMEDOWN || ev.code == KEY_BACK || ev.code == KEY_MINUS) { if (g_vol > 0) g_vol--; save_vol_state(); }
                    else if (ev.value == 1) {
                        if (ev.code == KEY_HOME || ev.code == KEY_ESC || ev.code == KEY_H || ev.code == BTN_MODE) h = 1;
                        else if (ev.code == KEY_UP || ev.code == BTN_DPAD_UP) u = 1;
                        else if (ev.code == KEY_DOWN || ev.code == BTN_DPAD_DOWN) d = 1;
                        else if (ev.code == KEY_LEFT || ev.code == BTN_DPAD_LEFT) l = 1;
                        else if (ev.code == KEY_RIGHT || ev.code == BTN_DPAD_RIGHT) r = 1;
                        else if (ev.code == KEY_Z || ev.code == KEY_ENTER || ev.code == BTN_EAST) a = 1;
                        else if (ev.code == KEY_X || ev.code == BTN_SOUTH) b = 1;
                    }
                }
            }
        }

        if (u && !prev_u) sel = (sel + item_cnt - 1) % item_cnt;
        if (d && !prev_d) sel = (sel + 1) % item_cnt;
        if (multi_disc && sel == 3) {
            if (l && !prev_l) next_disc = (next_disc + num_discs - 1) % num_discs;
            if (r && !prev_r) next_disc = (next_disc + 1) % num_discs;
        }
        if ((b && !prev_b) || (h && !prev_h)) { action = 0; break; }
        if (a && !prev_a) {
            if (sel == 0) { action = 0; break; }
            else if (sel == 1) {
                int ok = do_save_state(state_path, r_ser_sz, r_ser);
                snprintf(g_toast_msg, sizeof(g_toast_msg), "%s", ok ? "State Saved" : "Save Failed");
                g_toast_until = mono_now() + 1.5;
                action = 0;
                break;
            } else if (sel == 2) {
                int ok = do_load_state(state_path, r_unser);
                if (ok && multi_disc) save_active_disc(disc_path);
                snprintf(g_toast_msg, sizeof(g_toast_msg), "%s", ok ? "State Loaded" : "No Saved State");
                g_toast_until = mono_now() + 1.5;
                action = 0;
                break;
            } else if (multi_disc && sel == 3) {
                int ok = switch_disc_to(next_disc, disc_path);
                snprintf(g_toast_msg, sizeof(g_toast_msg), ok ? "Switched to Disc %u" : "Disc Switch Failed", next_disc + 1);
                g_toast_until = mono_now() + 2.2;
                action = 0;
                break;
            } else {
                action = 1;
                break;
            }
        }
        prev_u = u; prev_d = d; prev_l = l; prev_r = r; prev_a = a; prev_b = b; prev_h = h;
        usleep(16000);
    }

    free(snap);
    memset(g_ev_joy, 0, sizeof(g_ev_joy));
    wait_buttons_release();
    g_home_prev = 0;
    return action;
}

int main(int argc, char **argv) {
    if (argc < 3) return 1;
    const char *core_path = argv[1];
    const char *rom_path = argv[2];
    if (argc >= 5 && strcmp(argv[3], "--screenshot") == 0) {
        g_shot_mode = 1;
        g_shot_path = argv[4];
        g_shot_target = (argc >= 6) ? atoi(argv[5]) : 120;
        g_shot_start_at = (argc >= 7) ? atoi(argv[6]) : -1;
    }

    void *lib = dlopen(core_path, RTLD_LAZY);
    if (!lib) { fprintf(stderr, "dlopen failed: %s\n", dlerror()); return 1; }

    void (*r_init)(void) = dlsym(lib, "retro_init");
    void (*r_deinit)(void) = dlsym(lib, "retro_deinit");
    void (*r_set_env)(retro_env_t) = dlsym(lib, "retro_set_environment");
    void (*r_set_vid)(retro_video_cb_t) = dlsym(lib, "retro_set_video_refresh");
    void (*r_set_aud)(retro_audio_sample_t) = dlsym(lib, "retro_set_audio_sample");
    void (*r_set_aud_b)(retro_audio_batch_t) = dlsym(lib, "retro_set_audio_sample_batch");
    void (*r_set_ipoll)(retro_input_poll_t) = dlsym(lib, "retro_set_input_poll");
    void (*r_set_istate)(retro_input_state_t) = dlsym(lib, "retro_set_input_state");
    bool (*r_load)(const RetroGameInfo *) = dlsym(lib, "retro_load_game");
    void (*r_unload)(void) = dlsym(lib, "retro_unload_game");
    void (*r_run)(void) = dlsym(lib, "retro_run");
    void (*r_get_av)(RetroSystemAvInfo *) = dlsym(lib, "retro_get_system_av_info");
    void (*r_get_si)(RetroSystemInfo *) = dlsym(lib, "retro_get_system_info");
    void (*r_set_ctrl)(unsigned, unsigned) = dlsym(lib, "retro_set_controller_port_device");
    void *(*r_get_mem)(unsigned) = dlsym(lib, "retro_get_memory_data");
    size_t (*r_get_sz)(unsigned) = dlsym(lib, "retro_get_memory_size");
    size_t (*r_ser_sz)(void) = dlsym(lib, "retro_serialize_size");
    bool (*r_ser)(void *, size_t) = dlsym(lib, "retro_serialize");
    bool (*r_unser)(const void *, size_t) = dlsym(lib, "retro_unserialize");

    if (!r_init || !r_load || !r_run) return 2;

    RetroSystemInfo si;
    memset(&si, 0, sizeof(si));
    if (r_get_si) r_get_si(&si);

    void *rdata = NULL;
    size_t rsz = 0;
    if (!si.need_fullpath) {
        FILE *rf = fopen(rom_path, "rb");
        if (!rf) return 3;
        fseek(rf, 0, SEEK_END);
        long sz = ftell(rf);
        fseek(rf, 0, SEEK_SET);
        if (sz <= 0) { fclose(rf); return 4; }
        rdata = malloc((size_t)sz);
        if (!rdata || fread(rdata, 1, (size_t)sz, rf) != (size_t)sz) { fclose(rf); free(rdata); return 4; }
        fclose(rf);
        rsz = (size_t)sz;
    }

    if (!g_shot_mode) {
        load_vol_state();
        init_fb();
        init_input();
        wait_buttons_release();
    }

    init_storage_dirs();

    r_set_env(env_cb);
    r_set_vid(video_cb);
    r_set_aud(audio_sample_cb);
    r_set_aud_b(audio_batch_cb);
    r_set_ipoll(input_poll_cb);
    r_set_istate(input_state_cb);
    char srm_path[256];
    char state_path[256];
    char disc_path[256];
    build_save_path(rom_path, srm_path, sizeof(srm_path));
    build_state_path(rom_path, state_path, sizeof(state_path));
    build_disc_path(rom_path, disc_path, sizeof(disc_path));

    r_init();
    if (!g_shot_mode) load_initial_disc(disc_path);

    RetroGameInfo gi = { rom_path, rdata, rsz, NULL };
    if (!r_load(&gi)) { free(rdata); return 5; }
    if (r_set_ctrl) {
        r_set_ctrl(0, RETRO_DEVICE_JOYPAD);
        r_set_ctrl(1, RETRO_DEVICE_JOYPAD);
    }

    if (!g_shot_mode) load_sram(srm_path, r_get_mem, r_get_sz);

    RetroSystemAvInfo av;
    memset(&av, 0, sizeof(av));
    if (r_get_av) r_get_av(&av);
    if (av.geometry.aspect_ratio > 0.5f) g_aspect = av.geometry.aspect_ratio;
    double fps = (av.timing.fps > 20.0 && av.timing.fps < 120.0) ? av.timing.fps : 60.0;
    int rate = (av.timing.sample_rate > 8000.0) ? (int)av.timing.sample_rate : 48000;
    start_audio(rate);

    double frame_dt = 1.0 / fps;
    double next_t = mono_now();

    while (!g_quit) {
        int mult = g_shot_mode ? 1 : current_ff();
        for (int s = 0; s < mult && !g_quit; s++) {
            g_skip_av = (!g_shot_mode && s < mult - 1);
            r_run();
            g_frame_no++;
        }
        g_skip_av = 0;
        if (!g_shot_mode && g_open_menu) {
            g_open_menu = 0;
            if (g_alsa_pcm && g_snd_drop) g_snd_drop(g_alsa_pcm);
            if (run_home_menu(state_path, disc_path, r_ser_sz, r_ser, r_unser) == 1) {
                g_quit = 1;
                break;
            }
            if (g_alsa_pcm && g_snd_prepare) g_snd_prepare(g_alsa_pcm);
            next_t = mono_now();
            continue;
        }
        if (!g_shot_mode) {
            if ((g_frame_no % 900) == 0) save_sram(srm_path, r_get_mem, r_get_sz);
            if (mult == 1 && !g_alsa_pcm) {
                next_t += frame_dt;
                double now = mono_now();
                if (next_t > now) usleep((useconds_t)((next_t - now) * 1e6));
                else if (now - next_t > 0.025) next_t = now;
            } else {
                next_t = mono_now();
            }
        }
    }

    if (g_shot_mode && g_shot_rgba && g_shot_path) {
        FILE *out = fopen(g_shot_path, "wb");
        if (out) {
            uint32_t hdr[2] = { (uint32_t)g_shot_w, (uint32_t)g_shot_h };
            fwrite(hdr, sizeof(uint32_t), 2, out);
            fwrite(g_shot_rgba, 1, (size_t)g_shot_w * (size_t)g_shot_h * 4, out);
            fclose(out);
        }
        free(g_shot_rgba);
    }

    if (!g_shot_mode) {
        save_sram(srm_path, r_get_mem, r_get_sz);
        save_active_disc(disc_path);
    }
    stop_audio();
    if (r_unload) r_unload();
    if (r_deinit) r_deinit();
    dlclose(lib);
    free(rdata);
    if (g_fb_hw) munmap(g_fb_hw, g_fb_sz);
    free(g_fb_mem);
    if (g_fb_fd >= 0) close(g_fb_fd);
    if (g_rp2_fd >= 0) close(g_rp2_fd);
    for (int i = 0; i < g_ev_cnt; i++) close(g_ev_fds[i]);
    return 0;
}
