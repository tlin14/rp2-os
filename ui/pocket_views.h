#ifndef POCKET_VIEWS_H
#define POCKET_VIEWS_H

typedef struct {
    const char *title;
    const char *sub;
    const char *desc;
    const char *badge;
    uint8_t bg[3];
    uint8_t fg[3];
    int wide;
    int kind;
    const uint8_t *mask;
} MetroApp;

static const MetroApp METRO_APPS[13] = {
    { "Google", "Search | News", "Native Google Search, live Discover stories, Knowledge Panels, and article reader.", "LIVE", {255,255,255}, {32,33,36}, 0, 1, NULL },
    { "YouTube", "Search | 480p", "Search and play live YouTube videos over Wi-Fi directly to /dev/fb0.", "LIVE", {209,52,56}, {255,255,255}, 0, 2, NULL },
    { "Files", "eMMC | microSD", "Browse local ROMs, models, and config files on internal eMMC and microSD.", "LIVE", {217,119,6}, {255,255,255}, 0, 3, ICON_FILES },
    { "Game of Life", "44x28 | Sim", "Conway's Game of Life running natively on /dev/fb0 with Gosper Glider Gun.", "LIVE", {116,77,169}, {255,255,255}, 0, 3, ICON_LIFE },
    { "ChatGPT", "Cloud AI", "Native ChatGPT client over Wi-Fi using OpenAI API with gamepad OSK input.", "WIFI", {255,255,255}, {16,16,16}, 0, 4, ICON_METRO_CHATGPT },
    { "Media Player", "Video & Audio", "Offline video and audio player for MP4, MKV, MP3, WAV, and FLAC on microSD.", "AV", {13,148,136}, {255,255,255}, 0, 4, ICON_METRO_MEDIA },
    { "Email", "Inbox | IMAP", "Distraction-free IMAP inbox reader with Wi-Fi sync and quick triage.", "MAIL", {2,132,199}, {255,255,255}, 0, 4, ICON_METRO_EMAIL },
    { "Bible", "Offline Read", "Clean offline scripture reader with chapter jump, scroll, and bookmarks.", "READ", {124,45,18}, {255,255,255}, 0, 4, ICON_METRO_BIBLE },
    { "Weather", "Live Forecast", "Live Wi-Fi weather dashboard with temperature, humidity, wind, and city search.", "WIFI", {3,105,161}, {255,255,255}, 0, 4, ICON_METRO_WEATHER },
    { "World Clock", "TZ | Watch", "Multi-timezone desk clock with built-in stopwatch and lap counter.", "TIME", {51,65,85}, {255,255,255}, 0, 4, ICON_METRO_CLOCK },
    { "Metronome", "BPM | Click", "Precision visual pendulum and ALSA click metronome with tap tempo.", "BPM", {190,18,60}, {255,255,255}, 0, 4, ICON_METRO_METRONOME },
    { "Photos", "Digital Frame | Wallpaper", "Digital photo frame and slideshow viewer for JPEG and PNG photos on microSD.", "IMG", {5,150,105}, {255,255,255}, 1, 4, ICON_METRO_PHOTOS },
    { "Art Wall", "Digital Art Display", "Ambient 60 FPS generative digital art gallery with optional desk clock overlay.", "ART", {67,56,202}, {255,255,255}, 1, 4, ICON_METRO_ARTWALL }
};

#define GAME_COUNT 7
static const char *GAME_NAMES[GAME_COUNT] = {
    "Tetris", "Contra", "Legend of Kage", "Circus Charlie",
    "Pokemon Emerald", "Super Mario World", "Castlevania: SOTN"
};
static const char *GAME_TAGS[GAME_COUNT] = {
    "NES Puzzle | 60 FPS", "NES Action | 60 FPS", "NES Ninja | 60 FPS", "NES Arcade | 60 FPS",
    "GBA RPG | 1x-8x FF", "SNES Platformer | 60 FPS", "PS1 Metroidvania | 60 FPS"
};
static const char *GAME_BADGES[GAME_COUNT] = { "NES", "NES", "NES", "NES", "GBA", "SNES", "PS1" };
static const char *GAME_DESCS[GAME_COUNT] = {
    "Tengen's classic NES Tetris. A/B: Rotate, R2/L2: Speed, HOME: Save/Load Menu.",
    "Konami's 1988 run-and-gun classic. B: Shoot, Y: Turbo, A: Jump, HOME: Menu.",
    "Taito's 1986 ninja action classic. B: Sword, A: Shuriken, Up: Leap, HOME: Menu.",
    "Konami's 1986 circus arcade classic. Jump flaming rings and walk tightropes.",
    "Hoenn Pokemon RPG on GBA with auto saves and R2/L2 fast-forward (1x-8x).",
    "Nintendo's 1990 SNES masterpiece. B: Jump, Y: Run, A: Spin Jump, HOME: Menu.",
    "Konami's 1997 PS1 gothic classic. ARMv7 dynarec + NEON GPU, HOME: Save/Load."
};

#define GAME_BG_Y 44
#define GAME_BG_H 404

static uint32_t *g_game_bg_cache[GAME_COUNT] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL };
static int g_game_bg_theme = -1;
static int g_game_bg_flip = -1;

static void invalidate_game_bg_cache(void) {
    for (int i = 0; i < GAME_COUNT; i++) {
        if (g_game_bg_cache[i]) {
            free(g_game_bg_cache[i]);
            g_game_bg_cache[i] = NULL;
        }
    }
    g_game_bg_theme = g_theme_idx;
    g_game_bg_flip = g_game_shot_flip;
}

