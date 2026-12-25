#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "libnsfb.h"
#include "libnsfb_event.h"
#include "libnsfb_plot.h"
#include "libnsfb_plot_util.h"
#include "libnsfb_cursor.h"

#include "nsfb.h"
#include "surface.h"
#include "plot.h"
#include "cursor.h"

#define UNUSED(x) ((x) = (x))
#define RETROID_IOCTL_ADD_GPIO 0x40046b01u
#define RETROID_IOCTL_ADD_ADC  0x40046b02u
#define RP2_GPIO_N 19
#define RP2_TOTAL_N 21

static const int RP2_GPIOS[RP2_GPIO_N] = {
    11, 12, 73, 71, 14, 15, 17, 18, 75, 21, 67, 20, 60, 1, 4, 22, 23, 25, 24
};

typedef struct {
    int fb_fd;
    struct fb_var_screeninfo vinfo;
    uint8_t *hw_mem;
    size_t hw_sz;
    int hw_line_len;
    int y_off;
    int rp2_fd;
    uint8_t base[RP2_TOTAL_N];
    uint8_t prev[RP2_GPIO_N];
    uint64_t hold_ms[RP2_GPIO_N];
    uint64_t last_pan_ms;
    int dirty_pan;
    int ptr_x;
    int ptr_y;
    double ptr_fx;
    double ptr_fy;
    uint64_t last_poll_ms;
    int ptr_init;
    nsfb_event_t evq[32];
    int ev_head;
    int ev_tail;
} Rp2State;

static uint64_t rp2_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static void rp2_ev_push(Rp2State *st, nsfb_event_t ev) {
    int next = (st->ev_tail + 1) & 31;
    if (next == st->ev_head) return;
    st->evq[st->ev_tail] = ev;
    st->ev_tail = next;
}

static bool rp2_ev_pop(Rp2State *st, nsfb_event_t *ev) {
    if (st->ev_head == st->ev_tail) return false;
    *ev = st->evq[st->ev_head];
    st->ev_head = (st->ev_head + 1) & 31;
    return true;
}

static void rp2_blit_box(nsfb_t *nsfb, const nsfb_bbox_t *box) {
    Rp2State *st = nsfb->surface_priv;
    if (!st || !st->hw_mem || !nsfb->ptr) return;
    int y0 = box ? box->y0 : 0;
    int y1 = box ? box->y1 : nsfb->height;
    if (y0 < 0) y0 = 0;
    if (y1 > nsfb->height) y1 = nsfb->height;
    int copy_bytes = nsfb->width * 4;
    if (copy_bytes > st->hw_line_len) copy_bytes = st->hw_line_len;
    for (int y = y0; y < y1; y++) {
        memcpy(st->hw_mem + (size_t)(st->y_off + y) * (size_t)st->hw_line_len,
               nsfb->ptr + (size_t)y * (size_t)nsfb->linelen,
               (size_t)copy_bytes);
    }
    uint64_t now = rp2_now_ms();
    if (now - st->last_pan_ms >= 16) {
        st->last_pan_ms = now;
        st->dirty_pan = 0;
        st->vinfo.yoffset = 0;
        st->vinfo.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
        ioctl(st->fb_fd, FBIOPAN_DISPLAY, &st->vinfo);
    } else {
        st->dirty_pan = 1;
    }
}

