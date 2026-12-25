#ifndef POCKET_RADIO_H
#define POCKET_RADIO_H

#define RADIO_FM_MIN 875
#define RADIO_FM_MAX 1080
#define RADIO_MAX_PRESETS 12
#define RADIO_MAX_WEB 20
#define RADIO_PRESETS_PATH "/mnt/internal/radio_presets.conf"
#define RADIO_VIZ_SHM "/tmp/rp2_audio_viz"

#ifdef __linux__
#define MTK_FM_IOC_MAGIC 0xf5

typedef struct {
    uint8_t err;
    uint8_t band;
    uint8_t space;
    uint8_t hilo;
    uint16_t freq;
} MtkFmTuneParm;

typedef struct {
    int32_t rssi;
    uint16_t freq;
    int valid;
} MtkFmSoftMute;

typedef struct {
    uint16_t Month;
    uint16_t Day;
    uint16_t Year;
    uint16_t Hour;
    uint16_t Minute;
    uint8_t Local_Time_offset_signbit;
    uint8_t Local_Time_offset_half_hour;
} MtkRdsCt;

typedef struct {
    uint8_t TP;
    uint8_t TA;
    uint8_t Music;
    uint8_t Stereo;
    uint8_t Artificial_Head;
    uint8_t Compressed;
    uint8_t Dynamic_PTY;
    uint8_t Text_AB;
    uint32_t flag_status;
} MtkRdsFlag;

typedef struct {
    int16_t AF_Num;
    int16_t AF[2][25];
    uint8_t Addr_Cnt;
    uint8_t isMethod_A;
    uint8_t isAFNum_Get;
} MtkRdsAf;

typedef struct {
    uint8_t PS[4][8];
    uint8_t Addr_Cnt;
} MtkRdsPs;

typedef struct {
    uint8_t TextData[4][64];
    uint8_t GetLength;
    uint8_t isRTDisplay;
    uint8_t TextLength;
    uint8_t isTypeA;
    uint8_t BufCnt;
    uint16_t Addr_Cnt;
} MtkRdsRt;

typedef struct {
    unsigned long total;
    unsigned long groupA[16];
    unsigned long groupB[16];
} MtkRdsGc;

typedef struct {
    MtkRdsCt CT;
    MtkRdsFlag RDSFlag;
    uint16_t PI;
    uint8_t Switch_TP;
    uint8_t PTY;
    MtkRdsAf AF_Data;
    MtkRdsAf AFON_Data;
    uint8_t Radio_Page_Code;
    uint16_t Program_Item_Number_Code;
    uint8_t Extend_Country_Code;
    uint16_t Language_Code;
    MtkRdsPs PS_Data;
    uint8_t PS_ON[8];
    MtkRdsRt RT_Data;
    uint16_t event_status;
    MtkRdsGc gc;
} MtkRdsData;

#define MTK_FM_IOCTL_POWERUP        _IOWR(MTK_FM_IOC_MAGIC, 0, MtkFmTuneParm *)
#define MTK_FM_IOCTL_POWERDOWN      _IOWR(MTK_FM_IOC_MAGIC, 1, int32_t *)
#define MTK_FM_IOCTL_TUNE           _IOWR(MTK_FM_IOC_MAGIC, 2, MtkFmTuneParm *)
#define MTK_FM_IOCTL_SETVOL         _IOWR(MTK_FM_IOC_MAGIC, 4, uint32_t *)
#define MTK_FM_IOCTL_MUTE           _IOWR(MTK_FM_IOC_MAGIC, 6, uint32_t *)
#define MTK_FM_IOCTL_GETRSSI        _IOWR(MTK_FM_IOC_MAGIC, 7, int32_t *)
#define MTK_FM_IOCTL_GETMONOSTERO   _IOWR(MTK_FM_IOC_MAGIC, 13, uint16_t *)
#define MTK_FM_IOCTL_RDS_ONOFF      _IOWR(MTK_FM_IOC_MAGIC, 18, uint16_t *)
#define MTK_FM_IOCTL_ANA_SWITCH     _IOWR(MTK_FM_IOC_MAGIC, 30, int32_t *)
#define MTK_FM_IOCTL_SOFT_MUTE_TUNE _IOWR(MTK_FM_IOC_MAGIC, 63, MtkFmSoftMute *)
#endif

typedef struct {
    int freq;
    char name[24];
    int scanned;
} FmPreset;

typedef struct {
    char name[48];
    char meta[40];
    char tag[16];
    char url[256];
} WebStation;

static const FmPreset RADIO_DEF_PRESETS[8] = {
    {  885, "KQED NPR",    0 },
    {  911, "KCSM Jazz",   0 },
    {  949, "Wild 94.9",   0 },
    {  965, "KOIT FM",     0 },
    {  997, "99.7 NOW",    0 },
    { 1021, "KDFC Classic",0 },
    { 1045, "KFOG Rock",   0 },
    { 1061, "KMEL Hits",   0 }
};

static const WebStation RADIO_DEF_WEB[11] = {
    { "KQED 88.5 FM",      "San Francisco | NPR News",   "NEWS",   "https://streams.kqed.org/kqedradio" },
    { "WNYC 93.9 FM",      "New York | Public Radio",    "NEWS",   "https://fm939.wnyc.org/wnycfm" },
    { "BBC World Service", "London | Global News",       "WORLD",  "https://stream.live.vc.bbcmedia.co.uk/bbc_world_service" },
    { "WQXR 105.9 FM",     "New York | Classical",       "CLASS",  "https://stream.wqxr.org/wqxr" },
    { "France Musique",    "Paris | Classical & Piano",  "PIANO",  "https://icecast.radiofrance.fr/francemusiqueclassiqueplus-midfi.mp3" },
    { "Radio Swiss Jazz",  "Basel | Classic Jazz",       "JAZZ",   "https://stream.srg-ssr.ch/m/rsj/mp3_128" },
    { "Jazz Radio Lounge", "Lyon | Smooth Jazz",         "JAZZ",   "https://jazz-wr04.ice.infomaniak.ch/jazz-wr04-128.mp3" },
    { "FluxFM Chillhop",   "Berlin | Lo-Fi & Beats",     "LOFI",   "https://streams.fluxfm.de/Chillhop/mp3-128/streams.fluxfm.de/" },
    { "KEXP 90.3 FM",      "Seattle | Indie & Live",     "INDIE",  "https://kexp-mp3-128.streamguys1.com/kexp128.mp3" },
    { "FIP Radio France",  "Paris | Eclectic Groove",    "ECLEC",  "https://icecast.radiofrance.fr/fip-midfi.mp3" },
    { "Radio Paradise",    "California | Eclectic Mix",  "MIX",    "https://stream.radioparadise.com/aac-128" }
};

static int g_radio_tab = 0;
static int g_radio_fm_fd = -1;
static int g_radio_fm_hw = 0;
static pid_t g_radio_fm_audio_pid = -1;
static int g_radio_fm_playing = 0;
static int g_radio_fm_freq = 885;
static int g_radio_fm_ant = 0;
static int g_radio_fm_rssi = -104;
static int g_radio_fm_stereo = 0;
static int g_radio_fm_hp = 0;
static int g_radio_fm_scanning = 0;
static int g_radio_fm_scan_freq = 875;
static char g_radio_fm_ps[16] = "";
static char g_radio_fm_rt[80] = "";
static char g_radio_fm_status[96] = "READY";
static FmPreset g_radio_presets[RADIO_MAX_PRESETS];
static int g_radio_preset_cnt = 0;
static int g_radio_preset_sel = 0;
static int g_radio_presets_loaded = 0;
static double g_radio_last_poll = 0.0;