static void ensure_game_bg_cached(const Framebuffer *fb, int idx, const uint8_t *src) {
    if (g_game_bg_theme != g_theme_idx || g_game_bg_flip != g_game_shot_flip) {
        invalidate_game_bg_cache();
    }
    if (g_game_bg_cache[idx]) return;
    uint32_t *buf = malloc((size_t)fb->width * (size_t)GAME_BG_H * sizeof(uint32_t));
    if (!buf) return;
    const Theme *th = &THEMES[g_theme_idx];
    uint32_t sa = (g_theme_idx == 1) ? 196u : 182u;
    uint32_t inv = 256u - sa;
    uint32_t bg_r = (uint32_t)th->bg[0] * sa;
    uint32_t bg_g = (uint32_t)th->bg[1] * sa;
    uint32_t bg_b = (uint32_t)th->bg[2] * sa;

    for (int y = 0; y < GAME_BG_H; y++) {
        int sy = (y * CONTRA_SHOT_H) / GAME_BG_H;
        const uint8_t *srow = src + (size_t)sy * (size_t)CONTRA_SHOT_W * 4;
        uint32_t *drow = buf + (size_t)y * (size_t)fb->width;
        for (int x = 0; x < fb->width; x++) {
            int sx = (x * CONTRA_SHOT_W) / fb->width;
            const uint8_t *px = srow + (size_t)sx * 4;
            uint8_t r = (uint8_t)((bg_r + (uint32_t)px[0] * inv) >> 8);
            uint8_t g = (uint8_t)((bg_g + (uint32_t)px[1] * inv) >> 8);
            uint8_t b = (uint8_t)((bg_b + (uint32_t)px[2] * inv) >> 8);
            drow[x] = pack_rgb(fb, r, g, b);
        }
    }
    g_game_bg_cache[idx] = buf;
}

static void fb_blit_game_bg_fast(Framebuffer *fb, int idx, const uint8_t *src) {
    if (fb->headless || !fb->mem) return;
    ensure_game_bg_cached(fb, idx, src);
    uint32_t *buf = g_game_bg_cache[idx];
    if (!buf) return;
    size_t row_bytes = (size_t)fb->width * 4;
    for (int y = 0; y < GAME_BG_H; y++) {
        int py = GAME_BG_Y + y + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        memcpy(fb->mem + (size_t)py * (size_t)fb->line_len, buf + (size_t)y * (size_t)fb->width, row_bytes);
    }
}

static void fb_blit_rgba_scaled_fast(Framebuffer *fb, int dx, int dy, int dw, int dh,
                                     const uint8_t *src, int sw, int sh, uint32_t dim_256) {
    if (fb->headless || !fb->mem || !src || dw <= 0 || dh <= 0) return;
    int x0 = dx < 0 ? 0 : dx;
    int y0 = dy < GAME_BG_Y ? GAME_BG_Y : dy;
    int x1 = (dx + dw > fb->width) ? fb->width : (dx + dw);
    int y1 = (dy + dh > GAME_BG_Y + GAME_BG_H) ? (GAME_BG_Y + GAME_BG_H) : (dy + dh);
    if (x0 >= x1 || y0 >= y1) return;

    uint32_t step_x = ((uint32_t)sw << 16) / (uint32_t)dw;
    uint32_t step_y = ((uint32_t)sh << 16) / (uint32_t)dh;
    uint32_t sy_fp = (uint32_t)(y0 - dy) * step_y;
    uint32_t sx_start = (uint32_t)(x0 - dx) * step_x;
    const Theme *th = &THEMES[g_theme_idx];
    uint32_t inv = 256u - dim_256;
    uint32_t bg_r = (uint32_t)th->bg[0] * inv;
    uint32_t bg_g = (uint32_t)th->bg[1] * inv;
    uint32_t bg_b = (uint32_t)th->bg[2] * inv;

    for (int y = y0; y < y1; y++, sy_fp += step_y) {
        int py = y + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        int sy = (int)(sy_fp >> 16);
        const uint8_t *srow = src + (size_t)sy * (size_t)sw * 4;
        uint32_t *dst = (uint32_t *)(fb->mem + (size_t)py * (size_t)fb->line_len) + x0;
        uint32_t sx_fp = sx_start;
        if (dim_256 >= 255u) {
            for (int x = x0; x < x1; x++, sx_fp += step_x) {
                const uint8_t *px = srow + ((size_t)(sx_fp >> 16) << 2);
                *dst++ = pack_rgb(fb, px[0], px[1], px[2]);
            }
        } else {
            for (int x = x0; x < x1; x++, sx_fp += step_x) {
                const uint8_t *px = srow + ((size_t)(sx_fp >> 16) << 2);
                uint8_t r = (uint8_t)((bg_r + (uint32_t)px[0] * dim_256) >> 8);
                uint8_t g = (uint8_t)((bg_g + (uint32_t)px[1] * dim_256) >> 8);
                uint8_t b = (uint8_t)((bg_b + (uint32_t)px[2] * dim_256) >> 8);
                *dst++ = pack_rgb(fb, r, g, b);
            }
        }
    }
}

