#define _GNU_SOURCE
#include <arm_neon.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define BUF_BYTES (64u * 1024u * 1024u)
#define NUM_THREADS 4

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

typedef struct {
    const uint8_t *base;
    size_t len;
    int mode;
    uint64_t sink;
} WorkerArg;

static void *mem_worker(void *p) {
    WorkerArg *a = (WorkerArg *)p;
    const uint8_t *ptr = a->base;
    size_t n = a->len;
    uint32x4_t acc = vdupq_n_u32(0);

    if (a->mode == 0) {
        for (size_t i = 0; i < n; i += 64) {
            uint8x16_t v0 = vld1q_u8(ptr + i);
            uint8x16_t v1 = vld1q_u8(ptr + i + 16);
            uint8x16_t v2 = vld1q_u8(ptr + i + 32);
            uint8x16_t v3 = vld1q_u8(ptr + i + 48);
            uint16x8_t s0 = vaddl_u8(vget_low_u8(v0), vget_high_u8(v1));
            uint16x8_t s1 = vaddl_u8(vget_low_u8(v2), vget_high_u8(v3));
            acc = vpadalq_u16(acc, vaddq_u16(s0, s1));
        }
    } else if (a->mode == 1) {
        int8x16_t act = vdupq_n_s8(3);
        int32x4_t iacc = vdupq_n_s32(0);
        uint8x16_t mask = vdupq_n_u8(0x0F);
        int8x16_t bias = vdupq_n_s8(8);
        for (size_t i = 0; i < n; i += 16) {
            uint8x16_t raw = vld1q_u8(ptr + i);
            int8x16_t lo = vsubq_s8(vreinterpretq_s8_u8(vandq_u8(raw, mask)), bias);
            int8x16_t hi = vsubq_s8(vreinterpretq_s8_u8(vshrq_n_u8(raw, 4)), bias);
            int16x8_t p0 = vmull_s8(vget_low_s8(lo), vget_low_s8(act));
            int16x8_t p1 = vmull_s8(vget_high_s8(lo), vget_high_s8(act));
            int16x8_t p2 = vmull_s8(vget_low_s8(hi), vget_low_s8(act));
            int16x8_t p3 = vmull_s8(vget_high_s8(hi), vget_high_s8(act));
            iacc = vpadalq_s16(iacc, vaddq_s16(vaddq_s16(p0, p1), vaddq_s16(p2, p3)));
        }
        acc = vreinterpretq_u32_s32(iacc);
    } else {
        int16x8_t act = vdupq_n_s16(7);
        int16x8_t pos = vdupq_n_s16(0);
        int16x8_t neg = vdupq_n_s16(0);
        uint8x16_t m0 = vdupq_n_u8(0x03);
        uint8x16_t one = vdupq_n_u8(1);
        uint8x16_t two = vdupq_n_u8(2);
        for (size_t i = 0; i < n; i += 16) {
            uint8x16_t raw = vld1q_u8(ptr + i);
            for (int k = 0; k < 4; k++) {
                uint8x16_t t = vandq_u8(raw, m0);
                uint8x16_t is_p = vceqq_u8(t, one);
                uint8x16_t is_n = vceqq_u8(t, two);
                pos = vaddq_s16(pos, vandq_s16(act, vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(is_p)))));
                neg = vaddq_s16(neg, vandq_s16(act, vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(is_n)))));
                raw = vshrq_n_u8(raw, 2);
            }
        }
        acc = vpadalq_u16(acc, vreinterpretq_u16_s16(vsubq_s16(pos, neg)));
    }

    uint32_t out[4];
    vst1q_u32(out, acc);
    a->sink = (uint64_t)out[0] + out[1] + out[2] + out[3];
    return NULL;
}

static double run_mem_bench(const uint8_t *buf, int threads, int mode, int iters) {
    pthread_t th[NUM_THREADS];
    WorkerArg args[NUM_THREADS];
    size_t chunk = BUF_BYTES / (size_t)threads;

    double t0 = now_sec();
    for (int it = 0; it < iters; it++) {
        for (int i = 0; i < threads; i++) {
            args[i].base = buf + i * chunk;
            args[i].len = chunk;
            args[i].mode = mode;
            args[i].sink = 0;
            pthread_create(&th[i], NULL, mem_worker, &args[i]);
        }
        for (int i = 0; i < threads; i++) pthread_join(th[i], NULL);
    }
    double dt = now_sec() - t0;
    return ((double)BUF_BYTES * (double)iters) / (1024.0 * 1024.0 * dt);
}

static void bench_emmc(const char *path) {
    int fd = open(path, O_CREAT | O_RDWR | O_TRUNC, 0644);
    if (fd < 0) {
        printf("eMMC: cannot open %s\n", path);
        return;
    }
    uint8_t *block = malloc(1024 * 1024);
    memset(block, 0xA5, 1024 * 1024);
    for (int i = 0; i < 64; i++) {
        if (write(fd, block, 1024 * 1024) != 1024 * 1024) break;
    }
    fsync(fd);
    close(fd);

    int dc = open("/proc/sys/vm/drop_caches", O_WRONLY);
    if (dc >= 0) {
        (void)write(dc, "3\n", 2);
        close(dc);
    }

    fd = open(path, O_RDONLY);
    double t0 = now_sec();
    size_t total = 0;
    while (1) {
        ssize_t r = read(fd, block, 1024 * 1024);
        if (r <= 0) break;
        total += (size_t)r;
    }
    double dt = now_sec() - t0;
    printf("eMMC seq read (%zu MB): %.1f MB/s\n", total / (1024 * 1024),
           ((double)total / (1024.0 * 1024.0)) / dt);

    if (dc >= 0) {
        dc = open("/proc/sys/vm/drop_caches", O_WRONLY);
        if (dc >= 0) { (void)write(dc, "3\n", 2); close(dc); }
    }
    uint8_t page[4096];
    uint32_t rng = 0x12345678u;
    int ops = 1000;
    t0 = now_sec();
    for (int i = 0; i < ops; i++) {
        rng = rng * 1664525u + 1013904223u;
        off_t off = (off_t)((rng % 16384u) * 4096u);
        (void)pread(fd, page, sizeof(page), off);
    }
    dt = now_sec() - t0;
    printf("eMMC random 4KB pread (%d ops): %.0f IOPS (%.2f ms/read, %.1f MB/s)\n",
           ops, (double)ops / dt, (dt * 1000.0) / (double)ops,
           ((double)ops * 4.0) / (1024.0 * dt));

    close(fd);
    free(block);
    unlink(path);
}

int main(void) {
    uint8_t *buf = NULL;
    if (posix_memalign((void **)&buf, 64, BUF_BYTES) != 0) return 1;
    for (size_t i = 0; i < BUF_BYTES; i += 4096) buf[i] = (uint8_t)(i >> 12);

    double bw1 = run_mem_bench(buf, 1, 0, 4);
    double bw4 = run_mem_bench(buf, 4, 0, 6);
    double q4  = run_mem_bench(buf, 4, 1, 4);
    double ter = run_mem_bench(buf, 4, 2, 4);

    printf("RAM NEON read (1 core):  %.1f MB/s\n", bw1);
    printf("RAM NEON read (4 cores): %.1f MB/s\n", bw4);
    printf("NEON Q4_0 matvec (4c):   %.1f MB/s (%.2f B params/s)\n", q4, (q4 * 2.0) / 1000.0);
    printf("NEON Ternary 2b (4c):    %.1f MB/s (%.2f B params/s)\n", ter, (ter * 4.0) / 1000.0);

    free(buf);
    bench_emmc("/mnt/internal/.bench_tmp");
    return 0;
}
