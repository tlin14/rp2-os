#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>

#include "hd_font.h"

#define RETROID_IOCTL_ADD_GPIO 0x40046b01u
#define RETROID_IOCTL_ADD_ADC  0x40046b02u
#define RP2_GPIO_N 19
#define RP2_TOTAL_N 21

#define MOBILE_USER_AGENT \
    "Mozilla/5.0 (iPhone; CPU iPhone OS 17_5 like Mac OS X) " \
    "AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.5 Mobile/15E148 Safari/604.1"

#define FILTER_ID "rp2-mobile-fast-v2"

static const int RP2_GPIOS[RP2_GPIO_N] = {
    11, 12, 73, 71, 14, 15, 17, 18, 75, 21, 67, 20, 60, 1, 4, 22, 23, 25, 24
};

static const char *OSK_LAYERS[3][4] = {
    { "1234567890", "qwertyuiop", "asdfghjkl@", "zxcvbnm._-" },
    { "1234567890", "QWERTYUIOP", "ASDFGHJKL@", "ZXCVBNM,.?" },
    { "!@#$%^&*()", "-_=+[]{}|;", ":'\",.<>/?~", "1234567890" }
};
static const char *OSK_LAYER_NAMES[3] = { "abc", "ABC", "!@#" };

static const char *MOBILE_SHIM_JS =
    "(function(){"
    "try{"
    "Object.defineProperty(navigator,'platform',{get:function(){return 'iPhone';},configurable:true});"
    "Object.defineProperty(navigator,'maxTouchPoints',{get:function(){return 5;},configurable:true});"
    "if(!('ontouchstart' in window)){"
    "Object.defineProperty(window,'ontouchstart',{value:null,writable:true,configurable:true});"
    "}"
    "var sw=Math.min(window.innerWidth||426,430);"
    "Object.defineProperty(screen,'width',{get:function(){return sw;},configurable:true});"
    "Object.defineProperty(screen,'availWidth',{get:function(){return sw;},configurable:true});"
    "Object.defineProperty(screen,'height',{get:function(){return 844;},configurable:true});"
    "Object.defineProperty(screen,'availHeight',{get:function(){return 844;},configurable:true});"
    "var om=window.matchMedia;"
    "if(om){"
    "window.matchMedia=function(q){"
    "var m=om.call(window,q);"
    "if(!q)return m;"
    "var s=String(q).toLowerCase();"
    "if(s.indexOf(' and ')<0&&s.indexOf('not ')<0&&s.indexOf(',')<0){"
    "if(s.indexOf('pointer: coarse')>=0||s.indexOf('hover: none')>=0){"
    "return{matches:true,media:q,onchange:null,addListener:function(){},removeListener:function(){},"
    "addEventListener:function(){},removeEventListener:function(){},dispatchEvent:function(){return false;}};"
    "}"
    "if(s.indexOf('pointer: fine')>=0||s.indexOf('hover: hover')>=0){"
    "return{matches:false,media:q,onchange:null,addListener:function(){},removeListener:function(){},"
    "addEventListener:function(){},removeEventListener:function(){},dispatchEvent:function(){return false;}};"
    "}"
    "}"
    "return m;"
    "};"
    "}"
    "}catch(e){}"
    "})();";

static const char *AD_DOMAINS[] = {
    "doubleclick\\\\.net", "googlesyndication\\\\.com", "googleadservices\\\\.com",
    "googletagmanager\\\\.com", "google-analytics\\\\.com", "adservice\\\\.google\\\\.",
    "fundingchoicesmessages\\\\.google\\\\.com", "imasdk\\\\.googleapis\\\\.com",
    "amazon-adsystem\\\\.com", "adnxs\\\\.com", "criteo\\\\.com", "criteo\\\\.net",
    "taboola\\\\.com", "outbrain\\\\.com", "pubmatic\\\\.com", "rubiconproject\\\\.com",
    "openx\\\\.net", "casalemedia\\\\.com", "indexww\\\\.com", "smartadserver\\\\.com",
    "sharethrough\\\\.com", "triplelift\\\\.com", "33across\\\\.com", "yieldmo\\\\.com",
    "gumgum\\\\.com", "teads\\\\.tv", "kargo\\\\.com", "media\\\\.net", "adroll\\\\.com",
    "revcontent\\\\.com", "mgid\\\\.com", "zemanta\\\\.com", "lijit\\\\.com",
    "spotxchange\\\\.com", "moatads\\\\.com", "doubleverify\\\\.com",
    "adsafeprotected\\\\.com", "adform\\\\.net", "bidswitch\\\\.net", "rlcdn\\\\.com",
    "krxd\\\\.net", "bluekai\\\\.com", "demdex\\\\.net", "permutive\\\\.com",
    "permutive\\\\.app", "adsrvr\\\\.org", "advertising\\\\.com", "contextweb\\\\.com",
    "dotomi\\\\.com", "emxdgt\\\\.com", "eyeota\\\\.net", "liadm\\\\.com",
    "liveintent\\\\.com", "nativo\\\\.com", "undertone\\\\.com", "connatix\\\\.com",
    "connect\\\\.facebook\\\\.net", "hotjar\\\\.com", "chartbeat\\\\.com",
    "chartbeat\\\\.net", "newrelic\\\\.com", "nr-data\\\\.net", "sentry\\\\.io",
    "optimizely\\\\.com", "segment\\\\.io", "segment\\\\.com", "amplitude\\\\.com",
    "mixpanel\\\\.com", "fullstory\\\\.com", "clarity\\\\.ms", "branch\\\\.io",
    "braze\\\\.com", "onesignal\\\\.com", "intercom\\\\.io", "intercomcdn\\\\.com",
    "bat\\\\.bing\\\\.com", "ads-twitter\\\\.com", "analytics\\\\.tiktok\\\\.com",
    "sc-static\\\\.net", "ct\\\\.pinterest\\\\.com", "scorecardresearch\\\\.com",
    "quantserve\\\\.com", "bounceexchange\\\\.com", "jwpltx\\\\.com"
};

static char *build_adblock_json(size_t *out_len) {
    size_t n = sizeof(AD_DOMAINS) / sizeof(AD_DOMAINS[0]);
    size_t cap = n * 160 + 64;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    size_t pos = 0;
    buf[pos++] = '[';
    for (size_t i = 0; i < n; i++) {
        pos += (size_t)snprintf(
            buf + pos, cap - pos,
            "%s{\"trigger\":{\"url-filter\":\"^https?://[^/]*%s/\",\"load-type\":[\"third-party\"]},\"action\":{\"type\":\"block\"}}",
            (i > 0) ? "," : "", AD_DOMAINS[i]);
    }
    buf[pos++] = ']';
    buf[pos] = '\0';
    *out_len = pos;
    return buf;
}

typedef struct {
    int fb_fd;
    int headless;
    struct fb_var_screeninfo vinfo;
    uint8_t *hw_mem;
    uint8_t *back;
    uint8_t *prev_xwd;
    size_t hw_sz;
    int line_len;
    int width;
    int height;
    int phys_height;
    int y_off;
    uint32_t ro, go, bo, ao;

    int xwd_fd;
    uint8_t *xwd_map;
    size_t xwd_sz;
    size_t xwd_off;
    int xwd_stride;
    int xwd_rmask;
    int xwd_bmask;

    Display *dpy;
    GtkWidget *win;
    WebKitWebView *web;
    WebKitUserContentManager *ucm;
    WebKitUserContentFilterStore *filter_store;

    int rp2_fd;
    uint8_t base[RP2_TOTAL_N];
    uint8_t prev[RP2_GPIO_N];
    uint64_t hold_ms[RP2_GPIO_N];
    uint64_t rstick_scroll_ms[4];
    uint64_t last_input_ms;

    double ptr_fx;
    double ptr_fy;
    int ptr_x;
    int ptr_y;
    int cursor_visible;
    uint64_t cursor_last_ms;
    int prev_cur_vis;
    int prev_cur_x;
    int prev_cur_y;
    int prev_banner_vis;
    int prev_prog_w;
    int prev_overlay;
    int force_redraw;
    uint64_t last_splash_ms;

    double zoom;
    double progress;
    int loading;
    int page_committed;
    int initial_loaded;
    int crash_count;
    uint64_t last_crash_ms;
    char start_url[512];
    char cur_url[512];
    char cur_title[160];
    char last_rewrite[512];

    int show_hint;
    int osk_mode;
    int osk_layer;
    int osk_r;
    int osk_c;
    int osk_sug;
    char osk_buf[256];
    uint64_t banner_until;
    char banner_msg[96];
    uint64_t start_ms;
    uint64_t dump_sec;
    const char *dump_ppm;
    int quit;
} BrowserApp;