static WebStation g_radio_web[RADIO_MAX_WEB];
static int g_radio_web_cnt = 0;
static int g_radio_web_sel = 0;
static int g_radio_web_active = -1;
static int g_radio_web_playing = 0;
static int g_radio_web_search_mode = 0;
static char g_radio_web_query[64] = "";
static char g_radio_web_status[96] = "SELECT A STATION AND PRESS A";
static pid_t g_radio_web_pid = -1;
static double g_radio_web_start_t = 0.0;
static int g_radio_viz_theme = 0;
static int g_radio_viz_fd = -1;
static const AudioViz *g_radio_viz_map = NULL;
static float g_radio_bars[32];
static float g_radio_peaks[32];
static float g_radio_wave[64];
static float g_radio_phase = 0.0f;

static void radio_load_presets(void) {
    if (g_radio_presets_loaded) return;
    g_radio_presets_loaded = 1;
    g_radio_preset_cnt = 0;
    FILE *f = fopen(RADIO_PRESETS_PATH, "r");
    if (f) {
        char line[96];
        while (fgets(line, sizeof(line), f) && g_radio_preset_cnt < RADIO_MAX_PRESETS) {
            int freq = 0;
            char name[24] = "";
            if (sscanf(line, "%d %23[^\r\n]", &freq, name) >= 1) {
                if (freq >= RADIO_FM_MIN && freq <= RADIO_FM_MAX) {
                    FmPreset *p = &g_radio_presets[g_radio_preset_cnt++];
                    p->freq = freq;
                    p->scanned = 0;
                    if (name[0]) snprintf(p->name, sizeof(p->name), "%s", name);
                    else snprintf(p->name, sizeof(p->name), "%d.%d FM", freq / 10, freq % 10);
                }
            }
        }
        fclose(f);
    }
    if (g_radio_preset_cnt == 0) {
        for (int i = 0; i < 8; i++) g_radio_presets[i] = RADIO_DEF_PRESETS[i];
        g_radio_preset_cnt = 8;
    }
}

static void radio_save_presets(void) {
    FILE *f = fopen(RADIO_PRESETS_PATH, "w");
    if (!f) return;
    for (int i = 0; i < g_radio_preset_cnt; i++) {
        if (!g_radio_presets[i].scanned) {
            fprintf(f, "%d %s\n", g_radio_presets[i].freq, g_radio_presets[i].name);
        }
    }
    fclose(f);
}

static int radio_find_preset(int freq) {
    for (int i = 0; i < g_radio_preset_cnt; i++) {
        if (g_radio_presets[i].freq == freq) return i;
    }
    return -1;
}

static void radio_toggle_preset(void) {
    radio_load_presets();
    int idx = radio_find_preset(g_radio_fm_freq);
    if (idx >= 0 && !g_radio_presets[idx].scanned) {
        for (int i = idx; i + 1 < g_radio_preset_cnt; i++) g_radio_presets[i] = g_radio_presets[i + 1];
        g_radio_preset_cnt--;
        if (g_radio_preset_sel >= g_radio_preset_cnt && g_radio_preset_cnt > 0) g_radio_preset_sel = g_radio_preset_cnt - 1;
        snprintf(g_radio_fm_status, sizeof(g_radio_fm_status), "REMOVED %d.%d MHZ", g_radio_fm_freq / 10, g_radio_fm_freq % 10);
    } else {
        if (idx >= 0) {
            g_radio_presets[idx].scanned = 0;
            g_radio_preset_sel = idx;
        } else {
            if (g_radio_preset_cnt >= RADIO_MAX_PRESETS) g_radio_preset_cnt = RADIO_MAX_PRESETS - 1;
            FmPreset *p = &g_radio_presets[g_radio_preset_cnt];
            p->freq = g_radio_fm_freq;
            p->scanned = 0;
            if (g_radio_fm_ps[0]) snprintf(p->name, sizeof(p->name), "%s", g_radio_fm_ps);
            else snprintf(p->name, sizeof(p->name), "%d.%d FM", g_radio_fm_freq / 10, g_radio_fm_freq % 10);
            g_radio_preset_sel = g_radio_preset_cnt;
            g_radio_preset_cnt++;
        }
        snprintf(g_radio_fm_status, sizeof(g_radio_fm_status), "SAVED %d.%d MHZ PRESET", g_radio_fm_freq / 10, g_radio_fm_freq % 10);
    }
    radio_save_presets();
}

static void radio_web_load_defaults(void) {
    g_radio_web_cnt = 11;
    for (int i = 0; i < 11; i++) g_radio_web[i] = RADIO_DEF_WEB[i];
    g_radio_web_search_mode = 0;
    g_radio_web_query[0] = '\0';
    if (g_radio_web_sel >= g_radio_web_cnt) g_radio_web_sel = 0;
    if (!g_radio_web_playing) snprintf(g_radio_web_status, sizeof(g_radio_web_status), "11 FEATURED WORLD STATIONS");
}

static void radio_fm_audio_stop(void) {
    if (g_radio_fm_audio_pid > 0) {
        kill(g_radio_fm_audio_pid, SIGTERM);
        for (int i = 0; i < 10; i++) {
            if (waitpid(g_radio_fm_audio_pid, NULL, WNOHANG) == g_radio_fm_audio_pid) {
                g_radio_fm_audio_pid = -1;
                break;
            }
            usleep(15000);
        }
        if (g_radio_fm_audio_pid > 0) {
            kill(g_radio_fm_audio_pid, SIGKILL);
            waitpid(g_radio_fm_audio_pid, NULL, 0);
            g_radio_fm_audio_pid = -1;
        }
    }
}

static void radio_fm_audio_start(void) {
    radio_fm_audio_stop();
    if (access("/usr/bin/rp2-fm-audio", X_OK) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, STDIN_FILENO);
            dup2(dn, STDOUT_FILENO);
            dup2(dn, STDERR_FILENO);
            if (dn > 2) close(dn);
        }
        execl("/usr/bin/rp2-fm-audio", "rp2-fm-audio", (char *)NULL);
        _exit(127);
    }
    if (pid > 0) g_radio_fm_audio_pid = pid;
}

static void radio_web_close_viz(void) {
    if (g_radio_viz_map) {
        munmap((void *)g_radio_viz_map, sizeof(AudioViz));
        g_radio_viz_map = NULL;
    }
    if (g_radio_viz_fd >= 0) {
        close(g_radio_viz_fd);
        g_radio_viz_fd = -1;
    }
}

static void radio_web_stop(void) {
    if (g_radio_web_pid > 0) {
        kill(-g_radio_web_pid, SIGTERM);
        usleep(35000);
        if (waitpid(g_radio_web_pid, NULL, WNOHANG) == 0) {
            kill(-g_radio_web_pid, SIGKILL);
            waitpid(g_radio_web_pid, NULL, 0);
        }
        g_radio_web_pid = -1;
    }
    radio_web_close_viz();
    g_radio_web_playing = 0;
    g_radio_web_active = -1;
    snprintf(g_radio_web_status, sizeof(g_radio_web_status), "STOPPED  |  PRESS A TO STREAM");
}

static int radio_read_hp_state(void) {
    int st = 0;
    FILE *f = fopen("/sys/class/switch/h2w/state", "r");
    if (f) {
        if (fscanf(f, "%d", &st) != 1) st = 0;
        fclose(f);
    }
    return st > 0 ? 1 : 0;
}

