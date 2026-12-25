#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define MET_SYNC_MAGIC 0x5250324Du
#define AUDIO_VIZ_MAGIC 0x52503256u
#define VIZ_BANDS 32
#define VIZ_WAVE 256

typedef struct {
    volatile uint32_t magic;
    volatile uint32_t seq;
    volatile uint32_t active;
    volatile uint32_t frames_played;
    float bands[VIZ_BANDS];
    int16_t wave[VIZ_WAVE];
    float rms;
    float bass;
    float mid;
    float treble;
    float peak;
} AudioViz;

static void viz_fft256(float *re, float *im) {
    int j = 0;
    for (int i = 0; i < 256; i++) {
        if (i < j) {
            float tr = re[i]; re[i] = re[j]; re[j] = tr;
            float ti = im[i]; im[i] = im[j]; im[j] = ti;
        }
        int m = 128;
        while (m >= 1 && j >= m) { j -= m; m >>= 1; }
        j += m;
    }
    for (int len = 2; len <= 256; len <<= 1) {
        int half = len >> 1;
        float ang = -6.28318530718f / (float)len;
        float wpr = cosf(ang);
        float wpi = sinf(ang);
        for (int i = 0; i < 256; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (int k = 0; k < half; k++) {
                int u = i + k;
                int v = u + half;
                float tr = wr * re[v] - wi * im[v];
                float ti = wr * im[v] + wi * re[v];
                re[v] = re[u] - tr;
                im[v] = im[u] - ti;
                re[u] += tr;
                im[u] += ti;
                float nwr = wr * wpr - wi * wpi;
                wi = wr * wpi + wi * wpr;
                wr = nwr;
            }
        }
    }
}

typedef struct {
    volatile uint32_t magic;
    volatile uint32_t seq;
    volatile int32_t active;
    volatile int32_t bpm;
    volatile int32_t beats_per_bar;
    volatile int32_t beat;
    volatile int64_t total_beats;
    volatile double beat_origin_t;
    volatile double period;
} MetSync;

static volatile sig_atomic_t g_stop = 0;

static void on_sig(int sig) {
    (void)sig;
    g_stop = 1;
}

static double mono_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static int read_vol(void) {
    int v = 5;
    FILE *f = fopen("/tmp/rp2_vol", "r");
    if (f) {
        if (fscanf(f, "%d", &v) != 1) v = 5;
        fclose(f);
    }
    if (v < 0) v = 0;
    if (v > 15) v = 15;
    return v;
}

