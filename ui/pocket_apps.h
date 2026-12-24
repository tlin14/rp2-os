#ifndef POCKET_APPS_H
#define POCKET_APPS_H

static void fb_blit_rgba_scaled(Framebuffer *fb, int dx, int dy, int dw, int dh,
                                const uint8_t *src, int sw, int sh, uint8_t alpha_mul) {
    if (fb->headless || !fb->mem || !src || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    for (int y = 0; y < dh; y++) {
        int ty = dy + y;
        if (ty < 0 || ty >= fb->height) continue;
        int sy = (y * sh) / dh;
        const uint8_t *srow = src + (size_t)sy * (size_t)sw * 4;
        for (int x = 0; x < dw; x++) {
            int tx = dx + x;
            if (tx < 0 || tx >= fb->width) continue;
            int sx = (x * sw) / dw;
            const uint8_t *px = srow + (size_t)sx * 4;
            uint8_t a = (uint8_t)(((uint32_t)px[3] * (uint32_t)alpha_mul) / 255u);
            fb_blend_pixel(fb, tx, ty, px[0], px[1], px[2], a);
        }
    }
}

static void fb_fill_rect_alpha(Framebuffer *fb, int x, int y, int w, int h, const uint8_t rgb[3], uint8_t a) {
    if (fb->headless || !fb->mem || a == 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > fb->width) w = fb->width - x;
    if (y + h > fb->height) h = fb->height - y;
    if (w <= 0 || h <= 0) return;
    for (int r = 0; r < h; r++) {
        for (int c = 0; c < w; c++) {
            fb_blend_pixel(fb, x + c, y + r, rgb[0], rgb[1], rgb[2], a);
        }
    }
}

static void fb_draw_line_rgb(Framebuffer *fb, int x0, int y0, int x1, int y1, const uint8_t rgb[3]) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (1) {
        fb_blend_pixel(fb, x0, y0, rgb[0], rgb[1], rgb[2], 255);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static int run_curl_capture(const char *cmd, char *out, size_t out_sz) {
    out[0] = '\0';
    FILE *fp = popen(cmd, "r");
    if (!fp) return -1;
    size_t pos = 0;
    while (pos + 1 < out_sz) {
        size_t n = fread(out + pos, 1, out_sz - 1 - pos, fp);
        if (n == 0) break;
        pos += n;
    }
    out[pos] = '\0';
    return pclose(fp);
}

static int extract_json_str(const char *json, const char *key, char *out, size_t out_sz) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == ':' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return 0;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < out_sz) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'n') out[i++] = '\n';
            else if (*p == 't') out[i++] = ' ';
            else out[i++] = *p;
            p++;
        } else {
            out[i++] = *p++;
        }
    }
    out[i] = '\0';
    return i > 0;
}

static char g_cgpt_key[160] = "";
static char g_cgpt_prompt[256] = "Summarize 3 breakthroughs in ARM handheld Linux.";
static char g_cgpt_reply[4096] = "ChatGPT Native Client ready.\n\nPlace your OpenAI API key in /mnt/sd/rp2os/openai.key (or press Y to enter key via OSK).\n\nPress X to ask any question over Wi-Fi.";
static int g_cgpt_scroll = 0;
static char g_cgpt_status[64] = "READY";

static void cgpt_load_key(void) {
    const char *paths[2] = { "/mnt/sd/rp2os/openai.key", "/mnt/internal/openai.key" };
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(paths[i], "r");
        if (f) {
            if (fgets(g_cgpt_key, (int)sizeof(g_cgpt_key), f)) {
                size_t l = strlen(g_cgpt_key);
                while (l > 0 && (g_cgpt_key[l - 1] == '\n' || g_cgpt_key[l - 1] == '\r' || g_cgpt_key[l - 1] == ' ')) {
                    g_cgpt_key[--l] = '\0';
                }
            }
            fclose(f);
            if (g_cgpt_key[0]) return;
        }
    }
}