static void rp2_input_open(Rp2State *st) {
    st->rp2_fd = -1;
    for (int i = 0; i < 50; i++) {
        st->rp2_fd = open("/dev/retroid_input", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (st->rp2_fd >= 0) break;
        if (errno != EBUSY && errno != EINTR) return;
        usleep(10000);
    }
    if (st->rp2_fd < 0) return;
    for (int i = 0; i < RP2_GPIO_N; i++) {
        ioctl(st->rp2_fd, RETROID_IOCTL_ADD_GPIO, RP2_GPIOS[i]);
    }
    ioctl(st->rp2_fd, RETROID_IOCTL_ADD_ADC, 1);
    ioctl(st->rp2_fd, RETROID_IOCTL_ADD_ADC, 12);

    FILE *bf = fopen("/tmp/rp2_base", "rb");
    if (bf && fread(st->base, 1, RP2_TOTAL_N, bf) == RP2_TOTAL_N) {
        fclose(bf);
    } else {
        if (bf) fclose(bf);
        usleep(10000);
        ssize_t n = read(st->rp2_fd, st->base, RP2_TOTAL_N);
        if (n < RP2_GPIO_N) memset(st->base, 1, RP2_GPIO_N);
    }

    uint8_t cur[RP2_TOTAL_N];
    if (read(st->rp2_fd, cur, RP2_TOTAL_N) >= RP2_GPIO_N) {
        for (int i = 0; i < RP2_GPIO_N; i++) {
            st->prev[i] = (cur[i] != st->base[i]) ? 1 : 0;
        }
    }
}

static enum nsfb_key_code_e rp2_gpio_to_key(int idx) {
    switch (idx) {
    case 0:  return NSFB_KEY_UP;
    case 1:  return NSFB_KEY_DOWN;
    case 2:  return NSFB_KEY_LEFT;
    case 3:  return NSFB_KEY_RIGHT;
    case 4:  return NSFB_KEY_MOUSE_1;
    case 5:  return NSFB_KEY_BACKSPACE;
    case 8:  return NSFB_KEY_PAGEUP;
    case 9:  return NSFB_KEY_PAGEDOWN;
    case 10: return NSFB_KEY_MINUS;
    case 11: return NSFB_KEY_EQUALS;
    case 15: return NSFB_KEY_MOUSE_4;
    case 16: return NSFB_KEY_MOUSE_5;
    case 17: return NSFB_KEY_LEFT;
    case 18: return NSFB_KEY_RIGHT;
    default: return NSFB_KEY_UNKNOWN;
    }
}

static double rp2_stick_vel(int d) {
    int ad = (d < 0) ? -d : d;
    if (ad <= 16) return 0.0;
    double sgn = (d < 0) ? -1.0 : 1.0;
    double t = (double)(ad - 16) / 84.0;
    if (t > 1.0) t = 1.0;
    return sgn * (130.0 + 470.0 * t + 600.0 * t * t);
}

static void rp2_poll_hardware(nsfb_t *nsfb, Rp2State *st) {
    if (!st->ptr_init) {
        st->ptr_init = 1;
        nsfb_event_t mev;
        mev.type = NSFB_EVENT_MOVE_ABSOLUTE;
        mev.value.vector.x = st->ptr_x;
        mev.value.vector.y = st->ptr_y;
        mev.value.vector.z = 0;
        rp2_ev_push(st, mev);
    }
    if (st->rp2_fd < 0) return;

    uint8_t raw[RP2_TOTAL_N];
    ssize_t n = read(st->rp2_fd, raw, RP2_TOTAL_N);
    if (n < RP2_GPIO_N) return;

    uint64_t now = rp2_now_ms();
    for (int i = 0; i < RP2_GPIO_N; i++) {
        uint8_t pressed = (raw[i] != st->base[i]) ? 1 : 0;
        if (i == 14) {
            if (pressed && !st->prev[i]) {
                nsfb_event_t qev;
                qev.type = NSFB_EVENT_CONTROL;
                qev.value.controlcode = NSFB_CONTROL_QUIT;
                rp2_ev_push(st, qev);
            }
            st->prev[i] = pressed;
            continue;
        }
        enum nsfb_key_code_e kc = rp2_gpio_to_key(i);
        if (kc == NSFB_KEY_UNKNOWN) {
            st->prev[i] = pressed;
            continue;
        }
        if (pressed && !st->prev[i]) {
            nsfb_event_t kev;
            kev.type = NSFB_EVENT_KEY_DOWN;
            kev.value.keycode = kc;
            rp2_ev_push(st, kev);
            st->hold_ms[i] = now + ((i >= 15 && i <= 18) ? 45ULL : 220ULL);
        } else if (!pressed && st->prev[i]) {
            nsfb_event_t kev;
            kev.type = NSFB_EVENT_KEY_UP;
            kev.value.keycode = kc;
            rp2_ev_push(st, kev);
            st->hold_ms[i] = 0;
        } else if (pressed && kc != NSFB_KEY_MOUSE_1 && st->hold_ms[i] > 0 && now >= st->hold_ms[i]) {
            nsfb_event_t kev;
            kev.type = NSFB_EVENT_KEY_DOWN;
            kev.value.keycode = kc;
            rp2_ev_push(st, kev);
            st->hold_ms[i] = now + ((i >= 15 && i <= 18) ? 45ULL : 65ULL);
        }
        st->prev[i] = pressed;
    }

    double dt = (st->last_poll_ms > 0 && now > st->last_poll_ms)
                ? ((double)(now - st->last_poll_ms) / 1000.0) : 0.016;
    if (dt < 0.008) dt = 0.008;
    if (dt > 0.080) dt = 0.080;
    st->last_poll_ms = now;

    if (n >= RP2_TOTAL_N) {
        int bx = st->base[19] ? (int)st->base[19] : 128;
        int by = st->base[20] ? (int)st->base[20] : 128;
        int dx = bx - (int)raw[19];
        int dy = by - (int)raw[20];
        double vx = rp2_stick_vel(dx);
        double vy = rp2_stick_vel(dy);
        if (vx != 0.0 || vy != 0.0) {
            st->ptr_fx += vx * dt;
            st->ptr_fy += vy * dt;
            if (st->ptr_fx < 0.0) st->ptr_fx = 0.0;
            if (st->ptr_fy < 0.0) st->ptr_fy = 0.0;
            if (st->ptr_fx > (double)(nsfb->width - 1)) st->ptr_fx = (double)(nsfb->width - 1);
            if (st->ptr_fy > (double)(nsfb->height - 1)) st->ptr_fy = (double)(nsfb->height - 1);
            int nx = (int)(st->ptr_fx + 0.5);
            int ny = (int)(st->ptr_fy + 0.5);
            if (nx != st->ptr_x || ny != st->ptr_y) {
                st->ptr_x = nx;
                st->ptr_y = ny;
                nsfb_event_t mev;
                mev.type = NSFB_EVENT_MOVE_ABSOLUTE;
                mev.value.vector.x = nx;
                mev.value.vector.y = ny;
                mev.value.vector.z = 0;
                rp2_ev_push(st, mev);
            }
        }
    }
}

static int linux_defaults(nsfb_t *nsfb) {
    nsfb->width = 640;
    nsfb->height = 480;
    nsfb->format = NSFB_FMT_XBGR8888;
    select_plotters(nsfb);
    return 0;
}

static int linux_set_geometry(nsfb_t *nsfb, int width, int height, enum nsfb_format_e format) {
    if (width > 0) nsfb->width = width;
    if (height > 0) nsfb->height = height;
    if (format != NSFB_FMT_ANY) nsfb->format = format;
    select_plotters(nsfb);
    nsfb->linelen = nsfb->width * 4;
    return 0;
}

static int linux_initialise(nsfb_t *nsfb) {
    Rp2State *st = calloc(1, sizeof(Rp2State));
    if (!st) return -1;
    st->fb_fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (st->fb_fd < 0) {
        free(st);
        return -1;
    }
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    if (ioctl(st->fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0 ||
        ioctl(st->fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        close(st->fb_fd);
        free(st);
        return -1;
    }
    st->vinfo = vinfo;
    ioctl(st->fb_fd, FBIOBLANK, FB_BLANK_UNBLANK);
    st->hw_line_len = (int)finfo.line_length;
    st->hw_sz = (size_t)finfo.line_length * (size_t)vinfo.yres_virtual;
    if (st->hw_sz < (size_t)finfo.smem_len) st->hw_sz = (size_t)finfo.smem_len;
    st->hw_mem = mmap(NULL, st->hw_sz, PROT_READ | PROT_WRITE, MAP_SHARED, st->fb_fd, 0);
    if (st->hw_mem == MAP_FAILED) {
        close(st->fb_fd);
        free(st);
        return -1;
    }

    st->y_off = (vinfo.yres > 480) ? ((int)(vinfo.yres - 480) / 2) : 0;
    nsfb->width = 640;
    nsfb->height = 480;
    nsfb->format = (vinfo.red.offset == 0) ? NSFB_FMT_XBGR8888 : NSFB_FMT_XRGB8888;
    select_plotters(nsfb);
    nsfb->linelen = nsfb->width * 4;
    nsfb->ptr = calloc((size_t)nsfb->height, (size_t)nsfb->linelen);
    if (!nsfb->ptr) {
        munmap(st->hw_mem, st->hw_sz);
        close(st->fb_fd);
        free(st);
        return -1;
    }

    st->ptr_x = nsfb->width / 2;
    st->ptr_y = nsfb->height / 2;
    st->ptr_fx = (double)st->ptr_x;
    st->ptr_fy = (double)st->ptr_y;
    st->rp2_fd = -1;
    rp2_input_open(st);
    nsfb->surface_priv = st;
    return 0;
}

static int linux_finalise(nsfb_t *nsfb) {
    Rp2State *st = nsfb->surface_priv;
    if (st) {
        if (st->rp2_fd >= 0) close(st->rp2_fd);
        if (st->hw_mem && st->hw_mem != MAP_FAILED) munmap(st->hw_mem, st->hw_sz);
        if (st->fb_fd >= 0) close(st->fb_fd);
        free(st);
        nsfb->surface_priv = NULL;
    }
    free(nsfb->ptr);
    nsfb->ptr = NULL;
    return 0;
}

static int linux_claim(nsfb_t *nsfb, nsfb_bbox_t *box) {
    struct nsfb_cursor_s *cursor = nsfb->cursor;
    if (cursor && cursor->plotted && nsfb_plot_bbox_intersect(box, &cursor->loc)) {
        nsfb_cursor_clear(nsfb, cursor);
    }
    return 0;
}

static int linux_cursor(nsfb_t *nsfb, struct nsfb_cursor_s *cursor) {
    if (cursor && cursor->plotted) {
        nsfb_bbox_t redraw;
        nsfb_bbox_t fbarea = { 0, 0, nsfb->width, nsfb->height };
        nsfb_bbox_t loc_shift = cursor->loc;
        loc_shift.x0 -= cursor->hotspot_x;
        loc_shift.y0 -= cursor->hotspot_y;
        loc_shift.x1 -= cursor->hotspot_x;
        loc_shift.y1 -= cursor->hotspot_y;
        nsfb_plot_add_rect(&cursor->savloc, &loc_shift, &redraw);
        nsfb_plot_clip(&fbarea, &redraw);
        nsfb_cursor_clear(nsfb, cursor);
        nsfb_cursor_plot(nsfb, cursor);
        rp2_blit_box(nsfb, &redraw);
    }
    return true;
}

static int linux_update(nsfb_t *nsfb, nsfb_bbox_t *box) {
    struct nsfb_cursor_s *cursor = nsfb->cursor;
    if (cursor && !cursor->plotted) {
        nsfb_cursor_plot(nsfb, cursor);
    }
    rp2_blit_box(nsfb, box);
    return 0;
}

static bool linux_input(nsfb_t *nsfb, nsfb_event_t *event, int timeout) {
    Rp2State *st = nsfb->surface_priv;
    if (!st) return false;
    if (st->dirty_pan && (rp2_now_ms() - st->last_pan_ms) >= 16) {
        st->last_pan_ms = rp2_now_ms();
        st->dirty_pan = 0;
        st->vinfo.yoffset = 0;
        st->vinfo.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
        ioctl(st->fb_fd, FBIOPAN_DISPLAY, &st->vinfo);
    }
    if (rp2_ev_pop(st, event)) return true;

    uint64_t start = rp2_now_ms();
    while (1) {
        rp2_poll_hardware(nsfb, st);
        if (rp2_ev_pop(st, event)) return true;
        if (timeout == 0) return false;
        if (timeout > 0 && (int)(rp2_now_ms() - start) >= timeout) return false;
        usleep(16000);
    }
}

const nsfb_surface_rtns_t linux_rtns = {
    .defaults = linux_defaults,
    .initialise = linux_initialise,
    .finalise = linux_finalise,
    .input = linux_input,
    .claim = linux_claim,
    .update = linux_update,
    .cursor = linux_cursor,
    .geometry = linux_set_geometry,
};

NSFB_SURFACE_DEF(linux, NSFB_SURFACE_LINUX, &linux_rtns)