static void draw_games_carousel_frame(Framebuffer *fb, int center_idx, float offset_cards) {
    const Theme *th = &THEMES[g_theme_idx];
    const uint8_t *gshot1[GAME_COUNT] = {
        TETRIS_SHOT_1_RGBA, CONTRA_SHOT_1_RGBA, KAGE_SHOT_1_RGBA, CIRCUS_SHOT_1_RGBA,
        EMERALD_SHOT_1_RGBA, SMW_SHOT_1_RGBA, SOTN_SHOT_1_RGBA
    };
    const uint8_t *gshot2[GAME_COUNT] = {
        TETRIS_SHOT_2_RGBA, CONTRA_SHOT_2_RGBA, KAGE_SHOT_2_RGBA, CIRCUS_SHOT_2_RGBA,
        EMERALD_SHOT_2_RGBA, SMW_SHOT_2_RGBA, SOTN_SHOT_2_RGBA
    };
    const uint8_t *bg_src = g_game_shot_flip ? gshot2[center_idx] : gshot1[center_idx];

    draw_ide_chrome(fb, RAIL_GAMES, "L/R: Game   L1/R1: Mod   A: Play   Y: Flip Shot", 1, 0);
    fb_blit_game_bg_fast(fb, center_idx, bg_src);

    int order[3] = { -1, 1, 0 };
    for (int oi = 0; oi < 3; oi++) {
        int rel = order[oi];
        int idx = (center_idx + rel + GAME_COUNT) % GAME_COUNT;
        float pos = (float)rel + offset_cards;
        float dist = fabsf(pos);
        float sc = 1.0f - 0.18f * (dist > 1.0f ? 1.0f : dist);
        int cw = (int)(276.0f * sc);
        int ch = (int)(206.0f * sc);
        int cx = fb->width / 2 + (int)(pos * 292.0f) - cw / 2;
        int cy = 162 - ch / 2;
        uint32_t dim_256 = (dist < 0.25f) ? 256u : 136u;
        const uint8_t *main_img = g_game_shot_flip ? gshot2[idx] : gshot1[idx];

        fb_blit_rgba_scaled_fast(fb, cx, cy, cw, ch, main_img, CONTRA_SHOT_W, CONTRA_SHOT_H, dim_256);
        fb_draw_rrect(fb, cx - 2, cy - 2, cw + 4, ch + 4, 0, rel == 0 ? th->accent : th->border);
        if (rel == 0 && fabsf(offset_cards) < 0.18f) {
            fb_draw_rrect(fb, cx - 1, cy - 1, cw + 2, ch + 2, 0, th->accent);
            char tag[24];
            snprintf(tag, sizeof(tag), "0%d | %s", idx + 1, GAME_BADGES[idx]);
            fb_fill_rect_rgb(fb, cx + 8, cy + 8, 72, 20, th->bg);
            fb_draw_rrect(fb, cx + 8, cy + 8, 72, 20, 0, th->accent);
            fb_draw_hd_text(fb, &FONT_XS, cx + 14, hd_center_y(&FONT_XS, cy + 8, 20), 62, tag, th->accent);
        }
    }

    int dot_total = GAME_COUNT * 24 + 18;
    int dx = (fb->width - dot_total) / 2;
    for (int i = 0; i < GAME_COUNT; i++) {
        int dw = (i == center_idx) ? 34 : 16;
        fb_fill_rect_rgb(fb, dx, 278, dw, 3, (i == center_idx) ? th->accent : th->border);
        dx += dw + 8;
    }

    int mx = 18, mw = fb->width - 36, my = 294, mh = 138;
    fb_fill_rect_rgb(fb, mx, my, mw, mh, th->panel);
    fb_draw_rrect(fb, mx, my, mw, mh, 0, th->border);
    fb_draw_hd_text(fb, &FONT_LG, mx + 14, my + 8, mw - 140, GAME_NAMES[center_idx], th->text);
    fb_draw_hd_text(fb, &FONT_SM, mx + 14, my + 36, mw - 140, GAME_TAGS[center_idx], th->accent);
    fb_draw_hd_wrapped(fb, &FONT_MD, mx + 14, my + 58, mw - 134, my + mh - 6, GAME_DESCS[center_idx], th->dim, 0);

    fb_fill_rect_rgb(fb, mx + mw - 114, my + 50, 98, 36, th->accent);
    fb_draw_hd_text(fb, &FONT_SM, mx + mw - 100, hd_center_y(&FONT_SM, my + 50, 36), 76, "[A] PLAY", th->bg);
}

static void animate_games_carousel(Framebuffer *fb, int from_idx, int to_idx, int dir) {
    const int steps = 12;
    for (int s = 1; s < steps; s++) {
        float t = (float)s / (float)steps;
        float inv = 1.0f - t;
        float ease = 1.0f - inv * inv * inv;
        float off = (dir > 0) ? (1.0f - ease) : -(1.0f - ease);
        draw_games_carousel_frame(fb, to_idx, off);
        fb_present(fb);
        usleep(8000);
    }
    (void)from_idx;
}