static void cgpt_save_key(const char *k) {
    snprintf(g_cgpt_key, sizeof(g_cgpt_key), "%s", k);
    FILE *f = fopen("/mnt/internal/openai.key", "w");
    if (f) { fprintf(f, "%s\n", g_cgpt_key); fclose(f); }
}

static void cgpt_send_prompt(const char *prompt) {
    snprintf(g_cgpt_prompt, sizeof(g_cgpt_prompt), "%s", prompt);
    g_cgpt_scroll = 0;
    if (!g_cgpt_key[0]) cgpt_load_key();
    if (!g_cgpt_key[0]) {
        snprintf(g_cgpt_status, sizeof(g_cgpt_status), "NO API KEY");
        snprintf(g_cgpt_reply, sizeof(g_cgpt_reply),
                 "> %s\n\nNo OpenAI API key found.\n\nAdd your key to /mnt/sd/rp2os/openai.key via:\n./scripts/push_sd.sh openai.key rp2os/openai.key\n\nOr press Y to type your key with the OSK.",
                 prompt);
        return;
    }
    FILE *pf = fopen("/tmp/cgpt_req.json", "w");
    if (!pf) return;
    fprintf(pf, "{\"model\":\"gpt-4o-mini\",\"max_tokens\":220,\"messages\":[{\"role\":\"system\",\"content\":\"Be concise for a 640x480 handheld screen.\"},{\"role\":\"user\",\"content\":\"");
    for (const char *p = prompt; *p; p++) {
        if (*p == '"' || *p == '\\') fputc('\\', pf);
        if (*p == '\n' || *p == '\r') fputc(' ', pf);
        else fputc(*p, pf);
    }
    fprintf(pf, "\"}]}");
    fclose(pf);

    snprintf(g_cgpt_status, sizeof(g_cgpt_status), "QUERYING...");
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "curl -s -m 15 https://api.openai.com/v1/chat/completions "
             "-H 'Content-Type: application/json' "
             "-H 'Authorization: Bearer %s' "
             "-d @/tmp/cgpt_req.json 2>/dev/null",
             g_cgpt_key);
    static char resp[16384];
    run_curl_capture(cmd, resp, sizeof(resp));
    char content[3500];
    if (extract_json_str(resp, "content", content, sizeof(content))) {
        snprintf(g_cgpt_status, sizeof(g_cgpt_status), "ONLINE | GPT-4O-MINI");
        snprintf(g_cgpt_reply, sizeof(g_cgpt_reply), "> %s\n\n%s", prompt, content);
    } else if (extract_json_str(resp, "message", content, sizeof(content))) {
        snprintf(g_cgpt_status, sizeof(g_cgpt_status), "API ERROR");
        snprintf(g_cgpt_reply, sizeof(g_cgpt_reply), "> %s\n\nOpenAI API Error:\n%s", prompt, content);
    } else {
        snprintf(g_cgpt_status, sizeof(g_cgpt_status), "OFFLINE");
        snprintf(g_cgpt_reply, sizeof(g_cgpt_reply), "> %s\n\nCould not reach api.openai.com. Check Wi-Fi in System -> Wi-Fi Network.", prompt);
    }
}

#define MAX_MEDIA 32
typedef struct {
    char name[96];
    char path[256];
    int is_video;
    long size_kb;
} MediaItem;

static MediaItem g_media[MAX_MEDIA];
static int g_media_count = 0;
static int g_media_cursor = 0;
static int g_media_scanned = 0;

static int has_ext_ci(const char *name, const char *ext) {
    size_t nl = strlen(name), el = strlen(ext);
    if (nl < el) return 0;
    return strcasecmp(name + nl - el, ext) == 0;
}