static BrowserApp g_app;
static volatile sig_atomic_t g_sig_quit = 0;

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static inline uint32_t pack_px(const BrowserApp *a, uint8_t r, uint8_t g, uint8_t b) {
    return ((uint32_t)r << a->ro) | ((uint32_t)g << a->go) | ((uint32_t)b << a->bo) | (0xFFu << a->ao);
}

static void blend_px(BrowserApp *a, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t al) {
    if (x < 0 || y < 0 || x >= a->width || y >= a->height || al == 0) return;
    uint32_t *p = (uint32_t *)(a->back + (size_t)y * (size_t)a->width * 4) + x;
    if (al == 255) {
        *p = pack_px(a, r, g, b);
        return;
    }
    uint32_t dst = *p;
    uint32_t dr = (dst >> a->ro) & 0xFF;
    uint32_t dg = (dst >> a->go) & 0xFF;
    uint32_t db = (dst >> a->bo) & 0xFF;
    uint32_t inv = 255u - al;
    uint8_t or_ = (uint8_t)((r * al + dr * inv) / 255u);
    uint8_t og_ = (uint8_t)((g * al + dg * inv) / 255u);
    uint8_t ob_ = (uint8_t)((b * al + db * inv) / 255u);
    *p = pack_px(a, or_, og_, ob_);
}

static void fill_rect(BrowserApp *a, int x, int y, int w, int h, const uint8_t c[3], uint8_t al) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > a->width) w = a->width - x;
    if (y + h > a->height) h = a->height - y;
    if (w <= 0 || h <= 0) return;
    if (al == 255) {
        uint32_t px = pack_px(a, c[0], c[1], c[2]);
        for (int r = 0; r < h; r++) {
            uint32_t *row = (uint32_t *)(a->back + (size_t)(y + r) * (size_t)a->width * 4) + x;
            for (int col = 0; col < w; col++) row[col] = px;
        }
    } else {
        for (int r = 0; r < h; r++) {
            for (int col = 0; col < w; col++) blend_px(a, x + col, y + r, c[0], c[1], c[2], al);
        }
    }
}

static void draw_rect(BrowserApp *a, int x, int y, int w, int h, const uint8_t c[3], uint8_t al) {
    fill_rect(a, x, y, w, 1, c, al);
    fill_rect(a, x, y + h - 1, w, 1, c, al);
    fill_rect(a, x, y, 1, h, c, al);
    fill_rect(a, x + w - 1, y, 1, h, c, al);
}

static int text_w(const HdFont *f, const char *s) {
    int w = 0;
    while (*s && *s != '\n') {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 126) c = '?';
        w += f->glyphs[c - 32].adv;
    }
    return w;
}

static void draw_text(BrowserApp *a, const HdFont *f, int x, int y, int max_w, const char *s, const uint8_t c[3]) {
    int cx = x;
    while (*s && *s != '\n') {
        unsigned char ch = (unsigned char)*s++;
        if (ch >= 0x80) {
            if (ch == 0xE2 && (unsigned char)s[0] == 0x80 && (unsigned char)s[1] >= 0x90) {
                unsigned char b2 = (unsigned char)s[1];
                s += 2;
                if (b2 == 0x98 || b2 == 0x99) ch = '\'';
                else if (b2 == 0x9C || b2 == 0x9D) ch = '"';
                else if (b2 == 0x93 || b2 == 0x94) ch = '-';
                else ch = ' ';
            } else {
                while (((unsigned char)*s & 0xC0) == 0x80) s++;
                ch = ' ';
            }
        } else if (ch < 32 || ch > 126) {
            ch = ' ';
        }
        const HdGlyph *g = &f->glyphs[ch - 32];
        if (max_w > 0 && cx - x + g->adv > max_w) break;
        const uint8_t *bm = f->bitmap + g->off;
        for (int r = 0; r < g->h; r++) {
            for (int col = 0; col < g->w; col++) {
                uint8_t al = bm[r * g->w + col];
                if (al > 0) blend_px(a, cx + g->xoff + col, y + g->yoff + r, c[0], c[1], c[2], al);
            }
        }
        cx += g->adv;
    }
}

static void draw_cursor(BrowserApp *a, int x, int y) {
    static const char *CUR[14] = {
        "X.............",
        "XX............",
        "XOX...........",
        "XOOX..........",
        "XOOOX.........",
        "XOOOOX........",
        "XOOOOOX.......",
        "XOOOOOOX......",
        "XOOOOOOOX.....",
        "XOOOOXXXXX....",
        "XOOXOOX.......",
        "XOX.XOOX......",
        "XX...XOOX.....",
        "......XX......"
    };
    for (int r = 0; r < 14; r++) {
        for (int c = 0; c < 14; c++) {
            char ch = CUR[r][c];
            if (ch == 'X') blend_px(a, x + c, y + r, 10, 14, 22, 255);
            else if (ch == 'O') blend_px(a, x + c, y + r, 255, 255, 255, 255);
        }
    }
}

static void set_banner(BrowserApp *a, const char *msg, uint64_t dur_ms) {
    snprintf(a->banner_msg, sizeof(a->banner_msg), "%.95s", msg);
    a->banner_until = now_ms() + dur_ms;
    a->force_redraw = 1;
}

static void flush_hw_span(BrowserApp *a, int y0, int y1) {
    if (a->headless || !a->hw_mem || !a->back) return;
    if (y0 < 0) y0 = 0;
    if (y1 > a->height) y1 = a->height;
    if (y0 >= y1) return;
    size_t row_bytes = (size_t)a->width * 4;
    if ((int)row_bytes > a->line_len) row_bytes = (size_t)a->line_len;
    for (int y = y0; y < y1; y++) {
        memcpy(a->hw_mem + (size_t)(a->y_off + y) * (size_t)a->line_len,
               a->back + (size_t)y * (size_t)a->width * 4,
               row_bytes);
    }
    a->vinfo.yoffset = 0;
    a->vinfo.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
    ioctl(a->fb_fd, FBIOPAN_DISPLAY, &a->vinfo);
}

static void flush_hw(BrowserApp *a) {
    flush_hw_span(a, 0, a->height);
}

static void draw_loading_splash(BrowserApp *a, const char *url) {
    const uint8_t bg[3] = { 12, 16, 26 };
    const uint8_t card[3] = { 22, 30, 44 };
    const uint8_t acc[3] = { 66, 153, 255 };
    const uint8_t wht[3] = { 244, 248, 255 };
    const uint8_t dim[3] = { 150, 170, 200 };
    const uint8_t trk[3] = { 34, 46, 66 };

    fill_rect(a, 0, 0, a->width, a->height, bg, 255);
    int mx = 72, my = 160, mw = a->width - 144, mh = 160;
    fill_rect(a, mx, my, mw, mh, card, 255);
    draw_rect(a, mx, my, mw, mh, acc, 255);
    const char *ttl = "MOBILE BROWSER";
    int tw = text_w(&FONT_LG, ttl);
    draw_text(a, &FONT_LG, mx + (mw - tw) / 2, my + 24, mw - 24, ttl, wht);
    const char *sub = "WebKit Mobile  |  Fast Mode";
    int sw = text_w(&FONT_SM, sub);
    draw_text(a, &FONT_SM, mx + (mw - sw) / 2, my + 60, mw - 24, sub, acc);
    const char *u = (url && url[0]) ? url : "https://www.google.com";
    int uw = text_w(&FONT_XS, u);
    int ux = (uw < mw - 36) ? (mx + (mw - uw) / 2) : (mx + 18);
    draw_text(a, &FONT_XS, ux, my + 90, mw - 36, u, dim);

    int bx = mx + 36, by = my + 124, bw = mw - 72, bh = 8;
    fill_rect(a, bx, by, bw, bh, trk, 255);
    int pw = (int)(a->progress * (double)bw);
    if (pw < 32) {
        uint64_t ph = (now_ms() / 16) % (uint64_t)(bw - 64);
        fill_rect(a, bx + (int)ph, by, 64, bh, acc, 255);
    } else {
        if (pw > bw) pw = bw;
        fill_rect(a, bx, by, pw, bh, acc, 255);
    }
}

