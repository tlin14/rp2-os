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

#define METRO_APP_COUNT 15
static const MetroApp METRO_APPS[METRO_APP_COUNT] = {
    { "Google", "Search & Discover", "iPhone-style Google search, Discover feed & modern JS web pages.", "WEB", {255,255,255}, {32,33,36}, 0, 1, NULL },
    { "YouTube", "Search | 480p", "Search and play live YouTube videos over Wi-Fi directly to /dev/fb0.", "LIVE", {209,52,56}, {255,255,255}, 0, 2, NULL },
    { "Files", "eMMC | microSD", "Browse local ROMs, models, and config files on internal eMMC and microSD.", "LIVE", {217,119,6}, {255,255,255}, 0, 3, ICON_FILES },
    { "Game of Life", "44x28 | Sim", "Conway's Game of Life running natively on /dev/fb0 with Gosper Glider Gun.", "LIVE", {116,77,169}, {255,255,255}, 0, 3, ICON_LIFE },
    { "Radio", "FM | Web", "MT6580 hardware FM radio (87.5-108 MHz) with RDS and live worldwide Wi-Fi radio.", "FM", {28,32,40}, {245,166,35}, 0, 4, ICON_METRO_RADIO },
    { "Video", "Clips | Covers", "Square cover gallery and video player with audio for MP4, MKV, AVI, MOV.", "VID", {13,148,136}, {255,255,255}, 0, 4, ICON_METRO_VIDEO },
    { "Music", "Audio | EQ", "Offline music player with live equalizer for MP3, WAV, FLAC, OGG, and M4A tracks.", "MUS", {219,39,119}, {255,255,255}, 0, 4, ICON_METRO_MUSIC },
    { "Email", "Inbox | IMAP", "Distraction-free IMAP inbox reader with Wi-Fi sync and quick triage.", "MAIL", {2,132,199}, {255,255,255}, 0, 4, ICON_METRO_EMAIL },
    { "Bible", "66 Books | Full", "Complete 66-book offline Bible (1,189 chapters) with book/chapter picker and bookmarks.", "READ", {124,45,18}, {255,255,255}, 0, 4, ICON_METRO_BIBLE },
    { "Weather", "Live Forecast", "Live Wi-Fi weather dashboard with 24h hourly and 5-day forecasts.", "WIFI", {3,105,161}, {255,255,255}, 0, 4, ICON_METRO_WEATHER },
    { "World Clock", "TZ | Watch", "Multi-timezone desk clock with analog dial, solar bar, and precision chronograph.", "TIME", {51,65,85}, {255,255,255}, 0, 4, ICON_METRO_CLOCK },
    { "Metronome", "BPM | Click", "Precision visual pendulum and ALSA click metronome with tap tempo.", "BPM", {190,18,60}, {255,255,255}, 0, 4, ICON_METRO_METRONOME },
    { "Photos", "Gallery | Frame", "Photo frame and slideshow viewer for JPEG and PNG photos on microSD.", "IMG", {5,150,105}, {255,255,255}, 0, 4, ICON_METRO_PHOTOS },
    { "Art Wall", "100 Paintings", "Curated gallery of the top 100 most famous paintings in art history with clock and slideshow.", "ART", {67,56,202}, {255,255,255}, 0, 4, ICON_METRO_ARTWALL },
    { "Terminal", "Shell | Root", "Interactive root Linux shell terminal to run commands and control the RP2.", "SH", {22,30,38}, {34,211,102}, 0, 4, ICON_METRO_TERMINAL }
};

#define MAX_GAMES 128

typedef enum {
    SYS_NES = 0,
    SYS_SNES,
    SYS_GBC,
    SYS_GBA,
    SYS_PS1,
    SYS_COUNT
} GameSys;

typedef struct {
    const char *badge;
    const char *tag;
    const char *core;
    uint8_t top[3];
    uint8_t bot[3];
    uint8_t accent[3];
} SysStyle;

static const SysStyle SYS_STYLES[SYS_COUNT] = {
    { "NES",  "NES | 60 FPS",   "/usr/lib/libretro/fceumm_libretro.so",       {112, 22, 34}, { 30,  8, 14}, {244,  86,  96} },
    { "SNES", "SNES | 60 FPS",  "/usr/lib/libretro/snes9x2005_libretro.so",   { 58, 42,124}, { 18, 14, 44}, {162, 140, 255} },
    { "GBC",  "GBC | 60 FPS",   "/usr/lib/libretro/gambatte_libretro.so",     {120, 84, 16}, { 38, 26,  8}, {248, 202,  72} },
    { "GBA",  "GBA | 1x-8x FF", "/usr/lib/libretro/gpsp_libretro.so",         { 46, 44,132}, { 14, 14, 46}, {126, 158, 255} },
    { "PS1",  "PS1 | 60 FPS",   "/usr/lib/libretro/pcsx_rearmed_libretro.so", { 16, 68,128}, {  8, 22, 46}, { 72, 186, 255} }
};

typedef struct {
    char title[96];
    char stem[96];
    char path[256];
    char ext[12];
    char loc[24];
    long size_kb;
    GameSys sys;
    int multi_disc;
    uint8_t *cover_rgba;
    int cover_w;
    int cover_h;
    int cover_tried;
    uint8_t *bg_rgba;
    int bg_w;
    int bg_h;
    int bg_tried;
} GameItem;

static GameItem g_games[MAX_GAMES];
static int g_game_count = 0;
static int g_games_scanned = 0;

#define GAME_BG_Y 44
#define GAME_BG_H 404

static uint32_t *g_game_bg_cache = NULL;
static int g_game_bg_idx = -1;
static int g_game_bg_theme = -1;

static void invalidate_game_bg_cache(void) {
    if (g_game_bg_cache) {
        free(g_game_bg_cache);
        g_game_bg_cache = NULL;
    }
    g_game_bg_idx = -1;
    g_game_bg_theme = g_theme_idx;
}

static int game_sys_from_name(const char *name, char *ext_out, size_t ext_sz, int *is_m3u) {
    *is_m3u = 0;
    if (has_ext_ci(name, ".nes")) { snprintf(ext_out, ext_sz, "NES"); return SYS_NES; }
    if (has_ext_ci(name, ".sfc")) { snprintf(ext_out, ext_sz, "SFC"); return SYS_SNES; }
    if (has_ext_ci(name, ".smc")) { snprintf(ext_out, ext_sz, "SMC"); return SYS_SNES; }
    if (has_ext_ci(name, ".gbc")) { snprintf(ext_out, ext_sz, "GBC"); return SYS_GBC; }
    if (has_ext_ci(name, ".gb"))  { snprintf(ext_out, ext_sz, "GB");  return SYS_GBC; }
    if (has_ext_ci(name, ".gba")) { snprintf(ext_out, ext_sz, "GBA"); return SYS_GBA; }
    if (has_ext_ci(name, ".m3u")) { snprintf(ext_out, ext_sz, "M3U"); *is_m3u = 1; return SYS_PS1; }
    if (has_ext_ci(name, ".cue")) { snprintf(ext_out, ext_sz, "CUE"); return SYS_PS1; }
    if (has_ext_ci(name, ".chd")) { snprintf(ext_out, ext_sz, "CHD"); return SYS_PS1; }
    if (has_ext_ci(name, ".pbp")) { snprintf(ext_out, ext_sz, "PBP"); return SYS_PS1; }
    if (has_ext_ci(name, ".iso")) { snprintf(ext_out, ext_sz, "ISO"); return SYS_PS1; }
    return -1;
}

static void game_clean_title(const char *filename, char *stem_out, size_t stem_sz, char *title_out, size_t title_sz) {
    const char *dot = strrchr(filename, '.');
    size_t slen = dot ? (size_t)(dot - filename) : strlen(filename);
    if (slen >= stem_sz) slen = stem_sz - 1;
    memcpy(stem_out, filename, slen);
    stem_out[slen] = '\0';

    int has_space = 0;
    for (size_t i = 0; i < slen; i++) {
        if (stem_out[i] == ' ' || stem_out[i] == '_') { has_space = 1; break; }
    }

    size_t oi = 0;
    for (size_t i = 0; i < slen && oi + 2 < title_sz; i++) {
        unsigned char c = (unsigned char)stem_out[i];
        if (c == '_') c = ' ';
        if (c < 32 || c > 126) continue;
        if (!has_space && i > 0 && c >= 'A' && c <= 'Z' && stem_out[i - 1] >= 'a' && stem_out[i - 1] <= 'z') {
            title_out[oi++] = ' ';
        }
        title_out[oi++] = (char)c;
    }
    title_out[oi] = '\0';

    while (oi > 4) {
        while (oi > 0 && title_out[oi - 1] == ' ') title_out[--oi] = '\0';
        if (oi > 3 && title_out[oi - 1] == ')') {
            char *open = strrchr(title_out, '(');
            if (open && open > title_out + 2) {
                oi = (size_t)(open - title_out);
                title_out[oi] = '\0';
                continue;
            }
        }
        if (oi > 3 && title_out[oi - 1] == ']') {
            char *open = strrchr(title_out, '[');
            if (open && open > title_out + 2) {
                oi = (size_t)(open - title_out);
                title_out[oi] = '\0';
                continue;
            }
        }
        break;
    }
    while (oi > 0 && title_out[oi - 1] == ' ') title_out[--oi] = '\0';
    if (oi == 0) snprintf(title_out, title_sz, "%s", stem_out);
}

static void games_scan_dir(const char *dir, const char *loc_label) {
    DIR *d = opendir(dir);
    if (!d) return;

    char skip_names[64][128];
    int skip_cnt = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.') continue;
        if (!has_ext_ci(de->d_name, ".m3u")) continue;
        char mp[256];
        snprintf(mp, sizeof(mp), "%s/%s", dir, de->d_name);
        FILE *mf = fopen(mp, "r");
        if (!mf) continue;
        char line[256];
        while (fgets(line, sizeof(line), mf) && skip_cnt < 64) {
            size_t l = strlen(line);
            while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r' || line[l - 1] == ' ')) line[--l] = '\0';
            if (l == 0 || line[0] == '#') continue;
            const char *base = strrchr(line, '/');
            base = base ? (base + 1) : line;
            snprintf(skip_names[skip_cnt++], sizeof(skip_names[0]), "%s", base);
        }
        fclose(mf);
    }

    rewinddir(d);
    while ((de = readdir(d)) != NULL && g_game_count < MAX_GAMES) {
        if (de->d_name[0] == '.') continue;
        char ext[12];
        int is_m3u = 0;
        int sys = game_sys_from_name(de->d_name, ext, sizeof(ext), &is_m3u);
        if (sys < 0) continue;

        int skipped = 0;
        for (int s = 0; s < skip_cnt; s++) {
            if (strcasecmp(skip_names[s], de->d_name) == 0) { skipped = 1; break; }
        }
        if (skipped) continue;

        char full[256];
        snprintf(full, sizeof(full), "%s/%s", dir, de->d_name);
        struct stat st;
        if (stat(full, &st) != 0 || !S_ISREG(st.st_mode)) continue;

        char stem[96], title[96];
        game_clean_title(de->d_name, stem, sizeof(stem), title, sizeof(title));

        int dup = 0;
        for (int i = 0; i < g_game_count; i++) {
            if (g_games[i].sys == (GameSys)sys && strcasecmp(g_games[i].stem, stem) == 0) {
                dup = 1;
                break;
            }
        }
        if (dup) continue;

        GameItem *g = &g_games[g_game_count];
        memset(g, 0, sizeof(*g));
        snprintf(g->title, sizeof(g->title), "%s", title);
        snprintf(g->stem, sizeof(g->stem), "%s", stem);
        snprintf(g->path, sizeof(g->path), "%s", full);
        snprintf(g->ext, sizeof(g->ext), "%s", ext);
        snprintf(g->loc, sizeof(g->loc), "%s", loc_label);
        g->size_kb = (long)((st.st_size + 1023) / 1024);
        g->sys = (GameSys)sys;
        g->multi_disc = is_m3u;
        g_game_count++;
    }
    closedir(d);
}

static void games_scan_all(void) {
    for (int i = 0; i < g_game_count; i++) {
        if (g_games[i].cover_rgba) {
            stbi_image_free(g_games[i].cover_rgba);
            g_games[i].cover_rgba = NULL;
        }
        if (g_games[i].bg_rgba) {
            stbi_image_free(g_games[i].bg_rgba);
            g_games[i].bg_rgba = NULL;
        }
    }
    invalidate_game_bg_cache();
    g_game_count = 0;

    games_scan_dir("/mnt/sd/Games/NES", "microSD");
    games_scan_dir("/mnt/sd/Games/SNES", "microSD");
    games_scan_dir("/mnt/sd/Games/GBC", "microSD");
    games_scan_dir("/mnt/sd/Games/GBA", "microSD");
    games_scan_dir("/mnt/sd/Games/PS1", "microSD");
    games_scan_dir("/mnt/sd/Games", "microSD");
    games_scan_dir("/mnt/sd/roms/nes", "microSD");
    games_scan_dir("/mnt/sd/roms/snes", "microSD");
    games_scan_dir("/mnt/sd/roms/gbc", "microSD");
    games_scan_dir("/mnt/sd/roms/gba", "microSD");
    games_scan_dir("/mnt/sd/roms/ps1", "microSD");
    games_scan_dir("/mnt/sd/roms", "microSD");
    games_scan_dir("/mnt/internal/roms/nes", "eMMC");
    games_scan_dir("/mnt/internal/roms/snes", "eMMC");
    games_scan_dir("/mnt/internal/roms/gbc", "eMMC");
    games_scan_dir("/mnt/internal/roms/gba", "eMMC");
    games_scan_dir("/mnt/internal/roms/ps1", "eMMC");
    games_scan_dir("/usr/share/roms/nes", "Built-in");
    games_scan_dir("/usr/share/roms/snes", "Built-in");
    games_scan_dir("/usr/share/roms/gbc", "Built-in");
    games_scan_dir("/usr/share/roms/gba", "Built-in");

    for (int i = 0; i < g_game_count; i++) {
        for (int j = i + 1; j < g_game_count; j++) {
            int cmp = (int)g_games[i].sys - (int)g_games[j].sys;
            if (cmp == 0) cmp = strcasecmp(g_games[i].title, g_games[j].title);
            if (cmp > 0) {
                GameItem tmp = g_games[i];
                g_games[i] = g_games[j];
                g_games[j] = tmp;
            }
        }
    }
    g_games_scanned = 1;
}