static void media_scan_dir(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && g_media_count < MAX_MEDIA) {
        if (de->d_name[0] == '.') continue;
        int is_v = has_ext_ci(de->d_name, ".mp4") || has_ext_ci(de->d_name, ".mkv") || has_ext_ci(de->d_name, ".avi");
        int is_a = has_ext_ci(de->d_name, ".mp3") || has_ext_ci(de->d_name, ".wav") || has_ext_ci(de->d_name, ".ogg") || has_ext_ci(de->d_name, ".flac");
        if (!is_v && !is_a) continue;
        MediaItem *m = &g_media[g_media_count];
        snprintf(m->name, sizeof(m->name), "%s", de->d_name);
        snprintf(m->path, sizeof(m->path), "%s/%s", dir, de->d_name);
        m->is_video = is_v;
        struct stat st;
        m->size_kb = (stat(m->path, &st) == 0) ? (long)(st.st_size / 1024) : 0;
        g_media_count++;
    }
    closedir(d);
}

static void media_scan_all(void) {
    g_media_count = 0;
    media_scan_dir("/mnt/sd/media");
    media_scan_dir("/mnt/sd/Movies");
    media_scan_dir("/mnt/sd/Music");
    media_scan_dir("/mnt/sd");
    media_scan_dir("/mnt/internal/media");
    if (g_media_cursor >= g_media_count) g_media_cursor = 0;
    g_media_scanned = 1;
}

static void media_play_item(Framebuffer *fb, const MediaItem *m, int in_fds[MAX_EVENTS], int in_cnt) {
    const Theme *th = &THEMES[g_theme_idx];
    if (access("/usr/bin/ffmpeg", X_OK) != 0) return;

    if (!m->is_video) {
        pid_t apid = fork();
        if (apid == 0) {
            setpgid(0, 0);
            int dn = open("/dev/null", O_WRONLY);
            if (dn >= 0) { dup2(dn, STDOUT_FILENO); dup2(dn, STDERR_FILENO); close(dn); }
            char cmd[512];
            snprintf(cmd, sizeof(cmd),
                     "/usr/bin/ffmpeg -v quiet -i \"%s\" -f s16le -ac 2 -ar 48000 - | /usr/bin/rp2-pcm-play 48000",
                     m->path);
            execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
            _exit(127);
        }
        if (apid < 0) return;
        int tick = 0;
        struct timeval t0, t1;
        gettimeofday(&t0, NULL);
        while (1) {
            if (waitpid(apid, NULL, WNOHANG) == apid) break;
            UiButton b = poll_button_nowait(in_fds, in_cnt);
            if (b == UI_B || b == UI_HOME) {
                kill(-apid, SIGTERM); usleep(40000); kill(-apid, SIGKILL); waitpid(apid, NULL, 0);
                break;
            }
            if (b == UI_VOL_UP) set_system_vol(g_audio_vol + 1);
            if (b == UI_VOL_DOWN) set_system_vol(g_audio_vol - 1);
            gettimeofday(&t1, NULL);
            int sec = (int)(t1.tv_sec - t0.tv_sec);
            fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, th->bg);
            fb_draw_hd_text(fb, &FONT_XS, 24, 22, 300, "MEDIA PLAYER | AUDIO", th->accent);
            fb_draw_hd_text(fb, &FONT_LG, 24, 62, fb->width - 48, m->name, th->text);
            char el[64];
            snprintf(el, sizeof(el), "ELAPSED %02d:%02d   |   VOL %d%%", sec / 60, sec % 60, (g_audio_vol * 100) / 15);
            fb_draw_hd_text(fb, &FONT_SM, 24, 102, 420, el, th->dim);
            for (int i = 0; i < 28; i++) {
                float ph = (float)tick * 0.16f + (float)i * 0.45f;
                int bh = 22 + (int)((sinf(ph) * 0.5f + 0.5f) * 130.0f);
                fb_fill_rect_rgb(fb, 28 + i * 21, 340 - bh, 14, bh, th->accent);
            }
            fb_draw_hd_text(fb, &FONT_XS, 24, 444, 500, "VOL+/-: Volume   |   B / HOME: Stop", th->dim);
            fb_present(fb);
            tick++;
            usleep(40000);
        }
        return;
    }

    int pfd[2];
    if (pipe(pfd) != 0) return;
    pid_t vpid = fork();
    if (vpid == 0) {
        setpgid(0, 0);
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, STDERR_FILENO); close(dn); }
        execl("/usr/bin/ffmpeg", "ffmpeg", "-v", "quiet", "-re", "-i", m->path,
              "-vf", "scale=640:480:force_original_aspect_ratio=decrease,pad=640:480:(ow-iw)/2:(oh-ih)/2",
              "-pix_fmt", "rgba", "-f", "rawvideo", "-", (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    if (vpid < 0) { close(pfd[0]); return; }
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    const size_t fbytes = (size_t)fb->width * (size_t)fb->height * 4;
    uint8_t *buf = malloc(fbytes);
    if (buf) {
        size_t got = 0;
        while (1) {
            UiButton b = poll_button_nowait(in_fds, in_cnt);
            if (b == UI_B || b == UI_HOME) break;
            ssize_t n = read(pfd[0], buf + got, fbytes - got);
            if (n > 0) {
                got += (size_t)n;
                if (got >= fbytes) {
                    got = 0;
                    fb_blit_rgba(fb, 0, 0, fb->width, fb->height, buf);
                    fb_present(fb);
                }
            } else if (n == 0) {
                break;
            } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
                break;
            } else {
                usleep(5000);
            }
        }
        free(buf);
    }
    kill(-vpid, SIGTERM); usleep(40000); kill(-vpid, SIGKILL);
    waitpid(vpid, NULL, 0);
    close(pfd[0]);
}