static void radio_fm_set_mute(int mute) {
#ifdef __linux__
    if (g_radio_fm_fd >= 0) {
        uint32_t m = mute ? 1u : 0u;
        (void)ioctl(g_radio_fm_fd, MTK_FM_IOCTL_MUTE, &m);
    }
#endif
    if (mute) {
        radio_fm_audio_stop();
        g_radio_fm_playing = 0;
        snprintf(g_radio_fm_status, sizeof(g_radio_fm_status), "MUTED  |  PRESS A TO LISTEN");
    } else {
        radio_web_stop();
        radio_fm_audio_start();
        g_radio_fm_playing = 1;
        snprintf(g_radio_fm_status, sizeof(g_radio_fm_status),
                 g_radio_fm_hw ? "MT6580 FM I2S LIVE" : "SIMULATOR TUNER ACTIVE");
    }
}

static void radio_fm_tune(int freq10) {
    if (freq10 < RADIO_FM_MIN) freq10 = RADIO_FM_MAX;
    if (freq10 > RADIO_FM_MAX) freq10 = RADIO_FM_MIN;
    g_radio_fm_freq = freq10;
    g_radio_fm_ps[0] = '\0';
    g_radio_fm_rt[0] = '\0';
    int pi = radio_find_preset(freq10);
    if (pi >= 0) g_radio_preset_sel = pi;

#ifdef __linux__
    if (g_radio_fm_fd >= 0) {
        MtkFmTuneParm tp;
        memset(&tp, 0, sizeof(tp));
        tp.band = 1;
        tp.space = 1;
        tp.hilo = 0;
        tp.freq = (uint16_t)freq10;
        (void)ioctl(g_radio_fm_fd, MTK_FM_IOCTL_TUNE, &tp);
        int32_t rssi = -104;
        if (ioctl(g_radio_fm_fd, MTK_FM_IOCTL_GETRSSI, &rssi) == 0) g_radio_fm_rssi = rssi;
        uint16_t ms = 0;
        if (ioctl(g_radio_fm_fd, MTK_FM_IOCTL_GETMONOSTERO, &ms) == 0) g_radio_fm_stereo = (ms != 0);
        return;
    }
#endif
    int best_d = 999;
    int hit = -1;
    for (int i = 0; i < g_radio_preset_cnt; i++) {
        int d = abs(g_radio_presets[i].freq - freq10);
        if (d < best_d) { best_d = d; hit = i; }
    }
    if (best_d == 0 && hit >= 0) {
        g_radio_fm_rssi = -64 - (hit % 3) * 5;
        g_radio_fm_stereo = 1;
        snprintf(g_radio_fm_ps, sizeof(g_radio_fm_ps), "%s", g_radio_presets[hit].name);
        snprintf(g_radio_fm_rt, sizeof(g_radio_fm_rt), "Stereo FM Broadcast - %d.%d MHz", freq10 / 10, freq10 % 10);
    } else if (best_d <= 2) {
        g_radio_fm_rssi = -88;
        g_radio_fm_stereo = 0;
    } else {
        g_radio_fm_rssi = -104;
        g_radio_fm_stereo = 0;
    }
}

static void radio_fm_open(void) {
    radio_load_presets();
    if (g_radio_web_cnt == 0) radio_web_load_defaults();
    g_radio_fm_hp = radio_read_hp_state();
#ifdef __linux__
    if (g_radio_fm_fd < 0) {
        int fd = open("/dev/fm", O_RDWR | O_NONBLOCK);
        if (fd >= 0) {
            MtkFmTuneParm tp;
            memset(&tp, 0, sizeof(tp));
            tp.band = 1;
            tp.space = 1;
            tp.hilo = 0;
            tp.freq = (uint16_t)g_radio_fm_freq;
            if (ioctl(fd, MTK_FM_IOCTL_POWERUP, &tp) == 0) {
                g_radio_fm_fd = fd;
                g_radio_fm_hw = 1;
                int32_t ant = g_radio_fm_ant;
                (void)ioctl(fd, MTK_FM_IOCTL_ANA_SWITCH, &ant);
                uint32_t vol = 15;
                (void)ioctl(fd, MTK_FM_IOCTL_SETVOL, &vol);
                uint16_t rds_on = 1;
                (void)ioctl(fd, MTK_FM_IOCTL_RDS_ONOFF, &rds_on);
            } else {
                close(fd);
                g_radio_fm_hw = 0;
            }
        } else {
            g_radio_fm_hw = 0;
        }
    }
#else
    g_radio_fm_hw = 0;
#endif
    radio_fm_tune(g_radio_fm_freq);
    radio_fm_set_mute(0);
    g_radio_last_poll = mono_now();
}

static void radio_fm_close(void) {
    radio_fm_audio_stop();
    g_radio_fm_playing = 0;
#ifdef __linux__
    if (g_radio_fm_fd >= 0) {
        int32_t pdown = 0;
        (void)ioctl(g_radio_fm_fd, MTK_FM_IOCTL_POWERDOWN, &pdown);
        close(g_radio_fm_fd);
        g_radio_fm_fd = -1;
    }
#endif
}

static void radio_shutdown_all(void) {
    radio_web_stop();
    radio_fm_close();
}

static void radio_fm_toggle_ant(void) {
    g_radio_fm_ant = 1 - g_radio_fm_ant;
#ifdef __linux__
    if (g_radio_fm_fd >= 0) {
        int32_t ant = g_radio_fm_ant;
        (void)ioctl(g_radio_fm_fd, MTK_FM_IOCTL_ANA_SWITCH, &ant);
    }
#endif
    radio_fm_tune(g_radio_fm_freq);
    snprintf(g_radio_fm_status, sizeof(g_radio_fm_status),
             g_radio_fm_ant ? "INTERNAL SHORT ANTENNA" : "3.5MM HEADPHONE ANTENNA");
}

static void radio_fm_seek(int dir) {
    int step = (dir >= 0) ? 1 : -1;
#ifdef __linux__
    if (g_radio_fm_fd >= 0) {
        int cur = g_radio_fm_freq;
        int best_f = cur;
        int best_r = -9999;
        int found = 0;
        for (int i = 0; i < 206; i++) {
            cur += step;
            if (cur > RADIO_FM_MAX) cur = RADIO_FM_MIN;
            if (cur < RADIO_FM_MIN) cur = RADIO_FM_MAX;
            MtkFmSoftMute sm;
            memset(&sm, 0, sizeof(sm));
            sm.freq = (uint16_t)cur;
            if (ioctl(g_radio_fm_fd, MTK_FM_IOCTL_SOFT_MUTE_TUNE, &sm) == 0) {
                if (sm.rssi > best_r) { best_r = sm.rssi; best_f = cur; }
                if (sm.valid) {
                    radio_fm_tune(cur);
                    snprintf(g_radio_fm_status, sizeof(g_radio_fm_status), "LOCKED %d.%d MHZ", cur / 10, cur % 10);
                    found = 1;
                    break;
                }
            }
        }
        if (!found) {
            radio_fm_tune(best_f);
            snprintf(g_radio_fm_status, sizeof(g_radio_fm_status),
                     "NO STRONG LOCK - PLUG 3.5MM HEADPHONES");
        }
        return;
    }
#endif
    if (g_radio_preset_cnt > 0) {
        g_radio_preset_sel = (g_radio_preset_sel + (step > 0 ? 1 : g_radio_preset_cnt - 1)) % g_radio_preset_cnt;
        radio_fm_tune(g_radio_presets[g_radio_preset_sel].freq);
    }
}

static void draw_radio_subview(Framebuffer *fb);