static int try_load_rgba_path(uint8_t **out_rgba, int *out_w, int *out_h, const char *path) {
    int w = 0, h = 0, comp = 0;
    unsigned char *pix = stbi_load(path, &w, &h, &comp, 4);
    if (pix && w > 0 && h > 0) {
        *out_rgba = pix;
        *out_w = w;
        *out_h = h;
        return 1;
    }
    if (pix) stbi_image_free(pix);
    return 0;
}

static int try_load_cover_path(GameItem *g, const char *path) {
    return try_load_rgba_path(&g->cover_rgba, &g->cover_w, &g->cover_h, path);
}

static int try_load_screen_path(GameItem *g, const char *path) {
    return try_load_rgba_path(&g->bg_rgba, &g->bg_w, &g->bg_h, path);
}

static void build_alnum_slug(const char *src, char *out, size_t out_sz) {
    size_t si = 0;
    for (size_t i = 0; src[i] && si + 1 < out_sz; i++) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out[si++] = (char)c;
        else if (c >= 'A' && c <= 'Z') out[si++] = (char)(c + 32);
    }
    out[si] = '\0';
}

static void build_title_acronym(const char *src, char *out, size_t out_sz) {
    size_t oi = 0;
    int new_word = 1;
    for (size_t i = 0; src[i] && oi + 1 < out_sz; i++) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            if (new_word || (c >= '0' && c <= '9')) {
                out[oi++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
                new_word = 0;
            }
        } else {
            new_word = 1;
        }
    }
    out[oi] = '\0';
}

static int cover_slug_matches(const GameItem *g, const char *cslug) {
    size_t clen = strlen(cslug);
    if (clen < 3) return 0;
    char rslug[96];
    build_alnum_slug(g->title, rslug, sizeof(rslug));
    size_t rlen = strlen(rslug);
    if (strcmp(rslug, cslug) == 0) return 1;
    if (clen >= 4 && rlen >= clen && strcmp(rslug + rlen - clen, cslug) == 0) return 1;

    char acr[32];
    build_title_acronym(g->title, acr, sizeof(acr));
    if (strcmp(acr, cslug) == 0) return 1;

    const char *dash = strchr(g->title, '-');
    if (dash && dash[1]) {
        char sub_acr[32];
        build_title_acronym(dash + 1, sub_acr, sizeof(sub_acr));
        if (strlen(sub_acr) >= 3 && strcmp(sub_acr, cslug) == 0) return 1;
    }

    if (rlen > 0 && cslug[0] == rslug[0] && clen >= 5 && strstr(rslug, cslug + 1) != NULL) return 1;

    const char *sp = strchr(g->title, ' ');
    if (sp && clen >= 4 && cslug[clen - 1] >= '1' && cslug[clen - 1] <= '9') {
        size_t flen = (size_t)(sp - g->title);
        if (flen == clen - 1 && strncasecmp(g->title, cslug, flen) == 0) {
            int num = cslug[clen - 1] - '0';
            if ((num == 2 && strstr(g->title, " II")) ||
                (num == 3 && strstr(g->title, " III")) ||
                (num == 4 && strstr(g->title, " IV"))) {
                return 1;
            }
        }
    }
    return 0;
}

static void ensure_game_cover_loaded(int idx) {
    if (idx < 0 || idx >= g_game_count) return;
    GameItem *g = &g_games[idx];
    if (g->cover_tried) return;
    g->cover_tried = 1;

    const char *exts[2] = { ".jpg", ".png" };
    char side[300];
    const char *dot = strrchr(g->path, '.');
    size_t base_len = dot ? (size_t)(dot - g->path) : strlen(g->path);
    for (int e = 0; e < 2; e++) {
        if (base_len + 5 < sizeof(side)) {
            memcpy(side, g->path, base_len);
            snprintf(side + base_len, sizeof(side) - base_len, "%s", exts[e]);
            if (try_load_cover_path(g, side)) return;
        }
    }

    char slug[96];
    build_alnum_slug(g->stem, slug, sizeof(slug));

    const char *dirs[3] = { "/mnt/sd/Games/Covers", "/mnt/sd/roms/covers", "/mnt/internal/roms/covers" };
    const char *names[3] = { g->stem, g->title, slug };
    for (int d = 0; d < 3; d++) {
        for (int n = 0; n < 3; n++) {
            if (!names[n][0]) continue;
            for (int e = 0; e < 2; e++) {
                char path[300];
                snprintf(path, sizeof(path), "%s/%s%s", dirs[d], names[n], exts[e]);
                if (try_load_cover_path(g, path)) return;
            }
        }
    }

    for (int d = 0; d < 3; d++) {
        DIR *cd = opendir(dirs[d]);
        if (!cd) continue;
        struct dirent *de;
        while ((de = readdir(cd)) != NULL) {
            if (de->d_name[0] == '.') continue;
            if (!has_ext_ci(de->d_name, ".jpg") && !has_ext_ci(de->d_name, ".png")) continue;
            char cstem[96], cslug[96];
            const char *cdot = strrchr(de->d_name, '.');
            size_t cl = cdot ? (size_t)(cdot - de->d_name) : strlen(de->d_name);
            if (cl >= sizeof(cstem)) cl = sizeof(cstem) - 1;
            memcpy(cstem, de->d_name, cl);
            cstem[cl] = '\0';
            build_alnum_slug(cstem, cslug, sizeof(cslug));
            if (cover_slug_matches(g, cslug)) {
                char path[300];
                snprintf(path, sizeof(path), "%s/%s", dirs[d], de->d_name);
                if (try_load_cover_path(g, path)) {
                    closedir(cd);
                    return;
                }
            }
        }
        closedir(cd);
    }
}

static void ensure_game_screen_loaded(int idx) {
    if (idx < 0 || idx >= g_game_count) return;
    GameItem *g = &g_games[idx];
    if (g->bg_tried) return;
    g->bg_tried = 1;

    const char *exts[2] = { ".jpg", ".png" };
    char slug[96];
    build_alnum_slug(g->stem, slug, sizeof(slug));

    const char *dirs[3] = { "/mnt/sd/Games/Screens", "/mnt/sd/roms/screens", "/mnt/internal/roms/screens" };
    const char *names[3] = { g->stem, g->title, slug };
    for (int d = 0; d < 3; d++) {
        for (int n = 0; n < 3; n++) {
            if (!names[n][0]) continue;
            for (int e = 0; e < 2; e++) {
                char path[300];
                snprintf(path, sizeof(path), "%s/%s%s", dirs[d], names[n], exts[e]);
                if (try_load_screen_path(g, path)) return;
            }
        }
    }

    for (int d = 0; d < 3; d++) {
        DIR *cd = opendir(dirs[d]);
        if (!cd) continue;
        struct dirent *de;
        while ((de = readdir(cd)) != NULL) {
            if (de->d_name[0] == '.') continue;
            if (!has_ext_ci(de->d_name, ".jpg") && !has_ext_ci(de->d_name, ".png")) continue;
            char cstem[96], cslug[96];
            const char *cdot = strrchr(de->d_name, '.');
            size_t cl = cdot ? (size_t)(cdot - de->d_name) : strlen(de->d_name);
            if (cl >= sizeof(cstem)) cl = sizeof(cstem) - 1;
            memcpy(cstem, de->d_name, cl);
            cstem[cl] = '\0';
            build_alnum_slug(cstem, cslug, sizeof(cslug));
            if (cover_slug_matches(g, cslug)) {
                char path[300];
                snprintf(path, sizeof(path), "%s/%s", dirs[d], de->d_name);
                if (try_load_screen_path(g, path)) {
                    closedir(cd);
                    return;
                }
            }
        }
        closedir(cd);
    }
}

static void ensure_game_bg_cached(const Framebuffer *fb, int idx) {
    if (g_game_bg_theme != g_theme_idx || g_game_bg_idx != idx) {
        invalidate_game_bg_cache();
    }
    if (g_game_bg_cache) return;
    ensure_game_screen_loaded(idx);
    uint32_t *buf = malloc((size_t)fb->width * (size_t)GAME_BG_H * sizeof(uint32_t));
    if (!buf) return;
    const Theme *th = &THEMES[g_theme_idx];
    const GameItem *g = &g_games[idx];

    const uint8_t *src_rgba = (g->bg_rgba && g->bg_w > 0 && g->bg_h > 0) ? g->bg_rgba : g->cover_rgba;
    int src_w = (g->bg_rgba && g->bg_w > 0 && g->bg_h > 0) ? g->bg_w : g->cover_w;
    int src_h = (g->bg_rgba && g->bg_w > 0 && g->bg_h > 0) ? g->bg_h : g->cover_h;

    if (src_rgba && src_w > 0 && src_h > 0) {
        uint32_t sa = (g_theme_idx == 1) ? 196u : 182u;
        uint32_t inv = 256u - sa;
        uint32_t bg_r = (uint32_t)th->bg[0] * sa;
        uint32_t bg_g = (uint32_t)th->bg[1] * sa;
        uint32_t bg_b = (uint32_t)th->bg[2] * sa;
        for (int y = 0; y < GAME_BG_H; y++) {
            int sy = (y * src_h) / GAME_BG_H;
            const uint8_t *srow = src_rgba + (size_t)sy * (size_t)src_w * 4;
            uint32_t *drow = buf + (size_t)y * (size_t)fb->width;
            for (int x = 0; x < fb->width; x++) {
                int sx = (x * src_w) / fb->width;
                const uint8_t *px = srow + (size_t)sx * 4;
                uint8_t r = (uint8_t)((bg_r + (uint32_t)px[0] * inv) >> 8);
                uint8_t g2 = (uint8_t)((bg_g + (uint32_t)px[1] * inv) >> 8);
                uint8_t b = (uint8_t)((bg_b + (uint32_t)px[2] * inv) >> 8);
                drow[x] = pack_rgb(fb, r, g2, b);
            }
        }
    } else {
        const SysStyle *st = &SYS_STYLES[g->sys];
        uint32_t sa = (g_theme_idx == 1) ? 228u : 212u;
        uint32_t inv = 256u - sa;
        for (int y = 0; y < GAME_BG_H; y++) {
            int t = (y * 255) / (GAME_BG_H - 1);
            uint32_t sr = (uint32_t)(st->top[0] + ((st->bot[0] - st->top[0]) * t) / 255);
            uint32_t sg = (uint32_t)(st->top[1] + ((st->bot[1] - st->top[1]) * t) / 255);
            uint32_t sb = (uint32_t)(st->top[2] + ((st->bot[2] - st->top[2]) * t) / 255);
            uint8_t r = (uint8_t)(((uint32_t)th->bg[0] * sa + sr * inv) >> 8);
            uint8_t g2 = (uint8_t)(((uint32_t)th->bg[1] * sa + sg * inv) >> 8);
            uint8_t b = (uint8_t)(((uint32_t)th->bg[2] * sa + sb * inv) >> 8);
            uint32_t col = pack_rgb(fb, r, g2, b);
            uint32_t *drow = buf + (size_t)y * (size_t)fb->width;
            for (int x = 0; x < fb->width; x++) drow[x] = col;
        }
    }
    g_game_bg_cache = buf;
    g_game_bg_idx = idx;
}