static void draw_apps_metro_grid(Framebuffer *fb, int cursor) {
    const Theme *th = &THEMES[g_theme_idx];
    draw_ide_chrome(fb, RAIL_APPS, "D-Pad: Select App   A: Open   L1/R1: Module", 1, 0);

    int pad_x = 14, pad_y = 52, gap = 7;
    int col_w = (fb->width - pad_x * 2 - gap * 4) / 5;
    int row_h = 102;

    for (int i = 0; i < 13; i++) {
        const MetroApp *a = &METRO_APPS[i];
        int r = 0, c = 0, span = 1;
        if (i < 5) { r = 0; c = i; }
        else if (i < 10) { r = 1; c = i - 5; }
        else if (i == 10) { r = 2; c = 0; }
        else if (i == 11) { r = 2; c = 1; span = 2; }
        else { r = 2; c = 3; span = 2; }

        int x = pad_x + c * (col_w + gap);
        int y = pad_y + r * (row_h + gap);
        int w = col_w * span + gap * (span - 1);
        int sel = (i == cursor);

        fb_fill_rect_rgb(fb, x, y, w, row_h, a->bg);
        if (!sel) fb_fill_rect_alpha(fb, x, y, w, row_h, th->bg, 42);
        if (sel) {
            fb_draw_rrect(fb, x - 2, y - 2, w + 4, row_h + 4, 0, th->accent);
            fb_draw_rrect(fb, x - 1, y - 1, w + 2, row_h + 2, 0, th->accent);
        }

        if (a->kind == 1) {
            fb_blit_rgba(fb, x + 9, y + 9, GOOGLE_LOGO_28_W, GOOGLE_LOGO_28_H, GOOGLE_LOGO_28_RGBA);
        } else if (a->kind == 2) {
            fb_blit_rgba(fb, x + 9, y + 11, YT_LOGO_28_W, YT_LOGO_28_H, YT_LOGO_28_RGBA);
        } else if (a->kind == 3 && a->mask) {
            fb_blit_alpha(fb, x + 10, y + 10, HD_ICON_SZ, HD_ICON_SZ, a->mask, a->fg);
        } else if (a->kind == 4 && a->mask) {
            fb_blit_alpha(fb, x + 9, y + 9, APP_ICON_SZ, APP_ICON_SZ, a->mask, a->fg);
        }

        fb_draw_hd_text(fb, &FONT_SM, x + 10, y + row_h - 38, w - 16, a->title, a->fg);
        fb_draw_hd_text(fb, &FONT_XS, x + 10, y + row_h - 19, w - 16, a->sub, a->fg);
    }

    int iy = 382;
    fb_fill_rect_rgb(fb, pad_x, iy, fb->width - pad_x * 2, 54, th->card);
    fb_draw_rrect(fb, pad_x, iy, fb->width - pad_x * 2, 54, 0, th->border);
    fb_draw_hd_text(fb, &FONT_SM, pad_x + 12, iy + 8, 220, METRO_APPS[cursor].title, th->accent);
    fb_draw_hd_text(fb, &FONT_XS, pad_x + 12, iy + 29, fb->width - pad_x * 2 - 110, METRO_APPS[cursor].desc, th->text);
    fb_fill_rect_rgb(fb, fb->width - pad_x - 92, iy + 13, 80, 28, th->accent);
    fb_draw_hd_text(fb, &FONT_XS, fb->width - pad_x - 80, iy + 20, 64, "[A] OPEN", th->bg);
}

static void draw_system_view(Framebuffer *fb, int sys_cursor) {
    const Theme *th = &THEMES[g_theme_idx];
    draw_ide_chrome(fb, RAIL_SYS, "U/D: Select   A: Execute   Y: Theme   L1/R1: Module", 1, 0);

    const char *items[5] = { "Wi-Fi Network", "Bluetooth", "Display & Theme", "Input Tester", "Power & Reboot" };
    const char *tags[5] = { "NET", "BT", "LCD", "HW", "PWR" };
    int lw = 236;
    fb_fill_rect_rgb(fb, lw, 44, 1, 404, th->border);

    for (int i = 0; i < 5; i++) {
        int ry = 44 + i * 48;
        int sel = (i == sys_cursor);
        if (sel) fb_fill_rect_rgb(fb, 0, ry, lw, 47, th->accent);
        fb_fill_rect_rgb(fb, 0, ry + 47, lw, 1, th->border);
        char row[48];
        snprintf(row, sizeof(row), "0%d %s", i + 1, items[i]);
        fb_draw_hd_text(fb, &FONT_SM, 12, hd_center_y(&FONT_SM, ry, 47), lw - 56, row, sel ? th->bg : th->text);
        fb_draw_hd_text(fb, &FONT_XS, lw - 40, hd_center_y(&FONT_XS, ry, 47), 34, tags[i], sel ? th->bg : th->dim);
    }

    int rx = lw + 18, rw = fb->width - rx - 16;
    long free_mb = 0, total_mb = 1000, emmc_f = 0, emmc_t = 0, sd_f = 0, sd_t = 0;
    read_mem_mb(&free_mb, &total_mb);
    read_disk_mb("/mnt/internal", &emmc_f, &emmc_t);
    read_disk_mb("/mnt/sd", &sd_f, &sd_t);

    char path[64];
    snprintf(path, sizeof(path), "/system/%s", tags[sys_cursor]);
    fb_draw_hd_text(fb, &FONT_XS, rx, 50, rw, path, th->dim);
    fb_draw_hd_text(fb, &FONT_LG, rx, 72, rw, items[sys_cursor], th->text);

    const char *sdesc[5] = {
        "Scan wireless access points, connect with the gamepad OSK, and inspect IP link status.",
        "Scan and pair wireless headphones or gamepads over native BlueZ.",
        "Switch between Homebrew Hacker Dark and Crisp Light palettes.",
        "Verify every Retroid Pocket 2 GPIO button, analog stick, volume key, and power key.",
        "Sync filesystems cleanly. Press A to Reboot or X to Power Off."
    };
    fb_draw_hd_wrapped(fb, &FONT_SM, rx, 108, rw, 174, sdesc[sys_cursor], th->dim, 0);

    char buf[96];
    fb_fill_rect_rgb(fb, rx, 184, rw, 1, th->border);
    snprintf(buf, sizeof(buf), "RAM Free:      %ld / %ld MB", free_mb, total_mb);
    fb_draw_hd_text(fb, &FONT_SM, rx, 198, rw, buf, th->text);
    snprintf(buf, sizeof(buf), "Internal eMMC: %ld / %ld MB free", emmc_f, emmc_t);
    fb_draw_hd_text(fb, &FONT_SM, rx, 224, rw, buf, th->text);
    snprintf(buf, sizeof(buf), "MicroSD Card:  %ld / %ld MB free", sd_f, sd_t);
    fb_draw_hd_text(fb, &FONT_SM, rx, 250, rw, buf, th->text);
    snprintf(buf, sizeof(buf), "Theme:         %s", th->name);
    fb_draw_hd_text(fb, &FONT_SM, rx, 276, rw, buf, th->accent);
    fb_draw_hd_text(fb, &FONT_XS, rx, 304, rw, "CPU: MT6580 Quad Cortex-A7 NEON | Linux 3.18.19", th->dim);

    fb_fill_rect_rgb(fb, rx, 326, rw, 56, th->panel);
    fb_draw_rrect(fb, rx, 326, rw, 56, 0, th->border);
    for (int i = 0; i < HIST_N; i++) {
        int idx = (g_load_pos + i) % HIST_N;
        int h = (g_load_hist[idx] * 44) / 100;
        if (h < 3) h = 3;
        fb_fill_rect_rgb(fb, rx + 8 + i * 14, 376 - h, 9, h, th->accent);
    }

    if (sys_cursor == 4) {
        fb_fill_rect_rgb(fb, rx, 398, 130, 32, th->accent);
        fb_draw_hd_text(fb, &FONT_SM, rx + 16, 406, 108, "[A] REBOOT", th->bg);
        fb_fill_rect_rgb(fb, rx + 144, 398, 150, 32, th->warn);
        fb_draw_hd_text(fb, &FONT_SM, rx + 158, 406, 128, "[X] POWER OFF", th->bg);
    } else {
        fb_fill_rect_rgb(fb, rx, 398, 148, 32, th->accent);
        fb_draw_hd_text(fb, &FONT_SM, rx + 18, 406, 120, "[A] EXECUTE", th->bg);
    }
}