static int init_fb(BrowserApp *a) {
    a->width = 640;
    a->height = 480;
    a->fb_fd = -1;
    const char *hl = getenv("RP2_BROWSER_HEADLESS");
    if (hl && hl[0] == '1') {
        a->headless = 1;
        a->ro = 0; a->go = 8; a->bo = 16; a->ao = 24;
        a->back = calloc(1, (size_t)a->width * (size_t)a->height * 4);
        a->prev_xwd = calloc(1, (size_t)a->width * (size_t)a->height * 4);
        return (a->back && a->prev_xwd) ? 0 : -1;
    }
    const char *paths[2] = { "/dev/fb0", "/dev/graphics/fb0" };
    for (int i = 0; i < 2; i++) {
        a->fb_fd = open(paths[i], O_RDWR | O_CLOEXEC);
        if (a->fb_fd >= 0) break;
    }
    if (a->fb_fd < 0) return -1;
    struct fb_fix_screeninfo finfo;
    if (ioctl(a->fb_fd, FBIOGET_VSCREENINFO, &a->vinfo) < 0 ||
        ioctl(a->fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        close(a->fb_fd);
        a->fb_fd = -1;
        return -1;
    }
    ioctl(a->fb_fd, FBIOBLANK, FB_BLANK_UNBLANK);
    a->phys_height = (int)a->vinfo.yres;
    a->y_off = (a->phys_height > 480) ? ((a->phys_height - 480) / 2) : 0;
    a->line_len = (int)finfo.line_length;
    a->ro = a->vinfo.red.length ? a->vinfo.red.offset : 0;
    a->go = a->vinfo.green.length ? a->vinfo.green.offset : 8;
    a->bo = a->vinfo.blue.length ? a->vinfo.blue.offset : 16;
    a->ao = a->vinfo.transp.length ? a->vinfo.transp.offset : 24;
    a->hw_sz = (size_t)finfo.line_length * (size_t)a->vinfo.yres_virtual;
    if (a->hw_sz < (size_t)finfo.smem_len) a->hw_sz = (size_t)finfo.smem_len;
    a->hw_mem = mmap(NULL, a->hw_sz, PROT_READ | PROT_WRITE, MAP_SHARED, a->fb_fd, 0);
    if (a->hw_mem == MAP_FAILED) {
        a->hw_mem = NULL;
        close(a->fb_fd);
        a->fb_fd = -1;
        return -1;
    }
    a->back = calloc(1, (size_t)a->width * (size_t)a->height * 4);
    a->prev_xwd = calloc(1, (size_t)a->width * (size_t)a->height * 4);
    return (a->back && a->prev_xwd) ? 0 : -1;
}

static int init_xwd(BrowserApp *a, const char *path) {
    a->xwd_fd = -1;
    for (int i = 0; i < 60; i++) {
        a->xwd_fd = open(path, O_RDONLY | O_CLOEXEC);
        if (a->xwd_fd >= 0) {
            struct stat st;
            if (fstat(a->xwd_fd, &st) == 0 && st.st_size >= 640 * 480 * 4) {
                a->xwd_sz = (size_t)st.st_size;
                void *m = mmap(NULL, a->xwd_sz, PROT_READ, MAP_SHARED, a->xwd_fd, 0);
                if (m != MAP_FAILED) {
                    a->xwd_map = (uint8_t *)m;
                    uint32_t *hdr = (uint32_t *)m;
                    uint32_t hsz = ntohl(hdr[0]);
                    uint32_t stride = ntohl(hdr[12]);
                    uint32_t ncolors = ntohl(hdr[19]);
                    a->xwd_off = (size_t)hsz + (size_t)ncolors * 12u;
                    a->xwd_stride = (stride >= 2560) ? (int)stride : 2560;
                    a->xwd_rmask = (int)ntohl(hdr[14]);
                    a->xwd_bmask = (int)ntohl(hdr[16]);
                    if (a->xwd_off + (size_t)a->xwd_stride * 480u <= a->xwd_sz) return 0;
                    munmap(m, a->xwd_sz);
                    a->xwd_map = NULL;
                }
            }
            close(a->xwd_fd);
            a->xwd_fd = -1;
        }
        usleep(25000);
    }
    return -1;
}

static void init_input(BrowserApp *a) {
    a->rp2_fd = -1;
    if (a->headless) return;
    for (int i = 0; i < 50; i++) {
        a->rp2_fd = open("/dev/retroid_input", O_RDONLY | O_CLOEXEC);
        if (a->rp2_fd >= 0) break;
        if (errno != EBUSY && errno != EINTR) return;
        usleep(10000);
    }
    if (a->rp2_fd < 0) return;
    for (int i = 0; i < RP2_GPIO_N; i++) {
        ioctl(a->rp2_fd, RETROID_IOCTL_ADD_GPIO, RP2_GPIOS[i]);
    }
    ioctl(a->rp2_fd, RETROID_IOCTL_ADD_ADC, 1);
    ioctl(a->rp2_fd, RETROID_IOCTL_ADD_ADC, 12);

    FILE *bf = fopen("/tmp/rp2_base", "rb");
    if (bf && fread(a->base, 1, RP2_TOTAL_N, bf) == RP2_TOTAL_N) {
        fclose(bf);
    } else {
        if (bf) fclose(bf);
        usleep(10000);
        if (read(a->rp2_fd, a->base, RP2_TOTAL_N) < RP2_GPIO_N) memset(a->base, 1, RP2_GPIO_N);
    }
    uint8_t cur[RP2_TOTAL_N];
    if (read(a->rp2_fd, cur, RP2_TOTAL_N) >= RP2_GPIO_N) {
        for (int i = 0; i < RP2_GPIO_N; i++) a->prev[i] = (cur[i] != a->base[i]) ? 1 : 0;
    }
}

static void url_encode(const char *src, char *dst, size_t sz) {
    static const char HEX[17] = "0123456789ABCDEF";
    size_t j = 0;
    for (const char *p = src; *p && j + 4 < sz; p++) {
        unsigned char c = (unsigned char)*p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') {
            dst[j++] = (char)c;
        } else if (c == ' ') {
            dst[j++] = '+';
        } else {
            dst[j++] = '%';
            dst[j++] = HEX[(c >> 4) & 0xF];
            dst[j++] = HEX[c & 0xF];
        }
    }
    dst[j] = '\0';
}

static int rewrite_mobile_url(const char *in, char *out, size_t sz) {
    const char *scheme = strstr(in, "://");
    if (!scheme || (strncmp(in, "http://", 7) != 0 && strncmp(in, "https://", 8) != 0)) {
        snprintf(out, sz, "%s", in);
        return 0;
    }
    const char *host = scheme + 3;
    const char *path = strchr(host, '/');
    size_t hlen = path ? (size_t)(path - host) : strlen(host);
    if (hlen == 0 || hlen >= 128) {
        snprintf(out, sz, "%s", in);
        return 0;
    }
    char hbuf[128];
    memcpy(hbuf, host, hlen);
    hbuf[hlen] = '\0';
    for (size_t i = 0; i < hlen; i++) hbuf[i] = (char)tolower((unsigned char)hbuf[i]);
    const char *rest = path ? path : "/";

    if (strcmp(hbuf, "www.youtube.com") == 0 || strcmp(hbuf, "youtube.com") == 0) {
        snprintf(out, sz, "https://m.youtube.com%s", rest);
        return strcmp(in, out) != 0;
    }
    if (strcmp(hbuf, "www.facebook.com") == 0 || strcmp(hbuf, "facebook.com") == 0) {
        snprintf(out, sz, "https://m.facebook.com%s", rest);
        return strcmp(in, out) != 0;
    }
    if (strcmp(hbuf, "www.imdb.com") == 0 || strcmp(hbuf, "imdb.com") == 0) {
        snprintf(out, sz, "https://m.imdb.com%s", rest);
        return strcmp(in, out) != 0;
    }
    const char *wk = strstr(hbuf, ".wikipedia.org");
    if (wk && wk[14] == '\0' && strstr(hbuf, ".m.wikipedia.org") == NULL) {
        size_t lang_len = (size_t)(wk - hbuf);
        if (lang_len >= 2 && lang_len <= 12 && strchr(hbuf, '.') == wk) {
            char lang[16];
            memcpy(lang, hbuf, lang_len);
            lang[lang_len] = '\0';
            if (strcmp(lang, "www") != 0 && strcmp(lang, "m") != 0) {
                snprintf(out, sz, "https://%s.m.wikipedia.org%s", lang, rest);
                return strcmp(in, out) != 0;
            }
        }
    }
    snprintf(out, sz, "%s", in);
    return 0;
}