static int run_metronome(int bpm, int beats_per_bar, const char *shm_path) {
    if (bpm < 40) bpm = 40;
    if (bpm > 240) bpm = 240;
    if (beats_per_bar < 2) beats_per_bar = 4;

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    MetSync *sync = NULL;
    int sfd = -1;
    if (shm_path && shm_path[0]) {
        sfd = open(shm_path, O_RDWR | O_CREAT, 0666);
        if (sfd >= 0) {
            if (ftruncate(sfd, (off_t)sizeof(MetSync)) == 0) {
                void *m = mmap(NULL, sizeof(MetSync), PROT_READ | PROT_WRITE, MAP_SHARED, sfd, 0);
                if (m != MAP_FAILED) {
                    sync = (MetSync *)m;
                    memset(sync, 0, sizeof(*sync));
                    sync->magic = MET_SYNC_MAGIC;
                    sync->bpm = bpm;
                    sync->beats_per_bar = beats_per_bar;
                    sync->period = 60.0 / (double)bpm;
                }
            }
        }
    }

    void *lib = dlopen("/usr/lib/libasound.so.2", RTLD_LAZY);
    if (!lib) lib = dlopen("libasound.so.2", RTLD_LAZY);
    if (!lib) return 1;

    int (*p_open)(void **, const char *, int, int) = dlsym(lib, "snd_pcm_open");
    int (*p_set)(void *, int, int, unsigned int, unsigned int, int, unsigned int) = dlsym(lib, "snd_pcm_set_params");
    long (*p_writei)(void *, const void *, unsigned long) = dlsym(lib, "snd_pcm_writei");
    int (*p_delay)(void *, long *) = dlsym(lib, "snd_pcm_delay");
    int (*p_recover)(void *, int, int) = dlsym(lib, "snd_pcm_recover");
    int (*p_drop)(void *) = dlsym(lib, "snd_pcm_drop");
    int (*p_close)(void *) = dlsym(lib, "snd_pcm_close");
    if (!p_open || !p_set || !p_writei || !p_recover || !p_close) return 2;

    void *pcm = NULL;
    if (p_open(&pcm, "hw:0,0", 0, 0) != 0) return 3;
    if (p_set(pcm, 2, 3, 2, 48000u, 1, 25000u) != 0) {
        if (p_set(pcm, 2, 3, 2, 48000u, 1, 60000u) != 0) {
            p_close(pcm);
            return 4;
        }
    }

    const int sr = 48000;
    const double spb = (48000.0 * 60.0) / (double)bpm;
    const double period = 60.0 / (double)bpm;
    const int64_t lead_in = 1024;
    int click_len = (sr * 30) / 1000;
    int16_t accent_buf[1600];
    int16_t normal_buf[1600];
    if (click_len > 1600) click_len = 1600;
    for (int i = 0; i < click_len; i++) {
        float t = (float)i / (float)sr;
        float env = (t < 0.0012f) ? (t / 0.0012f) : expf(-8.0f * (t - 0.0012f) / 0.030f);
        float sa = (0.72f * sinf(6.2831853f * 1760.0f * t) + 0.28f * sinf(6.2831853f * 3520.0f * t)) * env;
        float sn = (0.75f * sinf(6.2831853f * 1046.5f * t) + 0.25f * sinf(6.2831853f * 2093.0f * t)) * env;
        accent_buf[i] = (int16_t)(sa * 30000.0f);
        normal_buf[i] = (int16_t)(sn * 24000.0f);
    }

    int16_t out[512];
    int64_t written = 0;
    int64_t gen_beat = 0;
    int64_t click_start = lead_in;
    int vol = read_vol();
    int chunks = 0;

    while (!g_stop) {
        if ((chunks++ % 8) == 0) vol = read_vol();
        int32_t gain = (vol <= 0) ? 0 : ((vol * vol * 224) / 225);

        for (int i = 0; i < 256; i++) {
            int64_t fidx = written + (int64_t)i;
            while (fidx >= click_start + (int64_t)click_len) {
                int64_t next_start = lead_in + (int64_t)llround((double)(gen_beat + 1) * spb);
                if (fidx < next_start) break;
                gen_beat++;
                click_start = next_start;
            }
            int16_t v = 0;
            if (fidx >= click_start && fidx < click_start + (int64_t)click_len) {
                int cpos = (int)(fidx - click_start);
                int16_t raw = ((gen_beat % beats_per_bar) == 0) ? accent_buf[cpos] : normal_buf[cpos];
                v = (int16_t)(((int32_t)raw * gain) >> 8);
            }
            out[i * 2] = v;
            out[i * 2 + 1] = v;
        }

        size_t off = 0;
        while (off < 256 && !g_stop) {
            long w = p_writei(pcm, out + off * 2, (unsigned long)(256 - off));
            if (w < 0) {
                if (p_recover(pcm, (int)w, 1) < 0) { g_stop = 1; break; }
            } else if (w == 0) {
                break;
            } else {
                off += (size_t)w;
                written += (int64_t)w;
            }
        }

        if (sync && !g_stop) {
            long delay = 0;
            if (p_delay && p_delay(pcm, &delay) == 0) {
                if (delay < 0) delay = 0;
            }
            double t_now = mono_sec();
            int64_t played = written - (int64_t)delay;
            if (played >= lead_in) {
                double bp = (double)(played - lead_in) / spb;
                int64_t tb = (int64_t)floor(bp);
                double frac = bp - (double)tb;
                uint32_t s = sync->seq;
                sync->seq = s + 1u;
                __sync_synchronize();
                sync->active = 1;
                sync->bpm = bpm;
                sync->beats_per_bar = beats_per_bar;
                sync->total_beats = tb;
                sync->beat = (int32_t)(tb % beats_per_bar);
                sync->beat_origin_t = t_now - frac * period;
                sync->period = period;
                __sync_synchronize();
                sync->seq = s + 2u;
            }
        }
    }

    if (sync) {
        sync->active = 0;
        munmap(sync, sizeof(MetSync));
    }
    if (sfd >= 0) close(sfd);
    if (p_drop) p_drop(pcm);
    p_close(pcm);
    dlclose(lib);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 4 && strcmp(argv[1], "--metronome") == 0) {
        int bpm = atoi(argv[2]);
        int bpb = atoi(argv[3]);
        const char *shm = (argc >= 5) ? argv[4] : NULL;
        return run_metronome(bpm, bpb, shm);
    }

    unsigned int rate = (argc >= 2) ? (unsigned int)atoi(argv[1]) : 44100u;
    if (rate < 8000 || rate > 192000) rate = 44100;
    const char *viz_path = (argc >= 3 && argv[2][0]) ? argv[2] : NULL;

    AudioViz *viz = NULL;
    int vfd = -1;
    if (viz_path) {
        vfd = open(viz_path, O_RDWR | O_CREAT, 0666);
        if (vfd >= 0 && ftruncate(vfd, (off_t)sizeof(AudioViz)) == 0) {
            void *vm = mmap(NULL, sizeof(AudioViz), PROT_READ | PROT_WRITE, MAP_SHARED, vfd, 0);
            if (vm != MAP_FAILED) {
                viz = (AudioViz *)vm;
                memset(viz, 0, sizeof(*viz));
                viz->magic = AUDIO_VIZ_MAGIC;
                viz->active = 1;
            }
        }
    }

    void *lib = dlopen("/usr/lib/libasound.so.2", RTLD_LAZY);
    if (!lib) lib = dlopen("libasound.so.2", RTLD_LAZY);

    int (*p_open)(void **, const char *, int, int) = lib ? dlsym(lib, "snd_pcm_open") : NULL;
    int (*p_set)(void *, int, int, unsigned int, unsigned int, int, unsigned int) = lib ? dlsym(lib, "snd_pcm_set_params") : NULL;
    long (*p_writei)(void *, const void *, unsigned long) = lib ? dlsym(lib, "snd_pcm_writei") : NULL;
    int (*p_recover)(void *, int, int) = lib ? dlsym(lib, "snd_pcm_recover") : NULL;
    int (*p_drain)(void *) = lib ? dlsym(lib, "snd_pcm_drain") : NULL;
    int (*p_close)(void *) = lib ? dlsym(lib, "snd_pcm_close") : NULL;

    void *pcm = NULL;
    if (p_open && p_set && p_writei && p_recover && p_close) {
        if (p_open(&pcm, "hw:0,0", 0, 0) == 0) {
            if (p_set(pcm, 2, 3, 2, rate, 1, 60000) != 0) {
                p_close(pcm);
                pcm = NULL;
            }
        }
    }
    if (!pcm && !viz) {
        if (lib) dlclose(lib);
        return 3;
    }

    int16_t buf[1024];
    int16_t vring[VIZ_WAVE];
    float vb_smooth[VIZ_BANDS];
    float hann[VIZ_WAVE];
    memset(vring, 0, sizeof(vring));
    memset(vb_smooth, 0, sizeof(vb_smooth));
    for (int i = 0; i < VIZ_WAVE; i++) {
        hann[i] = 0.5f - 0.5f * cosf(6.28318530718f * (float)i / (float)(VIZ_WAVE - 1));
    }
    static const int B_LO[VIZ_BANDS] = {
         1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 22,
        25, 28, 32, 36, 41, 46, 52, 58, 65, 73, 81, 90, 99, 108, 117, 123
    };
    static const int B_HI[VIZ_BANDS] = {
         2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 22, 25,
        28, 32, 36, 41, 46, 52, 58, 65, 73, 81, 90, 99, 108, 117, 123, 127
    };
    uint32_t total_frames = 0;
    int vol = read_vol();
    int chunks = 0;

    while (1) {
        size_t got = 0;
        uint8_t *raw = (uint8_t *)buf;
        while (got < sizeof(buf)) {
            ssize_t r = read(STDIN_FILENO, raw + got, sizeof(buf) - got);
            if (r <= 0) break;
            got += (size_t)r;
        }
        size_t frames = got / 4;
        if (frames == 0) break;

        if (viz && frames >= 4) {
            size_t step = frames / 128;
            if (step < 1) step = 1;
            size_t add = frames / step;
            if (add > VIZ_WAVE) add = VIZ_WAVE;
            if (add < VIZ_WAVE) memmove(vring, vring + add, (VIZ_WAVE - add) * sizeof(int16_t));
            for (size_t i = 0; i < add; i++) {
                size_t fi = i * step;
                int32_t m = ((int32_t)buf[fi * 2] + (int32_t)buf[fi * 2 + 1]) >> 1;
                vring[VIZ_WAVE - add + i] = (int16_t)m;
            }
            float re[VIZ_WAVE], im[VIZ_WAVE];
            float sum_sq = 0.0f;
            float pk = 0.0f;
            for (int i = 0; i < VIZ_WAVE; i++) {
                float x = (float)vring[i] / 32768.0f;
                float ax = fabsf(x);
                if (ax > pk) pk = ax;
                sum_sq += x * x;
                re[i] = x * hann[i];
                im[i] = 0.0f;
            }
            viz_fft256(re, im);
            float rms = sqrtf(sum_sq / (float)VIZ_WAVE);
            float bass = 0.0f, mid = 0.0f, treb = 0.0f;
            for (int b = 0; b < VIZ_BANDS; b++) {
                float acc = 0.0f;
                int cnt = 0;
                for (int k = B_LO[b]; k < B_HI[b] && k < 128; k++) {
                    float m = sqrtf(re[k] * re[k] + im[k] * im[k]);
                    acc += m;
                    cnt++;
                }
                if (cnt > 0) acc /= (float)cnt;
                float boost = 0.48f + 0.032f * (float)b;
                float val = log1pf(acc * boost * 2.4f) * 0.42f;
                if (val > 1.0f) val = 1.0f;
                if (val > vb_smooth[b]) vb_smooth[b] = vb_smooth[b] * 0.30f + val * 0.70f;
                else vb_smooth[b] = vb_smooth[b] * 0.84f + val * 0.16f;
                if (b < 7) bass += vb_smooth[b];
                else if (b < 19) mid += vb_smooth[b];
                else treb += vb_smooth[b];
            }
            bass /= 7.0f;
            mid /= 12.0f;
            treb /= 13.0f;
            uint32_t s = viz->seq;
            viz->seq = s + 1u;
            __sync_synchronize();
            viz->active = 1;
            viz->frames_played = total_frames;
            memcpy(viz->bands, vb_smooth, sizeof(vb_smooth));
            memcpy(viz->wave, vring, sizeof(vring));
            viz->rms = rms;
            viz->bass = bass;
            viz->mid = mid;
            viz->treble = treb;
            viz->peak = pk;
            __sync_synchronize();
            viz->seq = s + 2u;
        }

        if ((chunks++ % 16) == 0) vol = read_vol();
        int32_t gain = (vol <= 0) ? 0 : ((vol * vol * 224) / 225);
        for (size_t i = 0; i < frames * 2; i++) {
            buf[i] = (int16_t)(((int32_t)buf[i] * gain) >> 8);
        }

        if (pcm) {
            size_t off = 0;
            while (off < frames) {
                long w = p_writei(pcm, buf + off * 2, (unsigned long)(frames - off));
                if (w < 0) {
                    if (p_recover(pcm, (int)w, 1) < 0) break;
                } else if (w == 0) {
                    break;
                } else {
                    off += (size_t)w;
                    total_frames += (uint32_t)w;
                }
            }
        } else {
            total_frames += (uint32_t)frames;
            usleep((useconds_t)((frames * 1000000u) / rate));
        }
    }

    if (viz) {
        viz->active = 0;
        munmap(viz, sizeof(AudioViz));
    }
    if (vfd >= 0) close(vfd);
    if (pcm) {
        if (p_drain) p_drain(pcm);
        p_close(pcm);
    }
    if (lib) dlclose(lib);
    return 0;
}
