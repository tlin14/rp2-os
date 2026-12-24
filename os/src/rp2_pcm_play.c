#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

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

int main(int argc, char **argv) {
    unsigned int rate = (argc >= 2) ? (unsigned int)atoi(argv[1]) : 44100u;
    if (rate < 8000 || rate > 192000) rate = 44100;

    void *lib = dlopen("/usr/lib/libasound.so.2", RTLD_LAZY);
    if (!lib) lib = dlopen("libasound.so.2", RTLD_LAZY);
    if (!lib) return 1;

    int (*p_open)(void **, const char *, int, int) = dlsym(lib, "snd_pcm_open");
    int (*p_set)(void *, int, int, unsigned int, unsigned int, int, unsigned int) = dlsym(lib, "snd_pcm_set_params");
    long (*p_writei)(void *, const void *, unsigned long) = dlsym(lib, "snd_pcm_writei");
    int (*p_recover)(void *, int, int) = dlsym(lib, "snd_pcm_recover");
    int (*p_drain)(void *) = dlsym(lib, "snd_pcm_drain");
    int (*p_close)(void *) = dlsym(lib, "snd_pcm_close");
    if (!p_open || !p_set || !p_writei || !p_recover || !p_close) return 2;

    void *pcm = NULL;
    if (p_open(&pcm, "hw:0,0", 0, 0) != 0) return 3;
    if (p_set(pcm, 2, 3, 2, rate, 1, 60000) != 0) { p_close(pcm); return 4; }

    int16_t buf[1024];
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

        if ((chunks++ % 16) == 0) vol = read_vol();
        int32_t gain = (vol <= 0) ? 0 : ((vol * vol * 224) / 225);
        for (size_t i = 0; i < frames * 2; i++) {
            buf[i] = (int16_t)(((int32_t)buf[i] * gain) >> 8);
        }

        size_t off = 0;
        while (off < frames) {
            long w = p_writei(pcm, buf + off * 2, (unsigned long)(frames - off));
            if (w < 0) {
                if (p_recover(pcm, (int)w, 1) < 0) break;
            } else if (w == 0) {
                break;
            } else {
                off += (size_t)w;
            }
        }
    }

    if (p_drain) p_drain(pcm);
    p_close(pcm);
    dlclose(lib);
    return 0;
}