typedef struct {
    char from[48];
    char subject[96];
    char date[24];
    char body[512];
} MailMsg;

static MailMsg g_mail[8] = {
    { "system@pocketos", "Welcome to Native Mail", "Today", "Distraction-free IMAP mail reader for 640x480.\n\nTo connect your real inbox, create /mnt/sd/rp2os/mail.conf with 3 lines:\nimaps://imap.gmail.com:993/INBOX\nyour@email.com\nyour-app-password\n\nThen press Y to sync over Wi-Fi." },
    { "build@rp2", "PocketOS ARMv7 Ready", "19:45", "Kernel 3.18.19 booted cleanly with zero Android runtime.\nWi-Fi, Bluetooth, Native Games, Local LLM, and 13 Apps are active." },
    { "notes@local", "Handheld Quick Shortcuts", "Yesterday", "L1/R1: Switch Layer 1 Module\nSELECT: Universal Search anywhere\nY in AI Agents: Switch local LLM\nY in Games: Flip Start/Gameplay art" }
};
static int g_mail_count = 3;
static int g_mail_cursor = 0;
static char g_mail_status[64] = "LOCAL DEMO (Y: SYNC IMAP)";

static void mail_sync_imap(void) {
    const char *paths[2] = { "/mnt/sd/rp2os/mail.conf", "/mnt/internal/mail.conf" };
    char url[128] = "", user[128] = "", pass[128] = "";
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(paths[i], "r");
        if (f) {
            if (fgets(url, (int)sizeof(url), f) && fgets(user, (int)sizeof(user), f) && fgets(pass, (int)sizeof(pass), f)) {
                url[strcspn(url, "\r\n")] = '\0';
                user[strcspn(user, "\r\n")] = '\0';
                pass[strcspn(pass, "\r\n")] = '\0';
            }
            fclose(f);
            if (url[0] && user[0]) break;
        }
    }
    if (!url[0] || !user[0]) {
        snprintf(g_mail_status, sizeof(g_mail_status), "ADD mail.conf ON SD");
        return;
    }
    snprintf(g_mail_status, sizeof(g_mail_status), "SYNCING IMAP...");
    char cmd[512], out[4096];
    snprintf(cmd, sizeof(cmd), "curl -s -m 10 --url \"%s\" --user \"%s:%s\" -X \"EXAMINE INBOX\" 2>/dev/null", url, user, pass);
    run_curl_capture(cmd, out, sizeof(out));
    if (strstr(out, "EXISTS")) {
        snprintf(g_mail_status, sizeof(g_mail_status), "IMAP CONNECTED");
        snprintf(g_mail[0].from, sizeof(g_mail[0].from), "%s", user);
        snprintf(g_mail[0].subject, sizeof(g_mail[0].subject), "IMAP Inbox Synced");
        snprintf(g_mail[0].date, sizeof(g_mail[0].date), "Live");
        snprintf(g_mail[0].body, sizeof(g_mail[0].body), "Connected to %s.\n\nServer response:\n%.360s", url, out);
    } else {
        snprintf(g_mail_status, sizeof(g_mail_status), "IMAP FAILED");
    }
}