static void navigate_input(BrowserApp *a, const char *raw) {
    while (*raw == ' ') raw++;
    if (!*raw) return;
    char raw_url[640];
    if (strstr(raw, "://") || strncmp(raw, "data:", 5) == 0 || strncmp(raw, "about:", 6) == 0) {
        snprintf(raw_url, sizeof(raw_url), "%.639s", raw);
    } else if (strchr(raw, '.') && !strchr(raw, ' ')) {
        snprintf(raw_url, sizeof(raw_url), "https://%.630s", raw);
    } else {
        char enc[384];
        url_encode(raw, enc, sizeof(enc));
        snprintf(raw_url, sizeof(raw_url), "https://www.google.com/search?q=%s", enc);
    }
    char url[640];
    rewrite_mobile_url(raw_url, url, sizeof(url));
    snprintf(a->cur_url, sizeof(a->cur_url), "%.511s", url);
    webkit_web_view_load_uri(a->web, url);
    set_banner(a, url, 2200);
}

static void send_x11_char(Display *dpy, char ch) {
    if (!dpy) return;
    KeySym ks = NoSymbol;
    int need_shift = 0;
    if (ch >= 'a' && ch <= 'z') { ks = XK_a + (ch - 'a'); }
    else if (ch >= 'A' && ch <= 'Z') { ks = XK_A + (ch - 'A'); need_shift = 1; }
    else if (ch >= '0' && ch <= '9') { ks = XK_0 + (ch - '0'); }
    else if (ch == ' ') ks = XK_space;
    else if (ch == '.') ks = XK_period;
    else if (ch == ',') ks = XK_comma;
    else if (ch == '-') ks = XK_minus;
    else if (ch == '_') { ks = XK_underscore; need_shift = 1; }
    else if (ch == '/') ks = XK_slash;
    else if (ch == ':') { ks = XK_colon; need_shift = 1; }
    else if (ch == ';') ks = XK_semicolon;
    else if (ch == '?') { ks = XK_question; need_shift = 1; }
    else if (ch == '@') { ks = XK_at; need_shift = 1; }
    else if (ch == '!') { ks = XK_exclam; need_shift = 1; }
    else if (ch == '#') { ks = XK_numbersign; need_shift = 1; }
    else if (ch == '$') { ks = XK_dollar; need_shift = 1; }
    else if (ch == '%') { ks = XK_percent; need_shift = 1; }
    else if (ch == '&') { ks = XK_ampersand; need_shift = 1; }
    else if (ch == '*') { ks = XK_asterisk; need_shift = 1; }
    else if (ch == '(') { ks = XK_parenleft; need_shift = 1; }
    else if (ch == ')') { ks = XK_parenright; need_shift = 1; }
    else if (ch == '=') ks = XK_equal;
    else if (ch == '+') { ks = XK_plus; need_shift = 1; }
    else if (ch == '\'') ks = XK_apostrophe;
    else if (ch == '"') { ks = XK_quotedbl; need_shift = 1; }
    else if (ch == '\n') ks = XK_Return;
    else if (ch == '\b') ks = XK_BackSpace;
    if (ks == NoSymbol) return;
    KeyCode kc = XKeysymToKeycode(dpy, ks);
    if (!kc) return;
    KeyCode sh = need_shift ? XKeysymToKeycode(dpy, XK_Shift_L) : 0;
    if (sh) XTestFakeKeyEvent(dpy, sh, True, 0);
    XTestFakeKeyEvent(dpy, kc, True, 0);
    XTestFakeKeyEvent(dpy, kc, False, 0);
    if (sh) XTestFakeKeyEvent(dpy, sh, False, 0);
}

static void clear_focused_field(BrowserApp *a) {
    if (!a->dpy) return;
    KeyCode ctrl = XKeysymToKeycode(a->dpy, XK_Control_L);
    KeyCode ka = XKeysymToKeycode(a->dpy, XK_a);
    KeyCode bs = XKeysymToKeycode(a->dpy, XK_BackSpace);
    if (ctrl && ka) {
        XTestFakeKeyEvent(a->dpy, ctrl, True, 0);
        XTestFakeKeyEvent(a->dpy, ka, True, 0);
        XTestFakeKeyEvent(a->dpy, ka, False, 0);
        XTestFakeKeyEvent(a->dpy, ctrl, False, 0);
    }
    if (bs) {
        XTestFakeKeyEvent(a->dpy, bs, True, 0);
        XTestFakeKeyEvent(a->dpy, bs, False, 0);
    }
    XFlush(a->dpy);
}

static void type_into_page(BrowserApp *a, const char *text, int press_enter) {
    if (!a->dpy) return;
    for (const char *p = text; *p; p++) send_x11_char(a->dpy, *p);
    if (press_enter) send_x11_char(a->dpy, '\n');
    XFlush(a->dpy);
}

static void get_osk_sugs(const BrowserApp *a, const char *out[3]) {
    if (a->osk_mode == 1) {
        if (!a->osk_buf[0]) {
            out[0] = "google.com";
            out[1] = "en.m.wikipedia.org";
            out[2] = "news.ycombinator.com";
        } else {
            out[0] = ".com";
            out[1] = ".org";
            out[2] = "https://";
        }
    } else {
        out[0] = "TYPE + ENTER";
        out[1] = "TYPE ONLY";
        out[2] = "CLEAR FIELD";
    }
}

static void draw_osk_overlay(BrowserApp *a) {
    const uint8_t bg[3] = { 10, 14, 22 };
    const uint8_t card[3] = { 22, 30, 44 };
    const uint8_t acc[3] = { 66, 153, 255 };
    const uint8_t bd[3] = { 54, 72, 102 };
    const uint8_t wht[3] = { 244, 248, 255 };
    const uint8_t dim[3] = { 148, 168, 198 };

    fill_rect(a, 0, 0, a->width, a->height, bg, 236);
    int mx = 18, mw = a->width - 36;
    fill_rect(a, mx, 14, mw, 78, card, 255);
    draw_rect(a, mx, 14, mw, 78, acc, 255);
    const char *ttl = (a->osk_mode == 1) ? "SEARCH GOOGLE OR ENTER URL" : "TYPE INTO PAGE INPUT";
    draw_text(a, &FONT_XS, mx + 12, 22, 320, ttl, acc);
    char rlbl[64];
    snprintf(rlbl, sizeof(rlbl), "Y: %s  |  X: SPACE  |  START: GO", OSK_LAYER_NAMES[a->osk_layer]);
    int rw = text_w(&FONT_XS, rlbl);
    draw_text(a, &FONT_XS, mx + mw - rw - 12, 22, rw + 4, rlbl, acc);

    char disp[280];
    snprintf(disp, sizeof(disp), "> %s_", a->osk_buf);
    draw_text(a, &FONT_MD, mx + 12, 48, mw - 24, disp, wht);

    const char *sugs[3];
    get_osk_sugs(a, sugs);
    int sgap = 8, sw = (mw - sgap * 2) / 3;
    for (int i = 0; i < 3; i++) {
        int sx = mx + i * (sw + sgap);
        int sel = (a->osk_r == -1 && a->osk_sug == i);
        fill_rect(a, sx, 102, sw, 36, sel ? acc : card, 255);
        draw_rect(a, sx, 102, sw, 36, sel ? acc : bd, 255);
        int tw = text_w(&FONT_SM, sugs[i]);
        draw_text(a, &FONT_SM, sx + (sw - tw) / 2, 102 + (36 - FONT_SM.line_h) / 2, sw - 10, sugs[i], sel ? bg : dim);
    }

    int kw = 60, kh = 76, ox = mx + 2, oy = 148;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 10; c++) {
            int kx = ox + c * kw;
            int ky = oy + r * kh;
            char s[2] = { OSK_LAYERS[a->osk_layer][r][c], '\0' };
            int tw = text_w(&FONT_MD, s);
            int sel = (r == a->osk_r && c == a->osk_c);
            fill_rect(a, kx, ky, kw - 6, kh - 6, sel ? acc : card, 255);
            draw_rect(a, kx, ky, kw - 6, kh - 6, sel ? acc : bd, 255);
            draw_text(a, &FONT_MD, kx + (kw - 6 - tw) / 2, ky + (kh - 6 - FONT_MD.line_h) / 2, kw, s, sel ? bg : wht);
        }
    }
}