typedef struct {
    RailTab rail;
    int item_idx;
    const char *scope;
    const char *title;
} SearchHit;

static int build_search_hits(SearchHit out[6]) {
    int n = 0;
    char lq[64];
    size_t ql = strlen(g_search_query);
    for (size_t i = 0; i <= ql && i < sizeof(lq); i++) {
        char ch = g_search_query[i];
        lq[i] = (ch >= 'A' && ch <= 'Z') ? (char)(ch + 32) : ch;
    }

    for (int i = 0; i < GAME_COUNT && n < 6; i++) {
        if (!ql || strcasestr(GAME_NAMES[i], lq)) {
            out[n++] = (SearchHit){ RAIL_GAMES, i, "GAMES", GAME_NAMES[i] };
        }
    }
    for (int i = 0; i < 13 && n < 6; i++) {
        if (!ql || strcasestr(METRO_APPS[i].title, lq) || strcasestr(METRO_APPS[i].sub, lq)) {
            out[n++] = (SearchHit){ RAIL_APPS, i, "APPS", METRO_APPS[i].title };
        }
    }
    for (int i = 0; i < g_chat_count && n < 6; i++) {
        if (!ql || strcasestr(g_chats[i].title, lq) || strcasestr(g_chats[i].prompt, lq)) {
            out[n++] = (SearchHit){ RAIL_AI, i + 1, "AI", g_chats[i].title };
        }
    }
    const char *snames[5] = { "Wi-Fi Network", "Bluetooth", "Display & Theme", "Input Tester", "Power & Reboot" };
    for (int i = 0; i < 5 && n < 6; i++) {
        if (!ql || strcasestr(snames[i], lq)) {
            out[n++] = (SearchHit){ RAIL_SYS, i, "SYS", snames[i] };
        }
    }
    return n;
}

static void draw_universal_search(Framebuffer *fb) {
    const Theme *th = &THEMES[g_theme_idx];
    draw_ide_chrome(fb, g_search_return_rail, "D-Pad: Key   A: Type   Y: Del   L1/R1: Match   Start: Go   B/SEL: Close", 1, 0);

    int mx = 22, mw = fb->width - 44;
    fb_fill_rect_rgb(fb, mx, 48, mw, 34, th->card);
    fb_draw_rrect(fb, mx, 48, mw, 34, 0, th->accent);
    char qline[96];
    snprintf(qline, sizeof(qline), "SEARCH > %s_", g_search_query);
    fb_draw_hd_text(fb, &FONT_MD, mx + 12, 56, mw - 24, qline, th->accent);

    SearchHit hits[6];
    int hcnt = build_search_hits(hits);
    if (g_search_sel >= hcnt) g_search_sel = 0;
    for (int i = 0; i < 3; i++) {
        int hy = 90 + i * 32;
        if (i < hcnt) {
            int sel = (i == g_search_sel);
            fb_fill_rect_rgb(fb, mx, hy, mw, 28, sel ? th->accent : th->panel);
            fb_draw_rrect(fb, mx, hy, mw, 28, 0, sel ? th->accent : th->border);
            char lbl[96];
            snprintf(lbl, sizeof(lbl), "[%s]  %s", hits[i].scope, hits[i].title);
            fb_draw_hd_text(fb, &FONT_SM, mx + 10, hy + 6, mw - 20, lbl, sel ? th->bg : th->text);
        }
    }

    int kw = 58, kh = 54, ox = mx + 6, oy = 200;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 10; c++) {
            int kx = ox + c * kw;
            int ky = oy + r * kh;
            char s[2] = { OSK_ROWS[r][c], '\0' };
            int tw = hd_text_width(&FONT_MD, s);
            int sel = (r == g_search_osk_r && c == g_search_osk_c);
            fb_fill_rect_rgb(fb, kx, ky, kw - 6, kh - 6, sel ? th->accent : th->card);
            fb_draw_rrect(fb, kx, ky, kw - 6, kh - 6, 0, sel ? th->accent : th->border);
            fb_draw_hd_text(fb, &FONT_MD, kx + (kw - 6 - tw) / 2, ky + 14, kw, s, sel ? th->bg : th->text);
        }
    }
}