static void radio_fm_full_scan(Framebuffer *fb) {
    g_radio_fm_scanning = 1;
    g_radio_fm_scan_freq = RADIO_FM_MIN;
    int saved_cnt = 0;
    FmPreset saved[RADIO_MAX_PRESETS];
    for (int i = 0; i < g_radio_preset_cnt && saved_cnt < 6; i++) {
        if (!g_radio_presets[i].scanned) saved[saved_cnt++] = g_radio_presets[i];
    }

    int found_f[12];
    int found_r[12];
    int found_n = 0;
    int best_f = g_radio_fm_freq;
    int best_r = -9999;

#ifdef __linux__
    if (g_radio_fm_fd >= 0) {
        for (int f = RADIO_FM_MIN; f <= RADIO_FM_MAX; f += 2) {
            g_radio_fm_scan_freq = f;
            g_radio_fm_freq = f;
            MtkFmSoftMute sm;
            memset(&sm, 0, sizeof(sm));
            sm.freq = (uint16_t)f;
            if (ioctl(g_radio_fm_fd, MTK_FM_IOCTL_SOFT_MUTE_TUNE, &sm) == 0) {
                if (sm.rssi > best_r) { best_r = sm.rssi; best_f = f; }
                if (sm.valid && found_n < 12) {
                    found_f[found_n] = f;
                    found_r[found_n] = sm.rssi;
                    found_n++;
                }
            }
            if ((f - RADIO_FM_MIN) % 6 == 0) {
                snprintf(g_radio_fm_status, sizeof(g_radio_fm_status),
                         "SCANNING %d.%d MHZ... (%d FOUND)", f / 10, f % 10, found_n);
                draw_radio_subview(fb);
                fb_present(fb);
            }
        }
    } else
#endif
    {
        for (int f = RADIO_FM_MIN; f <= RADIO_FM_MAX; f += 8) {
            g_radio_fm_scan_freq = f;
            g_radio_fm_freq = f;
            snprintf(g_radio_fm_status, sizeof(g_radio_fm_status), "SCANNING %d.%d MHZ...", f / 10, f % 10);
            draw_radio_subview(fb);
            fb_present(fb);
            usleep(22000);
        }
    }

    g_radio_fm_scanning = 0;
    if (found_n > 0) {
        g_radio_preset_cnt = 0;
        for (int i = 0; i < saved_cnt && g_radio_preset_cnt < RADIO_MAX_PRESETS; i++) {
            g_radio_presets[g_radio_preset_cnt++] = saved[i];
        }
        for (int i = 0; i < found_n && g_radio_preset_cnt < RADIO_MAX_PRESETS; i++) {
            if (radio_find_preset(found_f[i]) < 0) {
                FmPreset *p = &g_radio_presets[g_radio_preset_cnt++];
                p->freq = found_f[i];
                p->scanned = 1;
                snprintf(p->name, sizeof(p->name), "CH %d.%d", found_f[i] / 10, found_f[i] % 10);
            }
        }
        radio_fm_tune(found_f[0]);
        snprintf(g_radio_fm_status, sizeof(g_radio_fm_status), "SCAN DONE: %d STATIONS FOUND", found_n);
    } else {
        radio_fm_tune(best_f);
        snprintf(g_radio_fm_status, sizeof(g_radio_fm_status),
                 g_radio_fm_hw ? "0 FM LOCKS - PLUG 3.5MM HEADPHONES OR PRESS R1" : "SCAN COMPLETE");
    }
    (void)found_r;
}

static int radio_fm_poll(void) {
    double now = mono_now();
    if (now - g_radio_last_poll < 0.25) return 0;
    g_radio_last_poll = now;
    g_radio_fm_hp = radio_read_hp_state();
#ifdef __linux__
    if (g_radio_fm_fd >= 0) {
        int32_t rssi = g_radio_fm_rssi;
        if (ioctl(g_radio_fm_fd, MTK_FM_IOCTL_GETRSSI, &rssi) == 0) g_radio_fm_rssi = rssi;
        uint16_t ms = 0;
        if (ioctl(g_radio_fm_fd, MTK_FM_IOCTL_GETMONOSTERO, &ms) == 0) g_radio_fm_stereo = (ms != 0);
        MtkRdsData rds;
        memset(&rds, 0, sizeof(rds));
        if (read(g_radio_fm_fd, &rds, sizeof(rds)) == (ssize_t)sizeof(rds)) {
            if (rds.event_status & 0x0008) {
                char tmp[9];
                for (int i = 0; i < 8; i++) {
                    uint8_t c = rds.PS_Data.PS[3][i];
                    tmp[i] = (c >= 32 && c <= 126) ? (char)c : ' ';
                }
                tmp[8] = '\0';
                int e = 7;
                while (e >= 0 && tmp[e] == ' ') tmp[e--] = '\0';
                if (tmp[0]) snprintf(g_radio_fm_ps, sizeof(g_radio_fm_ps), "%s", tmp);
            }
            if (rds.event_status & 0x0040) {
                int len = rds.RT_Data.TextLength;
                if (len > 64) len = 64;
                char tmp[65];
                for (int i = 0; i < len; i++) {
                    uint8_t c = rds.RT_Data.TextData[3][i];
                    tmp[i] = (c >= 32 && c <= 126) ? (char)c : ' ';
                }
                tmp[len] = '\0';
                while (len > 0 && tmp[len - 1] == ' ') tmp[--len] = '\0';
                if (tmp[0]) snprintf(g_radio_fm_rt, sizeof(g_radio_fm_rt), "%s", tmp);
            }
        }
        return 1;
    }
#endif
    return 0;
}

static void radio_web_start(int idx) {
    if (idx < 0 || idx >= g_radio_web_cnt) return;
    radio_fm_set_mute(1);
    radio_web_stop();
    if (net_link_state() == 0) {
        snprintf(g_radio_web_status, sizeof(g_radio_web_status), "NO WI-FI - CONNECT IN SYSTEM > WI-FI");
        return;
    }
    if (access("/usr/bin/ffmpeg", X_OK) != 0 || access("/usr/bin/curl", X_OK) != 0) {
        snprintf(g_radio_web_status, sizeof(g_radio_web_status), "STREAMING ENGINE UNAVAILABLE");
        return;
    }

    unlink(RADIO_VIZ_SHM);
    const char *url = g_radio_web[idx].url;
    pid_t pid = fork();
    if (pid == 0) {
        setpgid(0, 0);
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) {
            dup2(dn, STDIN_FILENO);
            dup2(dn, STDOUT_FILENO);
            dup2(dn, STDERR_FILENO);
            if (dn > 2) close(dn);
        }
        execl("/bin/sh", "sh", "-c",
              "if [ -p /tmp/rp2_bt_audio ]; then "
              "curl -sSL --connect-timeout 8 -A 'PocketOS-Radio/1.0' \"$1\" | "
              "/usr/bin/ffmpeg -nostdin -loglevel quiet -i pipe:0 -vn -f s16le -ac 2 -ar 44100 /tmp/rp2_bt_audio; "
              "elif [ -e /dev/snd/pcmC0D0p ] && [ -x /usr/bin/rp2-pcm-play ]; then "
              "curl -sSL --connect-timeout 8 -A 'PocketOS-Radio/1.0' \"$1\" | "
              "/usr/bin/ffmpeg -nostdin -loglevel quiet -i pipe:0 -vn -f s16le -ac 2 -ar 48000 pipe:1 | "
              "/usr/bin/rp2-pcm-play 48000 /tmp/rp2_audio_viz; "
              "else "
              "curl -sSL --connect-timeout 8 -A 'PocketOS-Radio/1.0' \"$1\" | "
              "/usr/bin/ffmpeg -nostdin -loglevel quiet -i pipe:0 -vn -f s16le -ac 2 -ar 48000 pipe:1 | "
              "/usr/bin/aplay -D hw:0,0 -q -t raw -f S16_LE -c 2 -r 48000; "
              "fi",
              "sh", url, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) {
        g_radio_web_pid = pid;
        g_radio_web_active = idx;
        g_radio_web_playing = 1;
        g_radio_web_start_t = mono_now();
        snprintf(g_radio_web_status, sizeof(g_radio_web_status), "BUFFERING %s...", g_radio_web[idx].name);
    }
}