static void draw_hint_overlay(BrowserApp *a) {
    const uint8_t bg[3] = { 8, 12, 20 };
    const uint8_t card[3] = { 16, 22, 34 };
    const uint8_t pill[3] = { 26, 36, 54 };
    const uint8_t acc[3] = { 66, 153, 255 };
    const uint8_t wht[3] = { 244, 248, 255 };
    const uint8_t dim[3] = { 150, 168, 198 };

    fill_rect(a, 0, 0, a->width, a->height, bg, 178);
    int mx = 52, my = 80, mw = a->width - 104, mh = 320;
    fill_rect(a, mx, my, mw, mh, card, 248);
    draw_rect(a, mx, my, mw, mh, acc, 255);
    draw_text(a, &FONT_MD, mx + 20, my + 16, 260, "MOBILE BROWSER", acc);
    draw_text(a, &FONT_XS, mx + 20, my + 44, mw - 40, a->cur_url[0] ? a->cur_url : "WebKit Mobile (Fast Mode)", dim);
    fill_rect(a, mx + 18, my + 66, mw - 36, 1, acc, 90);

    static const char *KEYS[8] = { "L-STICK", "R-STICK", "D-PAD", "A / B", "X", "START", "L1/R1", "L2/R2" };
    static const char *DESC[8] = { "Fast Cursor", "Scroll Page", "Scroll Page", "Click / Back", "URL / Search", "Type in Field", "Back / Forward", "Zoom Out / In" };
    for (int i = 0; i < 8; i++) {
        int col = i % 2;
        int row = i / 2;
        int rx = mx + 20 + col * 252;
        int ry = my + 82 + row * 48;
        fill_rect(a, rx, ry, 76, 30, pill, 255);
        draw_rect(a, rx, ry, 76, 30, acc, 160);
        int kw = text_w(&FONT_XS, KEYS[i]);
        draw_text(a, &FONT_XS, rx + (76 - kw) / 2, ry + (30 - FONT_XS.line_h) / 2, 72, KEYS[i], acc);
        draw_text(a, &FONT_SM, rx + 86, ry + (30 - FONT_SM.line_h) / 2, 160, DESC[i], wht);
    }
    const char *ft = "Y: Reload   |   SELECT / B: Close   |   HOME: Exit";
    int fw = text_w(&FONT_XS, ft);
    draw_text(a, &FONT_XS, mx + (mw - fw) / 2, my + mh - 30, mw - 24, ft, dim);
}