static void draw_models_modal(Framebuffer *fb) {
    const Theme *th = &THEMES[g_theme_idx];
    draw_ide_chrome(fb, RAIL_AI, "U/D: Select Model   A: Activate   Y: Rescan   B: Back", 1, 0);

    int mx = 40, mw = fb->width - 80;
    fb_fill_rect_rgb(fb, mx, 54, mw, 376, th->panel);
    fb_draw_rrect(fb, mx, 54, mw, 376, 0, th->accent);
    fb_draw_hd_text(fb, &FONT_MD, mx + 16, 68, mw - 32, "SELECT LOCAL MODEL (AI AGENTS)", th->accent);
    fb_fill_rect_rgb(fb, mx + 16, 96, mw - 32, 1, th->border);

    if (g_model_count == 0) {
        fb_draw_hd_text(fb, &FONT_SM, mx + 16, 118, mw - 32, "No models found in /mnt/internal/models or /mnt/sd/rp2os/models.", th->warn);
        return;
    }

    for (int i = 0; i < g_model_count && i < 6; i++) {
        int ry = 108 + i * 48;
        int sel = (i == g_model_modal_cursor);
        fb_fill_rect_rgb(fb, mx + 16, ry, mw - 32, 42, sel ? th->accent : th->card);
        fb_draw_rrect(fb, mx + 16, ry, mw - 32, 42, 0, sel ? th->accent : th->border);
        char line[96];
        snprintf(line, sizeof(line), "%s%s", (i == g_selected_model) ? "* " : "  ", g_models[i].name);
        fb_draw_hd_text(fb, &FONT_SM, mx + 26, ry + 6, mw - 180, line, sel ? th->bg : th->text);
        snprintf(line, sizeof(line), "%s | %ld MB | %s",
                 g_models[i].is_rp2m ? "NEON" : "GGUF", g_models[i].size_mb, g_models[i].loc);
        fb_draw_hd_text(fb, &FONT_XS, mx + 26, ry + 24, mw - 120, line, sel ? th->bg : th->dim);
    }
}

