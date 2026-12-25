#define _GNU_SOURCE
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t g_stop = 0;

static void on_sig(int sig) {
    (void)sig;
    g_stop = 1;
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

static void apply_fm_gain(int vol) {
    int gain = (vol <= 0) ? 0 : ((vol * 393216) / 15);
    char cmd[160];
    snprintf(cmd, sizeof(cmd),
             "/usr/bin/amixer -D hw:0 cset name='Audio FM I2S Volume' %d >/dev/null 2>&1",
             gain);
    (void)system(cmd);
    snprintf(cmd, sizeof(cmd), "/usr/bin/rp2-audio vol %d >/dev/null 2>&1", vol);
    (void)system(cmd);
}

int main(void) {
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    (void)system("/usr/bin/rp2-audio init >/dev/null 2>&1");
    int cur_vol = read_vol();
    apply_fm_gain(cur_vol);

    void *lib = dlopen("/usr/lib/libasound.so.2", RTLD_LAZY);
    if (!lib) lib = dlopen("libasound.so.2", RTLD_LAZY);
    if (!lib) return 1;

    int (*p_open)(void **, const char *, int, int) = dlsym(lib, "snd_pcm_open");
    int (*p_set)(void *, int, int, unsigned int, unsigned int, int, unsigned int) = dlsym(lib, "snd_pcm_set_params");
    int (*p_close)(void *) = dlsym(lib, "snd_pcm_close");
    if (!p_open || !p_set || !p_close) {
        dlclose(lib);
        return 2;
    }

    void *pb = NULL;
    if (p_open(&pb, "hw:0,21", 0, 0) != 0) {
        dlclose(lib);
        return 3;
    }

    if (p_set(pb, 2, 3, 2, 44100u, 0, 100000u) != 0) {
        if (p_set(pb, 2, 3, 2, 32000u, 0, 100000u) != 0) {
            p_close(pb);
            dlclose(lib);
            return 4;
        }
    }

    while (!g_stop) {
        usleep(120000);
        int nv = read_vol();
        if (nv != cur_vol) {
            cur_vol = nv;
            apply_fm_gain(cur_vol);
        }
    }

    p_close(pb);
    dlclose(lib);
    return 0;
}