static void radio_url_encode(const char *src, char *dst, size_t dst_sz) {
    static const char HEX[] = "0123456789ABCDEF";
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)src; *p && o + 4 < dst_sz; p++) {
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == '_') {
            dst[o++] = (char)*p;
        } else if (*p == ' ') {
            dst[o++] = '%'; dst[o++] = '2'; dst[o++] = '0';
        } else {
            dst[o++] = '%'; dst[o++] = HEX[*p >> 4]; dst[o++] = HEX[*p & 15];
        }
    }
    dst[o] = '\0';
}

static int radio_json_str(const char *obj, const char *end, const char *key, char *out, size_t out_sz) {
    char pat[48];
    snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    const char *p = strstr(obj, pat);
    if (!p || p >= end) return 0;
    p += strlen(pat);
    size_t o = 0;
    while (p < end && *p && *p != '"' && o + 1 < out_sz) {
        if (*p == '\\' && p + 1 < end) {
            p++;
            if (*p == 'u' && p + 4 < end) { p += 4; continue; }
            if (*p == 'n' || *p == 'r' || *p == 't') { out[o++] = ' '; p++; continue; }
        }
        unsigned char c = (unsigned char)*p++;
        out[o++] = (c >= 32 && c <= 126) ? (char)c : ' ';
    }
    out[o] = '\0';
    while (o > 0 && out[o - 1] == ' ') out[--o] = '\0';
    return o > 0;
}

static void radio_web_search(const char *query) {
    if (!query || !query[0]) {
        radio_web_load_defaults();
        return;
    }
    if (net_link_state() == 0) {
        snprintf(g_radio_web_status, sizeof(g_radio_web_status), "NO WI-FI FOR STATION SEARCH");
        return;
    }
    char enc[192];
    radio_url_encode(query, enc, sizeof(enc));
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "curl -sS -m 7 -A 'PocketOS-Radio/1.0' "
             "\"https://de1.api.radio-browser.info/json/stations/byname/%s?limit=16&hidebroken=true&order=clickcount&reverse=true\" 2>/dev/null",
             enc);
    FILE *fp = popen(cmd, "r");
    if (!fp) return;
    char *buf = malloc(65536);
    if (!buf) { pclose(fp); return; }
    size_t n = fread(buf, 1, 65535, fp);
    buf[n] = '\0';
    pclose(fp);

    WebStation found[RADIO_MAX_WEB];
    int cnt = 0;
    const char *p = buf;
    while (*p && cnt < RADIO_MAX_WEB) {
        const char *ob = strchr(p, '{');
        if (!ob) break;
        const char *oe = strchr(ob, '}');
        if (!oe) break;
        char name[48] = "", url[256] = "", country[32] = "", tags[32] = "", codec[16] = "";
        radio_json_str(ob, oe, "name", name, sizeof(name));
        if (!radio_json_str(ob, oe, "url_resolved", url, sizeof(url))) {
            radio_json_str(ob, oe, "url", url, sizeof(url));
        }
        radio_json_str(ob, oe, "countrycode", country, sizeof(country));
        radio_json_str(ob, oe, "tags", tags, sizeof(tags));
        radio_json_str(ob, oe, "codec", codec, sizeof(codec));
        if (name[0] && (strncmp(url, "http://", 7) == 0 || strncmp(url, "https://", 8) == 0)) {
            int dup = 0;
            for (int k = 0; k < cnt; k++) {
                if (strcmp(found[k].url, url) == 0) { dup = 1; break; }
            }
            if (!dup) {
                char *cm = strchr(tags, ',');
                if (cm) *cm = '\0';
                snprintf(found[cnt].name, sizeof(found[cnt].name), "%s", name);
                if (country[0] && tags[0]) snprintf(found[cnt].meta, sizeof(found[cnt].meta), "%s | %s", country, tags);
                else if (country[0]) snprintf(found[cnt].meta, sizeof(found[cnt].meta), "%s | Live Stream", country);
                else if (tags[0]) snprintf(found[cnt].meta, sizeof(found[cnt].meta), "Global | %s", tags);
                else snprintf(found[cnt].meta, sizeof(found[cnt].meta), "Worldwide Live Stream");
                if (codec[0]) snprintf(found[cnt].tag, sizeof(found[cnt].tag), "%.6s", codec);
                else snprintf(found[cnt].tag, sizeof(found[cnt].tag), "LIVE");
                snprintf(found[cnt].url, sizeof(found[cnt].url), "%s", url);
                cnt++;
            }
        }
        p = oe + 1;
    }
    free(buf);

    if (cnt > 0) {
        g_radio_web_cnt = cnt;
        for (int i = 0; i < cnt; i++) g_radio_web[i] = found[i];
        g_radio_web_sel = 0;
        g_radio_web_active = -1;
        g_radio_web_search_mode = 1;
        snprintf(g_radio_web_query, sizeof(g_radio_web_query), "%s", query);
        snprintf(g_radio_web_status, sizeof(g_radio_web_status), "%d STATIONS FOR \"%s\"", cnt, query);
    } else {
        snprintf(g_radio_web_status, sizeof(g_radio_web_status), "NO STATIONS FOUND FOR \"%s\"", query);
    }
}

static int radio_web_poll(void) {
    g_radio_phase += 0.14f;
    if (g_radio_web_pid > 0) {
        int st = 0;
        if (waitpid(g_radio_web_pid, &st, WNOHANG) == g_radio_web_pid) {
            g_radio_web_pid = -1;
            g_radio_web_playing = 0;
            g_radio_web_active = -1;
            radio_web_close_viz();
            snprintf(g_radio_web_status, sizeof(g_radio_web_status), "STREAM ENDED  |  PRESS A TO RECONNECT");
            return 1;
        }
    }

    int got_live = 0;
    if (g_radio_web_playing) {
        if (!g_radio_viz_map) {
            int fd = open(RADIO_VIZ_SHM, O_RDONLY);
            if (fd >= 0) {
                void *m = mmap(NULL, sizeof(AudioViz), PROT_READ, MAP_SHARED, fd, 0);
                if (m != MAP_FAILED) {
                    g_radio_viz_fd = fd;
                    g_radio_viz_map = (const AudioViz *)m;
                } else {
                    close(fd);
                }
            }
        }
        if (g_radio_viz_map && g_radio_viz_map->magic == AUDIO_VIZ_MAGIC && g_radio_viz_map->active) {
            got_live = 1;
            if (g_radio_web_active >= 0 && g_radio_web_active < g_radio_web_cnt) {
                snprintf(g_radio_web_status, sizeof(g_radio_web_status), "ON AIR  |  %s", g_radio_web[g_radio_web_active].meta);
            }
            for (int i = 0; i < 32; i++) {
                float v = g_radio_viz_map->bands[i];
                if (v < 0.0f) v = 0.0f;
                if (v > 1.0f) v = 1.0f;
                g_radio_bars[i] = g_radio_bars[i] * 0.42f + v * 0.58f;
                if (g_radio_bars[i] > g_radio_peaks[i]) g_radio_peaks[i] = g_radio_bars[i];
                else g_radio_peaks[i] = fmaxf(0.0f, g_radio_peaks[i] - 0.018f);
            }
            for (int i = 0; i < 64; i++) {
                g_radio_wave[i] = (float)g_radio_viz_map->wave[i * 4] / 32768.0f;
            }
        }
    }

    if (!got_live) {
        for (int i = 0; i < 32; i++) {
            float target = g_radio_web_playing
                ? (0.14f + 0.12f * sinf(g_radio_phase * 1.6f + (float)i * 0.35f))
                : (0.04f + 0.03f * sinf(g_radio_phase * 0.7f + (float)i * 0.28f));
            if (target < 0.02f) target = 0.02f;
            g_radio_bars[i] = g_radio_bars[i] * 0.78f + target * 0.22f;
            g_radio_peaks[i] = fmaxf(g_radio_bars[i], g_radio_peaks[i] - 0.014f);
        }
        for (int i = 0; i < 64; i++) {
            float amp = g_radio_web_playing ? 0.20f : 0.06f;
            g_radio_wave[i] = amp * sinf(g_radio_phase * 1.4f + (float)i * 0.22f) * sinf((float)i * 3.14159f / 63.0f);
        }
    }
    return g_radio_web_playing ? 1 : 0;
}