typedef struct {
    const char *title;
    const char *ref;
    const char *text;
} BibleChap;

static const BibleChap BIBLE_CHAPS[7] = {
    { "Genesis 1", "Creation",
      "1 In the beginning God created the heaven and the earth.\n\n"
      "2 And the earth was without form, and void; and darkness was upon the face of the deep. And the Spirit of God moved upon the face of the waters.\n\n"
      "3 And God said, Let there be light: and there was light.\n\n"
      "4 And God saw the light, that it was good: and God divided the light from the darkness.\n\n"
      "5 And God called the light Day, and the darkness he called Night. And the evening and the morning were the first day." },
    { "Psalm 23", "The Good Shepherd",
      "1 The LORD is my shepherd; I shall not want.\n\n"
      "2 He maketh me to lie down in green pastures: he leadeth me beside the still waters.\n\n"
      "3 He restoreth my soul: he leadeth me in the paths of righteousness for his name's sake.\n\n"
      "4 Yea, though I walk through the valley of the shadow of death, I will fear no evil: for thou art with me; thy rod and thy staff they comfort me.\n\n"
      "5 Thou preparest a table before me in the presence of mine enemies: thou anointest my head with oil; my cup runneth over.\n\n"
      "6 Surely goodness and mercy shall follow me all the days of my life: and I will dwell in the house of the LORD for ever." },
    { "Proverbs 3", "Trust & Wisdom",
      "5 Trust in the LORD with all thine heart; and lean not unto thine own understanding.\n\n"
      "6 In all thy ways acknowledge him, and he shall direct thy paths.\n\n"
      "7 Be not wise in thine own eyes: fear the LORD, and depart from evil.\n\n"
      "13 Happy is the man that findeth wisdom, and the man that getteth understanding.\n\n"
      "17 Her ways are ways of pleasantness, and all her paths are peace." },
    { "Matthew 5", "The Beatitudes",
      "3 Blessed are the poor in spirit: for theirs is the kingdom of heaven.\n\n"
      "4 Blessed are they that mourn: for they shall be comforted.\n\n"
      "5 Blessed are the meek: for they shall inherit the earth.\n\n"
      "6 Blessed are they which do hunger and thirst after righteousness: for they shall be filled.\n\n"
      "7 Blessed are the merciful: for they shall obtain mercy.\n\n"
      "8 Blessed are the pure in heart: for they shall see God.\n\n"
      "9 Blessed are the peacemakers: for they shall be called the children of God." },
    { "John 1", "The Word",
      "1 In the beginning was the Word, and the Word was with God, and the Word was God.\n\n"
      "2 The same was in the beginning with God.\n\n"
      "3 All things were made by him; and without him was not any thing made that was made.\n\n"
      "4 In him was life; and the life was the light of men.\n\n"
      "5 And the light shineth in darkness; and the darkness comprehended it not." },
    { "Romans 8", "More Than Conquerors",
      "28 And we know that all things work together for good to them that love God, to them who are the called according to his purpose.\n\n"
      "31 What shall we then say to these things? If God be for us, who can be against us?\n\n"
      "38 For I am persuaded, that neither death, nor life, nor angels, nor principalities, nor powers, nor things present, nor things to come,\n\n"
      "39 Nor height, nor depth, nor any other creature, shall be able to separate us from the love of God." },
    { "1 Corinthians 13", "The Way of Love",
      "4 Charity suffereth long, and is kind; charity envieth not; charity vaunteth not itself, is not puffed up,\n\n"
      "5 Doth not behave itself unseemly, seeketh not her own, is not easily provoked, thinketh no evil;\n\n"
      "7 Beareth all things, believeth all things, hopeth all things, endureth all things.\n\n"
      "13 And now abideth faith, hope, charity, these three; but the greatest of these is charity." }
};
static int g_bible_idx = 0;
static int g_bible_scroll = 0;
static int g_bible_bookmark = 1;