static void draw_new_app_subview(Framebuffer *fb, SubView sub) {
    const Theme *th = &THEMES[g_theme_idx];
    int mx = 16, mw = fb->width - 32;

    if (sub == SUB_CHATGPT) {
        draw_app_chrome(fb, "CHATGPT", "X: Ask Prompt   Y: API Key   U/D: Scroll   B/HOME: Back");
        fb_draw_hd_text(fb, &FONT_XS, mx, 42, mw, g_cgpt_status, th->accent);
        fb_fill_rect_rgb(fb, mx, 62, mw, 1, th->border);
        fb_draw_hd_wrapped(fb, &FONT_SM, mx, 72, mw, 436, g_cgpt_reply, th->text, g_cgpt_scroll);
    } else if (sub == SUB_MEDIA) {
        draw_app_chrome(fb, "MEDIA PLAYER", "U/D: Select   A: Play   Y: Rescan SD   B/HOME: Back");
        if (g_media_count == 0) {
            fb_draw_hd_wrapped(fb, &FONT_SM, mx, 56, mw, 300,
                               "No media files found.\n\nCopy .mp4, .mkv, .mp3, .wav, or .flac files to /mnt/sd/media/ via:\n./scripts/push_sd.sh movie.mp4 media/movie.mp4\n\nPress Y to rescan.",
                               th->dim, 0);
        } else {
            int start = (g_media_cursor >= 9) ? (g_media_cursor - 8) : 0;
            for (int i = 0; i < 9 && (start + i) < g_media_count; i++) {
                int idx = start + i;
                int ry = 42 + i * 44;
                int sel = (idx == g_media_cursor);
                fb_fill_rect_rgb(fb, mx, ry, mw, 38, sel ? th->accent : th->card);
                fb_draw_rrect(fb, mx, ry, mw, 38, 0, sel ? th->accent : th->border);
                fb_draw_hd_text(fb, &FONT_SM, mx + 12, hd_center_y(&FONT_SM, ry, 38), mw - 140, g_media[idx].name, sel ? th->bg : th->text);
                char meta[48];
                snprintf(meta, sizeof(meta), "%s | %ld KB", g_media[idx].is_video ? "VID" : "AUD", g_media[idx].size_kb);
                int mw2 = hd_text_width(&FONT_XS, meta);
                fb_draw_hd_text(fb, &FONT_XS, mx + mw - mw2 - 12, hd_center_y(&FONT_XS, ry, 38), mw2 + 4, meta, sel ? th->bg : th->dim);
            }
        }
    } else if (sub == SUB_EMAIL) {
        draw_app_chrome(fb, "EMAIL", "U/D: Select Mail   Y: Sync IMAP   B/HOME: Back");
        int lw = 228;
        fb_fill_rect_rgb(fb, lw, 32, 1, 416, th->border);
        fb_draw_hd_text(fb, &FONT_XS, 12, 42, lw - 24, g_mail_status, th->accent);
        fb_fill_rect_rgb(fb, 0, 62, lw, 1, th->border);
        for (int i = 0; i < g_mail_count; i++) {
            int ry = 64 + i * 56;
            int sel = (i == g_mail_cursor);
            if (sel) fb_fill_rect_rgb(fb, 0, ry, lw, 54, th->accent);
            fb_fill_rect_rgb(fb, 0, ry + 54, lw, 1, th->border);
            fb_draw_hd_text(fb, &FONT_SM, 10, ry + 8, lw - 20, g_mail[i].subject, sel ? th->bg : th->text);
            fb_draw_hd_text(fb, &FONT_XS, 10, ry + 30, lw - 20, g_mail[i].from, sel ? th->bg : th->dim);
        }
        int rx = lw + 16, rw = fb->width - rx - 14;
        MailMsg *m = &g_mail[g_mail_cursor];
        fb_draw_hd_text(fb, &FONT_MD, rx, 42, rw, m->subject, th->text);
        char fhdr[96];
        snprintf(fhdr, sizeof(fhdr), "From: %s   |   %s", m->from, m->date);
        fb_draw_hd_text(fb, &FONT_XS, rx, 70, rw, fhdr, th->accent);
        fb_fill_rect_rgb(fb, rx, 90, rw, 1, th->border);
        fb_draw_hd_wrapped(fb, &FONT_SM, rx, 102, rw, 436, m->body, th->text, 0);
    } else if (sub == SUB_BIBLE) {
        draw_app_chrome(fb, "BIBLE", "L/R: Chapter   U/D: Scroll   Y: Bookmark   B/HOME: Back");
        const BibleChap *c = &BIBLE_CHAPS[g_bible_idx];
        char hdr[96];
        snprintf(hdr, sizeof(hdr), "%s - %s%s", c->title, c->ref, (g_bible_idx == g_bible_bookmark) ? "  [BOOKMARK]" : "");
        fb_draw_hd_text(fb, &FONT_MD, mx, 42, mw - 80, hdr, th->accent);
        char pg[24];
        snprintf(pg, sizeof(pg), "%d / 7", g_bible_idx + 1);
        int pw = hd_text_width(&FONT_XS, pg);
        fb_draw_hd_text(fb, &FONT_XS, mx + mw - pw, 46, pw + 4, pg, th->dim);
        fb_fill_rect_rgb(fb, mx, 68, mw, 1, th->border);
        fb_draw_hd_wrapped(fb, &FONT_MD, mx, 80, mw, 436, c->text, th->text, g_bible_scroll);
    } else if (sub == SUB_WEATHER) {
        draw_app_chrome(fb, "WEATHER", "Y: Refresh Live   X: Change City   B/HOME: Back");
        fb_draw_hd_text(fb, &FONT_XS, mx, 44, mw, g_wx_status, th->accent);
        fb_draw_hd_text(fb, &FONT_LG, mx, 68, mw, g_wx_loc, th->text);
        fb_fill_rect_rgb(fb, mx, 108, mw, 116, th->card);
        fb_draw_rrect(fb, mx, 108, mw, 116, 0, th->accent);
        fb_draw_hd_text(fb, &FONT_LG, mx + 20, 128, 240, g_wx_temp, th->accent);
        fb_draw_hd_text(fb, &FONT_MD, mx + 20, 168, mw - 40, g_wx_cond, th->text);
        char line[96];
        snprintf(line, sizeof(line), "Feels Like: %s   |   Humidity: %s   |   Wind: %s", g_wx_feels, g_wx_hum, g_wx_wind);
        fb_fill_rect_rgb(fb, mx, 240, mw, 52, th->panel);
        fb_draw_rrect(fb, mx, 240, mw, 52, 0, th->border);
        fb_draw_hd_text(fb, &FONT_SM, mx + 14, hd_center_y(&FONT_SM, 240, 52), mw - 28, line, th->text);
        fb_draw_hd_text(fb, &FONT_XS, mx, 316, mw, "Live data fetched over Wi-Fi via wttr.in. Press X to enter any city.", th->dim);
    } else if (sub == SUB_CLOCK) {
        draw_app_chrome(fb, "WORLD CLOCK", "A: Start/Stop Watch   Y: Lap   X: Reset   B/HOME: Back");
        time_t now = time(NULL);
        const char *zones[6] = { "LOCAL", "SAN FRANCISCO", "NEW YORK", "LONDON (UTC)", "TOKYO", "SYDNEY" };
        const int offs[6] = { 99, -8, -5, 0, 9, 11 };
        for (int i = 0; i < 6; i++) {
            int col = i % 3;
            int row = i / 3;
            int cx = 16 + col * 204;
            int cy = 44 + row * 98;
            fb_fill_rect_rgb(fb, cx, cy, 196, 88, i == 0 ? th->card_hi : th->card);
            fb_draw_rrect(fb, cx, cy, 196, 88, 0, i == 0 ? th->accent : th->border);
            fb_draw_hd_text(fb, &FONT_XS, cx + 12, cy + 10, 172, zones[i], i == 0 ? th->accent : th->dim);
            time_t zt = (offs[i] == 99) ? now : (now + offs[i] * 3600);
            struct tm *tm = (offs[i] == 99) ? localtime(&zt) : gmtime(&zt);
            char tb[24];
            snprintf(tb, sizeof(tb), "%02d:%02d:%02d", tm ? tm->tm_hour : 0, tm ? tm->tm_min : 0, tm ? tm->tm_sec : 0);
            fb_draw_hd_text(fb, &FONT_LG, cx + 12, cy + 38, 172, tb, th->text);
        }
        double sw = clock_sw_elapsed();
        int mins = (int)(sw / 60.0);
        double secs = sw - mins * 60.0;
        fb_fill_rect_rgb(fb, 16, 250, 608, 184, th->panel);
        fb_draw_rrect(fb, 16, 250, 608, 184, 0, g_sw_running ? th->accent : th->border);
        fb_draw_hd_text(fb, &FONT_XS, 30, 264, 240, g_sw_running ? "STOPWATCH | RUNNING" : "STOPWATCH | PAUSED", th->accent);
        char sws[48];
        snprintf(sws, sizeof(sws), "%02d:%05.2f", mins, secs);
        fb_draw_hd_text(fb, &FONT_LG, 30, 294, 300, sws, th->text);
        for (int i = 0; i < g_sw_lap_cnt; i++) {
            int lm = (int)(g_sw_laps[i] / 60.0);
            double ls = g_sw_laps[i] - lm * 60.0;
            char lb[48];
            snprintf(lb, sizeof(lb), "LAP %d   %02d:%05.2f", i + 1, lm, ls);
            fb_draw_hd_text(fb, &FONT_SM, 340, 272 + i * 32, 260, lb, th->dim);
        }
    } else if (sub == SUB_METRONOME) {
        draw_app_chrome(fb, "METRONOME", "A: Start/Stop   L/R: BPM   U/D: Time Sig   Y: Tap   B: Back");
        int beats = MET_SIGS[g_met_sig_idx];
        char bpm_s[48];
        snprintf(bpm_s, sizeof(bpm_s), "%d BPM   |   %d/4", g_met_bpm, beats);
        int bw = hd_text_width(&FONT_LG, bpm_s);
        fb_draw_hd_text(fb, &FONT_LG, (fb->width - bw) / 2, 58, 400, bpm_s, th->accent);

        int bx0 = (fb->width - beats * 44) / 2;
        for (int i = 0; i < beats; i++) {
            int active = (g_met_running && i == g_met_beat);
            fb_fill_rect_rgb(fb, bx0 + i * 44, 112, 34, 18, active ? (i == 0 ? th->warn : th->accent) : th->card);
            fb_draw_rrect(fb, bx0 + i * 44, 112, 34, 18, 0, active ? th->accent : th->border);
        }

        int px = fb->width / 2, py = 380;
        double ang = 0.0;
        if (g_met_running) {
            struct timeval now;
            gettimeofday(&now, NULL);
            double dt = (double)(now.tv_sec - g_met_last.tv_sec) + (double)(now.tv_usec - g_met_last.tv_usec) * 1e-6;
            double period = 60.0 / (double)g_met_bpm;
            double frac = dt / period;
            if (frac > 1.0) frac = 1.0;
            ang = ((g_met_beat % 2 == 0) ? -0.65 : 0.65) * cos(frac * 3.14159);
        }
        int tx = px + (int)(sin(ang) * 190.0);
        int ty = py - (int)(cos(ang) * 190.0);
        fb_draw_line_rgb(fb, px, py, tx, ty, th->accent);
        fb_draw_line_rgb(fb, px + 1, py, tx + 1, ty, th->accent);
        fb_fill_circle(fb, tx, ty, 12, th->accent);
        fb_fill_circle(fb, px, py, 8, th->dim);
        fb_draw_hd_text(fb, &FONT_XS, 210, 412, 240, g_met_running ? "RUNNING | ALSA CLICK" : "PRESS A TO START", th->dim);
    } else if (sub == SUB_PHOTOS) {
        if (g_photo_count > 0) {
            photos_ensure_loaded(g_photo_idx);
            fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, th->bg);
            if (g_photo_rgba && g_photo_w > 0 && g_photo_h > 0) {
                int dw = fb->width, dh = fb->height, dx = 0, dy = 0;
                if (!g_photo_fill) {
                    float sx = (float)fb->width / (float)g_photo_w;
                    float sy = (float)fb->height / (float)g_photo_h;
                    float sc = sx < sy ? sx : sy;
                    dw = (int)(g_photo_w * sc);
                    dh = (int)(g_photo_h * sc);
                    dx = (fb->width - dw) / 2;
                    dy = (fb->height - dh) / 2;
                }
                fb_blit_rgba_scaled(fb, dx, dy, dw, dh, g_photo_rgba, g_photo_w, g_photo_h, 255);
            }
            if (!g_photo_slide) {
                fb_fill_rect_alpha(fb, 0, fb->height - 32, fb->width, 32, th->bg, 195);
                char info[128];
                snprintf(info, sizeof(info), "%d/%d  %s   |   L/R: Prev/Next   A: Slideshow   Y: Fit",
                         g_photo_idx + 1, g_photo_count, g_photo_names[g_photo_idx]);
                fb_draw_hd_text(fb, &FONT_XS, 12, fb->height - 22, fb->width - 24, info, th->accent);
            }
        } else {
            const uint8_t *builtin[5] = { EMERALD_SHOT_1_RGBA, TETRIS_SHOT_1_RGBA, CONTRA_SHOT_1_RGBA, KAGE_SHOT_1_RGBA, CIRCUS_SHOT_1_RGBA };
            int bi = g_photo_idx % 5;
            fb_blit_rgba_scaled(fb, 0, 0, fb->width, fb->height, builtin[bi], CONTRA_SHOT_W, CONTRA_SHOT_H, 255);
            if (!g_photo_slide) {
                fb_fill_rect_alpha(fb, 0, fb->height - 32, fb->width, 32, th->bg, 200);
                fb_draw_hd_text(fb, &FONT_XS, 12, fb->height - 22, fb->width - 24,
                                "DIGITAL FRAME (Put JPG/PNG in /mnt/sd/Photos)   L/R: Next   A: Slideshow   B: Exit", th->accent);
            }
        }
    } else if (sub == SUB_ARTWALL) {
        draw_art_wall(fb);
    }
}

#endif