static void draw_radio_subview(Framebuffer *fb) {
    radio_load_presets();
    if (g_radio_web_cnt == 0) radio_web_load_defaults();

    const uint8_t bg_top[3] = { 10, 12, 16 };
    const uint8_t bg_bot[3] = { 18, 21, 28 };
    const uint8_t card_bg[3] = { 22, 26, 34 };
    const uint8_t card_hi[3] = { 34, 41, 54 };
    const uint8_t dial_bg[3] = { 11, 14, 19 };
    const uint8_t border[3] = { 48, 56, 70 };
    const uint8_t white[3] = { 244, 247, 252 };
    const uint8_t soft[3] = { 154, 166, 186 };
    const uint8_t dim[3] = { 96, 108, 128 };
    const uint8_t amber[3] = { 245, 166, 35 };
    const uint8_t amber_hi[3] = { 255, 214, 120 };
    const uint8_t coral[3] = { 239, 68, 68 };
    const uint8_t emerald[3] = { 16, 214, 132 };
    const uint8_t cyan[3] = { 56, 189, 248 };
    const uint8_t violet[3] = { 168, 85, 247 };

    if (g_radio_tab == 0) {
        app_set_hint("FM RADIO TUNER",
                     "L/R: Tune 0.1MHz   L2/R2: Auto Seek   U/D: Preset   A: Play/Mute   B: Mute   X: Save Preset   Y: Full Scan   START: Antenna   L1/R1: Web Radio   HOME: Exit");
    } else {
        app_set_hint("WEB RADIO",
                     "U/D: Station   A: Play   B: Stop   X: Search Global   Y: Featured   L2/R2: Visualizer Color   L1/R1: FM Tuner   HOME: Exit");
    }

    fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);

    int mx = 16, mw = fb->width - 32;
    fb_fill_rrect(fb, mx, 12, 134, 30, 8, g_radio_tab == 0 ? amber : card_bg);
    fb_draw_rrect(fb, mx, 12, 134, 30, 8, g_radio_tab == 0 ? amber_hi : border);
    int tw_fm = hd_text_width(&FONT_XS, "FM TUNER");
    fb_draw_hd_text(fb, &FONT_XS, mx + (134 - tw_fm) / 2, hd_center_y(&FONT_XS, 12, 30), tw_fm + 4, "FM TUNER",
                    g_radio_tab == 0 ? bg_top : soft);

    fb_fill_rrect(fb, mx + 142, 12, 138, 30, 8, g_radio_tab == 1 ? emerald : card_bg);
    fb_draw_rrect(fb, mx + 142, 12, 138, 30, 8, g_radio_tab == 1 ? emerald : border);
    int tw_web = hd_text_width(&FONT_XS, "WEB RADIO");
    fb_draw_hd_text(fb, &FONT_XS, mx + 142 + (138 - tw_web) / 2, hd_center_y(&FONT_XS, 12, 30), tw_web + 4, "WEB RADIO",
                    g_radio_tab == 1 ? bg_top : soft);

    if (g_radio_tab == 0) {
        const char *hw_s = g_radio_fm_hw ? "MT6580 HW" : "SIM MODE";
        int hww = hd_text_width(&FONT_XS, hw_s) + 18;
        int rx = mx + mw;
        rx -= hww;
        fb_fill_rrect(fb, rx, 14, hww, 26, 7, card_bg);
        fb_draw_rrect(fb, rx, 14, hww, 26, 7, g_radio_fm_hw ? emerald : border);
        fb_draw_hd_text(fb, &FONT_XS, rx + 9, hd_center_y(&FONT_XS, 14, 26), hww - 14, hw_s,
                        g_radio_fm_hw ? emerald : soft);

        const char *ant_s = g_radio_fm_ant ? "INT ANT" : (g_radio_fm_hp ? "3.5MM ANT OK" : "3.5MM ANT");
        int antw = hd_text_width(&FONT_XS, ant_s) + 18;
        rx -= antw + 8;
        fb_fill_rrect(fb, rx, 14, antw, 26, 7, card_bg);
        fb_draw_rrect(fb, rx, 14, antw, 26, 7, g_radio_fm_hp ? amber : border);
        fb_draw_hd_text(fb, &FONT_XS, rx + 9, hd_center_y(&FONT_XS, 14, 26), antw - 14, ant_s,
                        g_radio_fm_hp ? amber_hi : soft);

        int hy = 52, hh = 198;
        fb_fill_rrect(fb, mx, hy, mw, hh, 14, card_bg);
        fb_draw_rrect(fb, mx, hy, mw, hh, 14, border);

        fb_fill_glow_f(fb, (float)(mx + 128), (float)(hy + 58), 96.0f, amber, g_radio_fm_playing ? 40 : 14);

        char fstr[16];
        snprintf(fstr, sizeof(fstr), "%d.%d", g_radio_fm_freq / 10, g_radio_fm_freq % 10);
        int ftw = fb_draw_big_text(fb, mx + 22, hy + 20, 34.0f, 58.0f, 5.2f, fstr,
                                   g_radio_fm_playing ? amber_hi : soft);
        fb_draw_hd_text(fb, &FONT_MD, mx + 22 + ftw + 8, hy + 56, 68, "MHz", amber);

        int pill_x = mx + mw - 188;
        fb_fill_rrect(fb, pill_x, hy + 18, 78, 24, 6, g_radio_fm_playing ? coral : dial_bg);
        fb_draw_rrect(fb, pill_x, hy + 18, 78, 24, 6, g_radio_fm_playing ? coral : border);
        fb_fill_circle(fb, pill_x + 12, hy + 30, 4, g_radio_fm_playing ? white : dim);
        fb_draw_hd_text(fb, &FONT_XS, pill_x + 22, hd_center_y(&FONT_XS, hy + 18, 24), 52,
                        g_radio_fm_playing ? "ON AIR" : "MUTED", g_radio_fm_playing ? white : dim);

        fb_fill_rrect(fb, pill_x + 86, hy + 18, 84, 24, 6, dial_bg);
        fb_draw_rrect(fb, pill_x + 86, hy + 18, 84, 24, 6, g_radio_fm_stereo ? emerald : border);
        const char *st_lbl = g_radio_fm_stereo ? "STEREO" : "MONO";
        int stw = hd_text_width(&FONT_XS, st_lbl);
        fb_draw_hd_text(fb, &FONT_XS, pill_x + 86 + (84 - stw) / 2, hd_center_y(&FONT_XS, hy + 18, 24), stw + 4,
                        st_lbl, g_radio_fm_stereo ? emerald : soft);

        int sig_bars = (g_radio_fm_rssi + 108) / 8;
        if (sig_bars < 0) sig_bars = 0;
        if (sig_bars > 6) sig_bars = 6;
        int sx = pill_x;
        int sy = hy + 52;
        fb_draw_hd_text(fb, &FONT_XS, sx, sy + 14, 52, "SIGNAL", dim);
        for (int b = 0; b < 6; b++) {
            int bh = 8 + b * 4;
            int bx = sx + 56 + b * 11;
            int by = sy + 28 - bh;
            const uint8_t *bc = (b < sig_bars) ? (b >= 4 ? emerald : amber) : border;
            fb_fill_rrect(fb, bx, by, 7, bh, 2, bc);
        }
        char dbm[24];
        snprintf(dbm, sizeof(dbm), "%d dBm", g_radio_fm_rssi);
        fb_draw_hd_text(fb, &FONT_XS, sx + 126, sy + 14, 58, dbm, soft);

        char rds_line[96];
        int pi = radio_find_preset(g_radio_fm_freq);
        if (g_radio_fm_ps[0] && g_radio_fm_rt[0]) {
            snprintf(rds_line, sizeof(rds_line), "RDS  %s  |  %s", g_radio_fm_ps, g_radio_fm_rt);
        } else if (g_radio_fm_ps[0]) {
            snprintf(rds_line, sizeof(rds_line), "RDS  %s", g_radio_fm_ps);
        } else if (pi >= 0) {
            snprintf(rds_line, sizeof(rds_line), "%s  |  %s", g_radio_presets[pi].name, g_radio_fm_status);
        } else {
            snprintf(rds_line, sizeof(rds_line), "%s", g_radio_fm_status);
        }
        fb_draw_hd_text(fb, &FONT_SM, mx + 22, hy + 88, mw - 44, rds_line, white);

        int dx = mx + 18, dy = hy + 118, dw = mw - 36, dh = 66;
        fb_fill_rrect(fb, dx, dy, dw, dh, 10, dial_bg);
        fb_draw_rrect(fb, dx, dy, dw, dh, 10, border);

        int sx0 = dx + 18, sw = dw - 36;
        for (int f = 875; f <= 1080; f += 5) {
            float u = (float)(f - RADIO_FM_MIN) / (float)(RADIO_FM_MAX - RADIO_FM_MIN);
            int tx = sx0 + (int)(u * (float)sw);
            int major = (f % 20 == 0);
            int mid = (f % 10 == 0);
            int th2 = major ? 20 : (mid ? 12 : 7);
            fb_fill_rect_rgb(fb, tx, dy + 12, major ? 2 : 1, th2, major ? amber : dim);
            if (major) {
                char lb[8];
                snprintf(lb, sizeof(lb), "%d", f / 10);
                int lw = hd_text_width(&FONT_XS, lb);
                fb_draw_hd_text(fb, &FONT_XS, tx - lw / 2, dy + 38, lw + 4, lb, soft);
            }
        }

        for (int i = 0; i < g_radio_preset_cnt; i++) {
            float u = (float)(g_radio_presets[i].freq - RADIO_FM_MIN) / (float)(RADIO_FM_MAX - RADIO_FM_MIN);
            int px = sx0 + (int)(u * (float)sw);
            fb_fill_circle(fb, px, dy + 57, 3, g_radio_presets[i].scanned ? cyan : amber);
        }

        float nu = (float)(g_radio_fm_freq - RADIO_FM_MIN) / (float)(RADIO_FM_MAX - RADIO_FM_MIN);
        int nx = sx0 + (int)(nu * (float)sw);
        fb_fill_glow_f(fb, (float)nx, (float)(dy + dh / 2), 18.0f, coral, 110);
        fb_fill_rect_rgb(fb, nx - 1, dy + 5, 3, dh - 10, coral);
        fb_fill_circle(fb, nx, dy + 8, 4, amber_hi);

        int by = hy + hh + 8;
        fb_fill_rrect(fb, mx, by, mw, 26, 7, card_bg);
        fb_draw_rrect(fb, mx, by, mw, 26, 7, border);
        if (g_radio_fm_scanning) {
            float sp = (float)(g_radio_fm_scan_freq - RADIO_FM_MIN) / (float)(RADIO_FM_MAX - RADIO_FM_MIN);
            int pw = (int)(sp * (float)(mw - 4));
            if (pw > 4) fb_fill_rrect_alpha(fb, mx + 2, by + 2, pw, 22, 6, amber, 90);
            fb_draw_hd_text(fb, &FONT_XS, mx + 12, hd_center_y(&FONT_XS, by, 26), mw - 24, g_radio_fm_status, amber_hi);
        } else if (g_radio_fm_hw && g_radio_fm_rssi < -94) {
            fb_draw_hd_text(fb, &FONT_XS, mx + 12, hd_center_y(&FONT_XS, by, 26), mw - 24,
                            "Plug 3.5mm wired headphones for FM antenna   |   R1: Wi-Fi Web Radio", amber_hi);
        } else {
            fb_draw_hd_text(fb, &FONT_XS, mx + 12, hd_center_y(&FONT_XS, by, 26), mw - 24,
                            "FM BAND 87.5-108.0 MHz   |   MT6580 I2S Hardware Audio   |   SELECT: Controls", soft);
        }

        int py = by + 34;
        int col_w = (mw - 10) / 2;
        int row_h = 38;
        int vis_rows = 4;
        int page_start = (g_radio_preset_sel / (vis_rows * 2)) * (vis_rows * 2);
        for (int i = 0; i < vis_rows * 2 && (page_start + i) < g_radio_preset_cnt; i++) {
            int idx = page_start + i;
            int col = i % 2;
            int row = i / 2;
            int cx = mx + col * (col_w + 10);
            int cy = py + row * (row_h + 6);
            int sel = (idx == g_radio_preset_sel);
            int tuned = (g_radio_presets[idx].freq == g_radio_fm_freq);
            fb_fill_rrect(fb, cx, cy, col_w, row_h, 9, sel ? card_hi : card_bg);
            fb_draw_rrect(fb, cx, cy, col_w, row_h, 9, sel ? amber : (tuned ? emerald : border));
            char fl[16];
            snprintf(fl, sizeof(fl), "%d.%d", g_radio_presets[idx].freq / 10, g_radio_presets[idx].freq % 10);
            fb_draw_hd_text(fb, &FONT_SM, cx + 12, hd_center_y(&FONT_SM, cy, row_h), 64, fl,
                            sel ? amber_hi : amber);
            fb_draw_hd_text(fb, &FONT_SM, cx + 80, hd_center_y(&FONT_SM, cy, row_h), col_w - 134,
                            g_radio_presets[idx].name, white);
            const char *bdg = g_radio_presets[idx].scanned ? "SCAN" : "FAV";
            int bw = hd_text_width(&FONT_XS, bdg);
            fb_draw_hd_text(fb, &FONT_XS, cx + col_w - bw - 12, hd_center_y(&FONT_XS, cy, row_h), bw + 4,
                            bdg, g_radio_presets[idx].scanned ? cyan : dim);
        }
    } else {
        const uint8_t *vcol = (g_radio_viz_theme == 0) ? emerald :
                              (g_radio_viz_theme == 1) ? amber :
                              (g_radio_viz_theme == 2) ? cyan : violet;
        const char *vnames[4] = { "EMERALD", "AMBER", "CYAN", "VIOLET" };

        int net = net_link_state();
        const char *ns = (net == 1) ? "WI-FI LIVE" : (net == 2 ? "ETHERNET" : "OFFLINE");
        int nsw = hd_text_width(&FONT_XS, ns) + 18;
        int rx = mx + mw - nsw;
        fb_fill_rrect(fb, rx, 14, nsw, 26, 7, card_bg);
        fb_draw_rrect(fb, rx, 14, nsw, 26, 7, net ? emerald : coral);
        fb_draw_hd_text(fb, &FONT_XS, rx + 9, hd_center_y(&FONT_XS, 14, 26), nsw - 14, ns, net ? emerald : coral);

        char fx_s[32];
        snprintf(fx_s, sizeof(fx_s), "FX: %s", vnames[g_radio_viz_theme]);
        int fxw = hd_text_width(&FONT_XS, fx_s) + 18;
        rx -= fxw + 8;
        fb_fill_rrect(fb, rx, 14, fxw, 26, 7, card_bg);
        fb_draw_rrect(fb, rx, 14, fxw, 26, 7, vcol);
        fb_draw_hd_text(fb, &FONT_XS, rx + 9, hd_center_y(&FONT_XS, 14, 26), fxw - 14, fx_s, vcol);

        int dy = 52, dh = 166;
        fb_fill_rrect(fb, mx, dy, mw, dh, 14, card_bg);
        fb_draw_rrect(fb, mx, dy, mw, dh, 14, g_radio_web_playing ? vcol : border);

        const char *np_name = (g_radio_web_playing && g_radio_web_active >= 0 && g_radio_web_active < g_radio_web_cnt)
                              ? g_radio_web[g_radio_web_active].name
                              : (g_radio_web_cnt > 0 ? g_radio_web[g_radio_web_sel].name : "PocketOS Web Radio");
        fb_draw_hd_text(fb, &FONT_MD, mx + 18, dy + 14, mw - 144, np_name, white);
        fb_draw_hd_text(fb, &FONT_XS, mx + 18, dy + 40, mw - 144, g_radio_web_status, g_radio_web_playing ? vcol : soft);

        if (g_radio_web_playing) {
            int el = (int)(mono_now() - g_radio_web_start_t);
            if (el < 0) el = 0;
            char tstr[24];
            snprintf(tstr, sizeof(tstr), "LIVE %02d:%02d", el / 60, el % 60);
            int tw = hd_text_width(&FONT_XS, tstr) + 28;
            int bx = mx + mw - tw - 14;
            fb_fill_rrect(fb, bx, dy + 14, tw, 24, 6, coral);
            fb_fill_circle(fb, bx + 11, dy + 26, 3, white);
            fb_draw_hd_text(fb, &FONT_XS, bx + 20, hd_center_y(&FONT_XS, dy + 14, 24), tw - 24, tstr, white);
        } else {
            fb_fill_rrect(fb, mx + mw - 100, dy + 14, 86, 24, 6, dial_bg);
            fb_draw_rrect(fb, mx + mw - 100, dy + 14, 86, 24, 6, border);
            int sw2 = hd_text_width(&FONT_XS, "STANDBY");
            fb_draw_hd_text(fb, &FONT_XS, mx + mw - 100 + (86 - sw2) / 2, hd_center_y(&FONT_XS, dy + 14, 24), sw2 + 4, "STANDBY", dim);
        }

        int vx = mx + 14, vy = dy + 64, vw = mw - 28, vh = 88;
        fb_fill_rrect(fb, vx, vy, vw, vh, 10, dial_bg);
        fb_draw_rrect(fb, vx, vy, vw, vh, 10, border);

        int bar_w = (vw - 24) / 32;
        int bx0 = vx + (vw - bar_w * 32) / 2;
        for (int i = 0; i < 32; i++) {
            float v = g_radio_bars[i];
            int bh = (int)(v * (float)(vh - 18));
            if (bh < 3) bh = 3;
            int bx = bx0 + i * bar_w + 2;
            int bw2 = bar_w - 4;
            if (bw2 < 3) bw2 = 3;
            int by2 = vy + vh - 6 - bh;
            fb_fill_rrect_alpha(fb, bx, by2, bw2, bh, 2, vcol, 210);
            int pk_y = vy + vh - 8 - (int)(g_radio_peaks[i] * (float)(vh - 18));
            if (pk_y < vy + 6) pk_y = vy + 6;
            fb_fill_rect_rgb(fb, bx, pk_y, bw2, 2, white);
        }

        for (int i = 0; i < 63; i++) {
            float x0 = (float)(vx + 10) + ((float)i / 63.0f) * (float)(vw - 20);
            float x1 = (float)(vx + 10) + ((float)(i + 1) / 63.0f) * (float)(vw - 20);
            float y0 = (float)(vy + vh / 2) + g_radio_wave[i] * 26.0f;
            float y1 = (float)(vy + vh / 2) + g_radio_wave[i + 1] * 26.0f;
            fb_draw_thick_line_aa(fb, x0, y0, x1, y1, 1.8f, white, g_radio_web_playing ? 150 : 55);
        }

        int sy = dy + dh + 10;
        char shdr[80];
        if (g_radio_web_search_mode) {
            snprintf(shdr, sizeof(shdr), "SEARCH: \"%s\" (%d)   |   X: Search   Y: Featured", g_radio_web_query, g_radio_web_cnt);
        } else {
            snprintf(shdr, sizeof(shdr), "FEATURED WORLDWIDE STATIONS (%d)   |   SELECT: Controls", g_radio_web_cnt);
        }
        fb_draw_hd_text(fb, &FONT_XS, mx + 2, sy, mw - 4, shdr, soft);

        int ly = sy + 20;
        int vis = 5;
        int start = (g_radio_web_sel >= vis) ? (g_radio_web_sel - (vis - 1)) : 0;
        for (int i = 0; i < vis && (start + i) < g_radio_web_cnt; i++) {
            int idx = start + i;
            int ry = ly + i * 44;
            int sel = (idx == g_radio_web_sel);
            int act = (g_radio_web_playing && idx == g_radio_web_active);
            fb_fill_rrect(fb, mx, ry, mw, 39, 9, sel ? card_hi : card_bg);
            fb_draw_rrect(fb, mx, ry, mw, 39, 9, act ? vcol : (sel ? white : border));

            if (act) {
                fb_fill_circle(fb, mx + 16, ry + 19, 4, vcol);
            } else {
                char num[8];
                snprintf(num, sizeof(num), "%02d", idx + 1);
                fb_draw_hd_text(fb, &FONT_XS, mx + 10, hd_center_y(&FONT_XS, ry, 39), 24, num, sel ? vcol : dim);
            }

            fb_draw_hd_text(fb, &FONT_SM, mx + 36, ry + 5, mw - 132, g_radio_web[idx].name, white);
            fb_draw_hd_text(fb, &FONT_XS, mx + 36, ry + 23, mw - 132, g_radio_web[idx].meta, sel ? soft : dim);

            const char *tag = act ? "ON AIR" : g_radio_web[idx].tag;
            int tw = hd_text_width(&FONT_XS, tag) + 14;
            fb_fill_rrect(fb, mx + mw - tw - 10, ry + 8, tw, 23, 6, act ? vcol : dial_bg);
            fb_draw_hd_text(fb, &FONT_XS, mx + mw - tw - 3, hd_center_y(&FONT_XS, ry + 8, 23), tw - 10,
                            tag, act ? bg_top : soft);
        }
    }
}

#endif