static char g_wx_city[64] = "";
static char g_wx_loc[64] = "San Francisco";
static char g_wx_temp[24] = "61 F";
static char g_wx_feels[24] = "59 F";
static char g_wx_cond[64] = "Partly Cloudy";
static char g_wx_hum[24] = "64%";
static char g_wx_wind[32] = "11 mph W";
static char g_wx_status[64] = "Press Y to fetch live weather";
static int g_wx_loaded = 0;

static void weather_fetch(void) {
    snprintf(g_wx_status, sizeof(g_wx_status), "FETCHING LIVE WEATHER...");
    char cmd[256], out[256];
    if (g_wx_city[0]) {
        snprintf(cmd, sizeof(cmd), "curl -s -m 8 \"https://wttr.in/%s?format=%%l|%%t|%%f|%%C|%%h|%%w\" 2>/dev/null", g_wx_city);
    } else {
        snprintf(cmd, sizeof(cmd), "curl -s -m 8 \"https://wttr.in/?format=%%l|%%t|%%f|%%C|%%h|%%w\" 2>/dev/null");
    }
    run_curl_capture(cmd, out, sizeof(out));
    out[strcspn(out, "\r\n")] = '\0';
    if (strchr(out, '|')) {
        char *parts[6] = { NULL, NULL, NULL, NULL, NULL, NULL };
        int pi = 0;
        char *p = out;
        parts[pi++] = p;
        while (*p && pi < 6) {
            if (*p == '|') { *p = '\0'; parts[pi++] = p + 1; }
            p++;
        }
        if (parts[0] && parts[0][0]) snprintf(g_wx_loc, sizeof(g_wx_loc), "%s", parts[0]);
        if (parts[1] && parts[1][0]) snprintf(g_wx_temp, sizeof(g_wx_temp), "%s", parts[1]);
        if (parts[2] && parts[2][0]) snprintf(g_wx_feels, sizeof(g_wx_feels), "%s", parts[2]);
        if (parts[3] && parts[3][0]) snprintf(g_wx_cond, sizeof(g_wx_cond), "%s", parts[3]);
        if (parts[4] && parts[4][0]) snprintf(g_wx_hum, sizeof(g_wx_hum), "%s", parts[4]);
        if (parts[5] && parts[5][0]) snprintf(g_wx_wind, sizeof(g_wx_wind), "%s", parts[5]);
        snprintf(g_wx_status, sizeof(g_wx_status), "LIVE | WTTR.IN");
        g_wx_loaded = 1;
    } else {
        snprintf(g_wx_status, sizeof(g_wx_status), "OFFLINE | CACHED SAMPLE");
    }
}

static int g_sw_running = 0;
static double g_sw_accum = 0.0;
static struct timeval g_sw_start;
static double g_sw_laps[4] = { 0, 0, 0, 0 };
static int g_sw_lap_cnt = 0;