static void save_ppm(const BrowserApp *a, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f || !a->back) {
        if (f) fclose(f);
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", a->width, a->height);
    for (int y = 0; y < a->height; y++) {
        const uint32_t *row = (const uint32_t *)(a->back + (size_t)y * (size_t)a->width * 4);
        for (int x = 0; x < a->width; x++) {
            uint32_t px = row[x];
            uint8_t rgb[3] = {
                (uint8_t)((px >> a->ro) & 0xFF),
                (uint8_t)((px >> a->go) & 0xFF),
                (uint8_t)((px >> a->bo) & 0xFF)
            };
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
}

static inline void convert_xwd_row(const BrowserApp *a, const uint32_t *src, uint32_t *dst, int swap_rb) {
    if (swap_rb) {
        for (int x = 0; x < a->width; x++) {
            uint32_t p = src[x];
            dst[x] = ((p & 0x000000FFu) << 16) | (p & 0x0000FF00u) | ((p & 0x00FF0000u) >> 16) | 0xFF000000u;
        }
    } else {
        for (int x = 0; x < a->width; x++) {
            dst[x] = src[x] | 0xFF000000u;
        }
    }
}

static inline void expand_dirty(int *y0, int *y1, int a0, int a1, int h) {
    if (a0 < 0) a0 = 0;
    if (a1 > h) a1 = h;
    if (a0 >= a1) return;
    if (a0 < *y0) *y0 = a0;
    if (a1 > *y1) *y1 = a1;
}

static void present_frame(BrowserApp *a) {
    if (!a->back) return;
    uint64_t now = now_ms();
    if (!a->page_committed && !a->osk_mode && !a->show_hint) {
        if (!a->force_redraw && now - a->last_splash_ms < 120ULL) return;
        a->last_splash_ms = now;
        a->force_redraw = 0;
        draw_loading_splash(a, a->cur_url);
        flush_hw(a);
        return;
    }

    int cur_overlay = a->osk_mode ? 1 : (a->show_hint ? 2 : 0);
    int banner_vis = (!cur_overlay && a->banner_until > now) ? 1 : 0;
    int prog_w = (!cur_overlay && a->loading && a->progress > 0.0 && a->progress < 1.0)
                 ? (int)(a->progress * (double)a->width) : 0;
    if (prog_w > 0 && prog_w < 20) prog_w = 20;
    if (prog_w > a->width) prog_w = a->width;
    int cur_vis = (!cur_overlay && a->cursor_visible) ? 1 : 0;

    int full = a->force_redraw || (cur_overlay != 0) || (a->prev_overlay != 0);
    int dirty_y0 = full ? 0 : a->height;
    int dirty_y1 = full ? a->height : 0;
    int swap_rb = (a->xwd_rmask == 0x00FF0000 && a->ro == 0) || (a->xwd_rmask == 0x000000FF && a->ro == 16);

    if (a->xwd_map) {
        size_t rbytes = (size_t)a->width * 4u;
        for (int y = 0; y < a->height; y++) {
            const uint8_t *src = a->xwd_map + a->xwd_off + (size_t)y * (size_t)a->xwd_stride;
            uint8_t *prev = a->prev_xwd + (size_t)y * rbytes;
            if (full || memcmp(src, prev, rbytes) != 0) {
                memcpy(prev, src, rbytes);
                convert_xwd_row(a, (const uint32_t *)src, (uint32_t *)(a->back + (size_t)y * rbytes), swap_rb);
                expand_dirty(&dirty_y0, &dirty_y1, y, y + 1, a->height);
            }
        }
    }

    int cur_changed = (cur_vis != a->prev_cur_vis) ||
                      (cur_vis && (a->ptr_x != a->prev_cur_x || a->ptr_y != a->prev_cur_y));
    int banner_changed = (banner_vis != a->prev_banner_vis);
    int prog_changed = (prog_w != a->prev_prog_w);

    if (!full && a->xwd_map) {
        if (a->prev_cur_vis && (cur_changed || (dirty_y0 < a->prev_cur_y + 14 && dirty_y1 > a->prev_cur_y))) {
            int ry0 = a->prev_cur_y < 0 ? 0 : a->prev_cur_y;
            int ry1 = a->prev_cur_y + 14 > a->height ? a->height : a->prev_cur_y + 14;
            for (int y = ry0; y < ry1; y++) {
                const uint32_t *src = (const uint32_t *)(a->prev_xwd + (size_t)y * (size_t)a->width * 4u);
                convert_xwd_row(a, src, (uint32_t *)(a->back + (size_t)y * (size_t)a->width * 4u), swap_rb);
            }
            expand_dirty(&dirty_y0, &dirty_y1, ry0, ry1, a->height);
        }
        if (cur_vis && cur_changed) {
            expand_dirty(&dirty_y0, &dirty_y1, a->ptr_y, a->ptr_y + 14, a->height);
        }
        int banner_hit = (dirty_y0 < 36 && dirty_y1 > 8);
        if ((a->prev_banner_vis || banner_vis) && (banner_changed || banner_hit)) {
            for (int y = 8; y < 36; y++) {
                const uint32_t *src = (const uint32_t *)(a->prev_xwd + (size_t)y * (size_t)a->width * 4u);
                convert_xwd_row(a, src, (uint32_t *)(a->back + (size_t)y * (size_t)a->width * 4u), swap_rb);
            }
            expand_dirty(&dirty_y0, &dirty_y1, 8, 36, a->height);
        }
        int prog_hit = (dirty_y0 < 3);
        if ((a->prev_prog_w > 0 || prog_w > 0) && (prog_changed || prog_hit)) {
            for (int y = 0; y < 3; y++) {
                const uint32_t *src = (const uint32_t *)(a->prev_xwd + (size_t)y * (size_t)a->width * 4u);
                convert_xwd_row(a, src, (uint32_t *)(a->back + (size_t)y * (size_t)a->width * 4u), swap_rb);
            }
            expand_dirty(&dirty_y0, &dirty_y1, 0, 3, a->height);
        }
    }

    if (dirty_y0 < dirty_y1) {
        if (prog_w > 0 && (full || prog_changed || dirty_y0 < 3)) {
            const uint8_t acc[3] = { 66, 153, 255 };
            fill_rect(a, 0, 0, prog_w, 3, acc, 255);
        }
        if (banner_vis && (full || banner_changed || (dirty_y0 < 36 && dirty_y1 > 8))) {
            const uint8_t bbg[3] = { 12, 16, 26 };
            const uint8_t bfg[3] = { 236, 242, 252 };
            const uint8_t acc[3] = { 66, 153, 255 };
            fill_rect(a, 12, 8, a->width - 24, 28, bbg, 220);
            draw_rect(a, 12, 8, a->width - 24, 28, acc, 160);
            draw_text(a, &FONT_XS, 22, 8 + (28 - FONT_XS.line_h) / 2, a->width - 44, a->banner_msg, bfg);
        }
        if (a->osk_mode) draw_osk_overlay(a);
        else if (a->show_hint) draw_hint_overlay(a);
        else if (cur_vis && (full || cur_changed || (dirty_y0 < a->ptr_y + 14 && dirty_y1 > a->ptr_y))) {
            draw_cursor(a, a->ptr_x, a->ptr_y);
        }

        flush_hw_span(a, dirty_y0, dirty_y1);
    }

    a->prev_cur_vis = cur_vis;
    a->prev_cur_x = a->ptr_x;
    a->prev_cur_y = a->ptr_y;
    a->prev_banner_vis = banner_vis;
    a->prev_prog_w = prog_w;
    a->prev_overlay = cur_overlay;
    a->force_redraw = 0;
}

static void handle_osk_button(BrowserApp *a, int idx) {
    a->force_redraw = 1;
    if (idx == 14) {
        a->osk_mode = 0;
        return;
    }
    if (idx == 0 || idx == 15) {
        if (a->osk_r == 0) { a->osk_r = -1; a->osk_sug = a->osk_c / 4; if (a->osk_sug > 2) a->osk_sug = 2; }
        else if (a->osk_r == -1) a->osk_r = 3;
        else a->osk_r--;
    } else if (idx == 1 || idx == 16) {
        if (a->osk_r == -1) a->osk_r = 0;
        else if (a->osk_r == 3) a->osk_r = -1;
        else a->osk_r++;
    } else if (idx == 2 || idx == 17) {
        if (a->osk_r == -1) a->osk_sug = (a->osk_sug + 2) % 3;
        else a->osk_c = (a->osk_c + 9) % 10;
    } else if (idx == 3 || idx == 18) {
        if (a->osk_r == -1) a->osk_sug = (a->osk_sug + 1) % 3;
        else a->osk_c = (a->osk_c + 1) % 10;
    } else if (idx == 7) {
        a->osk_layer = (a->osk_layer + 1) % 3;
    } else if (idx == 6) {
        size_t len = strlen(a->osk_buf);
        if (len + 1 < sizeof(a->osk_buf)) { a->osk_buf[len] = ' '; a->osk_buf[len + 1] = '\0'; }
    } else if (idx == 5) {
        size_t len = strlen(a->osk_buf);
        if (len > 0) a->osk_buf[len - 1] = '\0';
        else a->osk_mode = 0;
    } else if (idx == 4) {
        if (a->osk_r == -1) {
            if (a->osk_mode == 2) {
                if (a->osk_sug == 0) {
                    a->osk_mode = 0;
                    type_into_page(a, a->osk_buf, 1);
                } else if (a->osk_sug == 1) {
                    a->osk_mode = 0;
                    if (a->osk_buf[0]) type_into_page(a, a->osk_buf, 0);
                } else {
                    a->osk_buf[0] = '\0';
                    clear_focused_field(a);
                    set_banner(a, "Cleared input field", 1200);
                }
                return;
            }
            const char *sugs[3];
            get_osk_sugs(a, sugs);
            const char *w = sugs[a->osk_sug];
            if (!a->osk_buf[0] || strncmp(w, "https://", 8) == 0) {
                snprintf(a->osk_buf, sizeof(a->osk_buf), "%s", w);
            } else {
                size_t len = strlen(a->osk_buf);
                size_t wl = strlen(w);
                if (len + wl + 1 < sizeof(a->osk_buf)) memcpy(a->osk_buf + len, w, wl + 1);
            }
        } else {
            size_t len = strlen(a->osk_buf);
            if (len + 1 < sizeof(a->osk_buf)) {
                a->osk_buf[len] = OSK_LAYERS[a->osk_layer][a->osk_r][a->osk_c];
                a->osk_buf[len + 1] = '\0';
            }
        }
    } else if (idx == 13) {
        int mode = a->osk_mode;
        a->osk_mode = 0;
        if (mode == 1) {
            if (a->osk_buf[0]) navigate_input(a, a->osk_buf);
        } else {
            type_into_page(a, a->osk_buf, 1);
        }
    }
}

static void send_scroll(BrowserApp *a, unsigned int btn, int steps) {
    if (!a->dpy) return;
    XTestFakeMotionEvent(a->dpy, -1, a->ptr_x, a->ptr_y, 0);
    for (int k = 0; k < steps; k++) {
        XTestFakeButtonEvent(a->dpy, btn, True, 0);
        XTestFakeButtonEvent(a->dpy, btn, False, 0);
    }
    XFlush(a->dpy);
}

static void handle_button(BrowserApp *a, int idx) {
    if (a->osk_mode) {
        handle_osk_button(a, idx);
        return;
    }
    if (idx == 14) {
        a->quit = 1;
        gtk_main_quit();
        return;
    }
    if (idx == 12) {
        a->show_hint = !a->show_hint;
        a->force_redraw = 1;
        return;
    }
    if (a->show_hint) {
        if (idx == 4 || idx == 5 || idx == 13) {
            a->show_hint = 0;
            a->force_redraw = 1;
        }
        return;
    }
    if (idx == 0) {
        if (a->cursor_visible && now_ms() - a->cursor_last_ms > 2500ULL) a->cursor_visible = 0;
        send_scroll(a, 4, 3);
    } else if (idx == 1) {
        if (a->cursor_visible && now_ms() - a->cursor_last_ms > 2500ULL) a->cursor_visible = 0;
        send_scroll(a, 5, 3);
    } else if (idx == 2) {
        if (a->cursor_visible && now_ms() - a->cursor_last_ms > 2500ULL) a->cursor_visible = 0;
        send_scroll(a, 6, 2);
    } else if (idx == 3) {
        if (a->cursor_visible && now_ms() - a->cursor_last_ms > 2500ULL) a->cursor_visible = 0;
        send_scroll(a, 7, 2);
    } else if (idx == 4) {
        if (!a->cursor_visible) {
            a->cursor_visible = 1;
            a->cursor_last_ms = now_ms();
            set_banner(a, "Move Left Stick to aim cursor, press A to click", 1800);
        } else if (a->dpy) {
            a->cursor_last_ms = now_ms();
            XTestFakeMotionEvent(a->dpy, -1, a->ptr_x, a->ptr_y, 0);
            XTestFakeButtonEvent(a->dpy, 1, True, 0);
            XTestFakeButtonEvent(a->dpy, 1, False, 0);
            XFlush(a->dpy);
        }
    } else if (idx == 5) {
        if (webkit_web_view_can_go_back(a->web)) {
            webkit_web_view_go_back(a->web);
            set_banner(a, "Back", 1000);
        } else {
            a->quit = 1;
            gtk_main_quit();
        }
    } else if (idx == 8) {
        if (webkit_web_view_can_go_back(a->web)) {
            webkit_web_view_go_back(a->web);
            set_banner(a, "Back", 1000);
        }
    } else if (idx == 9) {
        if (webkit_web_view_can_go_forward(a->web)) {
            webkit_web_view_go_forward(a->web);
            set_banner(a, "Forward", 1000);
        }
    } else if (idx == 10) {
        a->zoom -= 0.1;
        if (a->zoom < 0.6) a->zoom = 0.6;
        webkit_web_view_set_zoom_level(a->web, a->zoom);
        char zm[32];
        snprintf(zm, sizeof(zm), "Zoom %d%%", (int)(a->zoom * 100.0 + 0.5));
        set_banner(a, zm, 1200);
    } else if (idx == 11) {
        a->zoom += 0.1;
        if (a->zoom > 2.2) a->zoom = 2.2;
        webkit_web_view_set_zoom_level(a->web, a->zoom);
        char zm[32];
        snprintf(zm, sizeof(zm), "Zoom %d%%", (int)(a->zoom * 100.0 + 0.5));
        set_banner(a, zm, 1200);
    } else if (idx == 6) {
        a->osk_mode = 1;
        a->osk_layer = 0;
        a->osk_r = 1;
        a->osk_c = 0;
        a->osk_buf[0] = '\0';
        a->force_redraw = 1;
    } else if (idx == 13) {
        a->osk_mode = 2;
        a->osk_layer = 0;
        a->osk_r = 1;
        a->osk_c = 0;
        a->osk_buf[0] = '\0';
        a->force_redraw = 1;
    } else if (idx == 7) {
        webkit_web_view_reload(a->web);
        set_banner(a, "Reloading...", 1400);
    }
}

static double stick_velocity(int d) {
    int ad = (d < 0) ? -d : d;
    if (ad <= 16) return 0.0;
    double sgn = (d < 0) ? -1.0 : 1.0;
    double t = (double)(ad - 16) / 84.0;
    if (t > 1.0) t = 1.0;
    return sgn * (130.0 + 470.0 * t + 600.0 * t * t);
}

static void poll_input(BrowserApp *a) {
    if (a->rp2_fd < 0) return;
    uint8_t raw[RP2_TOTAL_N];
    ssize_t n = read(a->rp2_fd, raw, RP2_TOTAL_N);
    if (n < RP2_GPIO_N) return;
    uint64_t now = now_ms();
    double dt = (a->last_input_ms > 0 && now > a->last_input_ms)
                ? ((double)(now - a->last_input_ms) / 1000.0) : 0.020;
    if (dt < 0.008) dt = 0.008;
    if (dt > 0.080) dt = 0.080;
    a->last_input_ms = now;

    for (int i = 0; i < RP2_GPIO_N; i++) {
        uint8_t pr = (raw[i] != a->base[i]) ? 1 : 0;
        int is_rslider = (i >= 15 && i <= 18);
        if (is_rslider && !a->osk_mode && !a->show_hint) {
            int ri = i - 15;
            if (pr) {
                if (now >= a->rstick_scroll_ms[ri]) {
                    if (a->cursor_visible && now - a->cursor_last_ms > 2500ULL) a->cursor_visible = 0;
                    static const unsigned int RBTN[4] = { 4, 5, 6, 7 };
                    send_scroll(a, RBTN[ri], (ri < 2) ? 2 : 1);
                    a->rstick_scroll_ms[ri] = now + 45ULL;
                }
            } else {
                a->rstick_scroll_ms[ri] = 0;
            }
            a->prev[i] = pr;
            continue;
        }
        if (pr && !a->prev[i]) {
            handle_button(a, i);
            a->hold_ms[i] = now + 220;
        } else if (!pr && a->prev[i]) {
            a->hold_ms[i] = 0;
        } else if (pr && a->hold_ms[i] > 0 && now >= a->hold_ms[i]) {
            if (i <= 3 || (a->osk_mode && (i == 5 || i >= 15))) {
                handle_button(a, i);
                a->hold_ms[i] = now + 65;
            }
        }
        a->prev[i] = pr;
    }

    if (n >= RP2_TOTAL_N && !a->osk_mode && !a->show_hint) {
        int bx = a->base[19] ? (int)a->base[19] : 128;
        int by = a->base[20] ? (int)a->base[20] : 128;
        int dx = bx - (int)raw[19];
        int dy = by - (int)raw[20];
        double vx = stick_velocity(dx);
        double vy = stick_velocity(dy);
        if (vx != 0.0 || vy != 0.0) {
            a->ptr_fx += vx * dt;
            a->ptr_fy += vy * dt;
            if (a->ptr_fx < 0.0) a->ptr_fx = 0.0;
            if (a->ptr_fy < 0.0) a->ptr_fy = 0.0;
            if (a->ptr_fx > (double)(a->width - 1)) a->ptr_fx = (double)(a->width - 1);
            if (a->ptr_fy > (double)(a->height - 1)) a->ptr_fy = (double)(a->height - 1);
            a->ptr_x = (int)(a->ptr_fx + 0.5);
            a->ptr_y = (int)(a->ptr_fy + 0.5);
            a->cursor_visible = 1;
            a->cursor_last_ms = now;
            if (a->dpy) {
                XTestFakeMotionEvent(a->dpy, -1, a->ptr_x, a->ptr_y, 0);
                XFlush(a->dpy);
            }
        }
    }
}

static gboolean on_tick(gpointer user_data) {
    BrowserApp *a = (BrowserApp *)user_data;
    if (a->quit || g_sig_quit) {
        a->quit = 1;
        gtk_main_quit();
        return G_SOURCE_REMOVE;
    }
    poll_input(a);
    present_frame(a);
    if (a->dump_sec > 0 && now_ms() - a->start_ms >= a->dump_sec * 1000ULL) {
        a->force_redraw = 1;
        present_frame(a);
        if (a->dump_ppm) save_ppm(a, a->dump_ppm);
        a->quit = 1;
        gtk_main_quit();
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

static void on_load_changed(WebKitWebView *wv, WebKitLoadEvent ev, gpointer ud) {
    BrowserApp *a = (BrowserApp *)ud;
    const char *uri = webkit_web_view_get_uri(wv);
    if (uri) snprintf(a->cur_url, sizeof(a->cur_url), "%s", uri);
    if (ev == WEBKIT_LOAD_STARTED) {
        a->loading = 1;
    } else if (ev == WEBKIT_LOAD_COMMITTED) {
        a->loading = 1;
        a->page_committed = 1;
        a->force_redraw = 1;
    } else if (ev == WEBKIT_LOAD_FINISHED) {
        a->loading = 0;
        a->page_committed = 1;
        a->crash_count = 0;
        a->force_redraw = 1;
        const char *ttl = webkit_web_view_get_title(wv);
        if (ttl && ttl[0]) snprintf(a->cur_title, sizeof(a->cur_title), "%s", ttl);
    }
}

static gboolean on_load_failed(WebKitWebView *wv, WebKitLoadEvent ev, gchar *uri, GError *err, gpointer ud) {
    (void)wv; (void)ev; (void)uri;
    BrowserApp *a = (BrowserApp *)ud;
    a->loading = 0;
    a->page_committed = 1;
    char msg[96];
    snprintf(msg, sizeof(msg), "Load failed: %s (Y: Retry)", (err && err->message) ? err->message : "network error");
    set_banner(a, msg, 4500);
    return FALSE;
}

static void on_progress(GObject *obj, GParamSpec *pspec, gpointer ud) {
    (void)pspec;
    BrowserApp *a = (BrowserApp *)ud;
    a->progress = webkit_web_view_get_estimated_load_progress(WEBKIT_WEB_VIEW(obj));
}

static GtkWidget *on_create(WebKitWebView *wv, WebKitNavigationAction *act, gpointer ud) {
    (void)ud;
    WebKitURIRequest *req = webkit_navigation_action_get_request(act);
    if (req) {
        const char *uri = webkit_uri_request_get_uri(req);
        if (uri && uri[0]) {
            char murl[640];
            rewrite_mobile_url(uri, murl, sizeof(murl));
            webkit_web_view_load_uri(wv, murl);
        }
    }
    return NULL;
}

static gboolean on_decide_policy(WebKitWebView *wv, WebKitPolicyDecision *dec, WebKitPolicyDecisionType type, gpointer ud) {
    BrowserApp *a = (BrowserApp *)ud;
    if (type != WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION) return FALSE;
    WebKitNavigationPolicyDecision *nd = WEBKIT_NAVIGATION_POLICY_DECISION(dec);
    WebKitNavigationAction *act = webkit_navigation_policy_decision_get_navigation_action(nd);
    if (!act || webkit_navigation_action_get_navigation_type(act) != WEBKIT_NAVIGATION_TYPE_LINK_CLICKED) return FALSE;
    WebKitURIRequest *req = webkit_navigation_action_get_request(act);
    if (!req) return FALSE;
    const char *uri = webkit_uri_request_get_uri(req);
    if (!uri || !uri[0]) return FALSE;
    char murl[640];
    if (rewrite_mobile_url(uri, murl, sizeof(murl)) && strcmp(murl, a->last_rewrite) != 0) {
        snprintf(a->last_rewrite, sizeof(a->last_rewrite), "%.511s", murl);
        webkit_policy_decision_ignore(dec);
        webkit_web_view_load_uri(wv, murl);
        return TRUE;
    }
    return FALSE;
}

static gboolean on_web_crash(WebKitWebView *wv, WebKitWebProcessTerminationReason reason, gpointer ud) {
    (void)reason;
    BrowserApp *a = (BrowserApp *)ud;
    uint64_t now = now_ms();
    if (now - a->last_crash_ms > 15000ULL) a->crash_count = 0;
    a->last_crash_ms = now;
    a->crash_count++;
    a->page_committed = 1;
    if (a->crash_count <= 2 && a->cur_url[0]) {
        set_banner(a, "Page reloaded (memory limit)", 2200);
        webkit_web_view_load_uri(wv, a->cur_url);
    } else {
        set_banner(a, "Page crashed - press Y to reload or X for URL", 5000);
    }
    return TRUE;
}

static void start_initial_load(BrowserApp *a) {
    if (a->initial_loaded) return;
    a->initial_loaded = 1;
    navigate_input(a, a->start_url);
}

static void on_filter_saved(GObject *src, GAsyncResult *res, gpointer ud) {
    BrowserApp *a = (BrowserApp *)ud;
    GError *err = NULL;
    WebKitUserContentFilter *flt = webkit_user_content_filter_store_save_finish(
        WEBKIT_USER_CONTENT_FILTER_STORE(src), res, &err);
    if (flt) {
        webkit_user_content_manager_add_filter(a->ucm, flt);
        webkit_user_content_filter_unref(flt);
    }
    if (err) g_error_free(err);
    start_initial_load(a);
}

static void on_filter_loaded(GObject *src, GAsyncResult *res, gpointer ud) {
    BrowserApp *a = (BrowserApp *)ud;
    GError *err = NULL;
    WebKitUserContentFilter *flt = webkit_user_content_filter_store_load_finish(
        WEBKIT_USER_CONTENT_FILTER_STORE(src), res, &err);
    if (flt) {
        webkit_user_content_manager_add_filter(a->ucm, flt);
        webkit_user_content_filter_unref(flt);
        start_initial_load(a);
        return;
    }
    if (err) g_error_free(err);
    size_t jlen = 0;
    char *json = build_adblock_json(&jlen);
    if (!json) {
        start_initial_load(a);
        return;
    }
    GBytes *rules = g_bytes_new_take(json, jlen);
    webkit_user_content_filter_store_save(a->filter_store, FILTER_ID, rules, NULL, on_filter_saved, a);
    g_bytes_unref(rules);
}

static void on_sig(int sig) {
    (void)sig;
    if (g_sig_quit) _exit(0);
    g_sig_quit = 1;
}

int main(int argc, char **argv) {
    memset(&g_app, 0, sizeof(g_app));
    g_app.fb_fd = -1;
    g_app.xwd_fd = -1;
    g_app.rp2_fd = -1;
    g_app.ptr_fx = 320.0;
    g_app.ptr_fy = 240.0;
    g_app.ptr_x = 320;
    g_app.ptr_y = 240;
    g_app.zoom = 1.35;
    g_app.force_redraw = 1;
    g_app.start_ms = now_ms();

    const char *ds = getenv("RP2_BROWSER_DUMP_SEC");
    if (ds && atoi(ds) > 0) g_app.dump_sec = (uint64_t)atoi(ds);
    g_app.dump_ppm = getenv("RP2_BROWSER_DUMP_PPM");

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    const char *start_url = (argc >= 2 && argv[1][0]) ? argv[1] : "https://www.google.com";
    const char *xwd_path = (argc >= 3 && argv[2][0]) ? argv[2] : "/tmp/xvfb/Xvfb_screen0";
    snprintf(g_app.start_url, sizeof(g_app.start_url), "%.511s", start_url);

    if (init_fb(&g_app) != 0) return 1;
    snprintf(g_app.cur_url, sizeof(g_app.cur_url), "%.511s", start_url);
    draw_loading_splash(&g_app, start_url);
    flush_hw(&g_app);
    g_app.last_splash_ms = now_ms();

    gtk_init(&argc, &argv);
    g_app.dpy = XOpenDisplay(NULL);
    init_xwd(&g_app, xwd_path);
    init_input(&g_app);

    WebKitMemoryPressureSettings *mps = webkit_memory_pressure_settings_new();
    webkit_memory_pressure_settings_set_memory_limit(mps, 384);
    webkit_memory_pressure_settings_set_strict_threshold(mps, 0.85);
    webkit_memory_pressure_settings_set_conservative_threshold(mps, 0.65);
    webkit_memory_pressure_settings_set_kill_threshold(mps, 0.0);
    webkit_memory_pressure_settings_set_poll_interval(mps, 10.0);
    webkit_website_data_manager_set_memory_pressure_settings(mps);
    webkit_memory_pressure_settings_free(mps);

    WebKitWebsiteDataManager *dm = webkit_website_data_manager_new(
        "base-data-directory", "/tmp/browser_data",
        "base-cache-directory", "/tmp/browser_cache",
        NULL);
    WebKitWebContext *ctx = webkit_web_context_new_with_website_data_manager(dm);
    webkit_web_context_set_cache_model(ctx, WEBKIT_CACHE_MODEL_DOCUMENT_BROWSER);
    const gchar *langs[3] = { "en-US", "en", NULL };
    webkit_web_context_set_preferred_languages(ctx, langs);
    WebKitCookieManager *cm = webkit_web_context_get_cookie_manager(ctx);
    webkit_cookie_manager_set_persistent_storage(cm, "/tmp/browser_data/cookies.sqlite", WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);

    WebKitSettings *st = webkit_settings_new_with_settings(
        "enable-javascript", TRUE,
        "enable-webgl", FALSE,
        "enable-webaudio", FALSE,
        "enable-media-stream", FALSE,
        "enable-mediasource", FALSE,
        "enable-encrypted-media", FALSE,
        "enable-webrtc", FALSE,
        "enable-media-capabilities", FALSE,
        "media-playback-requires-user-gesture", TRUE,
        "enable-smooth-scrolling", FALSE,
        "enable-hyperlink-auditing", FALSE,
        "enable-dns-prefetching", TRUE,
        "enable-page-cache", TRUE,
        "enable-site-specific-quirks", TRUE,
        "enable-back-forward-navigation-gestures", FALSE,
        "javascript-can-open-windows-automatically", FALSE,
        "hardware-acceleration-policy", WEBKIT_HARDWARE_ACCELERATION_POLICY_NEVER,
        "minimum-font-size", 10,
        "user-agent", MOBILE_USER_AGENT,
        NULL);

    g_app.ucm = webkit_user_content_manager_new();
    WebKitUserScript *mshim = webkit_user_script_new(
        MOBILE_SHIM_JS,
        WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
        NULL, NULL);
    webkit_user_content_manager_add_script(g_app.ucm, mshim);
    webkit_user_script_unref(mshim);

    g_app.win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(g_app.win), FALSE);
    gtk_window_set_default_size(GTK_WINDOW(g_app.win), 640, 480);
    gtk_widget_set_size_request(g_app.win, 640, 480);
    gtk_window_move(GTK_WINDOW(g_app.win), 0, 0);

    g_app.web = WEBKIT_WEB_VIEW(g_object_new(
        WEBKIT_TYPE_WEB_VIEW,
        "web-context", ctx,
        "settings", st,
        "user-content-manager", g_app.ucm,
        NULL));
    webkit_web_view_set_zoom_level(g_app.web, g_app.zoom);
    gtk_container_add(GTK_CONTAINER(g_app.win), GTK_WIDGET(g_app.web));

    g_signal_connect(g_app.web, "load-changed", G_CALLBACK(on_load_changed), &g_app);
    g_signal_connect(g_app.web, "load-failed", G_CALLBACK(on_load_failed), &g_app);
    g_signal_connect(g_app.web, "notify::estimated-load-progress", G_CALLBACK(on_progress), &g_app);
    g_signal_connect(g_app.web, "create", G_CALLBACK(on_create), &g_app);
    g_signal_connect(g_app.web, "decide-policy", G_CALLBACK(on_decide_policy), &g_app);
    g_signal_connect(g_app.web, "web-process-terminated", G_CALLBACK(on_web_crash), &g_app);

    gtk_widget_show_all(g_app.win);

    g_app.filter_store = webkit_user_content_filter_store_new("/tmp/browser_data/filters");
    webkit_user_content_filter_store_load(g_app.filter_store, FILTER_ID, NULL, on_filter_loaded, &g_app);

    g_timeout_add(20, on_tick, &g_app);
    gtk_main();

    if (g_app.filter_store) g_object_unref(g_app.filter_store);
    if (g_app.rp2_fd >= 0) close(g_app.rp2_fd);
    if (g_app.xwd_map) munmap(g_app.xwd_map, g_app.xwd_sz);
    if (g_app.xwd_fd >= 0) close(g_app.xwd_fd);
    if (g_app.hw_mem) munmap(g_app.hw_mem, g_app.hw_sz);
    if (g_app.fb_fd >= 0) close(g_app.fb_fd);
    if (g_app.dpy) XCloseDisplay(g_app.dpy);
    free(g_app.prev_xwd);
    free(g_app.back);
    return 0;
}