static void fb_blit_game_bg_fast(Framebuffer *fb, int idx) {
    if (fb->headless || !fb->mem) return;
    ensure_game_bg_cached(fb, idx);
    if (!g_game_bg_cache) return;
    size_t row_bytes = (size_t)fb->width * 4;
    for (int y = 0; y < GAME_BG_H; y++) {
        int py = GAME_BG_Y + y + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        memcpy(fb->mem + (size_t)py * (size_t)fb->line_len, g_game_bg_cache + (size_t)y * (size_t)fb->width, row_bytes);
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

static void draw_game_fallback_card(Framebuffer *fb, const GameItem *g, int cx, int cy, int cw, int ch, int dimmed) {
    const SysStyle *st = &SYS_STYLES[g->sys];
    const uint8_t wht[3] = { 244, 248, 255 };
    const uint8_t blk[3] = { 8, 10, 14 };
    fb_fill_grad_v(fb, cx, cy, cw, ch, st->top, st->bot);

    for (int gy = cy + 36; gy < cy + ch - 28; gy += 16) {
        fb_fill_rect_alpha(fb, cx + 10, gy, cw - 20, 1, wht, 16);
    }

    fb_fill_rect_alpha(fb, cx, cy, cw, 30, blk, 96);
    fb_fill_rect_rgb(fb, cx, cy + 30, cw, 2, st->accent);
    fb_draw_hd_text(fb, &FONT_SM, cx + 12, hd_center_y(&FONT_SM, cy, 30), 72, st->badge, st->accent);
    int ew = hd_text_width(&FONT_XS, g->ext);
    fb_draw_hd_text(fb, &FONT_XS, cx + cw - ew - 12, hd_center_y(&FONT_XS, cy, 30), ew + 4, g->ext, wht);

    fb_blit_alpha(fb, cx + cw - HD_ICON_SZ - 14, cy + ch - HD_ICON_SZ - 38, HD_ICON_SZ, HD_ICON_SZ, ICON_GAMEPAD, st->accent);
    fb_draw_hd_wrapped(fb, &FONT_MD, cx + 14, cy + 48, cw - 28, cy + ch - 44, g->title, wht, 0);

    fb_fill_rect_alpha(fb, cx, cy + ch - 28, cw, 28, blk, 110);
    char meta[48];
    if (g->multi_disc) snprintf(meta, sizeof(meta), "MULTI-DISC  |  %s", g->loc);
    else if (g->size_kb >= 1024) snprintf(meta, sizeof(meta), "%.1f MB  |  %s", (double)g->size_kb / 1024.0, g->loc);
    else snprintf(meta, sizeof(meta), "%ld KB  |  %s", g->size_kb, g->loc);
    fb_draw_hd_text(fb, &FONT_XS, cx + 12, hd_center_y(&FONT_XS, cy + ch - 28, 28), cw - 24, meta, wht);

    if (dimmed) fb_fill_rect_alpha(fb, cx, cy, cw, ch, blk, 115);
}

static void draw_games_carousel_frame(Framebuffer *fb, int center_idx, float offset_cards) {
    const Theme *th = &THEMES[g_theme_idx];
    if (!g_games_scanned) games_scan_all();

    if (g_game_count == 0) {
        draw_ide_chrome(fb, RAIL_GAMES, "Y: Rescan microSD   L1/R1: Module", 1, 0);
        int cx = 54, cy = 88, cw = fb->width - 108, ch = 304;
        fb_fill_rrect(fb, cx, cy, cw, ch, 12, th->card);
        fb_draw_rrect(fb, cx, cy, cw, ch, 12, th->border);
        fb_blit_alpha(fb, fb->width / 2 - HD_ICON_SZ / 2, cy + 24, HD_ICON_SZ, HD_ICON_SZ, ICON_GAMEPAD, th->accent);
        const char *ttl = "No Games Found";
        int tw = hd_text_width(&FONT_MD, ttl);
        fb_draw_hd_text(fb, &FONT_MD, (fb->width - tw) / 2, cy + 60, cw - 32, ttl, th->text);
        fb_draw_hd_wrapped(fb, &FONT_SM, cx + 26, cy + 96, cw - 52, cy + ch - 18,
                           "Drag and drop ROM files onto your microSD card:\n\n"
                           "  Games/NES/    (.nes)\n"
                           "  Games/SNES/   (.sfc, .smc)\n"
                           "  Games/GBC/    (.gb, .gbc)\n"
                           "  Games/GBA/    (.gba)\n"
                           "  Games/PS1/    (.cue, .m3u, .chd, .pbp)\n\n"
                           "Optional box art: Games/Covers/<name>.jpg\n"
                           "Press Y to rescan after adding files.",
                           th->dim, 0);
        return;
    }

    if (center_idx < 0 || center_idx >= g_game_count) center_idx = 0;
    ensure_game_cover_loaded(center_idx);
    draw_ide_chrome(fb, RAIL_GAMES, "L/R: Game   L1/R1: Mod   A: Play   Y: Rescan", 1, 0);
    fb_blit_game_bg_fast(fb, center_idx);

    int rels[5] = { -2, 2, -1, 1, 0 };
    int rel_cnt = 5;
    if (g_game_count == 1) { rels[0] = 0; rel_cnt = 1; }
    else if (g_game_count == 2) { rels[0] = 1; rels[1] = 0; rel_cnt = 2; }
    else if (g_game_count == 3) { rels[0] = -1; rels[1] = 1; rels[2] = 0; rel_cnt = 3; }

    for (int oi = 0; oi < rel_cnt; oi++) {
        int rel = rels[oi];
        if ((rel == -2 || rel == 2) && fabsf(offset_cards) < 0.01f) continue;
        int idx = (center_idx + rel + g_game_count * 2) % g_game_count;
        ensure_game_cover_loaded(idx);
        const GameItem *g = &g_games[idx];
        float pos = (float)rel + offset_cards;
        float dist = fabsf(pos);
        if (dist > 1.85f) continue;
        float sc = 1.0f - 0.18f * (dist > 1.0f ? 1.0f : dist);
        int ch = (int)(208.0f * sc);
        int cw = (int)(240.0f * sc);
        if (g->cover_rgba) {
            cw = (int)((float)ch * ((float)g->cover_w / (float)g->cover_h) + 0.5f);
            if (cw > (int)(276.0f * sc)) cw = (int)(276.0f * sc);
            if (cw < (int)(124.0f * sc)) cw = (int)(124.0f * sc);
        }
        int cx = fb->width / 2 + (int)(pos * 280.0f) - cw / 2;
        int cy = 162 - ch / 2;
        uint32_t dim_256 = (dist >= 1.0f) ? 136u : (uint32_t)(256.0f - 120.0f * dist);

        if (rel == 0 && fabsf(offset_cards) < 0.18f) {
            fb_fill_rect_alpha(fb, cx + 6, cy + 6, cw, ch, th->bg, 150);
        }
        if (g->cover_rgba) {
            fb_blit_rgba_scaled_fast(fb, cx, cy, cw, ch, g->cover_rgba, g->cover_w, g->cover_h, dim_256);
        } else {
            draw_game_fallback_card(fb, g, cx, cy, cw, ch, dim_256 < 200u);
        }
        fb_draw_rrect(fb, cx - 2, cy - 2, cw + 4, ch + 4, 0, dist < 0.35f ? th->accent : th->border);
        if (dist < 0.22f) {
            fb_draw_rrect(fb, cx - 1, cy - 1, cw + 2, ch + 2, 0, th->accent);
        }
    }

    int vis_dots = g_game_count < 16 ? g_game_count : 16;
    int dot_start = 0;
    if (g_game_count > vis_dots) {
        dot_start = center_idx - vis_dots / 2;
        if (dot_start < 0) dot_start = 0;
        if (dot_start + vis_dots > g_game_count) dot_start = g_game_count - vis_dots;
    }
    int dot_total = (vis_dots - 1) * 20 + 28;
    int dx = (fb->width - dot_total) / 2;
    for (int i = 0; i < vis_dots; i++) {
        int gi = dot_start + i;
        int dw = (gi == center_idx) ? 28 : 14;
        fb_fill_rect_rgb(fb, dx, 278, dw, 3, (gi == center_idx) ? th->accent : th->border);
        dx += dw + 6;
    }

    const GameItem *cg = &g_games[center_idx];
    const SysStyle *cs = &SYS_STYLES[cg->sys];
    int mx = 18, mw = fb->width - 36, my = 294, mh = 138;
    fb_fill_rect_rgb(fb, mx, my, mw, mh, th->panel);
    fb_draw_rrect(fb, mx, my, mw, mh, 0, th->border);
    fb_draw_hd_text(fb, &FONT_LG, mx + 14, my + 8, mw - 140, cg->title, th->text);
    char gtag[64];
    snprintf(gtag, sizeof(gtag), "%s  |  %s", cg->multi_disc ? "PS1 | Multi-Disc" : cs->tag, cg->loc);
    fb_draw_hd_text(fb, &FONT_SM, mx + 14, my + 36, mw - 140, gtag, th->accent);

    char gdesc[256];
    if (cg->multi_disc) {
        snprintf(gdesc, sizeof(gdesc), "Multi-disc PlayStation image (.m3u). Press HOME during gameplay to switch discs, save state, or load state.");
    } else if (cg->size_kb >= 1024) {
        snprintf(gdesc, sizeof(gdesc), "%s ROM (%.1f MB, .%s). Press R2/L2 for 1x-8x speed and HOME for Save/Load State menu.", cs->badge, (double)cg->size_kb / 1024.0, cg->ext);
    } else {
        snprintf(gdesc, sizeof(gdesc), "%s ROM (%ld KB, .%s). Press R2/L2 for 1x-8x speed and HOME for Save/Load State menu.", cs->badge, cg->size_kb, cg->ext);
    }
    fb_draw_hd_wrapped(fb, &FONT_MD, mx + 14, my + 58, mw - 134, my + mh - 6, gdesc, th->dim, 0);

    char tag[24];
    snprintf(tag, sizeof(tag), "%02d | %s", center_idx + 1, cs->badge);
    fb_fill_rect_rgb(fb, mx + mw - 114, my + 12, 98, 24, th->card);
    fb_draw_rrect(fb, mx + mw - 114, my + 12, 98, 24, 0, th->accent);
    int tw = hd_text_width(&FONT_XS, tag);
    fb_draw_hd_text(fb, &FONT_XS, mx + mw - 114 + (98 - tw) / 2, hd_center_y(&FONT_XS, my + 12, 24), 90, tag, th->accent);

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

    for (int i = 0; i < METRO_APP_COUNT; i++) {
        const MetroApp *a = &METRO_APPS[i];
        int r = i / 5;
        int c = i % 5;
        int span = 1;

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

    for (int i = 0; i < g_game_count && n < 6; i++) {
        if (!ql || strcasestr(g_games[i].title, lq) || strcasestr(SYS_STYLES[g_games[i].sys].badge, lq)) {
            out[n++] = (SearchHit){ RAIL_GAMES, i, "GAMES", g_games[i].title };
        }
    }
    for (int i = 0; i < METRO_APP_COUNT && n < 6; i++) {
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
    draw_ide_chrome(fb, RAIL_AI, "U/D: Select Model   A: Activate   X: Rescan   B: Back", 1, 0);

    int mx = 40, mw = fb->width - 80;
    fb_fill_rect_rgb(fb, mx, 54, mw, 376, th->panel);
    fb_draw_rrect(fb, mx, 54, mw, 376, 0, th->accent);
    fb_draw_hd_text(fb, &FONT_MD, mx + 16, 68, mw - 32, "SELECT LOCAL MODEL (AI AGENTS)", th->accent);
    fb_fill_rect_rgb(fb, mx + 16, 96, mw - 32, 1, th->border);

    if (g_model_count == 0) {
        fb_draw_hd_wrapped(fb, &FONT_SM, mx + 16, 118, mw - 32, 320,
                           "No local LLM models found.\n\nCopy .rp2m or .gguf model files into Models/ on your microSD card, then press X to rescan.",
                           th->warn, 0);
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

    if (sub == SUB_VIDEO) {
        char vhdr[48];
        int page = g_video_cursor / 6;
        int pages = (g_video_count + 5) / 6;
        if (pages > 1) snprintf(vhdr, sizeof(vhdr), "VIDEO  (%d/%d)", page + 1, pages);
        else snprintf(vhdr, sizeof(vhdr), "VIDEO");
        draw_app_chrome(fb, vhdr, "D-Pad: Select   A: Play   L1/R1: Page   Y: Rescan   HOME: Exit");
        if (g_video_count == 0) {
            int cx = 64, cy = 106, cw = fb->width - 128, ch = 268;
            fb_fill_rrect(fb, cx, cy, cw, ch, 12, th->card);
            fb_draw_rrect(fb, cx, cy, cw, ch, 12, th->border);
            fb_blit_alpha(fb, fb->width / 2 - APP_ICON_SZ / 2, cy + 24, APP_ICON_SZ, APP_ICON_SZ, ICON_METRO_VIDEO, th->accent);
            const char *ttl = "No Videos Found";
            int tw = hd_text_width(&FONT_MD, ttl);
            fb_draw_hd_text(fb, &FONT_MD, (fb->width - tw) / 2, cy + 74, cw - 32, ttl, th->text);
            fb_draw_hd_wrapped(fb, &FONT_SM, cx + 28, cy + 110, cw - 56, cy + ch - 14,
                               "Drag and drop MP4, MKV, AVI, or MOV videos into Videos/ on your microSD card, then press Y to rescan.\n\nPush over USB:\n./scripts/push_sd.sh clip.mp4 Videos/clip.mp4",
                               th->dim, 0);
        } else {
            int start = page * 6;
            int gx = 12, gy = 32, sq = VTHUMB_SZ, gap_x = 14, gap_y = 24;
            const uint8_t blk[3] = { 6, 8, 12 };
            const uint8_t wht[3] = { 246, 250, 255 };
            const uint8_t soft[3] = { 188, 200, 214 };
            const uint8_t teal1[3] = { 16, 48, 56 };
            const uint8_t teal2[3] = { 10, 24, 34 };
            for (int i = 0; i < 6 && (start + i) < g_video_count; i++) {
                int idx = start + i;
                int col = i % 3;
                int row = i / 3;
                int x = gx + col * (sq + gap_x);
                int y = gy + row * (sq + gap_y);
                int sel = (idx == g_video_cursor);
                video_ensure_thumb(idx);
                VideoItem *v = &g_videos[idx];

                if (v->thumb_rgba) {
                    fb_blit_rgba(fb, x, y, sq, sq, v->thumb_rgba);
                } else {
                    fb_fill_grad_v(fb, x, y, sq, sq, teal1, teal2);
                    fb_blit_alpha(fb, x + (sq - APP_ICON_SZ) / 2, y + 60, APP_ICON_SZ, APP_ICON_SZ, ICON_METRO_VIDEO, soft);
                }

                for (int gy_i = 0; gy_i < 58; gy_i++) {
                    uint8_t a = (uint8_t)((gy_i * 224) / 57);
                    fb_fill_rect_alpha(fb, x, y + sq - 58 + gy_i, sq, 1, blk, a);
                }

                fb_draw_hd_text(fb, &FONT_SM, x + 9, y + sq - 42, sq - 18, v->title, wht);
                char szbuf[32];
                if (v->size_kb >= 1024) snprintf(szbuf, sizeof(szbuf), "%.1f MB", (double)v->size_kb / 1024.0);
                else snprintf(szbuf, sizeof(szbuf), "%ld KB", v->size_kb);
                fb_draw_hd_text(fb, &FONT_XS, x + 9, y + sq - 21, sq - 18, szbuf, sel ? th->accent : soft);

                if (sel) {
                    float pcx = (float)(x + sq / 2);
                    float pcy = (float)(y + sq / 2 - 14);
                    fb_fill_circle_f(fb, pcx, pcy, 24.0f, blk, 175);
                    fb_draw_ring_f(fb, pcx, pcy, 24.0f, 2.2f, th->accent, 245);
                    for (int ty = -10; ty <= 10; ty++) {
                        int span = (10 - abs(ty)) * 16 / 10;
                        if (span < 1) span = 1;
                        fb_fill_rect_rgb(fb, (int)pcx - 5, (int)pcy + ty, span, 1, wht);
                    }
                    fb_draw_rrect(fb, x - 3, y - 3, sq + 6, sq + 6, 0, th->accent);
                    fb_draw_rrect(fb, x - 2, y - 2, sq + 4, sq + 4, 0, th->accent);
                    fb_draw_rrect(fb, x - 1, y - 1, sq + 2, sq + 2, 0, th->accent);
                } else {
                    fb_draw_rrect(fb, x, y, sq, sq, 0, th->border);
                }
            }
        }
    } else if (sub == SUB_MUSIC) {
        draw_app_chrome(fb, "MUSIC", "U/D: Track   L/R: Visual Effect   A: Play   Y: Rescan   HOME: Exit");
        if (g_music_count == 0) {
            int cx = 64, cy = 106, cw = fb->width - 128, ch = 268;
            fb_fill_rrect(fb, cx, cy, cw, ch, 12, th->card);
            fb_draw_rrect(fb, cx, cy, cw, ch, 12, th->border);
            fb_blit_alpha(fb, fb->width / 2 - APP_ICON_SZ / 2, cy + 24, APP_ICON_SZ, APP_ICON_SZ, ICON_METRO_MUSIC, th->accent);
            const char *ttl = "No Music Found";
            int tw = hd_text_width(&FONT_MD, ttl);
            fb_draw_hd_text(fb, &FONT_MD, (fb->width - tw) / 2, cy + 74, cw - 32, ttl, th->text);
            fb_draw_hd_wrapped(fb, &FONT_SM, cx + 28, cy + 110, cw - 56, cy + ch - 14,
                               "Drag and drop MP3, WAV, FLAC, OGG, or M4A tracks into Music/ on your microSD card, then press Y to rescan.\n\nPush over USB:\n./scripts/push_sd.sh song.mp3 Music/song.mp3",
                               th->dim, 0);
        } else {
            char mhdr[80];
            snprintf(mhdr, sizeof(mhdr), "%d TRACKS   |   FX: %s", g_music_count, MUSIC_VIZ_NAMES[g_music_viz_idx]);
            fb_draw_hd_text(fb, &FONT_XS, mx, 10, mw, mhdr, th->accent);
            int vis = 8;
            int start = (g_music_cursor >= vis) ? (g_music_cursor - (vis - 1)) : 0;
            for (int i = 0; i < vis && (start + i) < g_music_count; i++) {
                int idx = start + i;
                int ry = 32 + i * 54;
                int sel = (idx == g_music_cursor);
                fb_fill_rrect(fb, mx, ry, mw, 48, 8, sel ? th->accent : th->card);
                fb_draw_rrect(fb, mx, ry, mw, 48, 8, sel ? th->accent : th->border);
                char num[8];
                snprintf(num, sizeof(num), "%02d", idx + 1);
                fb_draw_hd_text(fb, &FONT_SM, mx + 12, hd_center_y(&FONT_SM, ry, 48), 28, num, sel ? th->bg : th->accent);
                fb_draw_hd_text(fb, &FONT_SM, mx + 44, hd_center_y(&FONT_SM, ry, 48), mw - 170, g_music[idx].title, sel ? th->bg : th->text);
                char meta[48];
                if (g_music[idx].size_kb >= 1024) snprintf(meta, sizeof(meta), "%s | %.1f MB", g_music[idx].fmt, (double)g_music[idx].size_kb / 1024.0);
                else snprintf(meta, sizeof(meta), "%s | %ld KB", g_music[idx].fmt, g_music[idx].size_kb);
                int mw2 = hd_text_width(&FONT_XS, meta);
                fb_draw_hd_text(fb, &FONT_XS, mx + mw - mw2 - 12, hd_center_y(&FONT_XS, ry, 48), mw2 + 4, meta, sel ? th->bg : th->dim);
            }
        }
    } else if (sub == SUB_EMAIL) {
        mail_load_conf();
        if (g_mail_view == MAIL_SIGNIN) {
            draw_app_chrome(fb, "EMAIL SIGN IN",
                            g_mail_signed_in
                                ? "U/D: Field   L/R: Provider   A: Edit/Sign In   B: Inbox   HOME: Exit"
                                : "U/D: Field   L/R: Provider   A: Edit/Sign In   HOME: Exit");
            int cx = 42, cy = 18, cw = fb->width - 84, ch = 444;
            fb_fill_rrect(fb, cx, cy, cw, ch, 14, th->panel);
            fb_draw_rrect(fb, cx, cy, cw, ch, 14, th->border);

            fb_blit_alpha(fb, cx + 22, cy + 18, APP_ICON_SZ, APP_ICON_SZ, ICON_METRO_EMAIL, th->accent);
            fb_draw_hd_text(fb, &FONT_MD, cx + 60, cy + 16, 260, "SIGN IN TO EMAIL", th->text);
            fb_draw_hd_text(fb, &FONT_XS, cx + 60, cy + 40, cw - 82, "Real IMAPS (TLS 993) Inbox Client", th->dim);
            fb_fill_rect_rgb(fb, cx + 20, cy + 62, cw - 40, 1, th->border);

            const char *flabels[4] = { "PROVIDER", "EMAIL ADDRESS", "PASSWORD / APP PASSWORD", "IMAP SERVER" };
            char masked[64];
            size_t plen = strlen(g_mail_pass);
            size_t mn = plen < 24 ? plen : 24;
            memset(masked, '*', mn);
            masked[mn] = '\0';

            for (int f = 0; f < 4; f++) {
                int fy = cy + 74 + f * 62;
                int sel = (g_mail_form_sel == f);
                fb_draw_hd_text(fb, &FONT_XS, cx + 22, fy, cw - 44, flabels[f], sel ? th->accent : th->dim);
                fb_fill_rrect(fb, cx + 22, fy + 16, cw - 44, 38, 8, sel ? th->card_hi : th->card);
                fb_draw_rrect(fb, cx + 22, fy + 16, cw - 44, 38, 8, sel ? th->accent : th->border);
                if (f == 0) {
                    char pval[64];
                    snprintf(pval, sizeof(pval), "<  %s  >", MAIL_PROVIDERS[g_mail_provider].name);
                    fb_draw_hd_text(fb, &FONT_SM, cx + 34, hd_center_y(&FONT_SM, fy + 16, 38), cw - 140, pval, sel ? th->accent : th->text);
                    fb_draw_hd_text(fb, &FONT_XS, cx + cw - 110, hd_center_y(&FONT_XS, fy + 16, 38), 80, "L/R Switch", th->dim);
                } else if (f == 1) {
                    const char *v = g_mail_user[0] ? g_mail_user : "you@gmail.com";
                    fb_draw_hd_text(fb, &FONT_SM, cx + 34, hd_center_y(&FONT_SM, fy + 16, 38), cw - 110, v, g_mail_user[0] ? th->text : th->dim);
                    if (sel) fb_draw_hd_text(fb, &FONT_XS, cx + cw - 82, hd_center_y(&FONT_XS, fy + 16, 38), 54, "A: Type", th->accent);
                } else if (f == 2) {
                    const char *v = masked[0] ? masked : "Enter password or 16-char App Password";
                    fb_draw_hd_text(fb, &FONT_SM, cx + 34, hd_center_y(&FONT_SM, fy + 16, 38), cw - 110, v, masked[0] ? th->text : th->dim);
                    if (sel) fb_draw_hd_text(fb, &FONT_XS, cx + cw - 82, hd_center_y(&FONT_XS, fy + 16, 38), 54, "A: Type", th->accent);
                } else {
                    fb_draw_hd_text(fb, &FONT_SM, cx + 34, hd_center_y(&FONT_SM, fy + 16, 38), cw - 110, g_mail_server, th->text);
                    if (sel) fb_draw_hd_text(fb, &FONT_XS, cx + cw - 82, hd_center_y(&FONT_XS, fy + 16, 38), 54, "A: Edit", th->accent);
                }
            }

            const char *note = g_mail_err[0] ? g_mail_err : MAIL_PROVIDERS[g_mail_provider].hint;
            fb_draw_hd_wrapped(fb, &FONT_XS, cx + 22, cy + 328, cw - 44, cy + 368, note, g_mail_err[0] ? th->warn : th->dim, 0);

            int by = cy + 382;
            int btn_w = g_mail_signed_in ? (cw - 56) / 2 : (cw - 44);
            int ssel = (g_mail_form_sel == 4);
            fb_fill_rrect(fb, cx + 22, by, btn_w, 42, 8, ssel ? th->accent : th->card_hi);
            fb_draw_rrect(fb, cx + 22, by, btn_w, 42, 8, th->accent);
            const char *slbl = "SIGN IN & SYNC INBOX";
            int slw = hd_text_width(&FONT_SM, slbl);
            fb_draw_hd_text(fb, &FONT_SM, cx + 22 + (btn_w - slw) / 2, hd_center_y(&FONT_SM, by, 42), btn_w - 16, slbl, ssel ? th->bg : th->accent);

            if (g_mail_signed_in) {
                int osel = (g_mail_form_sel == 5);
                int ox = cx + 34 + btn_w;
                fb_fill_rrect(fb, ox, by, btn_w, 42, 8, osel ? th->warn : th->card);
                fb_draw_rrect(fb, ox, by, btn_w, 42, 8, osel ? th->warn : th->border);
                const char *olbl = "SIGN OUT";
                int olw = hd_text_width(&FONT_SM, olbl);
                fb_draw_hd_text(fb, &FONT_SM, ox + (btn_w - olw) / 2, hd_center_y(&FONT_SM, by, 42), btn_w - 16, olbl, osel ? th->bg : th->warn);
            }
        } else if (g_mail_view == MAIL_READER && g_mail_count > 0) {
            draw_app_chrome(fb, "EMAIL READER", "U/D: Scroll   L2/R2: Page   B: Inbox   Y: Reload   HOME: Exit");
            MailMsg *m = &g_mail[g_mail_cursor];
            fb_fill_rrect(fb, 14, 12, fb->width - 28, 64, 10, th->card);
            fb_draw_rrect(fb, 14, 12, fb->width - 28, 64, 10, th->border);
            fb_draw_hd_text(fb, &FONT_MD, 26, 20, fb->width - 52, m->subject, th->text);
            char meta[140];
            snprintf(meta, sizeof(meta), "%s   |   %s", m->from, m->date);
            fb_draw_hd_text(fb, &FONT_XS, 26, 48, fb->width - 52, meta, th->accent);
            fb_draw_hd_wrapped(fb, &FONT_SM, 20, 88, fb->width - 40, 468, m->body, th->text, g_mail_scroll);
        } else {
            draw_app_chrome(fb, "EMAIL INBOX", "U/D: Message   A: Read Full   Y: Sync   X: Account   HOME: Exit");
            int lw = 252;
            fb_fill_rect_rgb(fb, lw, 0, 1, fb->height, th->border);
            fb_draw_hd_text(fb, &FONT_XS, 12, 12, lw - 24, g_mail_user[0] ? g_mail_user : "INBOX", th->accent);
            fb_draw_hd_text(fb, &FONT_XS, 12, 28, lw - 24, g_mail_status, th->dim);
            fb_fill_rect_rgb(fb, 0, 46, lw, 1, th->border);

            if (g_mail_count == 0) {
                fb_draw_hd_wrapped(fb, &FONT_SM, 14, 62, lw - 28, 300,
                                   "No messages loaded yet.\n\nPress Y to sync inbox or X for Account settings.", th->dim, 0);
                int rx = lw + 18, rw = fb->width - rx - 16;
                fb_draw_hd_text(fb, &FONT_MD, rx, 20, rw, "Inbox Ready", th->text);
                fb_draw_hd_wrapped(fb, &FONT_SM, rx, 56, rw, 360,
                                   g_mail_err[0] ? g_mail_err : "Press Y to fetch latest emails over IMAPS, or press X to change account / sign out.",
                                   g_mail_err[0] ? th->warn : th->dim, 0);
            } else {
                int vis = 7;
                int start = (g_mail_cursor >= vis) ? (g_mail_cursor - vis + 1) : 0;
                for (int i = 0; i < vis && (start + i) < g_mail_count; i++) {
                    int idx = start + i;
                    int ry = 50 + i * 61;
                    int sel = (idx == g_mail_cursor);
                    if (sel) fb_fill_rect_rgb(fb, 0, ry, lw, 59, th->accent);
                    fb_fill_rect_rgb(fb, 0, ry + 59, lw, 1, th->border);
                    int tx = 10;
                    if (g_mail[idx].unread) {
                        fb_fill_circle(fb, 11, ry + 16, 3, sel ? th->bg : th->accent);
                        tx = 20;
                    }
                    int dw = hd_text_width(&FONT_XS, g_mail[idx].date);
                    fb_draw_hd_text(fb, &FONT_XS, lw - dw - 8, ry + 10, dw + 4, g_mail[idx].date, sel ? th->bg : th->dim);
                    fb_draw_hd_text(fb, &FONT_SM, tx, ry + 8, lw - tx - dw - 14, g_mail[idx].from, sel ? th->bg : th->text);
                    fb_draw_hd_text(fb, &FONT_XS, tx, ry + 32, lw - tx - 10, g_mail[idx].subject, sel ? th->bg : th->dim);
                }

                int rx = lw + 16, rw = fb->width - rx - 14;
                MailMsg *m = &g_mail[g_mail_cursor];
                fb_draw_hd_text(fb, &FONT_MD, rx, 14, rw, m->subject, th->text);
                char fhdr[140];
                snprintf(fhdr, sizeof(fhdr), "From: %s   |   %s", m->from, m->date);
                fb_draw_hd_text(fb, &FONT_XS, rx, 44, rw, fhdr, th->accent);
                fb_fill_rect_rgb(fb, rx, 64, rw, 1, th->border);
                fb_draw_hd_wrapped(fb, &FONT_SM, rx, 76, rw, 468, m->body, th->text, 0);
            }
        }
    } else if (sub == SUB_BIBLE) {
        if (!g_bible_ready) bible_init();
        const BibleTheme *bt = &BIBLE_THEMES[g_bible_theme];
        bible_blit_paper(fb);

        if (g_bible_mode == 0) {
            app_set_hint("HOLY BIBLE",
                         "L/R or U/D: Flip Page   L1/R1: Chapter   A: Books   L2/R2: Font Size   X: Paper Theme   Y: Ribbon Bookmark   START: Go Bookmark   HOME: Exit");
            const char *bname = g_bible_ready ? g_bible_books[g_bible_book].name : "Bible";
            int is_bm = (g_bible_book == g_bible_bm_book && g_bible_chap == g_bible_bm_chap);
            int p_idx = g_bible_page;
            if (p_idx < 0) p_idx = 0;
            if (p_idx >= g_bible_page_cnt) p_idx = g_bible_page_cnt - 1;
            BiblePage *pg = &g_bible_pages[p_idx];

            if (pg->is_plate) {
                int ill_idx = bible_find_illus(g_bible_book, g_bible_chap);
                bible_ensure_plate(ill_idx);
                const BibleIllus *bi = &BIBLE_ILLUS[ill_idx];

                int box_x = 28, box_y = 28, box_w = 286, box_h = 398;
                fb_fill_rect_rgb(fb, box_x, box_y, box_w, box_h, bt->card);
                fb_draw_rrect(fb, box_x - 3, box_y - 3, box_w + 6, box_h + 6, 0, bt->gold);
                fb_draw_rrect(fb, box_x, box_y, box_w, box_h, 0, bt->gold);

                if (g_bible_plate_gray && g_bible_plate_w > 0 && g_bible_plate_h > 0) {
                    int max_pw = box_w - 14;
                    int max_ph = box_h - 14;
                    float sx = (float)max_pw / (float)g_bible_plate_w;
                    float sy = (float)max_ph / (float)g_bible_plate_h;
                    float sc = sx < sy ? sx : sy;
                    int dw = (int)((float)g_bible_plate_w * sc + 0.5f);
                    int dh = (int)((float)g_bible_plate_h * sc + 0.5f);
                    if (dw < 1) dw = 1;
                    if (dh < 1) dh = 1;
                    int dx = box_x + (box_w - dw) / 2;
                    int dy = box_y + (box_h - dh) / 2;
                    bible_blit_engraving(fb, dx, dy, dw, dh, g_bible_plate_gray, g_bible_plate_w, g_bible_plate_h, bt);
                    fb_draw_rrect(fb, dx - 1, dy - 1, dw + 2, dh + 2, 0, bt->gold);
                }

                int rx = 336, rw = 276;
                const char *test_lbl = (g_bible_books[g_bible_book].testament == 0) ? "OLD TESTAMENT" : "NEW TESTAMENT";
                int tlw = bible_text_width(&BIBLE_FONT_META, test_lbl);
                bible_draw_text(fb, &BIBLE_FONT_META, rx + (rw - tlw) / 2, 46, rw, test_lbl, bt->gold);

                int bnw = bible_text_width(&BIBLE_FONT_TITLE, bname);
                int bnx = rx + (bnw < rw ? (rw - bnw) / 2 : 0);
                bible_draw_text(fb, &BIBLE_FONT_TITLE, bnx, 76, rw, bname, bt->ink);

                bible_draw_ornament(fb, rx + rw / 2, 126, 92, bt->gold);

                char ch_lbl[48];
                snprintf(ch_lbl, sizeof(ch_lbl), (g_bible_book == 18) ? "Psalm %d" : "Chapter %d", g_bible_chap + 1);
                int clw = bible_text_width(&BIBLE_FONT_16, ch_lbl);
                bible_draw_text(fb, &BIBLE_FONT_16, rx + (rw - clw) / 2, 142, rw, ch_lbl, bt->crimson);

                int ptw = bible_text_width(&BIBLE_FONT_ITAL, bi->title);
                if (ptw <= rw) {
                    bible_draw_text(fb, &BIBLE_FONT_ITAL, rx + (rw - ptw) / 2, 186, rw, bi->title, bt->ink);
                } else {
                    bible_draw_wrapped(fb, &BIBLE_FONT_ITAL, rx, 182, rw, 232, bi->title, bt->ink);
                }
                int paw = bible_text_width(&BIBLE_FONT_META, bi->artist);
                bible_draw_text(fb, &BIBLE_FONT_META, rx + (paw < rw ? (rw - paw) / 2 : 0), 214, rw, bi->artist, bt->muted);

                if (g_bible_excerpt[0]) {
                    char eq[272];
                    snprintf(eq, sizeof(eq), "\"%s\"", g_bible_excerpt);
                    int q_lines = 1;
                    int qx = 0;
                    const char *qs = eq;
                    while (*qs) {
                        while (*qs == ' ' && qx == 0) qs++;
                        const char *qe = qs;
                        while (*qe && *qe != ' ') qe++;
                        int qw = bible_span_width(&BIBLE_FONT_ITAL, qs, (size_t)(qe - qs));
                        if (qx > 0 && qx + qw > rw - 16) { qx = 0; q_lines++; }
                        qx += qw + bible_char_adv(&BIBLE_FONT_ITAL, ' ');
                        qs = (*qe == ' ') ? (qe + 1) : qe;
                    }
                    if (q_lines > 6) q_lines = 6;
                    int bar_h = q_lines * BIBLE_FONT_ITAL.line_h + 6;
                    fb_fill_rect_alpha(fb, rx + 2, 250, 2, bar_h, bt->gold, 195);
                    bible_draw_wrapped(fb, &BIBLE_FONT_ITAL, rx + 14, 252, rw - 16, 404, eq, bt->ink);
                }

                char folio[64];
                snprintf(folio, sizeof(folio), "Plate  -  1 of %d   |   %s", g_bible_page_cnt, bible_font_label());
                int fw = bible_text_width(&BIBLE_FONT_META, folio);
                bible_draw_text(fb, &BIBLE_FONT_META, (fb->width - fw) / 2, 444, 420, folio, bt->muted);
                if (is_bm) bible_draw_ribbon(fb, fb->width - 34, 46, bt->crimson);
            } else {
                const BibleFont *bf = bible_body_font();
                const int left_x = 44;
                const int sp_w = bible_char_adv(bf, ' ');
                const int poetry = bible_is_poetry_book(g_bible_book);

                char run_hdr[64];
                snprintf(run_hdr, sizeof(run_hdr), "%s  -  %s %d", bname, (g_bible_book == 18) ? "Psalm" : "Chapter", g_bible_chap + 1);
                bible_draw_text(fb, &BIBLE_FONT_META, left_x, 14, 380, run_hdr, bt->muted);

                char meta_r[64];
                snprintf(meta_r, sizeof(meta_r), "%s  |  %s", bible_font_label(), bt->name);
                int mrw = bible_text_width(&BIBLE_FONT_META, meta_r);
                int r_pad = is_bm ? 48 : 44;
                bible_draw_text(fb, &BIBLE_FONT_META, fb->width - r_pad - mrw, 14, mrw + 6, meta_r, bt->muted);
                fb_fill_rect_alpha(fb, left_x, 38, fb->width - left_x * 2, 1, bt->gold, 150);

                if (pg->drop_ch) {
                    char dc[2] = { pg->drop_ch, '\0' };
                    bible_draw_text(fb, &BIBLE_FONT_DROP, left_x, pg->drop_y - 7, pg->drop_w + 4, dc, bt->crimson);
                }

                for (int li = 0; li < pg->line_count; li++) {
                    BibleLine *ln = &g_bible_lines[pg->line_start + li];
                    int x0 = left_x + ln->x_off;
                    int y0 = ln->y_off;

                    int skip_first_sp = (ln->w_count > 1 && (g_bible_words[ln->w_start].flags & 2) && g_bible_words[ln->w_start].len <= 1);
                    int natural_w = 0;
                    for (int k = 0; k < ln->w_count; k++) {
                        BibleWord *bw = &g_bible_words[ln->w_start + k];
                        int vw = 0;
                        if (bw->vnum > 0 && !(bw->flags & 2)) {
                            char vb[8];
                            snprintf(vb, sizeof(vb), "%u", (unsigned)bw->vnum);
                            vw = bible_text_width(&BIBLE_FONT_VNUM, vb) + 4;
                            if (k > 0) vw += 6;
                        }
                        const char *wp = (bw->flags & 2) ? (bw->ptr + 1) : bw->ptr;
                        size_t wl = (bw->flags & 2) ? (bw->len > 0 ? (size_t)(bw->len - 1) : 0) : (size_t)bw->len;
                        natural_w += vw + bible_span_width(bf, wp, wl);
                        if (k > 0 && !(k == 1 && skip_first_sp)) natural_w += sp_w;
                    }

                    int gaps = (int)ln->w_count - 1 - (skip_first_sp ? 1 : 0);
                    int extra = 0;
                    if (!poetry && !(ln->flags & 1) && gaps > 0) {
                        int diff = ln->max_w - natural_w;
                        if (diff > 0 && diff < 96) extra = diff;
                    }

                    int cx = x0;
                    int gap_i = 0;
                    for (int k = 0; k < ln->w_count; k++) {
                        BibleWord *bw = &g_bible_words[ln->w_start + k];
                        if (k > 0 && !(k == 1 && skip_first_sp)) {
                            int g_add = sp_w;
                            if (extra > 0) {
                                g_add += extra / gaps + (gap_i < (extra % gaps) ? 1 : 0);
                            }
                            gap_i++;
                            cx += g_add;
                        }
                        if (bw->vnum > 0 && !(bw->flags & 2)) {
                            if (k > 0) cx += 6;
                            char vb[8];
                            snprintf(vb, sizeof(vb), "%u", (unsigned)bw->vnum);
                            bible_draw_text(fb, &BIBLE_FONT_VNUM, cx, y0 - 2, 48, vb, bt->crimson);
                            cx += bible_text_width(&BIBLE_FONT_VNUM, vb) + 4;
                        }
                        const char *wp = (bw->flags & 2) ? (bw->ptr + 1) : bw->ptr;
                        size_t wl = (bw->flags & 2) ? (bw->len > 0 ? (size_t)(bw->len - 1) : 0) : (size_t)bw->len;
                        if (wl > 0) {
                            bible_draw_span(fb, bf, cx, y0, fb->width - cx - 24, wp, wl, bt->ink);
                            cx += bible_span_width(bf, wp, wl);
                        }
                    }
                }

                bible_draw_ornament(fb, fb->width / 2, 438, 64, bt->gold);
                char folio[64];
                snprintf(folio, sizeof(folio), "%d of %d", p_idx + 1, g_bible_page_cnt);
                int fw = bible_text_width(&BIBLE_FONT_META, folio);
                bible_draw_text(fb, &BIBLE_FONT_META, (fb->width - fw) / 2, 448, 220, folio, bt->muted);

                if (is_bm && g_bible_page == g_bible_bm_page) {
                    bible_draw_ribbon(fb, fb->width - 34, 52, bt->crimson);
                } else if (is_bm) {
                    bible_draw_ribbon(fb, fb->width - 34, 32, bt->crimson);
                }
            }
        } else {
            app_set_hint("HOLY BIBLE  |  INDEX",
                         g_bible_mode == 1
                             ? "U/D: Book   L1/R1: OT/NT   A: Chapters   START: Go Bookmark   X: Paper Theme   B: Reader   HOME: Exit"
                             : "D-Pad: Chapter   A: Open Chapter   B: Books   HOME: Exit");
            int lw = 244;
            fb_fill_rect_alpha(fb, lw, 12, 1, fb->height - 24, bt->gold, 160);
            const char *t_hdr = (g_bible_pick_book < 39) ? "Old Testament" : "New Testament";
            bible_draw_text(fb, &BIBLE_FONT_16, 26, 12, lw - 34, t_hdr, bt->crimson);
            fb_fill_rect_alpha(fb, 22, 44, lw - 30, 1, bt->gold, 140);

            int vis_b = 12;
            int start_b = g_bible_pick_book - vis_b / 2;
            if (start_b < 0) start_b = 0;
            if (start_b + vis_b > g_bible_book_cnt) start_b = g_bible_book_cnt - vis_b;
            if (start_b < 0) start_b = 0;
            for (int i = 0; i < vis_b && (start_b + i) < g_bible_book_cnt; i++) {
                int bi = start_b + i;
                int ry = 50 + i * 35;
                int sel = (bi == g_bible_pick_book);
                if (sel) {
                    fb_fill_rrect(fb, 18, ry, lw - 24, 32, 4, g_bible_mode == 1 ? bt->crimson : bt->card_hi);
                }
                const uint8_t *tcol = (sel && g_bible_mode == 1) ? bt->paper : bt->ink;
                const uint8_t *mcol = (sel && g_bible_mode == 1) ? bt->paper_dark : bt->muted;
                if (bi == g_bible_bm_book) {
                    fb_fill_circle_f(fb, 26.0f, (float)(ry + 16), 3.0f, (sel && g_bible_mode == 1) ? bt->paper : bt->crimson, 255);
                }
                bible_draw_text(fb, &BIBLE_FONT_14, 34, ry + 3, lw - 76, g_bible_books[bi].name, tcol);
                char ccnt_s[16];
                snprintf(ccnt_s, sizeof(ccnt_s), "%d", g_bible_books[bi].chap_cnt);
                int cw2 = bible_text_width(&BIBLE_FONT_META, ccnt_s);
                bible_draw_text(fb, &BIBLE_FONT_META, lw - cw2 - 14, ry + 8, cw2 + 4, ccnt_s, mcol);
            }

            int rx = lw + 18, rw = fb->width - rx - 22;
            int cc = g_bible_ready ? g_bible_books[g_bible_pick_book].chap_cnt : 1;
            bible_draw_text(fb, &BIBLE_FONT_TITLE, rx, 10, rw, g_bible_books[g_bible_pick_book].name, bt->ink);
            char csub[48];
            snprintf(csub, sizeof(csub), "%d %s", cc, (cc == 1) ? "Chapter" : "Chapters");
            bible_draw_text(fb, &BIBLE_FONT_ITAL, rx, 44, rw, csub, bt->muted);
            fb_fill_rect_alpha(fb, rx, 68, rw, 1, bt->gold, 140);

            int cols = 7;
            int rows_vis = 8;
            int cell_w = (rw - (cols - 1) * 6) / cols;
            int cell_h = 42;
            int cur_row = g_bible_pick_chap / cols;
            int start_row = cur_row - rows_vis / 2;
            int total_rows = (cc + cols - 1) / cols;
            if (start_row < 0) start_row = 0;
            if (start_row + rows_vis > total_rows) start_row = total_rows - rows_vis;
            if (start_row < 0) start_row = 0;

            for (int r = 0; r < rows_vis; r++) {
                for (int c = 0; c < cols; c++) {
                    int ci = (start_row + r) * cols + c;
                    if (ci >= cc) break;
                    int gx = rx + c * (cell_w + 6);
                    int gy = 78 + r * (cell_h + 6);
                    int sel = (g_bible_mode == 2 && ci == g_bible_pick_chap);
                    int is_cur = (g_bible_pick_book == g_bible_book && ci == g_bible_chap);
                    fb_fill_rrect(fb, gx, gy, cell_w, cell_h, 4, sel ? bt->crimson : (is_cur ? bt->card_hi : bt->card));
                    fb_draw_rrect(fb, gx, gy, cell_w, cell_h, 4, sel ? bt->crimson : (is_cur ? bt->gold : bt->paper_dark));
                    char num[8];
                    snprintf(num, sizeof(num), "%d", ci + 1);
                    int nw = bible_text_width(&BIBLE_FONT_14, num);
                    bible_draw_text(fb, &BIBLE_FONT_14, gx + (cell_w - nw) / 2, gy + (cell_h - BIBLE_FONT_14.line_h) / 2,
                                    cell_w, num, sel ? bt->paper : bt->ink);
                }
            }
        }
    } else if (sub == SUB_WEATHER) {
        wx_populate_defaults();
        draw_app_chrome(fb, "WEATHER", "L/R: Hourly   A/X: City   B: Auto Wi-Fi   Y: Refresh   HOME: Exit");

        uint8_t sky_top[3] = { 26, 98, 178 };
        uint8_t sky_bot[3] = { 72, 152, 222 };
        if (g_wx_cur_code >= 95) {
            sky_top[0] = 20; sky_top[1] = 26; sky_top[2] = 48;
            sky_bot[0] = 46; sky_bot[1] = 54; sky_bot[2] = 82;
        } else if ((g_wx_cur_code >= 51 && g_wx_cur_code <= 67) || (g_wx_cur_code >= 80 && g_wx_cur_code <= 82)) {
            sky_top[0] = 30; sky_top[1] = 48; sky_top[2] = 74;
            sky_bot[0] = 58; sky_bot[1] = 82; sky_bot[2] = 112;
        } else if ((g_wx_cur_code >= 71 && g_wx_cur_code <= 77) || g_wx_cur_code == 85 || g_wx_cur_code == 86) {
            sky_top[0] = 74; sky_top[1] = 104; sky_top[2] = 140;
            sky_bot[0] = 122; sky_bot[1] = 152; sky_bot[2] = 184;
        } else if (g_wx_cur_code == 3 || g_wx_cur_code == 45 || g_wx_cur_code == 48) {
            sky_top[0] = 52; sky_top[1] = 66; sky_top[2] = 86;
            sky_bot[0] = 82; sky_bot[1] = 98; sky_bot[2] = 118;
        } else if (!g_wx_cur_is_day) {
            sky_top[0] = 11; sky_top[1] = 18; sky_top[2] = 42;
            sky_bot[0] = 28; sky_bot[1] = 44; sky_bot[2] = 84;
        } else if (g_wx_cur_code == 2) {
            sky_top[0] = 42; sky_top[1] = 90; sky_top[2] = 146;
            sky_bot[0] = 88; sky_bot[1] = 136; sky_bot[2] = 182;
        }
        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, sky_top, sky_bot);

        const uint8_t white[3] = { 250, 252, 255 };
        const uint8_t soft[3] = { 206, 224, 244 };
        const uint8_t cyan[3] = { 122, 222, 255 };
        const uint8_t glass[3] = { 12, 24, 44 };
        const uint8_t track[3] = { 8, 16, 30 };

        fb_draw_hd_text(fb, &FONT_XS, 20, 14, 260, g_wx_status, cyan);
        fb_draw_hd_text(fb, &FONT_MD, 20, 32, 460, g_wx_loc, white);

        char tbig[16];
        snprintf(tbig, sizeof(tbig), "%do", g_wx_cur_temp);
        int btw = fb_draw_big_text(fb, 20, 62, 28.0f, 54.0f, 4.8f, tbig, white);
        int info_x = 34 + btw;
        if (info_x < 134) info_x = 134;
        fb_draw_hd_text(fb, &FONT_MD, info_x, 62, 340, g_wx_cond, white);

        fb_draw_hd_text(fb, &FONT_SM, info_x, 88, 22, "H:", soft);
        fb_draw_deg_temp(fb, &FONT_SM, info_x + 20, 88, g_wx_today_hi, white);
        fb_draw_hd_text(fb, &FONT_SM, info_x + 68, 88, 22, "L:", soft);
        fb_draw_deg_temp(fb, &FONT_SM, info_x + 88, 88, g_wx_today_lo, soft);

        char det[96];
        snprintf(det, sizeof(det), "Feels %d F   |   Humidity %d%%   |   Wind %d mph",
                 g_wx_cur_feels, g_wx_cur_hum, g_wx_cur_wind);
        fb_draw_hd_text(fb, &FONT_XS, info_x, 112, 355, det, soft);

        wx_draw_icon(fb, 558.0f, 70.0f, 82.0f, g_wx_cur_code, g_wx_cur_is_day);

        int hx = 14, hy = 138, hw = 612, hh = 122;
        fb_fill_rrect_alpha(fb, hx, hy, hw, hh, 12, glass, 96);
        fb_draw_rrect_alpha(fb, hx, hy, hw, hh, 12, white, 42);
        fb_draw_hd_text(fb, &FONT_XS, hx + 12, hy + 8, 200, "TODAY HOURLY FORECAST", soft);
        char hpg[32];
        int hvis = 8;
        int hmax_s = g_wx_hour_cnt > hvis ? (g_wx_hour_cnt - hvis) : 0;
        if (g_wx_hour_scroll > hmax_s) g_wx_hour_scroll = hmax_s;
        if (g_wx_hour_scroll < 0) g_wx_hour_scroll = 0;
        snprintf(hpg, sizeof(hpg), "< %d-%d / %dh >",
                 g_wx_hour_scroll + 1,
                 (g_wx_hour_scroll + hvis < g_wx_hour_cnt) ? (g_wx_hour_scroll + hvis) : g_wx_hour_cnt,
                 g_wx_hour_cnt);
        int hpw = hd_text_width(&FONT_XS, hpg);
        fb_draw_hd_text(fb, &FONT_XS, hx + hw - hpw - 12, hy + 8, hpw + 4, hpg, soft);
        fb_fill_rect_alpha(fb, hx + 10, hy + 25, hw - 20, 1, white, 38);

        int col_w = (hw - 20) / hvis;
        for (int i = 0; i < hvis && (g_wx_hour_scroll + i) < g_wx_hour_cnt; i++) {
            const WxHour *hr = &g_wx_hours[g_wx_hour_scroll + i];
            int cx = hx + 10 + i * col_w + col_w / 2;
            if (g_wx_hour_scroll + i == 0) {
                fb_fill_rrect_alpha(fb, hx + 12 + i * col_w, hy + 30, col_w - 4, hh - 37, 8, white, 24);
            }
            int lw = hd_text_width(&FONT_XS, hr->label);
            fb_draw_hd_text(fb, &FONT_XS, cx - lw / 2, hy + 33, col_w, hr->label,
                            (g_wx_hour_scroll + i == 0) ? white : soft);
            wx_draw_icon(fb, (float)cx, (float)(hy + 66), 26.0f, hr->code, hr->is_day);
            if (hr->pop >= 15) {
                char ps[8];
                snprintf(ps, sizeof(ps), "%d%%", hr->pop);
                int pw = hd_text_width(&FONT_XS, ps);
                fb_draw_hd_text(fb, &FONT_XS, cx - pw / 2, hy + 82, col_w, ps, cyan);
            }
            char ts[8];
            snprintf(ts, sizeof(ts), "%d", hr->temp);
            int tw = hd_text_width(&FONT_SM, ts);
            fb_draw_deg_temp(fb, &FONT_SM, cx - (tw + 6) / 2, hy + 98, hr->temp, white);
        }

        int dx = 14, dy = 272, dw = 612, dh = 194;
        fb_fill_rrect_alpha(fb, dx, dy, dw, dh, 12, glass, 96);
        fb_draw_rrect_alpha(fb, dx, dy, dw, dh, 12, white, 42);
        fb_draw_hd_text(fb, &FONT_XS, dx + 12, dy + 8, 260, "TODAY & 5-DAY FORECAST", soft);
        fb_fill_rect_alpha(fb, dx + 10, dy + 25, dw - 20, 1, white, 38);

        int wk_min = 999, wk_max = -999;
        for (int i = 0; i < g_wx_day_cnt; i++) {
            if (g_wx_days[i].lo < wk_min) wk_min = g_wx_days[i].lo;
            if (g_wx_days[i].hi > wk_max) wk_max = g_wx_days[i].hi;
        }
        if (wk_max <= wk_min) { wk_min = 40; wk_max = 75; }
        float span = (float)(wk_max - wk_min);

        for (int i = 0; i < g_wx_day_cnt && i < 6; i++) {
            const WxDay *dd = &g_wx_days[i];
            int ry = dy + 32 + i * 26;
            if (i > 0) fb_fill_rect_alpha(fb, dx + 14, ry - 4, dw - 28, 1, white, 22);
            fb_draw_hd_text(fb, &FONT_SM, dx + 14, ry, 76, dd->day, i == 0 ? white : soft);
            wx_draw_icon(fb, (float)(dx + 106), (float)(ry + 8), 19.0f, dd->code, 1);
            if (dd->pop >= 15) {
                char ps[8];
                snprintf(ps, sizeof(ps), "%d%%", dd->pop);
                fb_draw_hd_text(fb, &FONT_XS, dx + 130, ry + 2, 42, ps, cyan);
            }
            fb_draw_deg_temp(fb, &FONT_SM, dx + 190, ry, dd->lo, soft);

            int bar_x = dx + 244, bar_y = ry + 6, bar_w = 290, bar_h = 6;
            fb_fill_rrect_alpha(fb, bar_x, bar_y, bar_w, bar_h, 3, track, 128);
            int bx0 = bar_x + (int)(((float)(dd->lo - wk_min) / span) * (float)bar_w);
            int bx1 = bar_x + (int)(((float)(dd->hi - wk_min) / span) * (float)bar_w);
            if (bx1 < bx0 + 8) bx1 = bx0 + 8;
            if (bx1 > bar_x + bar_w) bx1 = bar_x + bar_w;
            for (int px = bx0; px < bx1; px++) {
                float tf = (float)wk_min + ((float)(px - bar_x) / (float)bar_w) * span;
                float u = (tf - 35.0f) / 55.0f;
                if (u < 0.0f) u = 0.0f;
                if (u > 1.0f) u = 1.0f;
                uint8_t br, bg, bb;
                if (u < 0.5f) {
                    float k = u * 2.0f;
                    br = (uint8_t)(72.0f + k * 84.0f);
                    bg = (uint8_t)(188.0f + k * 34.0f);
                    bb = (uint8_t)(255.0f - k * 90.0f);
                } else {
                    float k = (u - 0.5f) * 2.0f;
                    br = (uint8_t)(156.0f + k * 99.0f);
                    bg = (uint8_t)(222.0f - k * 102.0f);
                    bb = (uint8_t)(165.0f - k * 115.0f);
                }
                const uint8_t bc[3] = { br, bg, bb };
                fb_fill_rect_rgb(fb, px, bar_y, 1, bar_h, bc);
            }
            if (i == 0) {
                float cf = (float)(g_wx_cur_temp - wk_min) / span;
                if (cf < 0.0f) cf = 0.0f;
                if (cf > 1.0f) cf = 1.0f;
                float dot_x = (float)bar_x + cf * (float)bar_w;
                fb_fill_circle_f(fb, dot_x, (float)(bar_y + 3), 5.0f, track, 220);
                fb_fill_circle_f(fb, dot_x, (float)(bar_y + 3), 3.4f, white, 255);
            }
            fb_draw_deg_temp(fb, &FONT_SM, dx + 550, ry, dd->hi, white);
        }
    } else if (sub == SUB_CLOCK) {
        draw_app_chrome(fb, "WORLD CLOCK", "U/D: City   L1/L/R: Change Location   R1: Auto Wi-Fi   A: Start Watch   B: Stop Watch   Y: Lap   X: Reset   HOME: Exit");

        const uint8_t bg_top[3] = { 8, 12, 22 };
        const uint8_t bg_bot[3] = { 14, 20, 34 };
        const uint8_t white[3] = { 246, 248, 252 };
        const uint8_t soft[3] = { 154, 170, 198 };
        const uint8_t coral[3] = { 255, 92, 58 };
        const uint8_t gold[3] = { 255, 204, 82 };
        const uint8_t mint[3] = { 66, 232, 148 };
        const uint8_t card_bg[3] = { 18, 26, 44 };
        const uint8_t card_hi[3] = { 30, 44, 72 };
        const uint8_t dark_ring[3] = { 38, 50, 74 };

        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);

        struct timeval tv_now;
        gettimeofday(&tv_now, NULL);
        time_t utc_sec = tv_now.tv_sec;
        double sub_sec = (double)tv_now.tv_usec * 1e-6;

        const char *cnames[6] = { g_local_city, "NEW YORK", "LONDON", "PARIS", "TOKYO", "SYDNEY" };
        const char *ccodes[6] = { "LOCAL", "EST", "UTC", "CET", "JST", "AEDT" };
        const int coffs[6] = { g_local_tz_offset_sec, -5 * 3600, 0, 1 * 3600, 9 * 3600, 11 * 3600 };
        if (g_clock_sel < 0 || g_clock_sel >= 6) g_clock_sel = 0;

        time_t loc_t = utc_sec + coffs[0];
        struct tm loc_tm = *gmtime(&loc_t);
        time_t sel_t = utc_sec + coffs[g_clock_sel];
        struct tm sel_tm = *gmtime(&sel_t);
        int sel_day = (sel_tm.tm_hour >= 6 && sel_tm.tm_hour < 19);

        int hx = 14, hy = 14, hw = 390, hh = 304;
        uint8_t hero_top[3] = { 16, 24, 46 };
        uint8_t hero_bot[3] = { 24, 34, 62 };
        if (sel_day) {
            hero_top[0] = 24; hero_top[1] = 44; hero_top[2] = 74;
            hero_bot[0] = 18; hero_bot[1] = 30; hero_bot[2] = 52;
        }
        fb_fill_grad_v(fb, hx, hy, hw, hh, hero_top, hero_bot);
        fb_draw_rrect_alpha(fb, hx, hy, hw, hh, 14, white, 42);

        float wcx = (float)(hx + 104);
        float wcy = (float)(hy + 152);
        float wr = 90.0f;
        const uint8_t bezel_hi[3] = { 126, 142, 170 };
        const uint8_t dial_day[3] = { 245, 242, 234 };
        const uint8_t dial_night[3] = { 14, 20, 34 };
        const uint8_t ink_day[3] = { 26, 32, 44 };
        const uint8_t ink_night[3] = { 234, 240, 250 };
        const uint8_t tick_day[3] = { 150, 154, 162 };
        const uint8_t tick_night[3] = { 76, 92, 122 };
        const uint8_t *dial_bg = sel_day ? dial_day : dial_night;
        const uint8_t *dial_ink = sel_day ? ink_day : ink_night;
        const uint8_t *dial_tick = sel_day ? tick_day : tick_night;

        fb_fill_circle_f(fb, wcx, wcy, wr + 4.0f, bezel_hi, 75);
        fb_fill_circle_f(fb, wcx, wcy, wr, dial_bg, 255);
        fb_draw_ring_f(fb, wcx, wcy, wr, 2.2f, bezel_hi, 170);

        for (int m = 0; m < 60; m++) {
            float ang = ((float)m * 6.0f - 90.0f) * (3.14159265f / 180.0f);
            float ca = cosf(ang), sa = sinf(ang);
            int is_hr = (m % 5) == 0;
            float r0 = is_hr ? (wr - 14.0f) : (wr - 8.0f);
            float r1 = wr - 4.5f;
            const uint8_t *tc = (m == 0) ? coral : (is_hr ? dial_ink : dial_tick);
            fb_draw_thick_line_aa(fb, wcx + ca * r0, wcy + sa * r0,
                                  wcx + ca * r1, wcy + sa * r1,
                                  is_hr ? (m == 0 ? 3.2f : 2.2f) : 1.0f, tc, is_hr ? 245 : 165);
        }

        const char *qnum[4] = { "12", "3", "6", "9" };
        const int qox[4] = { -7, 60, -3, -66 };
        const int qoy[4] = { -68, -7, 55, -7 };
        for (int q = 0; q < 4; q++) {
            fb_draw_hd_text(fb, &FONT_XS, (int)wcx + qox[q], (int)wcy + qoy[q], 24, qnum[q], dial_ink);
        }

        double sec_f = (double)sel_tm.tm_sec + sub_sec;
        double min_f = (double)sel_tm.tm_min + sec_f / 60.0;
        double hr_f = (double)(sel_tm.tm_hour % 12) + min_f / 60.0;

        float hr_ang = (float)(hr_f * 30.0 - 90.0) * (3.14159265f / 180.0f);
        float min_ang = (float)(min_f * 6.0 - 90.0) * (3.14159265f / 180.0f);
        float sec_ang = (float)(sec_f * 6.0 - 90.0) * (3.14159265f / 180.0f);

        const uint8_t shd[3] = { 0, 0, 0 };
        fb_draw_thick_line_aa(fb, wcx + 2.0f, wcy + 2.0f, wcx + 2.0f + cosf(hr_ang) * 46.0f, wcy + 2.0f + sinf(hr_ang) * 46.0f, 5.2f, shd, 50);
        fb_draw_thick_line_aa(fb, wcx, wcy, wcx + cosf(hr_ang) * 46.0f, wcy + sinf(hr_ang) * 46.0f, 4.6f, dial_ink, 255);
        fb_draw_thick_line_aa(fb, wcx + 2.0f, wcy + 2.0f, wcx + 2.0f + cosf(min_ang) * 66.0f, wcy + 2.0f + sinf(min_ang) * 66.0f, 3.6f, shd, 45);
        fb_draw_thick_line_aa(fb, wcx, wcy, wcx + cosf(min_ang) * 66.0f, wcy + sinf(min_ang) * 66.0f, 3.0f, dial_ink, 255);
        fb_draw_thick_line_aa(fb, wcx - cosf(sec_ang) * 16.0f, wcy - sinf(sec_ang) * 16.0f,
                              wcx + cosf(sec_ang) * 74.0f, wcy + sinf(sec_ang) * 74.0f, 1.6f, coral, 255);
        fb_fill_circle_f(fb, wcx, wcy, 5.2f, coral, 255);
        fb_fill_circle_f(fb, wcx, wcy, 2.2f, dial_bg, 255);

        int tx = hx + 208;
        fb_fill_rrect_alpha(fb, tx, hy + 26, 92, 22, 11, sel_day ? gold : card_hi, sel_day ? 48 : 170);
        fb_draw_rrect_alpha(fb, tx, hy + 26, 92, 22, 11, sel_day ? gold : soft, 120);
        fb_fill_circle_f(fb, (float)(tx + 14), (float)(hy + 37), 4.2f, sel_day ? gold : soft, 255);
        fb_draw_hd_text(fb, &FONT_XS, tx + 24, hy + 31, 66, sel_day ? "DAYTIME" : "NIGHT", sel_day ? gold : white);

        fb_draw_hd_text(fb, &FONT_MD, tx, hy + 60, 174, cnames[g_clock_sel], white);

        int diff_sec = coffs[g_clock_sel] - coffs[0];
        int diff_h = diff_sec / 3600;
        int diff_m = abs(diff_sec % 3600) / 60;
        const char *day_rel = "TODAY";
        if (sel_tm.tm_yday != loc_tm.tm_yday) {
            day_rel = (sel_t > loc_t) ? "TOMORROW" : "YESTERDAY";
        }
        char sub_s[56];
        if (g_clock_msg[0]) {
            snprintf(sub_s, sizeof(sub_s), "%s", g_clock_msg);
        } else if (g_clock_sel == 0) {
            int loc_h = coffs[0] / 3600;
            int loc_m = abs(coffs[0] % 3600) / 60;
            if (loc_m > 0) snprintf(sub_s, sizeof(sub_s), "%s | UTC%+d:%02d", g_local_tz_custom ? "CUSTOM" : "LOCAL", loc_h, loc_m);
            else snprintf(sub_s, sizeof(sub_s), "%s | UTC%+d", g_local_tz_custom ? "CUSTOM" : "LOCAL", loc_h);
        } else if (diff_m > 0) {
            snprintf(sub_s, sizeof(sub_s), "%s | %+d:%02d (%s)", day_rel, diff_h, diff_m, ccodes[g_clock_sel]);
        } else {
            snprintf(sub_s, sizeof(sub_s), "%s | %+d HRS (%s)", day_rel, diff_h, ccodes[g_clock_sel]);
        }
        fb_draw_hd_text(fb, &FONT_XS, tx, hy + 86, 178, sub_s, g_clock_msg[0] ? coral : soft);

        char hm[16], ss[8];
        snprintf(hm, sizeof(hm), "%02d:%02d", sel_tm.tm_hour, sel_tm.tm_min);
        snprintf(ss, sizeof(ss), "%02d", sel_tm.tm_sec);
        int hmw = fb_draw_big_text(fb, tx, hy + 118, 24.0f, 46.0f, 3.8f, hm, white);
        fb_draw_hd_text(fb, &FONT_MD, tx + hmw + 4, hy + 142, 34, ss, coral);

        static const char *WDS[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
        static const char *MOS[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
        char dstr[32];
        snprintf(dstr, sizeof(dstr), "%s, %s %d, %d",
                 WDS[sel_tm.tm_wday % 7], MOS[sel_tm.tm_mon % 12], sel_tm.tm_mday, sel_tm.tm_year + 1900);
        fb_draw_hd_text(fb, &FONT_SM, tx, hy + 182, 178, dstr, soft);

        int sbx = tx, sby = hy + 234, sbw = 166, sbh = 12;
        fb_draw_hd_text(fb, &FONT_XS, sbx, sby - 16, 166, "24H SOLAR CYCLE", soft);
        for (int px = 0; px < sbw; px++) {
            float hr = ((float)px / (float)sbw) * 24.0f;
            float day_k = sinf((hr - 6.0f) * (3.14159265f / 12.0f));
            if (day_k < 0.0f) day_k = 0.0f;
            uint8_t sc[3] = {
                (uint8_t)(20.0f + day_k * 230.0f),
                (uint8_t)(30.0f + day_k * 160.0f),
                (uint8_t)(64.0f + day_k * 76.0f)
            };
            fb_fill_rect_rgb(fb, sbx + px, sby, 1, sbh, sc);
        }
        fb_draw_rrect_alpha(fb, sbx, sby, sbw, sbh, 4, white, 75);
        float sfrac = ((float)sel_tm.tm_hour + (float)sel_tm.tm_min / 60.0f) / 24.0f;
        float sdot = (float)sbx + sfrac * (float)sbw;
        fb_fill_circle_f(fb, sdot, (float)(sby + sbh / 2), 6.5f, bg_top, 230);
        fb_fill_circle_f(fb, sdot, (float)(sby + sbh / 2), 4.4f, sel_day ? gold : white, 255);
        fb_draw_hd_text(fb, &FONT_XS, sbx, sby + 16, 30, "00", soft);
        fb_draw_hd_text(fb, &FONT_XS, sbx + sbw / 2 - 7, sby + 16, 30, "12", soft);
        fb_draw_hd_text(fb, &FONT_XS, sbx + sbw - 16, sby + 16, 30, "24", soft);

        int rx = 414, rw = 212;
        for (int i = 0; i < 6; i++) {
            int ry = 14 + i * 51;
            int sel = (i == g_clock_sel);
            time_t ct = utc_sec + coffs[i];
            struct tm ctm = *gmtime(&ct);
            int cday = (ctm.tm_hour >= 6 && ctm.tm_hour < 19);

            fb_fill_rrect_alpha(fb, rx, ry, rw, 46, 9, sel ? card_hi : card_bg, sel ? 245 : 210);
            fb_draw_rrect_alpha(fb, rx, ry, rw, 46, 9, sel ? coral : white, sel ? 185 : 28);
            if (sel) fb_fill_rect_rgb(fb, rx, ry + 8, 3, 30, coral);

            fb_fill_circle_f(fb, (float)(rx + 15), (float)(ry + 23), 4.0f, cday ? gold : soft, 240);
            fb_draw_hd_text(fb, &FONT_SM, rx + 26, ry + 7, 114, cnames[i], sel ? white : soft);
            int ds_i = coffs[i] - coffs[0];
            int dh_i = ds_i / 3600;
            int dm_i = abs(ds_i % 3600) / 60;
            char off_s[20];
            if (i == 0) snprintf(off_s, sizeof(off_s), g_local_tz_custom ? "CUSTOM" : "LOCAL");
            else if (dm_i > 0) snprintf(off_s, sizeof(off_s), "%+d:%02d %s", dh_i, dm_i, ccodes[i]);
            else snprintf(off_s, sizeof(off_s), "%+dH %s", dh_i, ccodes[i]);
            fb_draw_hd_text(fb, &FONT_XS, rx + 26, ry + 27, 108, off_s, soft);

            char tshort[16];
            snprintf(tshort, sizeof(tshort), "%02d:%02d", ctm.tm_hour, ctm.tm_min);
            int tw = hd_text_width(&FONT_MD, tshort);
            fb_draw_hd_text(fb, &FONT_MD, rx + rw - tw - 10, hd_center_y(&FONT_MD, ry, 46), tw + 4, tshort, white);
        }

        int cx = 14, cy = 330, cw = 612, ch = 136;
        fb_fill_rrect_alpha(fb, cx, cy, cw, ch, 14, card_bg, 225);
        fb_draw_rrect_alpha(fb, cx, cy, cw, ch, 14, g_sw_running ? mint : white, g_sw_running ? 160 : 38);

        double sw = clock_sw_elapsed();
        int sw_min = (int)(sw / 60.0);
        int sw_sec = (int)fmod(sw, 60.0);
        int sw_cs = (int)(fmod(sw, 1.0) * 100.0);
        double sw_mod60 = fmod(sw, 60.0);

        float dcx = (float)(cx + 66), dcy = (float)(cy + 68), dr = 45.0f;
        fb_fill_circle_f(fb, dcx, dcy, dr, bg_top, 245);
        fb_draw_ring_f(fb, dcx, dcy, dr, 2.5f, dark_ring, 210);
        for (int t = 0; t < 12; t++) {
            float a = ((float)t * 30.0f - 90.0f) * (3.14159265f / 180.0f);
            fb_draw_thick_line_aa(fb, dcx + cosf(a) * (dr - 8.0f), dcy + sinf(a) * (dr - 8.0f),
                                  dcx + cosf(a) * (dr - 3.0f), dcy + sinf(a) * (dr - 3.0f),
                                  (t % 3 == 0) ? 2.0f : 1.1f, soft, 180);
        }
        if (sw_mod60 > 0.05) {
            fb_draw_arc_f(fb, dcx, dcy, dr, 3.0f, 0.0f, (float)(sw_mod60 * 6.0), g_sw_running ? mint : coral, 245);
        }
        float swa = (float)(sw_mod60 * 6.0 - 90.0) * (3.14159265f / 180.0f);
        fb_draw_thick_line_aa(fb, dcx, dcy, dcx + cosf(swa) * (dr - 9.0f), dcy + sinf(swa) * (dr - 9.0f),
                              2.0f, g_sw_running ? mint : coral, 255);
        fb_fill_circle_f(fb, dcx, dcy, 3.6f, white, 255);

        int stx = cx + 130;
        const char *st_lbl = g_sw_running ? "CHRONOGRAPH | RUNNING" : (sw > 0.0 ? "CHRONOGRAPH | PAUSED" : "CHRONOGRAPH | READY");
        fb_draw_hd_text(fb, &FONT_XS, stx, cy + 20, 240, st_lbl, g_sw_running ? mint : gold);

        char sw_main[16], sw_frac[8];
        snprintf(sw_main, sizeof(sw_main), "%02d:%02d", sw_min, sw_sec);
        snprintf(sw_frac, sizeof(sw_frac), ".%02d", sw_cs);
        int swmw = fb_draw_big_text(fb, stx, cy + 50, 24.0f, 46.0f, 3.8f, sw_main, white);
        fb_draw_big_text(fb, stx + swmw + 2, cy + 64, 15.0f, 32.0f, 2.8f, sw_frac, g_sw_running ? mint : coral);

        int lx = cx + 404, lw = 194;
        fb_fill_rect_alpha(fb, lx - 12, cy + 16, 1, ch - 32, white, 30);
        if (g_sw_lap_cnt == 0) {
            fb_draw_hd_text(fb, &FONT_XS, lx, cy + 18, lw, "LAPS", soft);
            fb_draw_hd_text(fb, &FONT_SM, lx, cy + 58, lw, "No laps recorded", soft);
        } else {
            for (int i = 0; i < g_sw_lap_cnt && i < 4; i++) {
                int ly = cy + 14 + i * 28;
                fb_fill_rrect_alpha(fb, lx, ly, lw, 24, 6, bg_top, 180);
                int lm = (int)(g_sw_laps[i] / 60.0);
                double ls = g_sw_laps[i] - lm * 60.0;
                char ltag[16], lval[24];
                snprintf(ltag, sizeof(ltag), "LAP %02d", i + 1);
                snprintf(lval, sizeof(lval), "%02d:%05.2f", lm, ls);
                fb_draw_hd_text(fb, &FONT_XS, lx + 8, ly + 5, 60, ltag, gold);
                int vw = hd_text_width(&FONT_XS, lval);
                fb_draw_hd_text(fb, &FONT_XS, lx + lw - vw - 8, ly + 5, vw + 4, lval, white);
            }
        }
    } else if (sub == SUB_METRONOME) {
        draw_app_chrome(fb, "METRONOME", "A: Start   B: Stop   L/R: BPM   U/D: Time Sig   Y: Tap Tempo   HOME: Exit");
        int beats = MET_SIGS[g_met_sig_idx];
        char bpm_s[48];
        snprintf(bpm_s, sizeof(bpm_s), "%d BPM   |   %d/4", g_met_bpm, beats);
        int bw = hd_text_width(&FONT_LG, bpm_s);
        fb_draw_hd_text(fb, &FONT_LG, (fb->width - bw) / 2, 34, 400, bpm_s, th->accent);

        int cur_beat = -1;
        int64_t total_beats = 0;
        double frac = 0.0;
        if (g_met_running) {
            if (!metronome_sync_sample(&cur_beat, &total_beats, &frac)) {
                double period = 60.0 / (double)g_met_bpm;
                double elapsed = mono_now() - g_met_start_mono;
                if (elapsed < 0.0) elapsed = 0.0;
                total_beats = (int64_t)floor(elapsed / period);
                cur_beat = (int)(total_beats % (int64_t)beats);
                frac = (elapsed - (double)total_beats * period) / period;
            }
            if (cur_beat >= 0) g_met_beat = cur_beat;
        }
        int pulse = (g_met_running && cur_beat >= 0 && frac < 0.22);

        int bx0 = (fb->width - beats * 46) / 2;
        for (int i = 0; i < beats; i++) {
            int active = (g_met_running && i == cur_beat);
            const uint8_t *col = (i == 0) ? th->warn : th->accent;
            if (active && pulse) {
                fb_draw_rrect(fb, bx0 + i * 46 - 3, 89, 42, 26, 0, col);
                fb_draw_rrect(fb, bx0 + i * 46 - 2, 90, 40, 24, 0, col);
            }
            fb_fill_rect_rgb(fb, bx0 + i * 46, 92, 36, 20, active ? col : th->card);
            fb_draw_rrect(fb, bx0 + i * 46, 92, 36, 20, 0, active ? col : th->border);
        }

        int px = fb->width / 2, py = 408;
        double ang = 0.0;
        if (g_met_running && cur_beat >= 0) {
            ang = ((total_beats % 2 == 0) ? -0.65 : 0.65) * cos(frac * 3.14159265);
        }
        int tx = px + (int)(sin(ang) * 220.0);
        int ty = py - (int)(cos(ang) * 220.0);
        fb_draw_line_rgb(fb, px, py, tx, ty, th->accent);
        fb_draw_line_rgb(fb, px + 1, py, tx + 1, ty, th->accent);
        if (pulse) {
            const uint8_t *pcol = (cur_beat == 0) ? th->warn : th->accent;
            fb_fill_circle_f(fb, (float)tx, (float)ty, 19.0f, pcol, 110);
            fb_fill_circle(fb, tx, ty, 14, pcol);
        } else {
            fb_fill_circle(fb, tx, ty, 13, th->accent);
        }
        fb_fill_circle(fb, px, py, 8, th->dim);
        const char *mstat = g_met_running ? "RUNNING" : "READY";
        int msw = hd_text_width(&FONT_XS, mstat);
        fb_draw_hd_text(fb, &FONT_XS, (fb->width - msw) / 2, 438, msw + 8, mstat, g_met_running ? th->accent : th->dim);
    } else if (sub == SUB_PHOTOS) {
        if (g_photo_count > 0) {
            char pt[64];
            snprintf(pt, sizeof(pt), "PHOTOS %d/%d", g_photo_idx + 1, g_photo_count);
            app_set_hint(pt, g_photo_fill
                         ? "L/R: Photo   A: Slideshow   B: Stop   Y: Fit Mode   HOME: Exit"
                         : "L/R: Photo   A: Slideshow   B: Stop   Y: Fill Mode   HOME: Exit");
            photos_ensure_loaded(g_photo_idx);
            fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, th->bg);
            if (g_photo_rgba && g_photo_w > 0 && g_photo_h > 0) {
                float sx = (float)fb->width / (float)g_photo_w;
                float sy = (float)fb->height / (float)g_photo_h;
                float sc = g_photo_fill ? (sx > sy ? sx : sy) : (sx < sy ? sx : sy);
                int dw = (int)((float)g_photo_w * sc);
                int dh = (int)((float)g_photo_h * sc);
                int dx = (fb->width - dw) / 2;
                int dy = (fb->height - dh) / 2;
                fb_blit_rgba_scaled(fb, dx, dy, dw, dh, g_photo_rgba, g_photo_w, g_photo_h, 255);
            }
        } else {
            draw_app_chrome(fb, "PHOTOS", "Y: Rescan Storage   HOME: Exit");
            int cx = 64, cy = 106, cw = fb->width - 128, ch = 268;
            fb_fill_rrect(fb, cx, cy, cw, ch, 12, th->card);
            fb_draw_rrect(fb, cx, cy, cw, ch, 12, th->border);
            fb_blit_alpha(fb, fb->width / 2 - APP_ICON_SZ / 2, cy + 24, APP_ICON_SZ, APP_ICON_SZ, ICON_METRO_PHOTOS, th->accent);
            const char *ttl = "No Photos Found";
            int tw = hd_text_width(&FONT_MD, ttl);
            fb_draw_hd_text(fb, &FONT_MD, (fb->width - tw) / 2, cy + 74, cw - 32, ttl, th->text);
            fb_draw_hd_wrapped(fb, &FONT_SM, cx + 28, cy + 110, cw - 56, cy + ch - 14,
                               "Drag and drop JPG or PNG photos into Photos/ on your microSD card, then press Y to rescan.\n\nPush over USB:\n./scripts/push_sd.sh pic.jpg Photos/pic.jpg",
                               th->dim, 0);
        }
    } else if (sub == SUB_ARTWALL) {
        draw_art_wall(fb);
    } else if (sub == SUB_TERMINAL) {
        term_init();
        app_set_hint("TERMINAL", g_term_menu
                     ? "U/D: Select Command   A: Run   B/Y: Close Menu   HOME: Exit"
                     : "A: Type Command   START: Run   Y: Quick Commands   B: Stop (^C)   X: Clear   L1/R1: History   U/D: Scroll   HOME: Exit");
        const uint8_t t_bg[3] = { 9, 13, 18 };
        const uint8_t t_bar[3] = { 16, 22, 30 };
        const uint8_t t_bd[3] = { 36, 48, 62 };
        const uint8_t t_green[3] = { 52, 211, 122 };
        const uint8_t t_cyan[3] = { 56, 189, 248 };
        const uint8_t t_amber[3] = { 245, 158, 11 };
        const uint8_t t_coral[3] = { 248, 113, 113 };
        const uint8_t t_fg[3] = { 226, 232, 240 };
        const uint8_t t_dim[3] = { 114, 132, 152 };

        fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, t_bg);

        fb_fill_rect_rgb(fb, 0, 0, fb->width, 32, t_bar);
        fb_fill_rect_rgb(fb, 0, 32, fb->width, 1, t_bd);
        const uint8_t *dot_c = (g_term_pid > 0) ? t_amber : (g_term_last_rc != 0 ? t_coral : t_green);
        fb_fill_circle_f(fb, 16.0f, 16.0f, 4.5f, dot_c, 255);
        char cwd_hdr[300];
        snprintf(cwd_hdr, sizeof(cwd_hdr), "root@rp2:%s", g_term_cwd);
        fb_draw_hd_text(fb, &FONT_XS, 28, hd_center_y(&FONT_XS, 0, 32), 450, cwd_hdr, t_cyan);

        char st_tag[48];
        if (g_term_pid > 0) snprintf(st_tag, sizeof(st_tag), "PID %d", (int)g_term_pid);
        else if (g_term_scroll > 0) snprintf(st_tag, sizeof(st_tag), "SCROLL +%d", g_term_scroll);
        else if (g_term_last_rc != 0) snprintf(st_tag, sizeof(st_tag), "EXIT %d", g_term_last_rc);
        else snprintf(st_tag, sizeof(st_tag), "/bin/sh");
        int stw = hd_text_width(&FONT_XS, st_tag);
        fb_draw_hd_text(fb, &FONT_XS, fb->width - stw - 14, hd_center_y(&FONT_XS, 0, 32), stw + 6, st_tag,
                        (g_term_pid > 0) ? t_amber : (g_term_last_rc != 0 ? t_coral : t_dim));

        int out_y = 38;
        int out_h = 396;
        int vis_rows = out_h / FONT_SM.line_h;
        int total_rows = term_count_rows();
        int max_scroll = (total_rows > vis_rows) ? (total_rows - vis_rows) : 0;
        if (g_term_scroll > max_scroll) g_term_scroll = max_scroll;
        if (g_term_scroll < 0) g_term_scroll = 0;
        int start_row = (total_rows > vis_rows) ? (total_rows - vis_rows - g_term_scroll) : 0;

        int row = 0;
        const char *p = g_term_buf;
        while (*p && row < start_row + vis_rows) {
            const char *nl = strchr(p, '\n');
            size_t llen = nl ? (size_t)(nl - p) : strlen(p);
            const uint8_t *lcol = t_fg;
            if (llen >= 2 && p[0] == '#' && p[1] == ' ') lcol = t_green;
            else if (strncmp(p, "PocketOS ", 9) == 0) lcol = t_cyan;
            else if (strncmp(p, "[exit ", 6) == 0 || strncmp(p, "[error:", 7) == 0 ||
                     strncmp(p, "^C", 2) == 0 || strncmp(p, "sh:", 3) == 0) lcol = t_coral;
            else if (strncmp(p, "Press A ", 8) == 0) lcol = t_dim;

            if (llen == 0) {
                row++;
            } else {
                size_t off = 0;
                while (off < llen) {
                    size_t chunk = llen - off;
                    if (chunk > TERM_COLS) chunk = TERM_COLS;
                    if (row >= start_row && row < start_row + vis_rows) {
                        char slice[TERM_COLS + 1];
                        memcpy(slice, p + off, chunk);
                        slice[chunk] = '\0';
                        fb_draw_hd_text(fb, &FONT_SM, 12, out_y + (row - start_row) * FONT_SM.line_h,
                                        fb->width - 26, slice, lcol);
                    }
                    row++;
                    off += chunk;
                    if (row >= start_row + vis_rows) break;
                }
            }
            if (!nl) break;
            p = nl + 1;
        }

        if (total_rows > vis_rows) {
            int track_y = out_y + 2;
            int track_h = out_h - 4;
            int thumb_h = (track_h * vis_rows) / total_rows;
            if (thumb_h < 20) thumb_h = 20;
            int thumb_y = track_y + ((track_h - thumb_h) * start_row) / max_scroll;
            fb_fill_rect_rgb(fb, fb->width - 6, track_y, 3, track_h, t_bar);
            fb_fill_rect_rgb(fb, fb->width - 6, thumb_y, 3, thumb_h, t_green);
        }

        int py = 438;
        fb_fill_rect_rgb(fb, 0, py, fb->width, 42, t_bar);
        fb_fill_rect_rgb(fb, 0, py, fb->width, 1, (g_term_pid > 0) ? t_amber : t_green);
        if (g_term_pid > 0) {
            char rmsg[64];
            snprintf(rmsg, sizeof(rmsg), "Running command (PID %d)...", (int)g_term_pid);
            fb_draw_hd_text(fb, &FONT_SM, 14, hd_center_y(&FONT_SM, py, 42), fb->width - 28, rmsg, t_amber);
        } else {
            fb_draw_hd_text(fb, &FONT_MD, 14, hd_center_y(&FONT_MD, py, 42), 20, "#", t_green);
            char pline[144];
            snprintf(pline, sizeof(pline), "%s_", g_term_cmd);
            fb_draw_hd_text(fb, &FONT_SM, 32, hd_center_y(&FONT_SM, py, 42), fb->width - 44, pline,
                            g_term_cmd[0] ? t_fg : t_dim);
        }

        if (g_term_menu) {
            fb_fill_rect_alpha(fb, 0, 0, fb->width, fb->height, t_bg, 168);
            int mx = 44, my = 32, mw = fb->width - 88, mh = 416;
            fb_fill_rrect(fb, mx, my, mw, mh, 12, t_bar);
            fb_draw_rrect(fb, mx, my, mw, mh, 12, t_green);
            fb_draw_hd_text(fb, &FONT_MD, mx + 18, my + 12, 260, "QUICK COMMANDS", t_green);
            char cnt_s[24];
            snprintf(cnt_s, sizeof(cnt_s), "%02d / %02d", g_term_menu_sel + 1, TERM_PRESET_CNT);
            int cw = hd_text_width(&FONT_XS, cnt_s);
            fb_draw_hd_text(fb, &FONT_XS, mx + mw - cw - 18, my + 17, cw + 6, cnt_s, t_dim);
            fb_fill_rect_rgb(fb, mx + 14, my + 42, mw - 28, 1, t_bd);

            int vis = 8;
            int start = (g_term_menu_sel >= vis) ? (g_term_menu_sel - vis + 1) : 0;
            for (int i = 0; i < vis && (start + i) < TERM_PRESET_CNT; i++) {
                int idx = start + i;
                int ry = my + 52 + i * 44;
                int sel = (idx == g_term_menu_sel);
                const uint8_t sel_bg[3] = { 22, 46, 36 };
                fb_fill_rrect(fb, mx + 14, ry, mw - 28, 38, 7, sel ? sel_bg : t_bg);
                fb_draw_rrect(fb, mx + 14, ry, mw - 28, 38, 7, sel ? t_green : t_bd);
                fb_draw_hd_text(fb, &FONT_SM, mx + 24, ry + 3, mw - 50, TERM_PRESETS[idx].label, sel ? t_green : t_fg);
                fb_draw_hd_text(fb, &FONT_XS, mx + 24, ry + 21, mw - 50, TERM_PRESETS[idx].cmd, t_dim);
            }
        }
    } else if (sub == SUB_RADIO) {
        draw_radio_subview(fb);
    }
}

#endif
