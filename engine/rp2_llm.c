#define _GNU_SOURCE
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define BLOCK_Q4    64
#define Q4_BYTES    34
#define MAX_SEQ     512
#define MAX_THREADS 4

typedef struct __attribute__((packed)) {
    char magic[4];
    uint32_t version;
    uint32_t arch_id;
    uint32_t n_layers;
    uint32_t dim;
    uint32_t hidden_dim;
    uint32_t n_heads;
    uint32_t n_kv_heads;
    uint32_t head_dim;
    uint32_t vocab_size;
    uint32_t bos_id;
    uint32_t eos_id;
    float rope_theta;
    float rms_eps;
    uint32_t has_qk_norm;
    uint32_t has_rope_freqs;
} Rp2Header;

typedef struct {
    float d;
    int8_t qs[BLOCK_Q4];
} BlockQ8;

typedef struct {
    const uint8_t *w;
    const BlockQ8 *x;
    float *out;
    int in_dim;
    int out_dim;
} MatvecJob;

typedef struct {
    pthread_t th[MAX_THREADS];
    int n_threads;
    volatile uint32_t gen;
    volatile uint32_t done;
    volatile int stop;
    MatvecJob job;
} SpinPool;

static float FP16_LUT[65536];

static void init_fp16_lut(void) {
    for (uint32_t h = 0; h < 65536; h++) {
        uint32_t s = (h >> 15) & 1u;
        uint32_t e = (h >> 10) & 31u;
        uint32_t m = h & 1023u;
        uint32_t f;
        if (e == 0) {
            if (m == 0) f = s << 31;
            else {
                e = 1;
                while ((m & 1024u) == 0) { m <<= 1; e--; }
                m &= 1023u;
                f = (s << 31) | ((e + 112u) << 23) | (m << 13);
            }
        } else if (e == 31) {
            f = (s << 31) | (255u << 23) | (m << 13);
        } else {
            f = (s << 31) | ((e + 112u) << 23) | (m << 13);
        }
        float val;
        memcpy(&val, &f, 4);
        FP16_LUT[h] = val;
    }
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void quantize_x_q8(const float *x, BlockQ8 *xq, int n) {
    int nb = n / BLOCK_Q4;
    for (int b = 0; b < nb; b++) {
        const float *src = x + b * BLOCK_Q4;
        float amax = 0.0f;
        for (int i = 0; i < BLOCK_Q4; i++) {
            float v = fabsf(src[i]);
            if (v > amax) amax = v;
        }
        float d = amax > 0.0f ? amax / 127.0f : 0.0f;
        float id = d > 0.0f ? 1.0f / d : 0.0f;
        xq[b].d = d;
        for (int i = 0; i < BLOCK_Q4; i++) {
            int q = (int)lrintf(src[i] * id);
            if (q > 127) q = 127;
            if (q < -127) q = -127;
            xq[b].qs[i] = (int8_t)q;
        }
    }
}

static void matvec_slice(const MatvecJob *job, int r0, int r1) {
    int nb = job->in_dim / BLOCK_Q4;
    size_t row_bytes = (size_t)nb * Q4_BYTES;
    const BlockQ8 *xq = job->x;

#ifdef __ARM_NEON
    const uint8x16_t mask = vdupq_n_u8(0x0F);
    const int8x16_t bias = vdupq_n_s8(8);

    int r = r0;
    for (; r + 1 < r1; r += 2) {
        const uint8_t *w0 = job->w + (size_t)r * row_bytes;
        const uint8_t *w1 = w0 + row_bytes;
        float acc0 = 0.0f;
        float acc1 = 0.0f;

        for (int b = 0; b < nb; b++) {
            const uint8_t *p0 = w0 + (size_t)b * Q4_BYTES;
            const uint8_t *p1 = w1 + (size_t)b * Q4_BYTES;
            __builtin_prefetch(p0 + 136, 0, 0);
            __builtin_prefetch(p1 + 136, 0, 0);

            uint16_t s0_h = (uint16_t)(p0[0] | ((uint16_t)p0[1] << 8));
            uint16_t s1_h = (uint16_t)(p1[0] | ((uint16_t)p1[1] << 8));
            float xd = xq[b].d;

            int8x16_t x0 = vld1q_s8(xq[b].qs + 0);
            int8x16_t x1 = vld1q_s8(xq[b].qs + 16);
            int8x16_t x2 = vld1q_s8(xq[b].qs + 32);
            int8x16_t x3 = vld1q_s8(xq[b].qs + 48);

            uint8x16_t q0a = vld1q_u8(p0 + 2);
            uint8x16_t q0b = vld1q_u8(p0 + 18);
            int8x16_t a0 = vsubq_s8(vreinterpretq_s8_u8(vandq_u8(q0a, mask)), bias);
            int8x16_t a1 = vsubq_s8(vreinterpretq_s8_u8(vandq_u8(q0b, mask)), bias);
            int8x16_t a2 = vsubq_s8(vreinterpretq_s8_u8(vshrq_n_u8(q0a, 4)), bias);
            int8x16_t a3 = vsubq_s8(vreinterpretq_s8_u8(vshrq_n_u8(q0b, 4)), bias);

            int16x8_t m0 = vmull_s8(vget_low_s8(a0), vget_low_s8(x0));
            m0 = vmlal_s8(m0, vget_high_s8(a0), vget_high_s8(x0));
            m0 = vmlal_s8(m0, vget_low_s8(a1), vget_low_s8(x1));
            m0 = vmlal_s8(m0, vget_high_s8(a1), vget_high_s8(x1));

            int16x8_t m1 = vmull_s8(vget_low_s8(a2), vget_low_s8(x2));
            m1 = vmlal_s8(m1, vget_high_s8(a2), vget_high_s8(x2));
            m1 = vmlal_s8(m1, vget_low_s8(a3), vget_low_s8(x3));
            m1 = vmlal_s8(m1, vget_high_s8(a3), vget_high_s8(x3));

            int32x4_t sum0 = vpadalq_s16(vpaddlq_s16(m0), m1);
            int32x2_t psum0 = vadd_s32(vget_low_s32(sum0), vget_high_s32(sum0));
            int32_t isum0 = vget_lane_s32(vpadd_s32(psum0, psum0), 0);
            acc0 += (float)isum0 * FP16_LUT[s0_h] * xd;

            uint8x16_t q1a = vld1q_u8(p1 + 2);
            uint8x16_t q1b = vld1q_u8(p1 + 18);
            int8x16_t b0 = vsubq_s8(vreinterpretq_s8_u8(vandq_u8(q1a, mask)), bias);
            int8x16_t b1 = vsubq_s8(vreinterpretq_s8_u8(vandq_u8(q1b, mask)), bias);
            int8x16_t b2 = vsubq_s8(vreinterpretq_s8_u8(vshrq_n_u8(q1a, 4)), bias);
            int8x16_t b3 = vsubq_s8(vreinterpretq_s8_u8(vshrq_n_u8(q1b, 4)), bias);

            int16x8_t n0 = vmull_s8(vget_low_s8(b0), vget_low_s8(x0));
            n0 = vmlal_s8(n0, vget_high_s8(b0), vget_high_s8(x0));
            n0 = vmlal_s8(n0, vget_low_s8(b1), vget_low_s8(x1));
            n0 = vmlal_s8(n0, vget_high_s8(b1), vget_high_s8(x1));

            int16x8_t n1 = vmull_s8(vget_low_s8(b2), vget_low_s8(x2));
            n1 = vmlal_s8(n1, vget_high_s8(b2), vget_high_s8(x2));
            n1 = vmlal_s8(n1, vget_low_s8(b3), vget_low_s8(x3));
            n1 = vmlal_s8(n1, vget_high_s8(b3), vget_high_s8(x3));

            int32x4_t sum1 = vpadalq_s16(vpaddlq_s16(n0), n1);
            int32x2_t psum1 = vadd_s32(vget_low_s32(sum1), vget_high_s32(sum1));
            int32_t isum1 = vget_lane_s32(vpadd_s32(psum1, psum1), 0);
            acc1 += (float)isum1 * FP16_LUT[s1_h] * xd;
        }
        job->out[r] = acc0;
        job->out[r + 1] = acc1;
    }
    for (; r < r1; r++) {
        const uint8_t *w0 = job->w + (size_t)r * row_bytes;
        float acc0 = 0.0f;
        for (int b = 0; b < nb; b++) {
            const uint8_t *p0 = w0 + (size_t)b * Q4_BYTES;
            uint16_t s0_h = (uint16_t)(p0[0] | ((uint16_t)p0[1] << 8));
            int8x16_t x0 = vld1q_s8(xq[b].qs + 0);
            int8x16_t x1 = vld1q_s8(xq[b].qs + 16);
            int8x16_t x2 = vld1q_s8(xq[b].qs + 32);
            int8x16_t x3 = vld1q_s8(xq[b].qs + 48);
            uint8x16_t q0a = vld1q_u8(p0 + 2);
            uint8x16_t q0b = vld1q_u8(p0 + 18);
            int8x16_t a0 = vsubq_s8(vreinterpretq_s8_u8(vandq_u8(q0a, mask)), bias);
            int8x16_t a1 = vsubq_s8(vreinterpretq_s8_u8(vandq_u8(q0b, mask)), bias);
            int8x16_t a2 = vsubq_s8(vreinterpretq_s8_u8(vshrq_n_u8(q0a, 4)), bias);
            int8x16_t a3 = vsubq_s8(vreinterpretq_s8_u8(vshrq_n_u8(q0b, 4)), bias);
            int16x8_t m0 = vmull_s8(vget_low_s8(a0), vget_low_s8(x0));
            m0 = vmlal_s8(m0, vget_high_s8(a0), vget_high_s8(x0));
            m0 = vmlal_s8(m0, vget_low_s8(a1), vget_low_s8(x1));
            m0 = vmlal_s8(m0, vget_high_s8(a1), vget_high_s8(x1));
            int16x8_t m1 = vmull_s8(vget_low_s8(a2), vget_low_s8(x2));
            m1 = vmlal_s8(m1, vget_high_s8(a2), vget_high_s8(x2));
            m1 = vmlal_s8(m1, vget_low_s8(a3), vget_low_s8(x3));
            m1 = vmlal_s8(m1, vget_high_s8(a3), vget_high_s8(x3));
            int32x4_t sum0 = vpadalq_s16(vpaddlq_s16(m0), m1);
            int32x2_t psum0 = vadd_s32(vget_low_s32(sum0), vget_high_s32(sum0));
            int32_t isum0 = vget_lane_s32(vpadd_s32(psum0, psum0), 0);
            acc0 += (float)isum0 * FP16_LUT[s0_h] * xq[b].d;
        }
        job->out[r] = acc0;
    }
#else
    for (int r = r0; r < r1; r++) {
        const uint8_t *w0 = job->w + (size_t)r * row_bytes;
        float acc = 0.0f;
        for (int b = 0; b < nb; b++) {
            const uint8_t *p = w0 + (size_t)b * Q4_BYTES;
            uint16_t sh = (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
            int32_t isum = 0;
            for (int i = 0; i < 32; i++) {
                uint8_t byte = p[2 + i];
                int8_t lo = (int8_t)(byte & 0x0F) - 8;
                int8_t hi = (int8_t)(byte >> 4) - 8;
                isum += (int32_t)lo * xq[b].qs[i] + (int32_t)hi * xq[b].qs[32 + i];
            }
            acc += (float)isum * FP16_LUT[sh] * xq[b].d;
        }
        job->out[r] = acc;
    }
#endif
}

typedef struct {
    SpinPool *pool;
    int tid;
} PoolArg;

static void *pool_worker(void *p) {
    PoolArg *pa = (PoolArg *)p;
    SpinPool *pool = pa->pool;
    int tid = pa->tid;
    uint32_t local_gen = 0;
    while (1) {
        int spins = 0;
        while (__atomic_load_n(&pool->gen, __ATOMIC_ACQUIRE) == local_gen) {
            if (__atomic_load_n(&pool->stop, __ATOMIC_RELAXED)) return NULL;
            if (++spins > 20000) usleep(1000);
        }
        local_gen++;
        int n = pool->job.out_dim;
        int nt = pool->n_threads;
        int r0 = (n * tid) / nt;
        int r1 = (n * (tid + 1)) / nt;
        matvec_slice(&pool->job, r0, r1);
        __atomic_fetch_add(&pool->done, 1, __ATOMIC_ACQ_REL);
    }
}

static void pool_init(SpinPool *pool, int n_threads) {
    memset(pool, 0, sizeof(*pool));
    if (n_threads < 1) n_threads = 1;
    if (n_threads > MAX_THREADS) n_threads = MAX_THREADS;
    pool->n_threads = n_threads;
    static PoolArg pargs[MAX_THREADS];
    for (int i = 1; i < n_threads; i++) {
        pargs[i].pool = pool;
        pargs[i].tid = i;
        pthread_create(&pool->th[i], NULL, pool_worker, &pargs[i]);
    }
}

static void pool_destroy(SpinPool *pool) {
    __atomic_store_n(&pool->stop, 1, __ATOMIC_RELEASE);
    for (int i = 1; i < pool->n_threads; i++) {
        pthread_join(pool->th[i], NULL);
    }
}

static void pool_matvec(SpinPool *pool, float *out, const BlockQ8 *xq, const uint8_t *w, int in_dim, int out_dim) {
    pool->job.w = w;
    pool->job.x = xq;
    pool->job.out = out;
    pool->job.in_dim = in_dim;
    pool->job.out_dim = out_dim;
    __atomic_store_n(&pool->done, 0, __ATOMIC_RELAXED);
    __atomic_fetch_add(&pool->gen, 1, __ATOMIC_ACQ_REL);

    int r1 = out_dim / pool->n_threads;
    matvec_slice(&pool->job, 0, r1);

    uint32_t expected = (uint32_t)(pool->n_threads - 1);
    while (__atomic_load_n(&pool->done, __ATOMIC_ACQUIRE) < expected) {
    }
}

static void rmsnorm(float *out, const float *x, const float *w, int n, float eps) {
    float ss = 0.0f;
    for (int i = 0; i < n; i++) ss += x[i] * x[i];
    ss = 1.0f / sqrtf(ss / (float)n + eps);
    for (int i = 0; i < n; i++) out[i] = x[i] * ss * w[i];
}

static void dequant_emb_row(float *out, const uint8_t *emb, int tok, int dim) {
    int nb = dim / BLOCK_Q4;
    const uint8_t *row = emb + (size_t)tok * (size_t)nb * Q4_BYTES;
    for (int b = 0; b < nb; b++) {
        const uint8_t *p = row + (size_t)b * Q4_BYTES;
        uint16_t sh = (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
        float d = FP16_LUT[sh];
        float *dst = out + b * BLOCK_Q4;
        for (int i = 0; i < 32; i++) {
            uint8_t byte = p[2 + i];
            dst[i]      = (float)((int)(byte & 0x0F) - 8) * d;
            dst[32 + i] = (float)((int)(byte >> 4) - 8) * d;
        }
    }
}

typedef struct {
    const float *attn_norm;
    const float *ffn_norm;
    const float *q_norm;
    const float *k_norm;
    const uint8_t *wq;
    const uint8_t *wk;
    const uint8_t *wv;
    const uint8_t *wo;
    const uint8_t *w_gate;
    const uint8_t *w_up;
    const uint8_t *w_down;
} LayerPtrs;

typedef struct {
    int fd;
    uint8_t *map;
    size_t map_size;
    Rp2Header h;
    char **vocab;
    const float *rope_freqs;
    const float *out_norm;
    const uint8_t *emb;
    LayerPtrs *layers;
} Rp2Model;

static int load_model(Rp2Model *m, const char *path) {
    memset(m, 0, sizeof(*m));
    m->fd = open(path, O_RDONLY);
    if (m->fd < 0) return -1;
    struct stat st;
    if (fstat(m->fd, &st) < 0) return -1;
    m->map_size = (size_t)st.st_size;
    m->map = mmap(NULL, m->map_size, PROT_READ, MAP_SHARED, m->fd, 0);
    if (m->map == MAP_FAILED) return -1;
    madvise(m->map, m->map_size, MADV_WILLNEED);

    const uint8_t *p = m->map;
    memcpy(&m->h, p, sizeof(Rp2Header));
    if (memcmp(m->h.magic, "RP2M", 4) != 0) return -1;
    p += sizeof(Rp2Header);

    uint32_t vocab_bytes = *(const uint32_t *)p;
    p += 4;
    const uint8_t *vp = p;
    m->vocab = calloc(m->h.vocab_size, sizeof(char *));
    for (uint32_t i = 0; i < m->h.vocab_size; i++) {
        uint16_t len = (uint16_t)(vp[0] | ((uint16_t)vp[1] << 8));
        vp += 2;
        m->vocab[i] = malloc((size_t)len + 1);
        memcpy(m->vocab[i], vp, len);
        m->vocab[i][len] = '\0';
        vp += len;
    }
    p += vocab_bytes;
    size_t off = (size_t)(p - m->map);
    off = (off + 63u) & ~63u;
    p = m->map + off;

    if (m->h.has_rope_freqs) {
        m->rope_freqs = (const float *)p;
        p += (size_t)(m->h.head_dim / 2) * sizeof(float);
    }
    m->out_norm = (const float *)p;
    p += (size_t)m->h.dim * sizeof(float);

    m->layers = calloc(m->h.n_layers, sizeof(LayerPtrs));
    for (uint32_t l = 0; l < m->h.n_layers; l++) {
        m->layers[l].attn_norm = (const float *)p; p += (size_t)m->h.dim * sizeof(float);
        m->layers[l].ffn_norm  = (const float *)p; p += (size_t)m->h.dim * sizeof(float);
        if (m->h.has_qk_norm) {
            m->layers[l].q_norm = (const float *)p; p += (size_t)m->h.head_dim * sizeof(float);
            m->layers[l].k_norm = (const float *)p; p += (size_t)m->h.head_dim * sizeof(float);
        }
    }

    off = (size_t)(p - m->map);
    off = (off + 63u) & ~63u;
    p = m->map + off;

    size_t dim = m->h.dim;
    size_t hd = m->h.head_dim;
    size_t q_dim = (size_t)m->h.n_heads * hd;
    size_t kv_dim = (size_t)m->h.n_kv_heads * hd;
    size_t hid = m->h.hidden_dim;

    m->emb = p;
    p += (size_t)m->h.vocab_size * (dim / BLOCK_Q4) * Q4_BYTES;

    for (uint32_t l = 0; l < m->h.n_layers; l++) {
        m->layers[l].wq = p;     p += q_dim  * (dim / BLOCK_Q4) * Q4_BYTES;
        m->layers[l].wk = p;     p += kv_dim * (dim / BLOCK_Q4) * Q4_BYTES;
        m->layers[l].wv = p;     p += kv_dim * (dim / BLOCK_Q4) * Q4_BYTES;
        m->layers[l].wo = p;     p += dim    * (q_dim / BLOCK_Q4) * Q4_BYTES;
        m->layers[l].w_gate = p; p += hid    * (dim / BLOCK_Q4) * Q4_BYTES;
        m->layers[l].w_up   = p; p += hid    * (dim / BLOCK_Q4) * Q4_BYTES;
        m->layers[l].w_down = p; p += dim    * (hid / BLOCK_Q4) * Q4_BYTES;
    }
    return 0;
}

typedef struct {
    float *x;
    float *xb;
    float *xb2;
    float *q;
    float *k;
    float *v;
    float *hb;
    float *hb2;
    float *att;
    float *logits;
    float *k_cache;
    float *v_cache;
    BlockQ8 *xq;
} RunState;

static void alloc_state(RunState *s, const Rp2Header *h) {
    size_t q_dim = (size_t)h->n_heads * h->head_dim;
    size_t kv_dim = (size_t)h->n_kv_heads * h->head_dim;
    size_t max_in = h->hidden_dim > q_dim ? h->hidden_dim : q_dim;
    if (h->dim > max_in) max_in = h->dim;

    s->x = calloc(h->dim, sizeof(float));
    s->xb = calloc(h->dim, sizeof(float));
    s->xb2 = calloc(q_dim, sizeof(float));
    s->q = calloc(q_dim, sizeof(float));
    s->k = calloc(kv_dim, sizeof(float));
    s->v = calloc(kv_dim, sizeof(float));
    s->hb = calloc(h->hidden_dim, sizeof(float));
    s->hb2 = calloc(h->hidden_dim, sizeof(float));
    s->att = calloc((size_t)h->n_heads * MAX_SEQ, sizeof(float));
    s->logits = calloc(h->vocab_size, sizeof(float));
    s->k_cache = calloc((size_t)h->n_layers * MAX_SEQ * kv_dim, sizeof(float));
    s->v_cache = calloc((size_t)h->n_layers * MAX_SEQ * kv_dim, sizeof(float));
    s->xq = calloc(max_in / BLOCK_Q4, sizeof(BlockQ8));
}

static void apply_rope(float *vec, int n_heads, int head_dim, int pos, float theta, const float *rope_freqs, int is_neox) {
    int half = head_dim / 2;
    for (int h = 0; h < n_heads; h++) {
        float *v = vec + h * head_dim;
        for (int j = 0; j < half; j++) {
            float freq = 1.0f / powf(theta, (float)(2 * j) / (float)head_dim);
            if (rope_freqs) freq /= rope_freqs[j];
            float ang = (float)pos * freq;
            float c = cosf(ang);
            float s = sinf(ang);
            if (is_neox) {
                float v0 = v[j];
                float v1 = v[j + half];
                v[j]        = v0 * c - v1 * s;
                v[j + half] = v0 * s + v1 * c;
            } else {
                float v0 = v[2 * j];
                float v1 = v[2 * j + 1];
                v[2 * j]     = v0 * c - v1 * s;
                v[2 * j + 1] = v0 * s + v1 * c;
            }
        }
    }
}

static void forward_token(Rp2Model *m, RunState *s, SpinPool *pool, int token, int pos, int need_logits) {
    const Rp2Header *h = &m->h;
    int dim = (int)h->dim;
    int hid = (int)h->hidden_dim;
    int hd = (int)h->head_dim;
    int nh = (int)h->n_heads;
    int nkv = (int)h->n_kv_heads;
    int q_dim = nh * hd;
    int kv_dim = nkv * hd;
    int kv_mul = nh / nkv;
    float inv_sqrt_hd = 1.0f / sqrtf((float)hd);

    dequant_emb_row(s->x, m->emb, token, dim);

    for (uint32_t l = 0; l < h->n_layers; l++) {
        const LayerPtrs *lp = &m->layers[l];
        rmsnorm(s->xb, s->x, lp->attn_norm, dim, h->rms_eps);
        quantize_x_q8(s->xb, s->xq, dim);

        pool_matvec(pool, s->q, s->xq, lp->wq, dim, q_dim);
        pool_matvec(pool, s->k, s->xq, lp->wk, dim, kv_dim);
        pool_matvec(pool, s->v, s->xq, lp->wv, dim, kv_dim);

        if (h->has_qk_norm) {
            for (int i = 0; i < nh; i++) rmsnorm(s->q + i * hd, s->q + i * hd, lp->q_norm, hd, h->rms_eps);
            for (int i = 0; i < nkv; i++) rmsnorm(s->k + i * hd, s->k + i * hd, lp->k_norm, hd, h->rms_eps);
        }

        apply_rope(s->q, nh, hd, pos, h->rope_theta, m->rope_freqs, h->arch_id == 1);
        apply_rope(s->k, nkv, hd, pos, h->rope_theta, m->rope_freqs, h->arch_id == 1);

        size_t loff = (size_t)l * MAX_SEQ * (size_t)kv_dim;
        memcpy(s->k_cache + loff + (size_t)pos * (size_t)kv_dim, s->k, (size_t)kv_dim * sizeof(float));
        memcpy(s->v_cache + loff + (size_t)pos * (size_t)kv_dim, s->v, (size_t)kv_dim * sizeof(float));

        for (int head = 0; head < nh; head++) {
            float *qh = s->q + head * hd;
            float *att = s->att + head * MAX_SEQ;
            int kvh = head / kv_mul;
            float max_a = -1e30f;

            for (int t = 0; t <= pos; t++) {
                const float *kh = s->k_cache + loff + (size_t)t * (size_t)kv_dim + kvh * hd;
                float score = 0.0f;
                for (int i = 0; i < hd; i++) score += qh[i] * kh[i];
                score *= inv_sqrt_hd;
                att[t] = score;
                if (score > max_a) max_a = score;
            }
            float sum = 0.0f;
            for (int t = 0; t <= pos; t++) {
                att[t] = expf(att[t] - max_a);
                sum += att[t];
            }
            float inv_sum = 1.0f / sum;
            float *oh = s->xb2 + head * hd;
            memset(oh, 0, (size_t)hd * sizeof(float));
            for (int t = 0; t <= pos; t++) {
                float a = att[t] * inv_sum;
                const float *vh = s->v_cache + loff + (size_t)t * (size_t)kv_dim + kvh * hd;
                for (int i = 0; i < hd; i++) oh[i] += a * vh[i];
            }
        }

        quantize_x_q8(s->xb2, s->xq, q_dim);
        pool_matvec(pool, s->xb, s->xq, lp->wo, q_dim, dim);
        for (int i = 0; i < dim; i++) s->x[i] += s->xb[i];

        rmsnorm(s->xb, s->x, lp->ffn_norm, dim, h->rms_eps);
        quantize_x_q8(s->xb, s->xq, dim);
        pool_matvec(pool, s->hb, s->xq, lp->w_gate, dim, hid);
        pool_matvec(pool, s->hb2, s->xq, lp->w_up, dim, hid);

        for (int i = 0; i < hid; i++) {
            float g = s->hb[i];
            s->hb[i] = (g / (1.0f + expf(-g))) * s->hb2[i];
        }

        quantize_x_q8(s->hb, s->xq, hid);
        pool_matvec(pool, s->xb, s->xq, lp->w_down, hid, dim);
        for (int i = 0; i < dim; i++) s->x[i] += s->xb[i];
    }

    if (need_logits) {
        rmsnorm(s->xb, s->x, m->out_norm, dim, h->rms_eps);
        quantize_x_q8(s->xb, s->xq, dim);
        pool_matvec(pool, s->logits, s->xq, m->emb, dim, (int)h->vocab_size);
    }
}

static int find_token(const Rp2Model *m, const char *s, size_t len) {
    for (uint32_t i = 0; i < m->h.vocab_size; i++) {
        if (strlen(m->vocab[i]) == len && memcmp(m->vocab[i], s, len) == 0) return (int)i;
    }
    return -1;
}

static int encode_greedy(const Rp2Model *m, const char *text, int *out, int max_out) {
    char buf[2048];
    size_t bi = 0;
    for (const char *p = text; *p && bi + 3 < sizeof(buf); p++) {
        if (*p == ' ') {
            buf[bi++] = (char)0xC4;
            buf[bi++] = (char)0xA0;
        } else if (*p == '\n') {
            buf[bi++] = (char)0xC4;
            buf[bi++] = (char)0x8A;
        } else {
            buf[bi++] = *p;
        }
    }
    buf[bi] = '\0';

    int n = 0;
    size_t pos = 0;
    while (pos < bi && n < max_out) {
        int best_id = -1;
        size_t best_len = 0;
        size_t max_try = bi - pos;
        if (max_try > 16) max_try = 16;
        for (size_t try_len = max_try; try_len >= 1; try_len--) {
            int id = find_token(m, buf + pos, try_len);
            if (id >= 0) {
                best_id = id;
                best_len = try_len;
                break;
            }
        }
        if (best_id >= 0) {
            out[n++] = best_id;
            pos += best_len;
        } else {
            pos++;
        }
    }
    return n;
}

static void print_token(const char *tok) {
    const unsigned char *p = (const unsigned char *)tok;
    while (*p) {
        if (p[0] == 0xC4 && p[1] == 0xA0) { putchar(' '); p += 2; }
        else if (p[0] == 0xC4 && p[1] == 0x8A) { putchar('\n'); p += 2; }
        else if (p[0] == 0xE2 && p[1] == 0x96 && p[2] == 0x81) { putchar(' '); p += 3; }
        else { putchar(*p); p++; }
    }
    fflush(stdout);
}

static int sample_argmax(const float *logits, uint32_t v) {
    int best = 0;
    float best_v = logits[0];
    for (uint32_t i = 1; i < v; i++) {
        if (logits[i] > best_v) { best_v = logits[i]; best = (int)i; }
    }
    return best;
}

static int sample_temp(float *logits, uint32_t v, float temp, uint64_t *rng) {
    if (temp <= 0.01f) return sample_argmax(logits, v);
    float max_v = logits[0];
    for (uint32_t i = 1; i < v; i++) if (logits[i] > max_v) max_v = logits[i];
    float sum = 0.0f;
    for (uint32_t i = 0; i < v; i++) {
        float p = expf((logits[i] - max_v) / temp);
        logits[i] = p;
        sum += p;
    }
    *rng = *rng * 6364136223846793005ULL + 1442695040888963407ULL;
    float r = (float)((*rng >> 33) & 0xFFFFFFu) / (float)0x1000000u * sum;
    float cdf = 0.0f;
    for (uint32_t i = 0; i < v; i++) {
        cdf += logits[i];
        if (cdf >= r) return (int)i;
    }
    return sample_argmax(logits, v);
}

static int encode_chat_turn(const Rp2Model *m, const char *prompt, int kv_pos, int *toks) {
    int n = 0;
    if (m->h.arch_id == 1) {
        int im_start = find_token(m, "<|im_start|>", 12);
        int im_end = find_token(m, "<|im_end|>", 10);
        if (im_start >= 0 && im_end >= 0) {
            if (kv_pos > 0) {
                toks[n++] = im_end;
                n += encode_greedy(m, "\n", toks + n, 4);
            }
            toks[n++] = im_start;
            n += encode_greedy(m, "user\n", toks + n, 16);
            n += encode_greedy(m, prompt, toks + n, 180);
            toks[n++] = im_end;
            n += encode_greedy(m, "\n", toks + n, 4);
            toks[n++] = im_start;
            n += encode_greedy(m, "assistant\n<think>\n\n</think>\n\n", toks + n, 32);
        }
    } else {
        int sh = find_token(m, "<|start_header_id|>", 19);
        int eh = find_token(m, "<|end_header_id|>", 17);
        int eot = find_token(m, "<|eot_id|>", 10);
        if (sh >= 0 && eh >= 0 && eot >= 0) {
            if (kv_pos == 0) toks[n++] = (int)m->h.bos_id;
            else toks[n++] = eot;
            toks[n++] = sh;
            n += encode_greedy(m, "user", toks + n, 8);
            toks[n++] = eh;
            n += encode_greedy(m, "\n\n", toks + n, 4);
            n += encode_greedy(m, prompt, toks + n, 180);
            toks[n++] = eot;
            toks[n++] = sh;
            n += encode_greedy(m, "assistant", toks + n, 8);
            toks[n++] = eh;
            n += encode_greedy(m, "\n\n", toks + n, 4);
        }
    }
    if (n == 0) {
        if (kv_pos == 0) toks[n++] = (int)m->h.bos_id;
        n += encode_greedy(m, prompt, toks + n, 200);
    }
    return n;
}

static void run_turn(Rp2Model *m, RunState *st, SpinPool *pool, int *kv_pos,
                     const char *prompt, int n_predict, float temp, uint64_t *rng,
                     int bench, double load_ms) {
    int prompt_toks[256];
    int n_prompt = encode_chat_turn(m, prompt, *kv_pos, prompt_toks);
    if (*kv_pos + n_prompt + 8 >= MAX_SEQ) {
        *kv_pos = 0;
        n_prompt = encode_chat_turn(m, prompt, 0, prompt_toks);
    }

    double t_pf0 = now_sec();
    for (int i = 0; i < n_prompt; i++) {
        forward_token(m, st, pool, prompt_toks[i], *kv_pos + i, i == n_prompt - 1);
    }
    *kv_pos += n_prompt;
    double pf_sec = now_sec() - t_pf0;

    int next = sample_temp(st->logits, m->h.vocab_size, temp, rng);
    int gen = 0;
    double t_gen0 = now_sec();

    for (int step = 0; step < n_predict && *kv_pos < MAX_SEQ - 2; step++) {
        if (next == (int)m->h.eos_id) break;
        if (m->h.arch_id == 1 && strcmp(m->vocab[next], "<|im_end|>") == 0) break;
        if (m->h.arch_id == 0 && strcmp(m->vocab[next], "<|eot_id|>") == 0) break;
        print_token(m->vocab[next]);
        gen++;
        if (step + 1 >= n_predict) { (*kv_pos)++; break; }
        forward_token(m, st, pool, next, *kv_pos, 1);
        (*kv_pos)++;
        next = sample_temp(st->logits, m->h.vocab_size, temp, rng);
    }
    double gen_sec = now_sec() - t_gen0;

    if (bench) {
        putchar('\n');
        fflush(stdout);
        fprintf(stderr, "[rp2-llm] load=%.1fms prefill=%d toks (%.2f tok/s) gen=%d toks (%.2f tok/s)\n",
                load_ms, n_prompt, (double)n_prompt / pf_sec, gen, gen > 0 ? (double)gen / gen_sec : 0.0);
    }
}

static void run_predict_next(Rp2Model *m, RunState *st, SpinPool *pool, const char *raw_prompt) {
    char clean[256];
    char prefix[32] = "";
    size_t rlen = strlen(raw_prompt);
    while (rlen > 0 && (raw_prompt[rlen - 1] == '\n' || raw_prompt[rlen - 1] == '\r')) rlen--;

    int trailing_sp = (rlen > 0 && raw_prompt[rlen - 1] == ' ');
    size_t ctx_len = rlen;
    if (trailing_sp) {
        while (ctx_len > 0 && raw_prompt[ctx_len - 1] == ' ') ctx_len--;
    } else {
        size_t sp = rlen;
        while (sp > 0 && raw_prompt[sp - 1] != ' ') sp--;
        if (sp > 0) {
            size_t plen = rlen - sp;
            if (plen >= sizeof(prefix)) plen = sizeof(prefix) - 1;
            for (size_t i = 0; i < plen; i++) {
                char c = raw_prompt[sp + i];
                if (c >= 'a' && c <= 'z') c = (char)(c - 32);
                prefix[i] = c;
            }
            prefix[plen] = '\0';
            ctx_len = sp;
            while (ctx_len > 0 && raw_prompt[ctx_len - 1] == ' ') ctx_len--;
        }
    }

    if (ctx_len >= sizeof(clean)) ctx_len = sizeof(clean) - 1;
    for (size_t i = 0; i < ctx_len; i++) {
        char c = raw_prompt[i];
        if (i == 0 && c >= 'a' && c <= 'z') c = (char)(c - 32);
        else if (i > 0 && c >= 'A' && c <= 'Z') c = (char)(c + 32);
        clean[i] = c;
    }
    clean[ctx_len] = '\0';
    if (ctx_len == 0) return;

    int toks[160];
    int n = 0;
    if (m->h.arch_id == 0) toks[n++] = (int)m->h.bos_id;
    n += encode_greedy(m, clean, toks + n, 140);
    if (n <= 0) return;

    for (int i = 0; i < n; i++) {
        forward_token(m, st, pool, toks[i], i, i == n - 1);
    }

    char top_words[3][24];
    float top_scores[3] = { -1e30f, -1e30f, -1e30f };
    int found = 0;
    size_t pre_len = strlen(prefix);

    for (uint32_t i = 0; i < m->h.vocab_size; i++) {
        float sc = st->logits[i];
        if (found == 3 && sc <= top_scores[2]) continue;
        const unsigned char *p = (const unsigned char *)m->vocab[i];
        if (p[0] == 0xC4 && p[1] == 0xA0) p += 2;
        else if (p[0] == 0xE2 && p[1] == 0x96 && p[2] == 0x81) p += 3;
        else if (p[0] == ' ') p += 1;
        else continue;

        char w[24];
        size_t wi = 0;
        int ok = 1;
        while (*p) {
            unsigned char c = *p++;
            if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32);
            if (c < 'A' || c > 'Z' || wi + 1 >= sizeof(w)) { ok = 0; break; }
            w[wi++] = (char)c;
        }
        w[wi] = '\0';
        if (!ok || wi < 2) continue;
        if (pre_len > 0 && (wi <= pre_len || strncmp(w, prefix, pre_len) != 0)) continue;

        int dup = -1;
        for (int k = 0; k < found; k++) {
            if (strcmp(top_words[k], w) == 0) { dup = k; break; }
        }
        if (dup >= 0) {
            if (sc > top_scores[dup]) {
                top_scores[dup] = sc;
                while (dup > 0 && top_scores[dup] > top_scores[dup - 1]) {
                    float ts = top_scores[dup - 1]; top_scores[dup - 1] = top_scores[dup]; top_scores[dup] = ts;
                    char tw[24]; memcpy(tw, top_words[dup - 1], 24); memcpy(top_words[dup - 1], top_words[dup], 24); memcpy(top_words[dup], tw, 24);
                    dup--;
                }
            }
            continue;
        }

        int pos = found < 3 ? found++ : 2;
        if (pos == 2 && sc <= top_scores[2]) continue;
        top_scores[pos] = sc;
        memcpy(top_words[pos], w, 24);
        while (pos > 0 && top_scores[pos] > top_scores[pos - 1]) {
            float ts = top_scores[pos - 1]; top_scores[pos - 1] = top_scores[pos]; top_scores[pos] = ts;
            char tw[24]; memcpy(tw, top_words[pos - 1], 24); memcpy(top_words[pos - 1], top_words[pos], 24); memcpy(top_words[pos], tw, 24);
            pos--;
        }
    }

    for (int i = 0; i < found; i++) {
        if (i > 0) putchar(' ');
        fputs(top_words[i], stdout);
    }
    putchar('\n');
    fflush(stdout);
}

int main(int argc, char **argv) {
    const char *model_path = NULL;
    const char *prompt = "Explain how an ARM CPU executes instructions in 3 concise bullet points.";
    int n_predict = 64;
    int n_threads = 4;
    float temp = 0.0f;
    int bench = 0;
    int interactive = 0;
    int predict_next = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) model_path = argv[++i];
        else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) prompt = argv[++i];
        else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) n_predict = atoi(argv[++i]);
        else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) n_threads = atoi(argv[++i]);
        else if (strcmp(argv[i], "--temp") == 0 && i + 1 < argc) temp = strtof(argv[++i], NULL);
        else if (strcmp(argv[i], "--bench") == 0) bench = 1;
        else if (strcmp(argv[i], "--interactive") == 0) interactive = 1;
        else if (strcmp(argv[i], "--predict-next") == 0) predict_next = 1;
    }
    if (!model_path) {
        fprintf(stderr, "Usage: %s -m <model.rp2m> [-p prompt] [-n tokens] [-t threads] [--temp f] [--bench] [--interactive]\n", argv[0]);
        return 1;
    }

    init_fp16_lut();
    double t_load0 = now_sec();
    Rp2Model m;
    if (load_model(&m, model_path) != 0) {
        fprintf(stderr, "Failed to load %s\n", model_path);
        return 1;
    }
    RunState st;
    alloc_state(&st, &m.h);
    SpinPool pool;
    pool_init(&pool, n_threads);
    double load_ms = (now_sec() - t_load0) * 1000.0;

    uint64_t rng = (uint64_t)time(NULL) ^ (uint64_t)getpid();
    int kv_pos = 0;

    if (predict_next) {
        run_predict_next(&m, &st, &pool, prompt);
    } else if (interactive) {
        putchar(4);
        fflush(stdout);
        char line[1024];
        while (fgets(line, sizeof(line), stdin) != NULL) {
            size_t len = strlen(line);
            while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
            if (strcmp(line, "/reset") == 0) {
                kv_pos = 0;
                putchar(4);
                fflush(stdout);
                continue;
            }
            if (len > 0) {
                run_turn(&m, &st, &pool, &kv_pos, line, n_predict, temp, &rng, 0, load_ms);
            }
            putchar(4);
            fflush(stdout);
        }
    } else {
        run_turn(&m, &st, &pool, &kv_pos, prompt, n_predict, temp, &rng, bench, load_ms);
        if (!bench) { putchar('\n'); fflush(stdout); }
    }

    pool_destroy(&pool);
    return 0;
}