static double clock_sw_elapsed(void) {
    if (!g_sw_running) return g_sw_accum;
    struct timeval now;
    gettimeofday(&now, NULL);
    return g_sw_accum + (double)(now.tv_sec - g_sw_start.tv_sec) + (double)(now.tv_usec - g_sw_start.tv_usec) * 1e-6;
}

static int g_met_bpm = 120;
static int g_met_sig_idx = 2;
static const int MET_SIGS[4] = { 2, 3, 4, 6 };
static int g_met_running = 0;
static int g_met_beat = 0;
static struct timeval g_met_last;
static struct timeval g_met_tap_last = { 0, 0 };

#define MAX_PHOTOS 24
static char g_photo_paths[MAX_PHOTOS][256];
static char g_photo_names[MAX_PHOTOS][96];
static int g_photo_count = 0;
static int g_photo_idx = 0;
static int g_photo_slide = 0;
static int g_photo_fill = 1;
static struct timeval g_photo_tick;
static uint8_t *g_photo_rgba = NULL;
static int g_photo_w = 0, g_photo_h = 0;
static int g_photo_loaded_idx = -1;

static void photos_scan_dir(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && g_photo_count < MAX_PHOTOS) {
        if (de->d_name[0] == '.') continue;
        if (has_ext_ci(de->d_name, ".jpg") || has_ext_ci(de->d_name, ".jpeg") || has_ext_ci(de->d_name, ".png")) {
            snprintf(g_photo_names[g_photo_count], sizeof(g_photo_names[0]), "%s", de->d_name);
            snprintf(g_photo_paths[g_photo_count], sizeof(g_photo_paths[0]), "%s/%s", dir, de->d_name);
            g_photo_count++;
        }
    }
    closedir(d);
}

static void photos_scan_all(void) {
    g_photo_count = 0;
    photos_scan_dir("/mnt/sd/Photos");
    photos_scan_dir("/mnt/sd/Wallpapers");
    photos_scan_dir("/mnt/sd/DCIM");
    photos_scan_dir("/mnt/sd");
    photos_scan_dir("/mnt/internal/photos");
    g_photo_idx = 0;
    g_photo_loaded_idx = -1;
    gettimeofday(&g_photo_tick, NULL);
}

static void photos_ensure_loaded(int idx) {
    if (idx == g_photo_loaded_idx || g_photo_count == 0) return;
    if (g_photo_rgba) { stbi_image_free(g_photo_rgba); g_photo_rgba = NULL; }
    int comp = 0;
    g_photo_rgba = stbi_load(g_photo_paths[idx], &g_photo_w, &g_photo_h, &comp, 4);
    g_photo_loaded_idx = idx;
}

static int g_art_mode = 0;
static int g_art_clock = 1;
static int g_art_frame = 0;
static int g_matrix_y[40];
static int g_art_init = 0;

static void draw_art_wall(Framebuffer *fb) {
    const Theme *th = &THEMES[g_theme_idx];
    if (!g_art_init) {
        for (int i = 0; i < 40; i++) g_matrix_y[i] = (i * 37) % 480;
        g_art_init = 1;
    }
    g_art_frame++;
    float t = (float)g_art_frame * 0.055f;

    if (g_art_mode == 0) {
        for (int y = 0; y < fb->height; y += 4) {
            for (int x = 0; x < fb->width; x += 4) {
                float fx = (float)x * 0.014f;
                float fy = (float)y * 0.014f;
                float v = sinf(fx + t) + sinf(fy - t * 0.7f) + sinf((fx + fy) * 0.7f + t * 0.5f);
                uint8_t col[3];
                hsv_to_rgb_u8((v + 3.0f) * 60.0f + t * 18.0f, col);
                fb_fill_rect_rgb(fb, x, y, 4, 4, col);
            }
        }
    } else if (g_art_mode == 1) {
        const uint8_t blk[3] = { 4, 6, 5 };
        fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, blk);
        for (int i = 0; i < 90; i++) {
            float z = fmodf((float)(i * 19) - t * 26.0f, 100.0f);
            if (z < 1.0f) z += 100.0f;
            float angle = (float)i * 2.39996f;
            float rad = (float)(20 + (i * 7) % 140) * (100.0f / z);
            int sx = fb->width / 2 + (int)(cosf(angle) * rad);
            int sy = fb->height / 2 + (int)(sinf(angle) * rad);
            int sz = (z < 28.0f) ? 4 : (z < 60.0f) ? 2 : 1;
            uint8_t lum = (uint8_t)(255.0f * (1.0f - z / 105.0f));
            uint8_t sc[3] = { (uint8_t)(lum / 2), lum, (uint8_t)(lum * 3 / 4) };
            fb_fill_rect_rgb(fb, sx, sy, sz, sz, sc);
        }
    } else if (g_art_mode == 2) {
        const uint8_t blk[3] = { 4, 7, 5 };
        fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, blk);
        for (int i = 0; i < 40; i++) {
            g_matrix_y[i] = (g_matrix_y[i] + 5 + (i % 4) * 2) % (fb->height + 140);
            int head = g_matrix_y[i];
            for (int k = 0; k < 14; k++) {
                int y = head - k * 14;
                if (y < 0 || y >= fb->height) continue;
                char ch[2] = { (char)('!' + ((i * 13 + k * 7 + g_art_frame / 3) % 60)), '\0' };
                uint8_t g = (k == 0) ? 255 : (uint8_t)(235 - k * 16);
                uint8_t col[3] = { (k == 0) ? 210 : 0, g, (k == 0) ? 225 : (uint8_t)(g / 3) };
                fb_draw_hd_text(fb, &FONT_SM, i * 16 + 2, y, 16, ch, col);
            }
        }
    } else {
        const uint8_t blk[3] = { 5, 8, 6 };
        fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, blk);
        int px = 0, py = 0;
        for (int i = 0; i < 240; i++) {
            float a = (float)i * 0.045f + t * 0.4f;
            int x = fb->width / 2 + (int)(sinf(3.0f * a + t) * 240.0f);
            int y = fb->height / 2 + (int)(sinf(4.0f * a) * 185.0f);
            uint8_t col[3];
            hsv_to_rgb_u8((float)i * 1.5f + t * 40.0f, col);
            if (i > 0) fb_draw_line_rgb(fb, px, py, x, y, col);
            px = x; py = y;
        }
    }

    const char *mnames[4] = { "01 PLASMA WAVES", "02 STARFIELD WARP", "03 MATRIX RAIN", "04 LISSAJOUS" };
    if (g_art_clock) {
        time_t now = time(NULL);
        struct tm *tm = localtime(&now);
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", tm ? tm->tm_hour : 12, tm ? tm->tm_min : 0);
        const uint8_t dark[3] = { 6, 9, 7 };
        fb_fill_rect_alpha(fb, fb->width - 136, 14, 122, 46, dark, 185);
        fb_draw_rrect(fb, fb->width - 136, 14, 122, 46, 0, th->accent);
        fb_draw_hd_text(fb, &FONT_LG, fb->width - 118, 22, 100, tbuf, th->accent);
    }
    const uint8_t dark[3] = { 6, 9, 7 };
    fb_fill_rect_alpha(fb, 0, fb->height - 30, fb->width, 30, dark, 185);
    fb_draw_hd_text(fb, &FONT_XS, 12, fb->height - 21, 240, mnames[g_art_mode], th->accent);
    fb_draw_hd_text(fb, &FONT_XS, 250, fb->height - 21, 380, "L/R: Art Mode   Y: Clock   B/HOME: Exit", th->text);
}

#endif
