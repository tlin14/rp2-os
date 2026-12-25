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

static void fb_fill_grad_v(Framebuffer *fb, int x, int y, int w, int h,
                           const uint8_t top[3], const uint8_t bot[3]) {
    if (fb->headless || !fb->mem || w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int x1 = (x + w > fb->width) ? fb->width : (x + w);
    if (x0 >= x1) return;
    int den = h > 1 ? (h - 1) : 1;
    for (int r = 0; r < h; r++) {
        int py = y + r;
        if (py < 0 || py >= fb->height) continue;
        int fpy = py + fb->y_off;
        if (fpy < 0 || fpy >= fb->phys_height) continue;
        uint8_t cr = (uint8_t)(top[0] + ((bot[0] - top[0]) * r) / den);
        uint8_t cg = (uint8_t)(top[1] + ((bot[1] - top[1]) * r) / den);
        uint8_t cb = (uint8_t)(top[2] + ((bot[2] - top[2]) * r) / den);
        uint32_t col = pack_rgb(fb, cr, cg, cb);
        uint32_t *p = (uint32_t *)(fb->mem + (size_t)fpy * (size_t)fb->line_len) + x0;
        int cnt = x1 - x0;
        for (int i = 0; i < cnt; i++) p[i] = col;
    }
}

static void fb_fill_rrect_alpha(Framebuffer *fb, int x, int y, int w, int h, int rad,
                                const uint8_t rgb[3], uint8_t a) {
    if (fb->headless || !fb->mem || w <= 0 || h <= 0 || a == 0) return;
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    fb_fill_rect_alpha(fb, x + rad, y, w - 2 * rad, h, rgb, a);
    fb_fill_rect_alpha(fb, x, y + rad, rad, h - 2 * rad, rgb, a);
    fb_fill_rect_alpha(fb, x + w - rad, y + rad, rad, h - 2 * rad, rgb, a);
    float rf = (float)rad;
    for (int dy = 0; dy < rad; dy++) {
        for (int dx = 0; dx < rad; dx++) {
            float fx = rf - (float)dx - 0.5f;
            float fy = rf - (float)dy - 0.5f;
            float d = sqrtf(fx * fx + fy * fy);
            if (d <= rf + 0.5f) {
                float cov = (d <= rf - 0.5f) ? 1.0f : (rf + 0.5f - d);
                uint8_t pa = (uint8_t)(cov * (float)a);
                fb_blend_pixel(fb, x + dx, y + dy, rgb[0], rgb[1], rgb[2], pa);
                fb_blend_pixel(fb, x + w - 1 - dx, y + dy, rgb[0], rgb[1], rgb[2], pa);
                fb_blend_pixel(fb, x + dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], pa);
                fb_blend_pixel(fb, x + w - 1 - dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], pa);
            }
        }
    }
}

static void fb_draw_rrect_alpha(Framebuffer *fb, int x, int y, int w, int h, int rad,
                                const uint8_t rgb[3], uint8_t a) {
    if (fb->headless || !fb->mem || w <= 2 || h <= 2 || a == 0) return;
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    fb_fill_rect_alpha(fb, x + rad, y, w - 2 * rad, 1, rgb, a);
    fb_fill_rect_alpha(fb, x + rad, y + h - 1, w - 2 * rad, 1, rgb, a);
    fb_fill_rect_alpha(fb, x, y + rad, 1, h - 2 * rad, rgb, a);
    fb_fill_rect_alpha(fb, x + w - 1, y + rad, 1, h - 2 * rad, rgb, a);
    float rf = (float)rad;
    for (int dy = 0; dy < rad; dy++) {
        for (int dx = 0; dx < rad; dx++) {
            float fx = rf - (float)dx - 0.5f;
            float fy = rf - (float)dy - 0.5f;
            float d = fabsf(sqrtf(fx * fx + fy * fy) - (rf - 0.5f));
            if (d < 1.0f) {
                uint8_t pa = (uint8_t)((1.0f - d) * (float)a);
                fb_blend_pixel(fb, x + dx, y + dy, rgb[0], rgb[1], rgb[2], pa);
                fb_blend_pixel(fb, x + w - 1 - dx, y + dy, rgb[0], rgb[1], rgb[2], pa);
                fb_blend_pixel(fb, x + dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], pa);
                fb_blend_pixel(fb, x + w - 1 - dx, y + h - 1 - dy, rgb[0], rgb[1], rgb[2], pa);
            }
        }
    }
}

static int g_local_tz_offset_sec = -28800;
static char g_app_hint_title[64] = "";
static char g_app_hint_text[256] = "";
static int g_show_hint = 0;

static void app_set_hint(const char *title, const char *hint) {
    snprintf(g_app_hint_title, sizeof(g_app_hint_title), "%s", title ? title : "CONTROLS");
    snprintf(g_app_hint_text, sizeof(g_app_hint_text), "%s", hint ? hint : "HOME: Exit");
}

static void draw_app_hint_overlay(Framebuffer *fb) {
    const Theme *th = &THEMES[g_theme_idx];
    const uint8_t scrim[3] = { 0, 0, 0 };
    const uint8_t panel[3] = { 12, 16, 26 };
    const uint8_t pill_bg[3] = { 24, 34, 52 };
    const uint8_t white[3] = { 244, 248, 255 };
    const uint8_t soft[3] = { 164, 178, 202 };

    fb_fill_rect_alpha(fb, 0, 0, fb->width, fb->height, scrim, 165);

    char keys[12][24];
    char descs[12][48];
    int cnt = 0;
    int has_home = 0;
    const char *p = g_app_hint_text;
    while (*p && cnt < 12) {
        while (*p == ' ' || *p == '|') p++;
        if (!*p) break;
        const char *seg_end = p;
        while (*seg_end) {
            if (*seg_end == '|') break;
            if (seg_end[0] == ' ' && seg_end[1] == ' ') break;
            seg_end++;
        }
        const char *trim_end = seg_end;
        while (trim_end > p && trim_end[-1] == ' ') trim_end--;
        const char *colon = NULL;
        for (const char *q = p; q < trim_end; q++) {
            if (*q == ':') { colon = q; break; }
        }
        if (colon && colon > p) {
            size_t kl = (size_t)(colon - p);
            while (kl > 0 && p[kl - 1] == ' ') kl--;
            if (kl >= sizeof(keys[0])) kl = sizeof(keys[0]) - 1;
            memcpy(keys[cnt], p, kl);
            keys[cnt][kl] = '\0';
            const char *ds = colon + 1;
            while (ds < trim_end && *ds == ' ') ds++;
            size_t dl = (size_t)(trim_end - ds);
            if (dl >= sizeof(descs[0])) dl = sizeof(descs[0]) - 1;
            memcpy(descs[cnt], ds, dl);
            descs[cnt][dl] = '\0';
            if (strcasecmp(keys[cnt], "HOME") == 0) has_home = 1;
            cnt++;
        }
        p = seg_end;
        while (*p == ' ' || *p == '|') p++;
    }
    if (!has_home && cnt < 12) {
        snprintf(keys[cnt], sizeof(keys[cnt]), "HOME");
        snprintf(descs[cnt], sizeof(descs[cnt]), "Exit App");
        cnt++;
    }

    int rows = (cnt + 1) / 2;
    if (rows < 1) rows = 1;
    int mw = 524;
    int mh = 56 + rows * 38 + 42;
    if (mh > 432) mh = 432;
    int mx = (fb->width - mw) / 2;
    int my = (fb->height - mh) / 2;

    fb_fill_rrect_alpha(fb, mx, my, mw, mh, 14, panel, 240);
    fb_draw_rrect_alpha(fb, mx, my, mw, mh, 14, th->accent, 210);

    fb_draw_hd_text(fb, &FONT_MD, mx + 18, my + 14, 248, g_app_hint_title, th->accent);

    int bpct = -1, bchg = 0;
    read_battery_status(&bpct, &bchg);
    time_t now_t = time(NULL) + g_local_tz_offset_sec;
    struct tm *tm = gmtime(&now_t);
    int net = net_link_state();
    char stat_s[64];
    snprintf(stat_s, sizeof(stat_s), "%02d:%02d  |  %s  |  VOL %d%%  |  %d%%",
             tm ? tm->tm_hour : 12, tm ? tm->tm_min : 0,
             net == 1 ? "WI-FI" : (net == 2 ? "ETH" : "OFF"),
             (g_audio_vol * 100) / 15, bpct >= 0 ? bpct : 84);
    int sw = hd_text_width(&FONT_XS, stat_s);
    fb_draw_hd_text(fb, &FONT_XS, mx + mw - sw - 18, my + 18, sw + 4, stat_s, soft);

    fb_fill_rect_alpha(fb, mx + 16, my + 44, mw - 32, 1, white, 34);

    int col_w = (mw - 36 - 14) / 2;
    for (int i = 0; i < cnt; i++) {
        int r = i / 2;
        int c = i % 2;
        int rx = mx + 18 + c * (col_w + 14);
        int ry = my + 56 + r * 38;
        int kw = 76;
        fb_fill_rrect_alpha(fb, rx, ry, kw, 28, 6, pill_bg, 245);
        fb_draw_rrect_alpha(fb, rx, ry, kw, 28, 6, th->accent, 175);
        int tw = hd_text_width(&FONT_XS, keys[i]);
        int tx = rx + (kw - tw) / 2;
        if (tx < rx + 4) tx = rx + 4;
        fb_draw_hd_text(fb, &FONT_XS, tx, ry + (28 - FONT_XS.line_h) / 2 + 1, kw - 8, keys[i], th->accent);
        fb_draw_hd_text(fb, &FONT_SM, rx + kw + 10, ry + (28 - FONT_SM.line_h) / 2 + 1, col_w - kw - 12, descs[i], white);
    }

    fb_fill_rect_alpha(fb, mx + 16, my + mh - 36, mw - 32, 1, white, 28);
    const char *fmsg = "SELECT / B: Close Hint   |   HOME: Exit App";
    int fw = hd_text_width(&FONT_XS, fmsg);
    fb_draw_hd_text(fb, &FONT_XS, mx + (mw - fw) / 2, my + mh - 24, fw + 8, fmsg, soft);
}

static void fb_fill_circle_f(Framebuffer *fb, float cx, float cy, float r,
                             const uint8_t rgb[3], uint8_t a) {
    if (fb->headless || !fb->mem || r <= 0.0f || a == 0) return;
    int x0 = (int)floorf(cx - r - 1.0f);
    int x1 = (int)ceilf(cx + r + 1.0f);
    int y0 = (int)floorf(cy - r - 1.0f);
    int y1 = (int)ceilf(cy + r + 1.0f);
    for (int y = y0; y <= y1; y++) {
        float dy = (float)y - cy;
        for (int x = x0; x <= x1; x++) {
            float dx = (float)x - cx;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= r + 0.6f) {
                float cov = (d <= r - 0.6f) ? 1.0f : ((r + 0.6f - d) / 1.2f);
                if (cov > 1.0f) cov = 1.0f;
                if (cov > 0.0f) fb_blend_pixel(fb, x, y, rgb[0], rgb[1], rgb[2], (uint8_t)(cov * (float)a));
            }
        }
    }
}

static void fb_draw_ring_f(Framebuffer *fb, float cx, float cy, float r, float thick,
                           const uint8_t rgb[3], uint8_t a) {
    if (fb->headless || !fb->mem || r <= 0.0f || a == 0) return;
    float half = thick * 0.5f;
    int x0 = (int)floorf(cx - r - half - 1.5f);
    int x1 = (int)ceilf(cx + r + half + 1.5f);
    int y0 = (int)floorf(cy - r - half - 1.5f);
    int y1 = (int)ceilf(cy + r + half + 1.5f);
    for (int y = y0; y <= y1; y++) {
        float dy = (float)y - cy;
        for (int x = x0; x <= x1; x++) {
            float dx = (float)x - cx;
            float d = fabsf(sqrtf(dx * dx + dy * dy) - r);
            if (d <= half + 0.7f) {
                float cov = (d <= half - 0.3f) ? 1.0f : ((half + 0.7f - d));
                if (cov > 1.0f) cov = 1.0f;
                if (cov > 0.0f) fb_blend_pixel(fb, x, y, rgb[0], rgb[1], rgb[2], (uint8_t)(cov * (float)a));
            }
        }
    }
}

static void fb_draw_arc_f(Framebuffer *fb, float cx, float cy, float r, float thick,
                          float a0_deg, float a1_deg, const uint8_t rgb[3], uint8_t a) {
    if (fb->headless || !fb->mem || r <= 0.0f || a == 0) return;
    float span = a1_deg - a0_deg;
    if (span <= 0.0f) return;
    if (span >= 360.0f) { fb_draw_ring_f(fb, cx, cy, r, thick, rgb, a); return; }
    float half = thick * 0.5f;
    int x0 = (int)floorf(cx - r - half - 1.5f);
    int x1 = (int)ceilf(cx + r + half + 1.5f);
    int y0 = (int)floorf(cy - r - half - 1.5f);
    int y1 = (int)ceilf(cy + r + half + 1.5f);
    for (int y = y0; y <= y1; y++) {
        float dy = (float)y - cy;
        for (int x = x0; x <= x1; x++) {
            float dx = (float)x - cx;
            float dist = sqrtf(dx * dx + dy * dy);
            float rd = fabsf(dist - r);
            if (rd <= half + 0.7f) {
                float ang = atan2f(dx, -dy) * (180.0f / 3.14159265f);
                if (ang < 0.0f) ang += 360.0f;
                float rel = fmodf(ang - a0_deg + 720.0f, 360.0f);
                if (rel <= span) {
                    float cov = (rd <= half - 0.3f) ? 1.0f : (half + 0.7f - rd);
                    if (cov > 1.0f) cov = 1.0f;
                    if (cov > 0.0f) fb_blend_pixel(fb, x, y, rgb[0], rgb[1], rgb[2], (uint8_t)(cov * (float)a));
                }
            }
        }
    }
}

static void fb_draw_thick_line_aa(Framebuffer *fb, float x0, float y0, float x1, float y1,
                                  float thick, const uint8_t rgb[3], uint8_t a) {
    if (fb->headless || !fb->mem || a == 0) return;
    float half = thick * 0.5f;
    float minx = x0 < x1 ? x0 : x1;
    float maxx = x0 > x1 ? x0 : x1;
    float miny = y0 < y1 ? y0 : y1;
    float maxy = y0 > y1 ? y0 : y1;
    int ix0 = (int)floorf(minx - half - 1.5f);
    int ix1 = (int)ceilf(maxx + half + 1.5f);
    int iy0 = (int)floorf(miny - half - 1.5f);
    int iy1 = (int)ceilf(maxy + half + 1.5f);
    float vx = x1 - x0;
    float vy = y1 - y0;
    float len2 = vx * vx + vy * vy;
    for (int y = iy0; y <= iy1; y++) {
        for (int x = ix0; x <= ix1; x++) {
            float t = 0.0f;
            if (len2 > 1e-4f) {
                t = (((float)x - x0) * vx + ((float)y - y0) * vy) / len2;
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
            }
            float px = x0 + t * vx;
            float py = y0 + t * vy;
            float dx = (float)x - px;
            float dy = (float)y - py;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= half + 0.7f) {
                float cov = (d <= half - 0.3f) ? 1.0f : (half + 0.7f - d);
                if (cov > 1.0f) cov = 1.0f;
                if (cov > 0.0f) fb_blend_pixel(fb, x, y, rgb[0], rgb[1], rgb[2], (uint8_t)(cov * (float)a));
            }
        }
    }
}

static int fb_draw_big_char(Framebuffer *fb, float x, float y, float w, float h,
                            float thick, char ch, const uint8_t rgb[3]) {
    if (ch == ':') {
        float cx = x + w * 0.22f;
        fb_fill_circle_f(fb, cx, y + h * 0.30f, thick * 0.65f, rgb, 255);
        fb_fill_circle_f(fb, cx, y + h * 0.70f, thick * 0.65f, rgb, 255);
        return (int)(w * 0.45f);
    }
    if (ch == '.') {
        fb_fill_circle_f(fb, x + w * 0.22f, y + h - thick * 0.5f, thick * 0.65f, rgb, 255);
        return (int)(w * 0.45f);
    }
    if (ch == 'o') {
        float rr = thick * 1.15f;
        fb_draw_ring_f(fb, x + rr + 2.0f, y + rr + 1.0f, rr, thick * 0.62f, rgb, 255);
        return (int)(rr * 2.0f + 5.0f);
    }
    if (ch == '-') {
        fb_draw_thick_line_aa(fb, x + 2.0f, y + h * 0.5f, x + w * 0.65f, y + h * 0.5f, thick, rgb, 255);
        return (int)(w * 0.75f);
    }
    if (ch == ' ') return (int)(w * 0.45f);
    if (ch < '0' || ch > '9') return (int)(w * 0.5f);

    static const uint8_t SEGS[10] = {
        0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
    };
    uint8_t m = SEGS[ch - '0'];
    float pad = thick * 0.55f;
    float l = x + pad;
    float r = x + w - pad;
    float t = y + pad;
    float b = y + h - pad;
    float mid = y + h * 0.5f;
    float g = thick * 0.55f;

    if (m & 0x01) fb_draw_thick_line_aa(fb, l + g, t, r - g, t, thick, rgb, 255);
    if (m & 0x02) fb_draw_thick_line_aa(fb, r, t + g, r, mid - g, thick, rgb, 255);
    if (m & 0x04) fb_draw_thick_line_aa(fb, r, mid + g, r, b - g, thick, rgb, 255);
    if (m & 0x08) fb_draw_thick_line_aa(fb, l + g, b, r - g, b, thick, rgb, 255);
    if (m & 0x10) fb_draw_thick_line_aa(fb, l, mid + g, l, b - g, thick, rgb, 255);
    if (m & 0x20) fb_draw_thick_line_aa(fb, l, t + g, l, mid - g, thick, rgb, 255);
    if (m & 0x40) fb_draw_thick_line_aa(fb, l + g, mid, r - g, mid, thick, rgb, 255);
    return (int)(w + thick * 1.15f);
}

static int fb_draw_big_text(Framebuffer *fb, int x, int y, float dw, float dh,
                            float thick, const char *s, const uint8_t rgb[3]) {
    int cx = x;
    for (const char *p = s; *p; p++) {
        cx += fb_draw_big_char(fb, (float)cx, (float)y, dw, dh, thick, *p, rgb);
    }
    return cx - x;
}

static void fb_draw_deg_temp(Framebuffer *fb, const HdFont *font, int x, int y,
                             int temp_f, const uint8_t rgb[3]) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", temp_f);
    fb_draw_hd_text(fb, font, x, y, 64, buf, rgb);
    int tw = hd_text_width(font, buf);
    float rr = (font == &FONT_XS) ? 2.0f : 2.5f;
    fb_draw_ring_f(fb, (float)(x + tw) + rr + 1.5f, (float)y + rr + 2.5f, rr, 1.3f, rgb, 255);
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

#define MAX_VIDEOS 32
#define VTHUMB_SZ  196
typedef struct {
    char name[96];
    char title[96];
    char path[256];
    long size_kb;
    int thumb_tried;
    uint8_t *thumb_rgba;
} VideoItem;

static VideoItem g_videos[MAX_VIDEOS];
static int g_video_count = 0;
static int g_video_cursor = 0;
static int g_video_scanned = 0;

#define MAX_MUSIC 64
typedef struct {
    char name[96];
    char title[96];
    char fmt[12];
    char path[256];
    long size_kb;
} MusicItem;

static MusicItem g_music[MAX_MUSIC];
static int g_music_count = 0;
static int g_music_cursor = 0;
static int g_music_scanned = 0;

static int has_ext_ci(const char *name, const char *ext) {
    size_t nl = strlen(name), el = strlen(ext);
    if (nl < el) return 0;
    return strcasecmp(name + nl - el, ext) == 0;
}

static void make_clean_title(const char *filename, char *out, size_t sz) {
    size_t n = 0;
    const char *dot = strrchr(filename, '.');
    size_t lim = dot ? (size_t)(dot - filename) : strlen(filename);
    for (size_t i = 0; i < lim && n + 1 < sz; i++) {
        unsigned char c = (unsigned char)filename[i];
        if (c == '_' || c == '-') c = ' ';
        if (c < 32 || c > 126) continue;
        out[n++] = (char)c;
    }
    out[n] = '\0';
    if (n == 0) snprintf(out, sz, "%s", filename);
}

static void video_thumb_cache_path(const char *name, char *out, size_t sz) {
    const char *base = "/tmp/vthumbs";
    struct stat st;
    if (stat("/mnt/sd/rp2os", &st) == 0 && S_ISDIR(st.st_mode)) {
        mkdir("/mnt/sd/rp2os/vthumbs", 0755);
        base = "/mnt/sd/rp2os/vthumbs";
    } else {
        mkdir("/tmp/vthumbs", 0755);
    }
    char safe[96];
    size_t n = 0;
    for (size_t i = 0; name[i] && n + 1 < sizeof(safe); i++) {
        char c = name[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.') {
            safe[n++] = c;
        } else {
            safe[n++] = '_';
        }
    }
    safe[n] = '\0';
    snprintf(out, sz, "%s/%s.rgba", base, safe);
}

static void video_crop_square_rgba(const uint8_t *src, int sw, int sh, uint8_t *dst, int dsz) {
    int bx0 = sw, by0 = sh, bx1 = -1, by1 = -1;
    for (int y = 0; y < sh; y += 2) {
        const uint8_t *row = src + (size_t)y * (size_t)sw * 4;
        for (int x = 0; x < sw; x += 2) {
            const uint8_t *p = row + (size_t)x * 4;
            if (p[0] > 6 || p[1] > 6 || p[2] > 6) {
                if (x < bx0) bx0 = x;
                if (x > bx1) bx1 = x;
                if (y < by0) by0 = y;
                if (y > by1) by1 = y;
            }
        }
    }
    int cx0 = 0, cy0 = 0, side = (sw < sh) ? sw : sh;
    if (bx1 > bx0 + 24 && by1 > by0 + 24) {
        int bw = bx1 - bx0 + 1;
        int bh = by1 - by0 + 1;
        side = (bw < bh) ? bw : bh;
        cx0 = bx0 + (bw - side) / 2;
        cy0 = by0 + (bh - side) / 2;
    } else {
        cx0 = (sw - side) / 2;
        cy0 = (sh - side) / 2;
    }
    if (side < 1) side = 1;
    for (int y = 0; y < dsz; y++) {
        float fy = (float)cy0 + ((float)y + 0.5f) * (float)side / (float)dsz - 0.5f;
        int sy0 = (int)floorf(fy);
        float wy = fy - (float)sy0;
        if (sy0 < 0) { sy0 = 0; wy = 0.0f; }
        int sy1 = (sy0 + 1 < sh) ? (sy0 + 1) : (sh - 1);
        const uint8_t *r0 = src + (size_t)sy0 * (size_t)sw * 4;
        const uint8_t *r1 = src + (size_t)sy1 * (size_t)sw * 4;
        uint8_t *drow = dst + (size_t)y * (size_t)dsz * 4;
        for (int x = 0; x < dsz; x++) {
            float fx = (float)cx0 + ((float)x + 0.5f) * (float)side / (float)dsz - 0.5f;
            int sx0 = (int)floorf(fx);
            float wx = fx - (float)sx0;
            if (sx0 < 0) { sx0 = 0; wx = 0.0f; }
            int sx1 = (sx0 + 1 < sw) ? (sx0 + 1) : (sw - 1);
            const uint8_t *p00 = r0 + (size_t)sx0 * 4;
            const uint8_t *p10 = r0 + (size_t)sx1 * 4;
            const uint8_t *p01 = r1 + (size_t)sx0 * 4;
            const uint8_t *p11 = r1 + (size_t)sx1 * 4;
            float w00 = (1.0f - wx) * (1.0f - wy);
            float w10 = wx * (1.0f - wy);
            float w01 = (1.0f - wx) * wy;
            float w11 = wx * wy;
            uint8_t *dp = drow + (size_t)x * 4;
            dp[0] = (uint8_t)(p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11);
            dp[1] = (uint8_t)(p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11);
            dp[2] = (uint8_t)(p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11);
            dp[3] = 255;
        }
    }
}

static int video_extract_frame_ffmpeg(const char *path, const char *seek_str, uint8_t *buf320) {
    if (access("/usr/bin/ffmpeg", X_OK) != 0) return 0;
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid == 0) {
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, STDERR_FILENO); close(dn); }
        execl("/usr/bin/ffmpeg", "ffmpeg", "-nostdin", "-loglevel", "quiet",
              "-ss", seek_str, "-i", path, "-frames:v", "1",
              "-vf", "scale=320:320:force_original_aspect_ratio=decrease:flags=fast_bilinear,pad=320:320:(ow-iw)/2:(oh-ih)/2",
              "-pix_fmt", "rgba", "-f", "rawvideo", "pipe:1", (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    if (pid < 0) { close(pfd[0]); return 0; }
    size_t want = 320u * 320u * 4u;
    size_t got = 0;
    while (got < want) {
        ssize_t n = read(pfd[0], buf320 + got, want - got);
        if (n > 0) got += (size_t)n;
        else if (n == 0) break;
        else if (errno != EINTR) break;
    }
    close(pfd[0]);
    waitpid(pid, NULL, 0);
    return (got == want);
}

static void video_ensure_thumb(int idx) {
    if (idx < 0 || idx >= g_video_count) return;
    VideoItem *v = &g_videos[idx];
    if (v->thumb_rgba || v->thumb_tried) return;
    v->thumb_tried = 1;

    size_t tbytes = (size_t)VTHUMB_SZ * (size_t)VTHUMB_SZ * 4u;
    char cpath[320];
    video_thumb_cache_path(v->name, cpath, sizeof(cpath));
    struct stat st;
    if (stat(cpath, &st) == 0 && (size_t)st.st_size == tbytes) {
        FILE *cf = fopen(cpath, "rb");
        if (cf) {
            uint8_t *buf = malloc(tbytes);
            if (buf && fread(buf, 1, tbytes, cf) == tbytes) {
                v->thumb_rgba = buf;
                fclose(cf);
                return;
            }
            free(buf);
            fclose(cf);
        }
    }

    char side[280];
    const char *dot = strrchr(v->path, '.');
    size_t stem_len = dot ? (size_t)(dot - v->path) : strlen(v->path);
    const char *sexts[2] = { ".jpg", ".png" };
    for (int e = 0; e < 2; e++) {
        if (stem_len + 5 < sizeof(side)) {
            memcpy(side, v->path, stem_len);
            snprintf(side + stem_len, sizeof(side) - stem_len, "%s", sexts[e]);
            int sw = 0, sh = 0, comp = 0;
            uint8_t *im = stbi_load(side, &sw, &sh, &comp, 4);
            if (im && sw > 0 && sh > 0) {
                uint8_t *dst = malloc(tbytes);
                if (dst) {
                    video_crop_square_rgba(im, sw, sh, dst, VTHUMB_SZ);
                    v->thumb_rgba = dst;
                }
                stbi_image_free(im);
                if (v->thumb_rgba) return;
            }
        }
    }

    uint8_t *raw320 = malloc(320u * 320u * 4u);
    if (!raw320) return;
    int ok = video_extract_frame_ffmpeg(v->path, "1", raw320);
    if (!ok) ok = video_extract_frame_ffmpeg(v->path, "0", raw320);
    if (ok) {
        uint8_t *dst = malloc(tbytes);
        if (dst) {
            video_crop_square_rgba(raw320, 320, 320, dst, VTHUMB_SZ);
            v->thumb_rgba = dst;
            FILE *cf = fopen(cpath, "wb");
            if (cf) {
                fwrite(dst, 1, tbytes, cf);
                fclose(cf);
            }
        }
    }
    free(raw320);
}

static void video_scan_dir(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && g_video_count < MAX_VIDEOS) {
        if (de->d_name[0] == '.') continue;
        if (!has_ext_ci(de->d_name, ".mp4") && !has_ext_ci(de->d_name, ".mkv") &&
            !has_ext_ci(de->d_name, ".avi") && !has_ext_ci(de->d_name, ".mov")) continue;
        char full[256];
        snprintf(full, sizeof(full), "%s/%s", dir, de->d_name);
        int dup = 0;
        for (int i = 0; i < g_video_count; i++) {
            if (strcmp(g_videos[i].path, full) == 0) { dup = 1; break; }
        }
        if (dup) continue;
        VideoItem *v = &g_videos[g_video_count];
        memset(v, 0, sizeof(*v));
        snprintf(v->name, sizeof(v->name), "%s", de->d_name);
        make_clean_title(de->d_name, v->title, sizeof(v->title));
        snprintf(v->path, sizeof(v->path), "%s", full);
        struct stat st;
        v->size_kb = (stat(v->path, &st) == 0) ? (long)(st.st_size / 1024) : 0;
        g_video_count++;
    }
    closedir(d);
}

static void video_sort(void) {
    for (int i = 0; i < g_video_count; i++) {
        for (int j = i + 1; j < g_video_count; j++) {
            if (strcmp(g_videos[i].name, g_videos[j].name) > 0) {
                VideoItem tmp = g_videos[i];
                g_videos[i] = g_videos[j];
                g_videos[j] = tmp;
            }
        }
    }
}

static void video_scan_all(void) {
    for (int i = 0; i < g_video_count; i++) {
        free(g_videos[i].thumb_rgba);
        g_videos[i].thumb_rgba = NULL;
    }
    g_video_count = 0;
    video_scan_dir("/mnt/sd/media");
    video_scan_dir("/mnt/sd/Movies");
    video_scan_dir("/mnt/sd/Videos");
    video_scan_dir("/mnt/sd");
    video_scan_dir("/mnt/internal/media");
    video_sort();
    if (g_video_cursor >= g_video_count) g_video_cursor = 0;
    g_video_scanned = 1;
}

static void music_scan_dir(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && g_music_count < MAX_MUSIC) {
        if (de->d_name[0] == '.') continue;
        const char *fmt = NULL;
        if (has_ext_ci(de->d_name, ".mp3")) fmt = "MP3";
        else if (has_ext_ci(de->d_name, ".wav")) fmt = "WAV";
        else if (has_ext_ci(de->d_name, ".ogg")) fmt = "OGG";
        else if (has_ext_ci(de->d_name, ".flac")) fmt = "FLAC";
        else if (has_ext_ci(de->d_name, ".m4a")) fmt = "M4A";
        else if (has_ext_ci(de->d_name, ".aac")) fmt = "AAC";
        if (!fmt) continue;
        char full[256];
        snprintf(full, sizeof(full), "%s/%s", dir, de->d_name);
        int dup = 0;
        for (int i = 0; i < g_music_count; i++) {
            if (strcmp(g_music[i].path, full) == 0) { dup = 1; break; }
        }
        if (dup) continue;
        MusicItem *m = &g_music[g_music_count];
        snprintf(m->name, sizeof(m->name), "%s", de->d_name);
        make_clean_title(de->d_name, m->title, sizeof(m->title));
        snprintf(m->fmt, sizeof(m->fmt), "%s", fmt);
        snprintf(m->path, sizeof(m->path), "%s", full);
        struct stat st;
        m->size_kb = (stat(m->path, &st) == 0) ? (long)(st.st_size / 1024) : 0;
        g_music_count++;
    }
    closedir(d);
}

static void music_scan_all(void) {
    g_music_count = 0;
    music_scan_dir("/mnt/sd/Music");
    music_scan_dir("/mnt/sd/media");
    music_scan_dir("/mnt/sd");
    music_scan_dir("/mnt/internal/media");
    for (int i = 0; i < g_music_count; i++) {
        for (int j = i + 1; j < g_music_count; j++) {
            if (strcmp(g_music[i].name, g_music[j].name) > 0) {
                MusicItem tmp = g_music[i];
                g_music[i] = g_music[j];
                g_music[j] = tmp;
            }
        }
    }
    if (g_music_cursor >= g_music_count) g_music_cursor = 0;
    g_music_scanned = 1;
}

#define AUDIO_VIZ_MAGIC 0x52503256u
#define VIZ_BANDS 32
#define VIZ_WAVE 256
#define MUSIC_VIZ_COUNT 6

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

typedef struct {
    float x, y, z, pz;
    uint8_t col_idx;
} VizStar;

typedef struct {
    float x, y, vx, vy, life, max_life;
    uint8_t r, g, b;
} VizSpark;

typedef struct {
    float x, y, r, max_r, speed;
    uint8_t cr, cg, cb;
    int alive;
} VizRipple;

typedef struct {
    float x, y, ph, spd;
    uint8_t warm;
} VizFirefly;

typedef struct {
    float bands[VIZ_BANDS];
    float peaks[VIZ_BANDS];
    float wave[VIZ_WAVE];
    float bass, mid, treble, rms, prev_rms;
    float time_s;
    VizStar stars[220];
    VizSpark sparks[72];
    VizRipple ripples[16];
    VizFirefly flies[32];
    int inited;
} MusicVizState;

static const char *MUSIC_VIZ_NAMES[MUSIC_VIZ_COUNT] = {
    "Neon Spectrum",
    "Aurora Ribbon",
    "Celestial Halo",
    "Piano Starlight",
    "Cosmic Warp",
    "Ghibli Pond"
};

static int g_music_viz_idx = 0;
static int g_music_pure_viz = 0;
static MusicVizState g_mviz;

static void mv_hsv_rgb(float h, float s, float v, uint8_t out[3]) {
    h = fmodf(h, 360.0f);
    if (h < 0.0f) h += 360.0f;
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60.0f) { r = c; g = x; }
    else if (h < 120.0f) { r = x; g = c; }
    else if (h < 180.0f) { g = c; b = x; }
    else if (h < 240.0f) { g = x; b = c; }
    else if (h < 300.0f) { r = x; b = c; }
    else { r = c; b = x; }
    out[0] = (uint8_t)((r + m) * 255.0f);
    out[1] = (uint8_t)((g + m) * 255.0f);
    out[2] = (uint8_t)((b + m) * 255.0f);
}

static void mviz_init(MusicVizState *st) {
    memset(st, 0, sizeof(*st));
    for (int i = 0; i < 220; i++) {
        st->stars[i].x = ((float)(rand() % 2000) / 1000.0f - 1.0f) * 180.0f;
        st->stars[i].y = ((float)(rand() % 2000) / 1000.0f - 1.0f) * 135.0f;
        st->stars[i].z = 0.08f + (float)(rand() % 1000) / 1000.0f;
        st->stars[i].pz = st->stars[i].z;
        st->stars[i].col_idx = (uint8_t)(i % 4);
    }
    for (int i = 0; i < 32; i++) {
        st->flies[i].x = (float)(30 + (rand() % 580));
        st->flies[i].y = (float)(90 + (rand() % 340));
        st->flies[i].ph = (float)(rand() % 628) * 0.01f;
        st->flies[i].spd = 0.6f + (float)(rand() % 100) * 0.012f;
        st->flies[i].warm = (uint8_t)(i % 2);
    }
    st->inited = 1;
}

static void mviz_synth_sample(MusicVizState *st, float t) {
    st->prev_rms = st->rms;
    float b_acc = 0.0f, m_acc = 0.0f, t_acc = 0.0f;
    for (int i = 0; i < VIZ_BANDS; i++) {
        float f = (float)i / (float)VIZ_BANDS;
        float w1 = sinf(t * (1.8f + f * 3.1f) + (float)i * 0.38f) * 0.5f + 0.5f;
        float w2 = sinf(t * (0.9f + f * 1.4f) - (float)i * 0.22f) * 0.5f + 0.5f;
        float pulse = powf(sinf(t * 2.1f) * 0.5f + 0.5f, 3.0f) * (1.0f - f * 0.7f);
        float v = (0.16f + 0.56f * w1 * w2 + 0.32f * pulse) * (1.05f - 0.35f * f);
        if (v > 1.0f) v = 1.0f;
        st->bands[i] = st->bands[i] * 0.45f + v * 0.55f;
        if (st->bands[i] > st->peaks[i]) st->peaks[i] = st->bands[i];
        else st->peaks[i] = fmaxf(0.0f, st->peaks[i] - 0.015f);
        if (i < 7) b_acc += st->bands[i];
        else if (i < 19) m_acc += st->bands[i];
        else t_acc += st->bands[i];
    }
    st->bass = b_acc / 7.0f;
    st->mid = m_acc / 12.0f;
    st->treble = t_acc / 13.0f;
    st->rms = (st->bass + st->mid + st->treble) / 3.0f;
    for (int i = 0; i < VIZ_WAVE; i++) {
        float x = (float)i / (float)VIZ_WAVE * 6.2831853f;
        st->wave[i] = 0.45f * sinf(x * 2.0f + t * 4.2f)
                    + 0.30f * sinf(x * 5.0f - t * 6.8f) * (0.5f + st->mid)
                    + 0.18f * sinf(x * 11.0f + t * 9.5f) * (0.4f + st->treble);
    }
}

static int mviz_read_shm(MusicVizState *st, const AudioViz *av) {
    if (!av || av->magic != AUDIO_VIZ_MAGIC || !av->active) return 0;
    uint32_t s1, s2;
    float tb[VIZ_BANDS];
    int16_t tw[VIZ_WAVE];
    float rms = 0, bass = 0, mid = 0, treb = 0;
    for (int tries = 0; tries < 6; tries++) {
        s1 = av->seq;
        if (s1 & 1u) continue;
        __sync_synchronize();
        memcpy(tb, (const void *)av->bands, sizeof(tb));
        memcpy(tw, (const void *)av->wave, sizeof(tw));
        rms = av->rms; bass = av->bass; mid = av->mid; treb = av->treble;
        __sync_synchronize();
        s2 = av->seq;
        if (s1 == s2) {
            st->prev_rms = st->rms;
            for (int i = 0; i < VIZ_BANDS; i++) {
                float v = tb[i];
                if (v < 0.0f) v = 0.0f;
                if (v > 1.0f) v = 1.0f;
                st->bands[i] = st->bands[i] * 0.35f + v * 0.65f;
                if (st->bands[i] > st->peaks[i]) st->peaks[i] = st->bands[i];
                else st->peaks[i] = fmaxf(0.0f, st->peaks[i] - 0.014f);
            }
            for (int i = 0; i < VIZ_WAVE; i++) st->wave[i] = (float)tw[i] / 32768.0f;
            st->rms = rms;
            st->bass = bass;
            st->mid = mid;
            st->treble = treb;
            return 1;
        }
    }
    return 0;
}

static void fb_draw_ellipse_ring(Framebuffer *fb, float cx, float cy, float rx, float ry,
                                 const uint8_t rgb[3], uint8_t alpha) {
    if (rx < 2.0f || ry < 2.0f || alpha == 0) return;
    int segs = (int)(rx * 0.9f);
    if (segs < 28) segs = 28;
    if (segs > 96) segs = 96;
    float px = cx + rx, py = cy;
    for (int i = 1; i <= segs; i++) {
        float a = (float)i * 6.2831853f / (float)segs;
        float nx = cx + cosf(a) * rx;
        float ny = cy + sinf(a) * ry;
        fb_draw_thick_line_aa(fb, px, py, nx, ny, 1.3f, rgb, alpha);
        px = nx; py = ny;
    }
}

static void fb_fill_glow_f(Framebuffer *fb, float cx, float cy, float rad,
                           const uint8_t rgb[3], uint8_t max_a) {
    if (fb->headless || !fb->mem || rad < 1.0f || max_a == 0) return;
    int x0 = (int)floorf(cx - rad);
    int x1 = (int)ceilf(cx + rad);
    int y0 = (int)floorf(cy - rad);
    int y1 = (int)ceilf(cy + rad);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= fb->width) x1 = fb->width - 1;
    if (y1 >= fb->height) y1 = fb->height - 1;
    float inv_r2 = 1.0f / (rad * rad);
    for (int y = y0; y <= y1; y++) {
        float dy = (float)y - cy;
        float dy2 = dy * dy;
        for (int x = x0; x <= x1; x++) {
            float dx = (float)x - cx;
            float d2 = dx * dx + dy2;
            float u = 1.0f - d2 * inv_r2;
            if (u > 0.0f) {
                uint8_t a = (uint8_t)(u * u * (float)max_a);
                if (a > 0) fb_blend_pixel(fb, x, y, rgb[0], rgb[1], rgb[2], a);
            }
        }
    }
}

static void mviz_render_effect(Framebuffer *fb, MusicVizState *st, int mode, float dt) {
    st->time_s += dt;
    float t = st->time_s;
    const uint8_t white[3] = { 248, 250, 255 };

    if (mode == 0) {
        const uint8_t bg_top[3] = { 6, 8, 22 };
        const uint8_t bg_bot[3] = { 18, 12, 34 };
        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);
        uint8_t glow[3] = { 126, 52, 224 };
        fb_fill_glow_f(fb, 320.0f, 338.0f, 210.0f + st->bass * 95.0f, glow, (uint8_t)(52 + st->bass * 62));
        const uint8_t hor[3] = { 90, 180, 255 };
        fb_fill_rect_alpha(fb, 14, 342, fb->width - 28, 1, hor, 110);

        int bx0 = 18;
        int bw = 14, gap = 5;
        for (int i = 0; i < VIZ_BANDS; i++) {
            float v = st->bands[i];
            int bh = 8 + (int)(v * 246.0f);
            int x = bx0 + i * (bw + gap);
            uint8_t c_bot[3], c_top[3];
            float hue = 188.0f + (float)i * 5.2f + sinf(t * 0.4f) * 18.0f;
            mv_hsv_rgb(hue, 0.85f, 0.96f, c_top);
            mv_hsv_rgb(hue + 28.0f, 0.92f, 0.62f, c_bot);
            fb_fill_grad_v(fb, x, 340 - bh, bw, bh, c_top, c_bot);
            fb_fill_rect_alpha(fb, x + 2, 340 - bh, bw - 4, 2, white, 165);

            int py = 338 - (int)(st->peaks[i] * 246.0f) - 6;
            if (py < 48) py = 48;
            fb_fill_rect_rgb(fb, x, py, bw, 3, white);

            int rh = (bh * 38) / 100;
            if (rh > 108) rh = 108;
            for (int ry = 0; ry < rh; ry += 2) {
                uint8_t ra = (uint8_t)((1.0f - (float)ry / (float)(rh + 1)) * 78.0f);
                fb_fill_rect_alpha(fb, x, 345 + ry, bw, 2, c_bot, ra);
            }
        }
    } else if (mode == 1) {
        const uint8_t bg_top[3] = { 4, 10, 24 };
        const uint8_t bg_bot[3] = { 12, 24, 42 };
        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);
        for (int i = 0; i < 48; i++) {
            int sx = (i * 97 + 29) % fb->width;
            int sy = (i * 53 + 17) % 210;
            uint8_t sa = (uint8_t)(70 + (int)(sinf(t * 2.1f + (float)i) * 55.0f + 55.0f));
            fb_blend_pixel(fb, sx, sy, 220, 238, 255, sa);
            if (i % 4 == 0) fb_blend_pixel(fb, sx + 1, sy, 180, 220, 255, sa / 2);
        }

        const uint8_t c_em[3] = { 32, 232, 168 };
        const uint8_t c_cy[3] = { 64, 206, 255 };
        const uint8_t c_vi[3] = { 218, 104, 255 };

        for (int x = 0; x < fb->width; x += 4) {
            int wi = (x * (VIZ_WAVE - 1)) / fb->width;
            int bi = (x * (VIZ_BANDS - 1)) / fb->width;
            float wv = st->wave[wi];
            float amp = 52.0f + st->bass * 90.0f + st->bands[bi] * 55.0f;
            float y_base = 258.0f + sinf((float)x * 0.012f + t * 1.1f) * 34.0f + wv * amp;
            int ch = 44 + (int)(st->bands[bi] * 115.0f);
            for (int dy = 0; dy < ch; dy += 4) {
                uint8_t a = (uint8_t)((1.0f - (float)dy / (float)ch) * 68.0f);
                fb_fill_rect_alpha(fb, x, (int)y_base - dy, 4, 4, (dy < ch / 2) ? c_em : c_cy, a);
            }
        }

        float p1x = 0, p1y = 258, p2x = 0, p2y = 278, p3x = 0, p3y = 240;
        for (int s = 0; s <= 96; s++) {
            float fx = (float)s * (float)fb->width / 96.0f;
            int wi = (s * (VIZ_WAVE - 1)) / 96;
            float wv = st->wave[wi];
            float y1 = 256.0f + sinf(fx * 0.011f + t * 1.3f) * 32.0f + wv * (70.0f + st->bass * 95.0f);
            float y2 = 282.0f + cosf(fx * 0.015f - t * 1.7f) * 28.0f + wv * (56.0f + st->mid * 85.0f);
            float y3 = 232.0f + sinf(fx * 0.018f + t * 2.2f) * 24.0f - wv * (48.0f + st->treble * 75.0f);
            if (s > 0) {
                fb_draw_thick_line_aa(fb, p1x, p1y, fx, y1, 3.2f, c_em, 215);
                fb_draw_thick_line_aa(fb, p2x, p2y, fx, y2, 2.6f, c_cy, 225);
                fb_draw_thick_line_aa(fb, p3x, p3y, fx, y3, 2.0f, c_vi, 195);
                fb_draw_thick_line_aa(fb, p1x, p1y, fx, y1, 1.0f, white, 150);
            }
            p1x = fx; p1y = y1; p2x = fx; p2y = y2; p3x = fx; p3y = y3;
        }
    } else if (mode == 2) {
        const uint8_t bg_top[3] = { 6, 7, 18 };
        const uint8_t bg_bot[3] = { 16, 10, 28 };
        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);
        float cx = 320.0f, cy = 252.0f;
        float base_r = 62.0f + st->bass * 24.0f;

        uint8_t orb_c[3];
        mv_hsv_rgb(205.0f + sinf(t * 0.45f) * 45.0f, 0.78f, 0.95f, orb_c);
        fb_fill_glow_f(fb, cx, cy, base_r + 86.0f, orb_c, (uint8_t)(58 + st->bass * 68));
        fb_fill_circle_f(fb, cx, cy, base_r - 2.0f, bg_top, 235);
        fb_draw_ring_f(fb, cx, cy, base_r, 2.4f, orb_c, 220);
        fb_draw_ring_f(fb, cx, cy, base_r * 0.68f, 1.4f, white, (uint8_t)(80 + st->mid * 130));

        const int rays = 64;
        for (int i = 0; i < rays; i++) {
            int bi = (i < 32) ? i : (63 - i);
            float v = st->bands[bi];
            float ang = ((float)i / (float)rays) * 6.2831853f - 1.5707963f + t * 0.22f;
            float ca = cosf(ang), sa = sinf(ang);
            float r0 = base_r - 4.0f - v * 14.0f;
            float r1 = base_r + 12.0f + v * 126.0f;
            uint8_t rc[3];
            mv_hsv_rgb(38.0f + (float)bi * 7.2f + t * 14.0f, 0.85f, 0.98f, rc);
            fb_draw_thick_line_aa(fb, cx + ca * r0, cy + sa * r0, cx + ca * r1, cy + sa * r1,
                                  2.3f + v * 1.4f, rc, 235);
            if (v > 0.35f) {
                fb_fill_circle_f(fb, cx + ca * (r1 + 4.0f), cy + sa * (r1 + 4.0f), 2.2f, white, 210);
            }
        }
        for (int i = 0; i < 36; i++) {
            float a = t * (0.28f + st->mid * 0.5f) * ((i % 2) ? 1.0f : -0.7f) + (float)i * 0.71f;
            float rr = 148.0f + (float)((i * 29) % 120) + sinf(t + (float)i) * 14.0f;
            float px = cx + cosf(a) * rr;
            float py = cy + sinf(a) * rr * 0.78f;
            uint8_t sc[3];
            mv_hsv_rgb(44.0f + (float)(i * 9), 0.65f, 1.0f, sc);
            fb_fill_circle_f(fb, px, py, 1.6f + (i % 3) * 0.6f, sc, (uint8_t)(120 + st->treble * 120));
        }
    } else if (mode == 3) {
        const uint8_t bg_top[3] = { 7, 10, 22 };
        const uint8_t bg_bot[3] = { 22, 16, 36 };
        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);

        int kw = 19, ox = 16;
        for (int i = 0; i < VIZ_BANDS; i++) {
            float v = st->bands[i];
            int kx = ox + i * kw;
            uint8_t kc[3];
            mv_hsv_rgb(38.0f + (float)i * 6.8f, 0.78f, 1.0f, kc);

            int beam_h = (int)(v * 320.0f);
            if (beam_h > 6) {
                for (int dy = 0; dy < beam_h; dy += 6) {
                    uint8_t a = (uint8_t)((1.0f - (float)dy / (float)beam_h) * (40.0f + v * 125.0f));
                    fb_fill_rect_alpha(fb, kx + 2, 422 - dy, kw - 5, 6, kc, a);
                }
            }

            if (v > 0.24f && (rand() % 100) < (int)(v * 48.0f)) {
                for (int s = 0; s < 72; s++) {
                    if (st->sparks[s].life <= 0.0f) {
                        st->sparks[s].x = (float)(kx + 4 + (rand() % (kw - 8)));
                        st->sparks[s].y = 420.0f - v * 28.0f;
                        st->sparks[s].vx = ((float)(rand() % 100) / 50.0f - 1.0f) * 16.0f;
                        st->sparks[s].vy = -(55.0f + v * 135.0f + (float)(rand() % 40));
                        st->sparks[s].life = 1.6f + (float)(rand() % 100) * 0.012f;
                        st->sparks[s].max_life = st->sparks[s].life;
                        st->sparks[s].r = kc[0];
                        st->sparks[s].g = kc[1];
                        st->sparks[s].b = kc[2];
                        break;
                    }
                }
            }

            uint8_t key_bg[3] = {
                (uint8_t)(28 + v * (kc[0] - 28)),
                (uint8_t)(30 + v * (kc[1] - 30)),
                (uint8_t)(42 + v * (kc[2] - 42))
            };
            fb_fill_rrect(fb, kx + 1, 426, kw - 3, 44, 3, key_bg);
            fb_fill_rect_alpha(fb, kx + 2, 426, kw - 5, 3, white, (uint8_t)(40 + v * 210));
        }

        for (int i = 0; i < VIZ_BANDS - 1; i++) {
            int m = i % 7;
            if (m != 2 && m != 6) {
                int bx = ox + i * kw + kw - 6;
                const uint8_t eb[3] = { 10, 12, 20 };
                fb_fill_rrect(fb, bx, 426, 10, 26, 2, eb);
            }
        }

        for (int s = 0; s < 72; s++) {
            VizSpark *sp = &st->sparks[s];
            if (sp->life <= 0.0f) continue;
            sp->life -= dt;
            sp->x += (sp->vx + sinf(t * 2.5f + (float)s) * 10.0f) * dt;
            sp->y += sp->vy * dt;
            if (sp->life > 0.0f && sp->y > 20.0f) {
                float k = sp->life / sp->max_life;
                uint8_t sc[3] = { sp->r, sp->g, sp->b };
                fb_fill_circle_f(fb, sp->x, sp->y, 3.6f * k + 1.2f, sc, (uint8_t)(k * 120.0f));
                fb_fill_circle_f(fb, sp->x, sp->y, 1.8f * k + 0.6f, white, (uint8_t)(k * 230.0f));
            }
        }
    } else if (mode == 4) {
        const uint8_t bg_top[3] = { 4, 4, 12 };
        const uint8_t bg_bot[3] = { 14, 8, 28 };
        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);
        float cx = 320.0f, cy = 248.0f;
        uint8_t neb1[3] = { 196, 62, 186 };
        uint8_t neb2[3] = { 46, 198, 255 };
        fb_fill_glow_f(fb, cx, cy, 130.0f + st->bass * 110.0f, neb1, (uint8_t)(56 + st->bass * 72));
        fb_fill_glow_f(fb, cx, cy, 68.0f + st->treble * 72.0f, neb2, (uint8_t)(48 + st->treble * 64));

        float spd = (0.34f + st->bass * 1.55f + st->mid * 0.75f) * dt;
        static const uint8_t SCOLS[4][3] = {
            { 245, 248, 255 }, { 120, 224, 255 }, { 255, 214, 140 }, { 226, 152, 255 }
        };
        for (int i = 0; i < 220; i++) {
            VizStar *sr = &st->stars[i];
            sr->pz = sr->z;
            sr->z -= spd;
            if (sr->z <= 0.03f) {
                sr->x = ((float)(rand() % 2000) / 1000.0f - 1.0f) * 180.0f;
                sr->y = ((float)(rand() % 2000) / 1000.0f - 1.0f) * 135.0f;
                sr->z = 1.0f;
                sr->pz = 1.0f;
            }
            float sx = cx + sr->x / sr->z;
            float sy = cy + sr->y / sr->z;
            float px = cx + sr->x / sr->pz;
            float py = cy + sr->y / sr->pz;
            if (sx >= 0 && sx < fb->width && sy >= 0 && sy < fb->height) {
                float bright = 1.0f - sr->z;
                uint8_t a = (uint8_t)(60.0f + bright * 195.0f);
                fb_draw_thick_line_aa(fb, px, py, sx, sy, 1.0f + bright * 1.6f, SCOLS[sr->col_idx], a);
                if (bright > 0.65f) fb_fill_circle_f(fb, sx, sy, 1.8f * bright, white, a);
            }
        }
    } else {
        const uint8_t bg_top[3] = { 6, 14, 28 };
        const uint8_t bg_bot[3] = { 12, 30, 48 };
        fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);

        const uint8_t moon[3] = { 246, 236, 198 };
        fb_fill_glow_f(fb, 536.0f, 108.0f, 78.0f, moon, 54);
        fb_fill_circle_f(fb, 536.0f, 108.0f, 22.0f, moon, 225);
        for (int ry = 0; ry < 14; ry++) {
            float w = (28.0f - (float)ry * 1.5f) + sinf(t * 2.2f + (float)ry) * 6.0f;
            if (w > 4.0f) {
                fb_fill_rect_alpha(fb, (int)(536.0f - w * 0.5f), 156 + ry * 14, (int)w, 2, moon, (uint8_t)(72 - ry * 4));
            }
        }

        int spawn_rip = (st->rms > st->prev_rms + 0.025f && st->rms > 0.14f) || ((int)(t * 10.0f) % 9 == 0 && st->mid > 0.22f);
        if (spawn_rip) {
            for (int i = 0; i < 16; i++) {
                if (!st->ripples[i].alive) {
                    int max_b = 0;
                    for (int b = 1; b < VIZ_BANDS; b++) if (st->bands[b] > st->bands[max_b]) max_b = b;
                    uint8_t rc[3];
                    mv_hsv_rgb(42.0f + (float)max_b * 5.2f, 0.62f, 0.98f, rc);
                    st->ripples[i].x = 70.0f + ((float)max_b / (float)VIZ_BANDS) * 500.0f + (float)((rand() % 40) - 20);
                    st->ripples[i].y = 180.0f + (float)(rand() % 250);
                    st->ripples[i].r = 6.0f;
                    st->ripples[i].max_r = 68.0f + st->bands[max_b] * 92.0f;
                    st->ripples[i].speed = 38.0f + st->mid * 44.0f;
                    st->ripples[i].cr = rc[0];
                    st->ripples[i].cg = rc[1];
                    st->ripples[i].cb = rc[2];
                    st->ripples[i].alive = 1;
                    break;
                }
            }
        }

        for (int i = 0; i < 16; i++) {
            VizRipple *rp = &st->ripples[i];
            if (!rp->alive) continue;
            rp->r += rp->speed * dt;
            if (rp->r >= rp->max_r) { rp->alive = 0; continue; }
            float k = 1.0f - (rp->r / rp->max_r);
            uint8_t rc[3] = { rp->cr, rp->cg, rp->cb };
            fb_draw_ellipse_ring(fb, rp->x, rp->y, rp->r, rp->r * 0.52f, rc, (uint8_t)(k * 200.0f));
            if (rp->r > 18.0f) {
                fb_draw_ellipse_ring(fb, rp->x, rp->y, rp->r * 0.68f, rp->r * 0.35f, white, (uint8_t)(k * 95.0f));
            }
        }

        for (int i = 0; i < 32; i++) {
            VizFirefly *ff = &st->flies[i];
            ff->ph += ff->spd * dt;
            float fx = ff->x + sinf(ff->ph * 0.9f) * 24.0f;
            float fy = ff->y + cosf(ff->ph * 0.7f) * 16.0f;
            float pulse = 0.45f + 0.55f * (sinf(ff->ph * 2.3f) * 0.5f + 0.5f) + st->treble * 0.35f;
            if (pulse > 1.0f) pulse = 1.0f;
            uint8_t fc[3] = { ff->warm ? 255 : 118, ff->warm ? 220 : 244, ff->warm ? 112 : 210 };
            fb_fill_glow_f(fb, fx, fy, 11.0f * pulse, fc, (uint8_t)(88.0f * pulse));
            fb_fill_circle_f(fb, fx, fy, 2.0f * pulse, white, (uint8_t)(230.0f * pulse));
        }
    }
}

static void mviz_draw_hud(Framebuffer *fb, const char *title, const char *fmt,
                          int track_idx, int track_cnt, int sec, int paused, int viz_idx) {
    const uint8_t scrim[3] = { 6, 8, 16 };
    const uint8_t white[3] = { 246, 248, 254 };
    const uint8_t soft[3] = { 166, 184, 210 };
    const uint8_t accent[3] = { 96, 226, 255 };
    const uint8_t amber[3] = { 255, 198, 72 };
    for (int y = 0; y < 74; y++) {
        uint8_t a = (uint8_t)(((74 - y) * 185) / 74);
        fb_fill_rect_alpha(fb, 0, y, fb->width, 1, scrim, a);
    }
    fb_draw_hd_text(fb, &FONT_MD, 18, 12, fb->width - 216, title, white);
    char meta[96];
    snprintf(meta, sizeof(meta), "%02d/%02d  |  %s  |  %02d:%02d  |  VOL %d%%%s",
             track_idx + 1, track_cnt > 0 ? track_cnt : 1, fmt,
             sec / 60, sec % 60, (g_audio_vol * 100) / 15, paused ? "  |  PAUSED" : "");
    fb_draw_hd_text(fb, &FONT_XS, 18, 40, fb->width - 216, meta, paused ? amber : soft);

    char vtag[48];
    snprintf(vtag, sizeof(vtag), "%d/%d  %s", viz_idx + 1, MUSIC_VIZ_COUNT, MUSIC_VIZ_NAMES[viz_idx]);
    int vw = hd_text_width(&FONT_XS, vtag) + 22;
    if (vw > 188) vw = 188;
    int vx = fb->width - vw - 16;
    fb_fill_rrect_alpha(fb, vx, 14, vw, 28, 14, scrim, 175);
    fb_draw_rrect_alpha(fb, vx, 14, vw, 28, 14, accent, 165);
    fb_draw_hd_text(fb, &FONT_XS, vx + 11, 14 + (28 - FONT_XS.line_h) / 2, vw - 22, vtag, accent);
}

static int music_play_item(Framebuffer *fb, int start_idx, int in_fds[MAX_EVENTS], int in_cnt) {
    if (access("/usr/bin/ffmpeg", X_OK) != 0 || g_music_count <= 0) return 0;
    if (!g_mviz.inited) mviz_init(&g_mviz);

    int cur = start_idx;
    if (cur < 0 || cur >= g_music_count) cur = 0;
    int exit_app = 0;
    int show_hint = 0;
    const char *viz_shm = "/tmp/rp2_audio_viz";

    while (1) {
        g_music_cursor = cur;
        const MusicItem *m = &g_music[cur];
        unlink(viz_shm);

        pid_t apid = fork();
        if (apid == 0) {
            setpgid(0, 0);
            int dn = open("/dev/null", O_WRONLY);
            if (dn >= 0) { dup2(dn, STDOUT_FILENO); dup2(dn, STDERR_FILENO); close(dn); }
            const char *acmd =
                "if [ -p /tmp/rp2_bt_audio ]; then "
                "exec /usr/bin/ffmpeg -nostdin -loglevel quiet -i \"$1\" -vn -f s16le -ac 2 -ar 44100 /tmp/rp2_bt_audio; "
                "else "
                "/usr/bin/ffmpeg -nostdin -loglevel quiet -i \"$1\" -vn -f s16le -ac 2 -ar 48000 pipe:1 | /usr/bin/rp2-pcm-play 48000 /tmp/rp2_audio_viz; "
                "fi";
            execl("/bin/sh", "sh", "-c", acmd, "sh", m->path, (char *)NULL);
            _exit(127);
        }
        if (apid < 0) return 0;

        int vfd = -1;
        const AudioViz *av = NULL;
        int paused = 0;
        double elapsed = 0.0;
        double last_t = mono_now();
        int next_action = 0;
        app_set_hint("MUSIC PLAYER",
                     "L/R or Y: Visual Effect   L1/R1: Prev/Next Song   A: Pause   X: Pure Visuals   VOL+/-: Volume   B: Track List   HOME: Exit");

        while (1) {
            if (!paused && waitpid(apid, NULL, WNOHANG) == apid) {
                apid = -1;
                next_action = 1;
                break;
            }
            UiButton b = poll_button_nowait(in_fds, in_cnt);
            if (b == UI_SELECT) {
                show_hint = !show_hint;
            } else if (show_hint && (b == UI_B || b == UI_A || b == UI_START)) {
                show_hint = 0;
            } else if (b == UI_B || b == UI_HOME) {
                if (b == UI_HOME) exit_app = 1;
                next_action = 0;
                break;
            } else if (b == UI_LEFT) {
                g_music_viz_idx = (g_music_viz_idx + MUSIC_VIZ_COUNT - 1) % MUSIC_VIZ_COUNT;
            } else if (b == UI_RIGHT || b == UI_Y) {
                g_music_viz_idx = (g_music_viz_idx + 1) % MUSIC_VIZ_COUNT;
            } else if (b == UI_X) {
                g_music_pure_viz = !g_music_pure_viz;
            } else if (b == UI_L1) {
                next_action = -1;
                break;
            } else if (b == UI_R1) {
                next_action = 1;
                break;
            } else if (b == UI_A || b == UI_START) {
                paused = !paused;
                kill(-apid, paused ? SIGSTOP : SIGCONT);
            } else if (b == UI_VOL_UP) {
                set_system_vol(g_audio_vol + 1);
            } else if (b == UI_VOL_DOWN) {
                set_system_vol(g_audio_vol - 1);
            }

            if (!av) {
                vfd = open(viz_shm, O_RDONLY);
                if (vfd >= 0) {
                    void *vm = mmap(NULL, sizeof(AudioViz), PROT_READ, MAP_SHARED, vfd, 0);
                    if (vm != MAP_FAILED) av = (const AudioViz *)vm;
                    close(vfd);
                    vfd = -1;
                }
            }

            double now = mono_now();
            float dt = (float)(now - last_t);
            last_t = now;
            if (dt < 0.004f) dt = 0.004f;
            if (dt > 0.08f) dt = 0.08f;
            if (!paused) {
                elapsed += (double)dt;
                if (!mviz_read_shm(&g_mviz, av)) {
                    mviz_synth_sample(&g_mviz, g_mviz.time_s);
                }
                mviz_render_effect(fb, &g_mviz, g_music_viz_idx, dt);
            } else {
                mviz_render_effect(fb, &g_mviz, g_music_viz_idx, 0.0f);
            }

            if (!g_music_pure_viz) {
                mviz_draw_hud(fb, m->title, m->fmt, cur, g_music_count, (int)elapsed, paused, g_music_viz_idx);
            }
            if (show_hint) draw_app_hint_overlay(fb);
            fb_present(fb);
            usleep(22000);
        }

        if (av) { munmap((void *)av, sizeof(AudioViz)); av = NULL; }
        if (apid > 0) {
            if (paused) kill(-apid, SIGCONT);
            kill(-apid, SIGTERM);
            usleep(35000);
            kill(-apid, SIGKILL);
            waitpid(apid, NULL, 0);
        }
        unlink(viz_shm);

        if (next_action == 0) break;
        cur = (cur + g_music_count + next_action) % g_music_count;
    }
    return exit_app;
}

static int video_play_item(Framebuffer *fb, const VideoItem *v, int in_fds[MAX_EVENTS], int in_cnt) {
    if (access("/usr/bin/ffmpeg", X_OK) != 0) return 0;
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t vpid = fork();
    if (vpid == 0) {
        setpgid(0, 0);
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, STDERR_FILENO); close(dn); }
        const char *vcmd =
            "if [ -p /tmp/rp2_bt_audio ]; then "
            "(/usr/bin/ffmpeg -nostdin -loglevel quiet -threads 1 -i \"$1\" -vn -ac 2 -ar 44100 -f s16le /tmp/rp2_bt_audio 2>/dev/null) & "
            "elif [ -e /dev/snd/pcmC0D0p ] && [ -x /usr/bin/rp2-pcm-play ]; then "
            "(/usr/bin/ffmpeg -nostdin -loglevel quiet -threads 1 -i \"$1\" -vn -ac 2 -ar 48000 -f s16le pipe:1 | /usr/bin/rp2-pcm-play 48000 2>/dev/null) & "
            "fi; "
            "exec /usr/bin/ffmpeg -nostdin -loglevel quiet -re -threads 2 -i \"$1\" -an "
            "-vf \"scale=640:480:force_original_aspect_ratio=decrease:flags=fast_bilinear,pad=640:480:(ow-iw)/2:(oh-ih)/2,fps=24\" "
            "-pix_fmt rgba -f rawvideo pipe:1";
        execl("/bin/sh", "sh", "-c", vcmd, "sh", v->path, (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    if (vpid < 0) { close(pfd[0]); return 0; }
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    const size_t fbytes = (size_t)fb->width * (size_t)fb->height * 4;
    uint8_t *buf = malloc(fbytes);
    int exit_app = 0;
    int show_hint = 0;
    app_set_hint("VIDEO PLAYER", "VOL+/-: Volume   B: Stop   HOME: Exit");
    if (buf) {
        size_t got = 0;
        while (1) {
            UiButton b = poll_button_nowait(in_fds, in_cnt);
            if (b == UI_SELECT) show_hint = !show_hint;
            else if (b == UI_B || b == UI_HOME) {
                if (b == UI_HOME) exit_app = 1;
                break;
            }
            if (b == UI_VOL_UP) set_system_vol(g_audio_vol + 1);
            if (b == UI_VOL_DOWN) set_system_vol(g_audio_vol - 1);
            ssize_t n = read(pfd[0], buf + got, fbytes - got);
            if (n > 0) {
                got += (size_t)n;
                if (got >= fbytes) {
                    got = 0;
                    fb_blit_rgba(fb, 0, 0, fb->width, fb->height, buf);
                    if (show_hint) draw_app_hint_overlay(fb);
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
    return exit_app;
}

#define MAX_MAIL 16
#define MAIL_PROV_COUNT 6

typedef enum {
    MAIL_SIGNIN = 0,
    MAIL_INBOX,
    MAIL_READER
} MailView;

typedef struct {
    const char *name;
    const char *server;
    const char *hint;
} MailProvider;

static const MailProvider MAIL_PROVIDERS[MAIL_PROV_COUNT] = {
    { "Gmail", "imap.gmail.com:993", "Use a 16-char Google App Password (myaccount.google.com/apppasswords)" },
    { "iCloud", "imap.mail.me.com:993", "Use an Apple App-Specific Password (appleid.apple.com)" },
    { "Outlook", "outlook.office365.com:993", "Use your Outlook email and account or app password" },
    { "Yahoo", "imap.mail.yahoo.com:993", "Use a Yahoo App Password (login.yahoo.com/account/security)" },
    { "Fastmail", "imap.fastmail.com:993", "Use a Fastmail IMAP App Password (Settings -> Privacy & Security)" },
    { "Custom IMAP", "imap.example.com:993", "Enter any IMAPS (TLS port 993) server address" }
};

typedef struct {
    unsigned long uid;
    int unread;
    int body_loaded;
    char from[96];
    char subject[140];
    char date[32];
    char body[4096];
} MailMsg;

static MailMsg g_mail[MAX_MAIL];
static int g_mail_count = 0;
static int g_mail_cursor = 0;
static int g_mail_scroll = 0;
static int g_mail_total_exists = 0;
static MailView g_mail_view = MAIL_SIGNIN;
static int g_mail_form_sel = 0;
static int g_mail_provider = 0;
static char g_mail_server[128] = "imap.gmail.com:993";
static char g_mail_user[128] = "";
static char g_mail_pass[128] = "";
static int g_mail_signed_in = 0;
static int g_mail_conf_loaded = 0;
static char g_mail_status[96] = "NOT SIGNED IN";
static char g_mail_err[160] = "";

static int mail_hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static size_t mail_b64_decode(const char *src, size_t slen, char *dst, size_t dsz) {
    static const int8_t T[128] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1
    };
    size_t di = 0;
    uint32_t acc = 0;
    int bits = 0;
    for (size_t i = 0; i < slen && di + 1 < dsz; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '=') break;
        if (c >= 128) continue;
        int8_t v = T[c];
        if (v < 0) continue;
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            dst[di++] = (char)((acc >> bits) & 0xFF);
        }
    }
    dst[di] = '\0';
    return di;
}

static void mail_decode_rfc2047(const char *src, char *out, size_t sz) {
    char tmp[256];
    size_t ti = 0;
    const char *p = src;
    while (*p && ti + 1 < sizeof(tmp)) {
        if (p[0] == '=' && p[1] == '?') {
            const char *q1 = strchr(p + 2, '?');
            const char *q2 = q1 ? strchr(q1 + 1, '?') : NULL;
            const char *end = q2 ? strstr(q2 + 1, "?=") : NULL;
            if (q1 && q2 && end && (q2 - q1 == 2)) {
                char enc = q1[1];
                const char *data = q2 + 1;
                size_t dlen = (size_t)(end - data);
                if (enc == 'Q' || enc == 'q') {
                    for (size_t i = 0; i < dlen && ti + 1 < sizeof(tmp); i++) {
                        if (data[i] == '_') tmp[ti++] = ' ';
                        else if (data[i] == '=' && i + 2 < dlen) {
                            int h1 = mail_hex_val(data[i + 1]);
                            int h2 = mail_hex_val(data[i + 2]);
                            if (h1 >= 0 && h2 >= 0) {
                                tmp[ti++] = (char)((h1 << 4) | h2);
                                i += 2;
                            }
                        } else {
                            tmp[ti++] = data[i];
                        }
                    }
                } else if (enc == 'B' || enc == 'b') {
                    char dec[192];
                    size_t dn = mail_b64_decode(data, dlen, dec, sizeof(dec));
                    for (size_t i = 0; i < dn && ti + 1 < sizeof(tmp); i++) tmp[ti++] = dec[i];
                }
                p = end + 2;
                while (*p == ' ' || *p == '\t') {
                    if (p[1] == '=' && p[2] == '?') { p++; break; }
                    break;
                }
                continue;
            }
        }
        tmp[ti++] = *p++;
    }
    tmp[ti] = '\0';
    size_t oi = 0;
    for (size_t i = 0; tmp[i] && oi + 1 < sz; i++) {
        unsigned char c = (unsigned char)tmp[i];
        if (c == 0xE2 && (unsigned char)tmp[i + 1] == 0x80) {
            unsigned char b2 = (unsigned char)tmp[i + 2];
            if (b2 == 0x98 || b2 == 0x99) { out[oi++] = '\''; i += 2; continue; }
            if (b2 == 0x9C || b2 == 0x9D) { out[oi++] = '"'; i += 2; continue; }
            if (b2 == 0x93 || b2 == 0x94) { out[oi++] = '-'; i += 2; continue; }
        }
        if (c >= 32 && c <= 126) out[oi++] = (char)c;
        else if (c == '\t') out[oi++] = ' ';
    }
    out[oi] = '\0';
}

static void mail_shorten_date(const char *raw, char *out, size_t sz) {
    const char *p = raw;
    const char *comma = strchr(p, ',');
    if (comma) p = comma + 1;
    while (*p == ' ') p++;
    int day = 0, hr = -1, mn = -1;
    char mon[8] = "";
    char yr[8] = "";
    if (sscanf(p, "%d %7s %7s %d:%d", &day, mon, yr, &hr, &mn) >= 3) {
        if (hr >= 0 && mn >= 0) snprintf(out, sz, "%.3s %d %02d:%02d", mon, day, hr, mn);
        else snprintf(out, sz, "%.3s %d", mon, day);
        return;
    }
    snprintf(out, sz, "%.16s", p);
}

static int mail_parse_imap_str(const char **pp, char *out, size_t sz) {
    const char *p = *pp;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    out[0] = '\0';
    if (strncmp(p, "NIL", 3) == 0 && (p[3] == ' ' || p[3] == ')' || p[3] == '\0' || p[3] == '\r' || p[3] == '\n')) {
        *pp = p + 3;
        return 0;
    }
    if (*p == '"') {
        p++;
        size_t n = 0;
        while (*p && *p != '"') {
            if (*p == '\\' && p[1]) p++;
            if (n + 1 < sz) out[n++] = *p;
            p++;
        }
        out[n] = '\0';
        if (*p == '"') p++;
        *pp = p;
        return 1;
    }
    if (*p == '{') {
        p++;
        long lit = strtol(p, (char **)&p, 10);
        while (*p && *p != '\n') p++;
        if (*p == '\n') p++;
        size_t n = 0;
        for (long i = 0; i < lit && *p; i++) {
            if (n + 1 < sz) out[n++] = *p;
            p++;
        }
        out[n] = '\0';
        *pp = p;
        return 1;
    }
    *pp = p;
    return 0;
}

static void mail_skip_imap_item(const char **pp) {
    const char *p = *pp;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p == '(') {
        int depth = 0;
        while (*p) {
            if (*p == '"') {
                p++;
                while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; p++; }
                if (*p == '"') p++;
                continue;
            }
            if (*p == '{') {
                p++;
                long lit = strtol(p, (char **)&p, 10);
                while (*p && *p != '\n') p++;
                if (*p == '\n') p++;
                while (lit > 0 && *p) { p++; lit--; }
                continue;
            }
            if (*p == '(') depth++;
            else if (*p == ')') { depth--; p++; if (depth <= 0) break; continue; }
            p++;
        }
        *pp = p;
        return;
    }
    char dummy[8];
    if (*p == '"' || *p == '{' || strncmp(p, "NIL", 3) == 0) {
        mail_parse_imap_str(&p, dummy, sizeof(dummy));
        *pp = p;
        return;
    }
    while (*p && *p != ' ' && *p != ')' && *p != '\r' && *p != '\n') p++;
    *pp = p;
}

static void mail_write_curl_cfg(const char *cfg_path) {
    FILE *f = fopen(cfg_path, "wb");
    if (!f) return;
    chmod(cfg_path, 0600);
    fputs("user = \"", f);
    for (const char *p = g_mail_user; *p; p++) {
        if (*p == '\\' || *p == '"') fputc('\\', f);
        fputc(*p, f);
    }
    fputc(':', f);
    for (const char *p = g_mail_pass; *p; p++) {
        if ((g_mail_provider == 0 || g_mail_provider == 1) && *p == ' ') continue;
        if (*p == '\\' || *p == '"') fputc('\\', f);
        fputc(*p, f);
    }
    fputs("\"\n", f);
    fclose(f);
}

static void mail_build_base_url(char *out, size_t sz) {
    if (strncmp(g_mail_server, "imaps://", 8) == 0 || strncmp(g_mail_server, "imap://", 7) == 0) {
        snprintf(out, sz, "%s", g_mail_server);
    } else {
        snprintf(out, sz, "imaps://%s", g_mail_server);
    }
    size_t l = strlen(out);
    while (l > 8 && out[l - 1] == '/') out[--l] = '\0';
}

static void mail_save_conf(void) {
    const char *paths[2] = { "/mnt/internal/mail.conf", "/mnt/sd/rp2os/mail.conf" };
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(paths[i], "wb");
        if (f) {
            chmod(paths[i], 0600);
            fprintf(f, "MAIL2\n%d\n%s\n%s\n%s\n", g_mail_provider, g_mail_server, g_mail_user, g_mail_pass);
            fclose(f);
        }
    }
}

static void mail_load_conf(void) {
    if (g_mail_conf_loaded) return;
    g_mail_conf_loaded = 1;
    const char *paths[2] = { "/mnt/internal/mail.conf", "/mnt/sd/rp2os/mail.conf" };
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(paths[i], "r");
        if (!f) continue;
        char l1[128] = "", l2[128] = "", l3[128] = "", l4[128] = "", l5[128] = "";
        if (fgets(l1, (int)sizeof(l1), f)) {
            l1[strcspn(l1, "\r\n")] = '\0';
            if (strcmp(l1, "MAIL2") == 0) {
                if (fgets(l2, (int)sizeof(l2), f) && fgets(l3, (int)sizeof(l3), f) &&
                    fgets(l4, (int)sizeof(l4), f) && fgets(l5, (int)sizeof(l5), f)) {
                    l2[strcspn(l2, "\r\n")] = '\0';
                    l3[strcspn(l3, "\r\n")] = '\0';
                    l4[strcspn(l4, "\r\n")] = '\0';
                    l5[strcspn(l5, "\r\n")] = '\0';
                    int p = atoi(l2);
                    if (p >= 0 && p < MAIL_PROV_COUNT) g_mail_provider = p;
                    snprintf(g_mail_server, sizeof(g_mail_server), "%s", l3);
                    snprintf(g_mail_user, sizeof(g_mail_user), "%s", l4);
                    snprintf(g_mail_pass, sizeof(g_mail_pass), "%s", l5);
                    if (g_mail_user[0] && g_mail_pass[0]) {
                        g_mail_signed_in = 1;
                        g_mail_view = MAIL_INBOX;
                        snprintf(g_mail_status, sizeof(g_mail_status), "SIGNED IN (Y: SYNC)");
                    }
                }
            } else if (fgets(l2, (int)sizeof(l2), f) && fgets(l3, (int)sizeof(l3), f)) {
                l2[strcspn(l2, "\r\n")] = '\0';
                l3[strcspn(l3, "\r\n")] = '\0';
                const char *srv = l1;
                if (strncmp(srv, "imaps://", 8) == 0) srv += 8;
                char host[128];
                snprintf(host, sizeof(host), "%s", srv);
                char *sl = strchr(host, '/');
                if (sl) *sl = '\0';
                g_mail_provider = 5;
                for (int k = 0; k < MAIL_PROV_COUNT - 1; k++) {
                    if (strcasecmp(host, MAIL_PROVIDERS[k].server) == 0) { g_mail_provider = k; break; }
                }
                snprintf(g_mail_server, sizeof(g_mail_server), "%s", host);
                snprintf(g_mail_user, sizeof(g_mail_user), "%s", l2);
                snprintf(g_mail_pass, sizeof(g_mail_pass), "%s", l3);
                if (g_mail_user[0] && g_mail_pass[0]) {
                    g_mail_signed_in = 1;
                    g_mail_view = MAIL_INBOX;
                    snprintf(g_mail_status, sizeof(g_mail_status), "SIGNED IN (Y: SYNC)");
                }
            }
        }
        fclose(f);
        if (g_mail_signed_in) break;
    }
}

static void mail_sign_out(void) {
    unlink("/mnt/internal/mail.conf");
    unlink("/mnt/sd/rp2os/mail.conf");
    memset(g_mail_pass, 0, sizeof(g_mail_pass));
    g_mail_user[0] = '\0';
    g_mail_signed_in = 0;
    g_mail_count = 0;
    g_mail_cursor = 0;
    g_mail_scroll = 0;
    g_mail_total_exists = 0;
    g_mail_view = MAIL_SIGNIN;
    g_mail_form_sel = 0;
    g_mail_err[0] = '\0';
    snprintf(g_mail_status, sizeof(g_mail_status), "SIGNED OUT");
}

static void mail_clean_body(const char *raw, char *out, size_t sz) {
    char *decoded = calloc(1, 16384);
    if (!decoded) { snprintf(out, sz, "%.400s", raw); return; }

    const char *src = raw;
    size_t slen = strlen(raw);
    int is_qp = 0, is_b64 = 0, is_html = 0;

    const char *ct_plain = strcasestr(raw, "Content-Type: text/plain");
    const char *ct_html = strcasestr(raw, "Content-Type: text/html");
    const char *part = ct_plain ? ct_plain : ct_html;
    if (part) {
        if (!ct_plain && ct_html) is_html = 1;
        const char *hdr_end = strstr(part, "\r\n\r\n");
        int skip = 4;
        if (!hdr_end) { hdr_end = strstr(part, "\n\n"); skip = 2; }
        if (hdr_end) {
            for (const char *h = part; h < hdr_end; h++) {
                if (strncasecmp(h, "quoted-printable", 16) == 0) is_qp = 1;
                if (strncasecmp(h, "base64", 6) == 0) is_b64 = 1;
            }
            src = hdr_end + skip;
            const char *next_b = strstr(src, "\n--");
            slen = next_b ? (size_t)(next_b - src) : strlen(src);
        }
    } else {
        if (strstr(raw, "=\r\n") || strstr(raw, "=\n") || strstr(raw, "=20") || strstr(raw, "=3D")) is_qp = 1;
        if (strcasestr(raw, "<html") || strcasestr(raw, "<body") || strcasestr(raw, "<div") || strcasestr(raw, "<br")) is_html = 1;
    }

    if (is_b64) {
        mail_b64_decode(src, slen, decoded, 16384);
        if (strcasestr(decoded, "<html") || strcasestr(decoded, "<div") || strcasestr(decoded, "<br")) is_html = 1;
    } else if (is_qp) {
        size_t di = 0;
        for (size_t i = 0; i < slen && di + 1 < 16384; i++) {
            if (src[i] == '=') {
                if (i + 1 < slen && src[i + 1] == '\r' && i + 2 < slen && src[i + 2] == '\n') { i += 2; continue; }
                if (i + 1 < slen && src[i + 1] == '\n') { i += 1; continue; }
                if (i + 2 < slen) {
                    int h1 = mail_hex_val(src[i + 1]);
                    int h2 = mail_hex_val(src[i + 2]);
                    if (h1 >= 0 && h2 >= 0) {
                        decoded[di++] = (char)((h1 << 4) | h2);
                        i += 2;
                        continue;
                    }
                }
            }
            decoded[di++] = src[i];
        }
        decoded[di] = '\0';
        if (strcasestr(decoded, "<html") || strcasestr(decoded, "<div") || strcasestr(decoded, "<br")) is_html = 1;
    } else {
        size_t cp = slen < 16383 ? slen : 16383;
        memcpy(decoded, src, cp);
        decoded[cp] = '\0';
    }

    size_t oi = 0;
    int in_tag = 0, skip_blk = 0, nl_run = 0, sp_run = 0;
    for (size_t i = 0; decoded[i] && oi + 1 < sz; i++) {
        unsigned char c = (unsigned char)decoded[i];
        if (is_html) {
            if (c == '<') {
                if (strncasecmp(decoded + i, "<style", 6) == 0 || strncasecmp(decoded + i, "<script", 7) == 0) skip_blk = 1;
                else if (strncasecmp(decoded + i, "</style", 7) == 0 || strncasecmp(decoded + i, "</script", 8) == 0) skip_blk = 0;
                else if (!skip_blk && (strncasecmp(decoded + i, "<br", 3) == 0 || strncasecmp(decoded + i, "</p", 3) == 0 ||
                         strncasecmp(decoded + i, "</div", 5) == 0 || strncasecmp(decoded + i, "</tr", 4) == 0 ||
                         strncasecmp(decoded + i, "<li", 3) == 0)) {
                    if (nl_run < 2 && oi > 0) { out[oi++] = '\n'; nl_run++; sp_run = 0; }
                }
                in_tag = 1;
                continue;
            }
            if (in_tag) {
                if (c == '>') in_tag = 0;
                continue;
            }
            if (skip_blk) continue;
            if (c == '&') {
                if (strncasecmp(decoded + i, "&amp;", 5) == 0) { c = '&'; i += 4; }
                else if (strncasecmp(decoded + i, "&lt;", 4) == 0) { c = '<'; i += 3; }
                else if (strncasecmp(decoded + i, "&gt;", 4) == 0) { c = '>'; i += 3; }
                else if (strncasecmp(decoded + i, "&quot;", 6) == 0) { c = '"'; i += 5; }
                else if (strncasecmp(decoded + i, "&#39;", 5) == 0 || strncasecmp(decoded + i, "&apos;", 6) == 0) {
                    c = '\'';
                    i += (decoded[i + 1] == '#') ? 4 : 5;
                } else if (strncasecmp(decoded + i, "&nbsp;", 6) == 0) { c = ' '; i += 5; }
            }
        }
        if (c == '\r') continue;
        if (c == '\n') {
            if (nl_run < 2 && oi > 0) { out[oi++] = '\n'; nl_run++; sp_run = 0; }
            continue;
        }
        if (c == 0xE2 && (unsigned char)decoded[i + 1] == 0x80) {
            unsigned char b2 = (unsigned char)decoded[i + 2];
            if (b2 == 0x98 || b2 == 0x99) { c = '\''; i += 2; }
            else if (b2 == 0x9C || b2 == 0x9D) { c = '"'; i += 2; }
            else if (b2 == 0x93 || b2 == 0x94) { c = '-'; i += 2; }
            else { i += 2; continue; }
        }
        if (c == '\t' || c == ' ') {
            if (sp_run == 0 && oi > 0 && out[oi - 1] != '\n') { out[oi++] = ' '; sp_run = 1; }
            continue;
        }
        if (c >= 32 && c <= 126) {
            out[oi++] = (char)c;
            nl_run = 0;
            sp_run = 0;
        }
    }
    out[oi] = '\0';
    free(decoded);
    if (oi == 0) snprintf(out, sz, "(Empty message body)");
}

static int mail_sync_imap(void) {
    if (!g_mail_user[0]) {
        snprintf(g_mail_err, sizeof(g_mail_err), "Enter your email address first.");
        return 0;
    }
    if (!g_mail_pass[0]) {
        snprintf(g_mail_err, sizeof(g_mail_err), "Enter your password or App Password first.");
        return 0;
    }
    if (!g_mail_server[0]) {
        snprintf(g_mail_err, sizeof(g_mail_err), "Enter an IMAP server hostname.");
        return 0;
    }

    const char *cfg = "/tmp/.rp2_mail_cfg";
    mail_write_curl_cfg(cfg);
    char base[192];
    mail_build_base_url(base, sizeof(base));

    char cmd[512];
    char *out = calloc(1, 32768);
    if (!out) { unlink(cfg); return 0; }

    snprintf(cmd, sizeof(cmd), "/usr/bin/curl -sS -m 14 -K %s --url \"%s/\" -X \"EXAMINE INBOX\" 2>&1", cfg, base);
    run_curl_capture(cmd, out, 32768);

    const char *ex = strstr(out, " EXISTS");
    if (!ex) {
        if (strcasestr(out, "Login denied") || strcasestr(out, "AUTHENTICATIONFAILED") || strcasestr(out, "(67)")) {
            snprintf(g_mail_err, sizeof(g_mail_err), "Login denied. Check email and App Password.");
        } else if (strcasestr(out, "Could not resolve") || strcasestr(out, "(6)")) {
            snprintf(g_mail_err, sizeof(g_mail_err), "Cannot reach %s. Check Wi-Fi.", g_mail_server);
        } else if (strcasestr(out, "timed out") || strcasestr(out, "(28)")) {
            snprintf(g_mail_err, sizeof(g_mail_err), "Connection timed out to %s.", g_mail_server);
        } else {
            snprintf(g_mail_err, sizeof(g_mail_err), "Sign-in failed: %.96s", out[0] ? out : "No server response");
        }
        snprintf(g_mail_status, sizeof(g_mail_status), "SIGN-IN FAILED");
        free(out);
        unlink(cfg);
        return 0;
    }

    const char *num = ex;
    while (num > out && num[-1] >= '0' && num[-1] <= '9') num--;
    int total = atoi(num);
    g_mail_total_exists = total;
    g_mail_signed_in = 1;
    g_mail_err[0] = '\0';
    mail_save_conf();

    g_mail_count = 0;
    if (total > 0) {
        int start = (total > MAX_MAIL) ? (total - MAX_MAIL + 1) : 1;
        out[0] = '\0';
        snprintf(cmd, sizeof(cmd),
                 "/usr/bin/curl -s -m 18 -K %s --url \"%s/INBOX\" -X \"FETCH %d:%d (UID FLAGS ENVELOPE)\" 2>/dev/null",
                 cfg, base, start, total);
        run_curl_capture(cmd, out, 32768);

        MailMsg parsed[MAX_MAIL];
        int pcnt = 0;
        const char *p = out;
        while ((p = strstr(p, " FETCH (")) != NULL && pcnt < MAX_MAIL) {
            p += 8;
            const char *line_end = strstr(p, "\n* ");
            const char *chunk_end = line_end ? line_end : (p + strlen(p));
            MailMsg m;
            memset(&m, 0, sizeof(m));
            m.unread = 1;

            const char *up = strstr(p, "UID ");
            if (up && up < chunk_end) m.uid = strtoul(up + 4, NULL, 10);

            const char *fp = strstr(p, "FLAGS (");
            if (fp && fp < chunk_end) {
                const char *fe = strchr(fp + 7, ')');
                if (fe && fe < chunk_end) {
                    const char *sn = strstr(fp + 7, "\\Seen");
                    if (sn && sn < fe) m.unread = 0;
                }
            }

            const char *ep = strstr(p, "ENVELOPE (");
            if (ep && ep < chunk_end) {
                ep += 10;
                char raw_date[96] = "", raw_subj[192] = "";
                mail_parse_imap_str(&ep, raw_date, sizeof(raw_date));
                mail_parse_imap_str(&ep, raw_subj, sizeof(raw_subj));
                mail_shorten_date(raw_date, m.date, sizeof(m.date));
                mail_decode_rfc2047(raw_subj, m.subject, sizeof(m.subject));
                if (!m.subject[0]) snprintf(m.subject, sizeof(m.subject), "(No Subject)");

                while (*ep == ' ') ep++;
                if (*ep == '(') {
                    ep++;
                    while (*ep == ' ') ep++;
                    if (*ep == '(') {
                        ep++;
                        char fname[96] = "", adl[32] = "", mbox[64] = "", host[64] = "";
                        mail_parse_imap_str(&ep, fname, sizeof(fname));
                        mail_parse_imap_str(&ep, adl, sizeof(adl));
                        mail_parse_imap_str(&ep, mbox, sizeof(mbox));
                        mail_parse_imap_str(&ep, host, sizeof(host));
                        char dec_name[96] = "";
                        mail_decode_rfc2047(fname, dec_name, sizeof(dec_name));
                        if (dec_name[0]) snprintf(m.from, sizeof(m.from), "%s", dec_name);
                        else if (mbox[0] && host[0]) snprintf(m.from, sizeof(m.from), "%s@%s", mbox, host);
                        else snprintf(m.from, sizeof(m.from), "Unknown Sender");
                    }
                } else {
                    mail_skip_imap_item(&ep);
                    snprintf(m.from, sizeof(m.from), "Unknown Sender");
                }
                snprintf(m.body, sizeof(m.body), "Press A to load and read this message.");
                parsed[pcnt++] = m;
            }
            p = line_end ? (line_end + 1) : chunk_end;
        }
        for (int i = 0; i < pcnt; i++) {
            g_mail[i] = parsed[pcnt - 1 - i];
        }
        g_mail_count = pcnt;
    }

    free(out);
    unlink(cfg);
    if (g_mail_cursor >= g_mail_count) g_mail_cursor = 0;
    g_mail_scroll = 0;
    g_mail_view = MAIL_INBOX;
    snprintf(g_mail_status, sizeof(g_mail_status), "INBOX: %d TOTAL", total);
    return 1;
}

static void mail_fetch_body(int idx) {
    if (idx < 0 || idx >= g_mail_count) return;
    MailMsg *m = &g_mail[idx];
    if (m->body_loaded || m->uid == 0) return;

    const char *cfg = "/tmp/.rp2_mail_cfg";
    mail_write_curl_cfg(cfg);
    char base[192];
    mail_build_base_url(base, sizeof(base));
    char *raw = calloc(1, 32768);
    if (!raw) { unlink(cfg); return; }

    char cmd[512];
    snprintf(cmd, sizeof(cmd), "/usr/bin/curl -s -m 16 -K %s --url \"%s/INBOX/;UID=%lu;SECTION=1\" 2>/dev/null",
             cfg, base, m->uid);
    run_curl_capture(cmd, raw, 32768);
    if (!raw[0] || strcasestr(raw, "Content-Type: multipart/")) {
        raw[0] = '\0';
        snprintf(cmd, sizeof(cmd), "/usr/bin/curl -s -m 16 -K %s --url \"%s/INBOX/;UID=%lu;SECTION=TEXT\" 2>/dev/null",
                 cfg, base, m->uid);
        run_curl_capture(cmd, raw, 32768);
    }
    unlink(cfg);

    if (raw[0]) {
        mail_clean_body(raw, m->body, sizeof(m->body));
        m->body_loaded = 1;
        m->unread = 0;
    } else {
        snprintf(m->body, sizeof(m->body), "Could not download message body. Press Y to retry.");
    }
    free(raw);
}

#define BIBLE_MAX_BOOKS 66
#define BIBLE_MAX_CHAPS 1200
#define BIBLE_MAX_WORDS 6400
#define BIBLE_MAX_LINES 1400
#define BIBLE_MAX_PAGES 96

typedef struct {
    char name[24];
    uint16_t chap_start;
    uint16_t chap_cnt;
    uint32_t testament;
} BibleBook;

typedef struct {
    uint32_t offset;
    uint32_t length;
} BibleChapIdx;

typedef struct {
    const char *name;
    uint8_t paper[3];
    uint8_t paper_dark[3];
    uint8_t edge[3];
    uint8_t ink[3];
    uint8_t muted[3];
    uint8_t crimson[3];
    uint8_t gold[3];
    uint8_t card[3];
    uint8_t card_hi[3];
    int night;
} BibleTheme;

static const BibleTheme BIBLE_THEMES[3] = {
    {
        "Parchment",
        {247, 241, 227}, {228, 217, 194}, { 88,  64,  42},
        { 33,  25,  19}, {116,  98,  78}, {148,  36,  40},
        {162, 122,  56}, {238, 229, 210}, {225, 212, 186}, 0
    },
    {
        "Aged Vellum",
        {236, 223, 197}, {214, 196, 166}, { 74,  52,  32},
        { 36,  25,  17}, {110,  90,  68}, {138,  30,  34},
        {142, 102,  42}, {225, 209, 179}, {211, 192, 158}, 0
    },
    {
        "Candlelight",
        { 22,  19,  17}, { 13,  11,  10}, { 46,  36,  28},
        {228, 218, 198}, {150, 136, 116}, {214,  98,  94},
        {198, 158,  90}, { 33,  28,  24}, { 50,  42,  36}, 1
    }
};

typedef struct {
    const char *ptr;
    uint16_t len;
    uint16_t vnum;
    uint8_t flags;
} BibleWord;

typedef struct {
    uint16_t w_start;
    uint16_t w_count;
    int16_t x_off;
    int16_t y_off;
    int16_t max_w;
    uint8_t flags;
} BibleLine;

typedef struct {
    int is_plate;
    int line_start;
    int line_count;
    char drop_ch;
    int drop_w;
    int drop_y;
} BiblePage;

static BibleBook g_bible_books[BIBLE_MAX_BOOKS];
static BibleChapIdx g_bible_chaps[BIBLE_MAX_CHAPS];
static int g_bible_book_cnt = 0;
static int g_bible_chap_total = 0;
static char g_bible_trans[56] = "Berean Standard Bible (BSB)";
static char g_bible_path[128] = "";
static int g_bible_ready = 0;
static int g_bible_book = 0;
static int g_bible_chap = 0;
static int g_bible_page = 0;
static int g_bible_page_cnt = 1;
static int g_bible_theme = 0;
static int g_bible_font_idx = 1;
static int g_bible_bm_book = 18;
static int g_bible_bm_chap = 22;
static int g_bible_bm_page = 1;
static int g_bible_mode = 0;
static int g_bible_pick_book = 0;
static int g_bible_pick_chap = 0;
static char g_bible_text[32768] = "Bible database not loaded.";
static char g_bible_excerpt[260] = "";

static BibleWord g_bible_words[BIBLE_MAX_WORDS];
static int g_bible_word_cnt = 0;
static BibleLine g_bible_lines[BIBLE_MAX_LINES];
static int g_bible_line_cnt = 0;
static BiblePage g_bible_pages[BIBLE_MAX_PAGES];

static uint32_t *g_bible_paper_cache = NULL;
static int g_bible_paper_theme = -1;
static uint8_t *g_bible_plate_gray = NULL;
static int g_bible_plate_w = 0;
static int g_bible_plate_h = 0;
static int g_bible_plate_idx = -1;
static uint32_t *g_bible_flip_a = NULL;
static uint32_t *g_bible_flip_b = NULL;

static const BibleFont *bible_body_font(void) {
    if (g_bible_font_idx == 0) return &BIBLE_FONT_14;
    if (g_bible_font_idx == 2) return &BIBLE_FONT_19;
    return &BIBLE_FONT_16;
}

static const char *bible_font_label(void) {
    if (g_bible_font_idx == 0) return "14pt";
    if (g_bible_font_idx == 2) return "19pt";
    return "16pt";
}

static int bible_char_adv(const BibleFont *f, char c) {
    int ic = (unsigned char)c;
    if (ic < f->first_ch || ic > f->last_ch) {
        if (f->first_ch <= '?' && f->last_ch >= '?') ic = '?';
        else return 0;
    }
    return f->glyphs[ic - f->first_ch].adv;
}

static int bible_span_width(const BibleFont *f, const char *s, size_t len) {
    int w = 0;
    for (size_t i = 0; i < len && s[i]; i++) w += bible_char_adv(f, s[i]);
    return w;
}

static int bible_text_width(const BibleFont *f, const char *s) {
    return bible_span_width(f, s, strlen(s));
}

static void bible_draw_span(Framebuffer *fb, const BibleFont *f, int x, int y, int max_w,
                            const char *s, size_t len, const uint8_t rgb[3]) {
    int cx = x;
    for (size_t i = 0; i < len && s[i]; i++) {
        int ic = (unsigned char)s[i];
        if (ic < f->first_ch || ic > f->last_ch) {
            if (f->first_ch <= '?' && f->last_ch >= '?') ic = '?';
            else continue;
        }
        const BibleGlyph *g = &f->glyphs[ic - f->first_ch];
        if (max_w > 0 && cx - x + g->adv > max_w) break;
        const uint8_t *bm = f->bitmap + g->off;
        for (int row = 0; row < g->h; row++) {
            for (int col = 0; col < g->w; col++) {
                uint8_t a = bm[row * g->w + col];
                if (a > 0) fb_blend_pixel(fb, cx + g->xoff + col, y + g->yoff + row, rgb[0], rgb[1], rgb[2], a);
            }
        }
        cx += g->adv;
    }
}

static void bible_draw_text(Framebuffer *fb, const BibleFont *f, int x, int y, int max_w,
                            const char *s, const uint8_t rgb[3]) {
    bible_draw_span(fb, f, x, y, max_w, s, strlen(s), rgb);
}

static void bible_draw_wrapped(Framebuffer *fb, const BibleFont *f, int x, int y, int max_w, int max_y,
                               const char *s, const uint8_t rgb[3]) {
    int cx = x;
    int cy = y;
    while (*s && cy + f->line_h <= max_y) {
        if (*s == '\n') {
            cx = x;
            cy += f->line_h;
            s++;
            continue;
        }
        while (*s == ' ' && cx == x) s++;
        if (!*s) break;
        const char *we = s;
        while (*we && *we != ' ' && *we != '\n') we++;
        size_t wl = (size_t)(we - s);
        int ww = bible_span_width(f, s, wl);
        if (cx > x && cx - x + ww > max_w) {
            cx = x;
            cy += f->line_h;
            if (cy + f->line_h > max_y) break;
        }
        bible_draw_span(fb, f, cx, cy, max_w - (cx - x), s, wl, rgb);
        cx += ww;
        s = we;
        if (*s == ' ') {
            cx += bible_char_adv(f, ' ');
            s++;
        }
    }
}

static int bible_is_poetry_book(int book) {
    return (book == 17 || book == 18 || book == 19 || book == 21 || book == 24);
}

static int bible_find_illus(int book, int chap0) {
    int ch1 = chap0 + 1;
    for (int i = 0; i < BIBLE_ILLUS_COUNT; i++) {
        if (BIBLE_ILLUS[i].book == book && ch1 >= BIBLE_ILLUS[i].ch_start && ch1 <= BIBLE_ILLUS[i].ch_end) {
            return i;
        }
    }
    int fb_book = book;
    if (book == 2 || book == 4) fb_book = 1;
    else if (book == 20 || book == 21) fb_book = 19;
    else if (book == 27 || book == 28 || book == 30) fb_book = 29;
    else if (book == 33 || book == 34 || book == 35) fb_book = 32;
    else if (book == 36 || book == 38) fb_book = 37;
    else if (book >= 45 && book <= 64) fb_book = (book % 2 == 0) ? 43 : 44;
    for (int i = 0; i < BIBLE_ILLUS_COUNT; i++) {
        if (BIBLE_ILLUS[i].book == fb_book) return i;
    }
    return 0;
}

static void bible_ensure_plate(int idx) {
    if (idx < 0 || idx >= BIBLE_ILLUS_COUNT) idx = 0;
    if (idx == g_bible_plate_idx && g_bible_plate_gray) return;
    if (g_bible_plate_gray) { stbi_image_free(g_bible_plate_gray); g_bible_plate_gray = NULL; }
    static const char *DIRS[3] = {
        "/usr/share/bible/illus",
        "/mnt/sd/rp2os/bible_illus",
        "/work/os/usr/share/bible/illus"
    };
    char path[256];
    int comp = 0;
    for (int i = 0; i < 3; i++) {
        snprintf(path, sizeof(path), "%s/%s", DIRS[i], BIBLE_ILLUS[idx].file);
        if (access(path, R_OK) == 0) {
            g_bible_plate_gray = stbi_load(path, &g_bible_plate_w, &g_bible_plate_h, &comp, 1);
            if (g_bible_plate_gray) break;
        }
    }
    g_bible_plate_idx = idx;
}

static void bible_ensure_paper_cache(const Framebuffer *fb) {
    if (g_bible_paper_cache && g_bible_paper_theme == g_bible_theme) return;
    if (!g_bible_paper_cache) {
        g_bible_paper_cache = malloc((size_t)fb->width * (size_t)fb->height * sizeof(uint32_t));
        if (!g_bible_paper_cache) return;
    }
    const BibleTheme *bt = &BIBLE_THEMES[g_bible_theme];
    for (int y = 0; y < fb->height; y++) {
        uint32_t *row = g_bible_paper_cache + (size_t)y * (size_t)fb->width;
        for (int x = 0; x < fb->width; x++) {
            int r = bt->paper[0];
            int g = bt->paper[1];
            int b = bt->paper[2];

            uint32_t h = (uint32_t)(x * 374761393u + y * 668265263u);
            h = (h ^ (h >> 13)) * 1274126177u;
            int grain = (int)((h >> 24) % 5u) - 2;
            r += grain; g += grain; b += grain;

            if (x < 6) {
                float k = (float)x / 6.0f;
                r = (int)(bt->edge[0] * (1.0f - k * 0.25f));
                g = (int)(bt->edge[1] * (1.0f - k * 0.25f));
                b = (int)(bt->edge[2] * (1.0f - k * 0.25f));
            } else if (x < 30) {
                float u = (float)(x - 6) / 24.0f;
                float s = (1.0f - u) * (1.0f - u) * 0.14f;
                r = (int)(r * (1.0f - s));
                g = (int)(g * (1.0f - s));
                b = (int)(b * (1.0f - s));
            } else if (x >= fb->width - 10) {
                int rx = fb->width - 1 - x;
                if (rx < 4) {
                    r = bt->edge[0]; g = bt->edge[1]; b = bt->edge[2];
                } else if ((rx % 2) == 0) {
                    r = bt->paper_dark[0]; g = bt->paper_dark[1]; b = bt->paper_dark[2];
                }
            }

            if (y < 5 || y >= fb->height - 5) {
                int dy = (y < 5) ? (5 - y) : (y - (fb->height - 6));
                float s = (float)dy * 0.025f;
                r = (int)(r * (1.0f - s));
                g = (int)(g * (1.0f - s));
                b = (int)(b * (1.0f - s));
            }

            if (r < 0) r = 0; else if (r > 255) r = 255;
            if (g < 0) g = 0; else if (g > 255) g = 255;
            if (b < 0) b = 0; else if (b > 255) b = 255;
            row[x] = pack_rgb(fb, (uint8_t)r, (uint8_t)g, (uint8_t)b);
        }
    }
    g_bible_paper_theme = g_bible_theme;
}

static void bible_blit_paper(Framebuffer *fb) {
    if (fb->headless || !fb->mem) return;
    bible_ensure_paper_cache(fb);
    if (!g_bible_paper_cache) return;
    size_t row_bytes = (size_t)fb->width * 4;
    for (int y = 0; y < fb->height; y++) {
        int py = y + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        memcpy(fb->mem + (size_t)py * (size_t)fb->line_len,
               g_bible_paper_cache + (size_t)y * (size_t)fb->width, row_bytes);
    }
}

static void bible_blit_engraving(Framebuffer *fb, int dx, int dy, int dw, int dh,
                                 const uint8_t *gray, int sw, int sh, const BibleTheme *bt) {
    if (fb->headless || !fb->mem || !gray || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    const uint8_t dk_r = bt->night ? 14 : (uint8_t)(bt->ink[0] + 6);
    const uint8_t dk_g = bt->night ? 11 : (uint8_t)(bt->ink[1] + 4);
    const uint8_t dk_b = bt->night ?  9 : (uint8_t)(bt->ink[2] + 2);
    const uint8_t lt_r = bt->night ? 216 : bt->paper[0];
    const uint8_t lt_g = bt->night ? 198 : bt->paper[1];
    const uint8_t lt_b = bt->night ? 166 : bt->paper[2];

    for (int y = 0; y < dh; y++) {
        int ty = dy + y;
        if (ty < 0 || ty >= fb->height) continue;
        int py = ty + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        float sy = ((float)y + 0.5f) * (float)sh / (float)dh - 0.5f;
        int y0 = (int)floorf(sy);
        int y1 = y0 + 1;
        float fy = sy - (float)y0;
        if (y0 < 0) y0 = 0;
        if (y1 >= sh) y1 = sh - 1;
        const uint8_t *r0 = gray + (size_t)y0 * (size_t)sw;
        const uint8_t *r1 = gray + (size_t)y1 * (size_t)sw;
        uint32_t *dst = (uint32_t *)(fb->mem + (size_t)py * (size_t)fb->line_len);
        for (int x = 0; x < dw; x++) {
            int tx = dx + x;
            if (tx < 0 || tx >= fb->width) continue;
            float sx = ((float)x + 0.5f) * (float)sw / (float)dw - 0.5f;
            int x0 = (int)floorf(sx);
            int x1 = x0 + 1;
            float fx = sx - (float)x0;
            if (x0 < 0) x0 = 0;
            if (x1 >= sw) x1 = sw - 1;
            float top = (float)r0[x0] * (1.0f - fx) + (float)r0[x1] * fx;
            float bot = (float)r1[x0] * (1.0f - fx) + (float)r1[x1] * fx;
            float lum = (top * (1.0f - fy) + bot * fy) / 255.0f;
            uint8_t cr = (uint8_t)(dk_r + (lt_r - dk_r) * lum);
            uint8_t cg = (uint8_t)(dk_g + (lt_g - dk_g) * lum);
            uint8_t cb = (uint8_t)(dk_b + (lt_b - dk_b) * lum);
            dst[tx] = pack_rgb(fb, cr, cg, cb);
        }
    }
}

static void bible_draw_ornament(Framebuffer *fb, int cx, int cy, int half_w, const uint8_t gold[3]) {
    fb_fill_rect_alpha(fb, cx - half_w, cy, half_w - 10, 1, gold, 180);
    fb_fill_rect_alpha(fb, cx + 10, cy, half_w - 10, 1, gold, 180);
    for (int d = -4; d <= 4; d++) {
        int span = 4 - abs(d);
        fb_fill_rect_rgb(fb, cx - span, cy + d, span * 2 + 1, 1, gold);
    }
    fb_fill_circle_f(fb, (float)(cx - 10), (float)cy, 1.8f, gold, 210);
    fb_fill_circle_f(fb, (float)(cx + 10), (float)cy, 1.8f, gold, 210);
}

static void bible_draw_ribbon(Framebuffer *fb, int x, int h, const uint8_t crimson[3]) {
    int w = 18;
    for (int ry = 0; ry < h; ry++) {
        for (int rx = 0; rx < w; rx++) {
            int notch = ry - (h - 9);
            if (notch > 0) {
                int dist = abs(rx - (w / 2));
                if (dist < notch) continue;
            }
            float shade = 1.0f - 0.22f * fabsf(((float)rx / (float)(w - 1)) - 0.35f);
            uint8_t cr = (uint8_t)(crimson[0] * shade);
            uint8_t cg = (uint8_t)(crimson[1] * shade);
            uint8_t cb = (uint8_t)(crimson[2] * shade);
            fb_blend_pixel(fb, x + rx, ry, cr, cg, cb, 238);
        }
    }
}

static void bible_paginate(void) {
    const BibleFont *bf = bible_body_font();
    const int sp_w = bible_char_adv(bf, ' ');
    const int text_w = 550;
    const int body_top = 52;
    const int body_bot = 428;
    const int poetry = bible_is_poetry_book(g_bible_book);

    g_bible_word_cnt = 0;
    g_bible_line_cnt = 0;
    g_bible_page_cnt = 0;
    g_bible_excerpt[0] = '\0';

    const char *p = g_bible_text;
    int verse_idx = 0;
    while (*p && g_bible_word_cnt < BIBLE_MAX_WORDS) {
        while (*p == '\n' || *p == '\r' || *p == ' ') p++;
        if (!*p) break;
        const char *line_end = strchr(p, '\n');
        const char *seg_end = line_end ? line_end : (p + strlen(p));
        while (seg_end > p && (seg_end[-1] == '\r' || seg_end[-1] == ' ')) seg_end--;

        int vnum = 0;
        const char *q = p;
        while (q < seg_end && *q >= '0' && *q <= '9') {
            vnum = vnum * 10 + (*q - '0');
            q++;
        }
        if (q > p && q < seg_end && *q == ' ') {
            while (q < seg_end && *q == ' ') q++;
        } else {
            vnum = 0;
            q = p;
        }

        if (verse_idx == 0 && q < seg_end) {
            size_t elen = (size_t)(seg_end - q);
            if (elen >= sizeof(g_bible_excerpt) - 1) elen = sizeof(g_bible_excerpt) - 4;
            memcpy(g_bible_excerpt, q, elen);
            g_bible_excerpt[elen] = '\0';
            if ((size_t)(seg_end - q) > elen) strcat(g_bible_excerpt, "...");
        }

        int first_in_verse = 1;
        while (q < seg_end && g_bible_word_cnt < BIBLE_MAX_WORDS) {
            while (q < seg_end && *q == ' ') q++;
            if (q >= seg_end) break;
            const char *we = q;
            while (we < seg_end && *we != ' ') we++;
            BibleWord *bw = &g_bible_words[g_bible_word_cnt++];
            bw->ptr = q;
            bw->len = (uint16_t)(we - q);
            bw->vnum = first_in_verse ? (uint16_t)vnum : 0;
            bw->flags = 0;
            if (first_in_verse) {
                if (verse_idx == 0) {
                    bw->flags |= 1;
                    char fc = q[0];
                    if ((fc >= 'A' && fc <= 'Z') || (fc >= 'a' && fc <= 'z')) bw->flags |= 2;
                } else if (poetry || (verse_idx % 4) == 0) {
                    bw->flags |= 1;
                }
            }
            first_in_verse = 0;
            q = we;
        }
        verse_idx++;
        if (!line_end) break;
        p = line_end + 1;
    }

    g_bible_pages[g_bible_page_cnt].is_plate = 1;
    g_bible_pages[g_bible_page_cnt].line_start = 0;
    g_bible_pages[g_bible_page_cnt].line_count = 0;
    g_bible_pages[g_bible_page_cnt].drop_ch = 0;
    g_bible_pages[g_bible_page_cnt].drop_w = 0;
    g_bible_pages[g_bible_page_cnt].drop_y = 0;
    g_bible_page_cnt++;

    if (g_bible_word_cnt == 0) return;

    char drop_ch = 0;
    int drop_w = 0;
    if (g_bible_words[0].flags & 2) {
        char fc = g_bible_words[0].ptr[0];
        if (fc >= 'a' && fc <= 'z') fc = (char)(fc - 32);
        drop_ch = fc;
        drop_w = bible_char_adv(&BIBLE_FONT_DROP, fc) + 6;
    }

    int wi = 0;
    int first_text_page = 1;
    while (wi < g_bible_word_cnt && g_bible_page_cnt < BIBLE_MAX_PAGES) {
        BiblePage *pg = &g_bible_pages[g_bible_page_cnt];
        pg->is_plate = 0;
        pg->line_start = g_bible_line_cnt;
        pg->line_count = 0;
        pg->drop_ch = first_text_page ? drop_ch : 0;
        pg->drop_w = first_text_page ? drop_w : 0;
        pg->drop_y = body_top + 2;

        int cur_y = body_top;
        int drop_lines_left = (first_text_page && drop_ch) ? 2 : 0;
        int in_para_first = (first_text_page && drop_ch) ? 1 : 0;

        while (wi < g_bible_word_cnt && cur_y + bf->line_h <= body_bot && g_bible_line_cnt < BIBLE_MAX_LINES) {
            if ((g_bible_words[wi].flags & 1) && pg->line_count > 0) {
                cur_y += poetry ? 5 : 9;
                if (cur_y + bf->line_h > body_bot) break;
                in_para_first = 1;
            }
            int x_off = 0;
            uint8_t lflags = 0;
            if (drop_lines_left > 0) {
                x_off = drop_w;
                lflags |= 2;
                drop_lines_left--;
            } else if (poetry && !(g_bible_words[wi].flags & 1)) {
                x_off = 22;
                lflags |= 4;
            } else if (!poetry && in_para_first && !(g_bible_words[wi].flags & 2)) {
                x_off = 18;
            }
            in_para_first = 0;

            int avail = text_w - x_off;
            int w_start = wi;
            int line_w = 0;
            int count = 0;

            while (wi < g_bible_word_cnt) {
                if (count > 0 && (g_bible_words[wi].flags & 1)) break;
                BibleWord *bw = &g_bible_words[wi];
                int v_w = 0;
                if (bw->vnum > 0 && !(bw->flags & 2)) {
                    char vb[8];
                    snprintf(vb, sizeof(vb), "%u", (unsigned)bw->vnum);
                    v_w = bible_text_width(&BIBLE_FONT_VNUM, vb) + 4;
                    if (count > 0) v_w += 6;
                }
                const char *wp = (bw->flags & 2) ? (bw->ptr + 1) : bw->ptr;
                size_t wl = (bw->flags & 2) ? (bw->len > 0 ? (size_t)(bw->len - 1) : 0) : (size_t)bw->len;
                int ww = v_w + bible_span_width(bf, wp, wl);
                int add = (count > 0 ? sp_w : 0) + ww;
                if (count > 0 && line_w + add > avail) break;
                line_w += add;
                count++;
                wi++;
            }
            if (count == 0) { wi++; continue; }

            if (wi >= g_bible_word_cnt || (g_bible_words[wi].flags & 1) || poetry) {
                lflags |= 1;
            }
            BibleLine *ln = &g_bible_lines[g_bible_line_cnt++];
            ln->w_start = (uint16_t)w_start;
            ln->w_count = (uint16_t)count;
            ln->x_off = (int16_t)x_off;
            ln->y_off = (int16_t)cur_y;
            ln->max_w = (int16_t)avail;
            ln->flags = lflags;
            pg->line_count++;
            cur_y += bf->line_h;
        }
        g_bible_page_cnt++;
        first_text_page = 0;
    }

    if (g_bible_page >= g_bible_page_cnt) g_bible_page = g_bible_page_cnt - 1;
    if (g_bible_page < 0) g_bible_page = 0;
}

static void bible_save_state(void) {
    FILE *f = fopen("/mnt/internal/bible_state.dat", "w");
    if (f) {
        fprintf(f, "%d %d %d %d %d %d %d %d\n",
                g_bible_book, g_bible_chap, g_bible_page,
                g_bible_theme, g_bible_font_idx,
                g_bible_bm_book, g_bible_bm_chap, g_bible_bm_page);
        fclose(f);
    }
}

static void bible_save_bookmark(void) {
    g_bible_bm_book = g_bible_book;
    g_bible_bm_chap = g_bible_chap;
    g_bible_bm_page = g_bible_page;
    FILE *f = fopen("/mnt/internal/bible_bm.dat", "w");
    if (f) {
        fprintf(f, "%d %d %d\n", g_bible_bm_book, g_bible_bm_chap, g_bible_bm_page);
        fclose(f);
    }
    bible_save_state();
}

static void bible_load_chapter(int book, int chap) {
    if (!g_bible_ready || g_bible_book_cnt <= 0) return;
    if (book < 0) book = 0;
    if (book >= g_bible_book_cnt) book = g_bible_book_cnt - 1;
    int cc = g_bible_books[book].chap_cnt;
    if (cc <= 0) return;
    if (chap < 0) chap = 0;
    if (chap >= cc) chap = cc - 1;
    g_bible_book = book;
    g_bible_chap = chap;
    g_bible_page = 0;

    int gi = g_bible_books[book].chap_start + chap;
    if (gi < 0 || gi >= g_bible_chap_total) return;
    FILE *f = fopen(g_bible_path, "rb");
    if (!f) return;
    uint32_t off = g_bible_chaps[gi].offset;
    uint32_t len = g_bible_chaps[gi].length;
    if (len >= sizeof(g_bible_text)) len = (uint32_t)(sizeof(g_bible_text) - 1);
    if (fseek(f, (long)off, SEEK_SET) == 0) {
        size_t n = fread(g_bible_text, 1, len, f);
        g_bible_text[n] = '\0';
    }
    fclose(f);
    bible_paginate();
}

static void bible_step_chapter(int delta) {
    if (!g_bible_ready || g_bible_book_cnt <= 0) return;
    int b = g_bible_book;
    int c = g_bible_chap + delta;
    while (c < 0) {
        b = (b + g_bible_book_cnt - 1) % g_bible_book_cnt;
        c += g_bible_books[b].chap_cnt;
    }
    while (c >= g_bible_books[b].chap_cnt) {
        c -= g_bible_books[b].chap_cnt;
        b = (b + 1) % g_bible_book_cnt;
    }
    bible_load_chapter(b, c);
}

static void bible_step_page(int delta) {
    if (!g_bible_ready) return;
    int np = g_bible_page + delta;
    if (np < 0) {
        bible_step_chapter(-1);
        g_bible_page = g_bible_page_cnt - 1;
    } else if (np >= g_bible_page_cnt) {
        bible_step_chapter(1);
        g_bible_page = 0;
    } else {
        g_bible_page = np;
    }
}

static void bible_copy_fb(const Framebuffer *fb, uint32_t *dst) {
    size_t row_bytes = (size_t)fb->width * 4;
    for (int y = 0; y < fb->height; y++) {
        int py = y + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        memcpy(dst + (size_t)y * (size_t)fb->width,
               fb->mem + (size_t)py * (size_t)fb->line_len, row_bytes);
    }
}

static void bible_animate_flip(Framebuffer *fb, const uint32_t *prev_buf, const uint32_t *next_buf, int dir) {
    if (fb->headless || !fb->mem || !prev_buf || !next_buf) return;
    const BibleTheme *bt = &BIBLE_THEMES[g_bible_theme];
    const int steps = 10;
    const int w = fb->width;
    const int h = fb->height;

    for (int s = 1; s < steps; s++) {
        float t = (float)s / (float)steps;
        float e = (t < 0.5f) ? (4.0f * t * t * t) : (1.0f - powf(-2.0f * t + 2.0f, 3.0f) * 0.5f);
        float swell = sinf(e * 3.14159265f);
        int curl_w = 18 + (int)(44.0f * swell);
        int shad_w = 10 + (int)(30.0f * swell);
        int fold_x = (dir > 0) ? (int)((1.0f - e) * (float)w) : (int)(e * (float)w);

        const uint32_t *left_src = (dir > 0) ? prev_buf : next_buf;
        const uint32_t *right_src = (dir > 0) ? next_buf : prev_buf;

        for (int y = 0; y < h; y++) {
            int py = y + fb->y_off;
            if (py < 0 || py >= fb->phys_height) continue;
            uint32_t *dst = (uint32_t *)(fb->mem + (size_t)py * (size_t)fb->line_len);
            const uint32_t *ls = left_src + (size_t)y * (size_t)w;
            const uint32_t *rs = right_src + (size_t)y * (size_t)w;

            int c0 = (dir > 0) ? (fold_x - curl_w) : fold_x;
            int c1 = (dir > 0) ? fold_x : (fold_x + curl_w);
            int s0 = (dir > 0) ? fold_x : (fold_x - shad_w);
            int s1 = (dir > 0) ? (fold_x + shad_w) : fold_x;

            for (int x = 0; x < w; x++) {
                if (x >= c0 && x < c1) {
                    float u = (dir > 0)
                        ? (float)(x - c0) / (float)(curl_w > 0 ? curl_w : 1)
                        : (float)(c1 - 1 - x) / (float)(curl_w > 0 ? curl_w : 1);
                    float lit = 0.72f + 0.30f * sinf(u * 2.55f);
                    if (u > 0.82f) lit *= 0.78f;
                    int mx = fold_x + (fold_x - x);
                    if (mx < 0) mx = 0;
                    if (mx >= w) mx = w - 1;
                    uint32_t gp = (dir > 0) ? ls[mx] : rs[mx];
                    int gr = (int)((gp >> fb->ro) & 0xFF);
                    int gg = (int)((gp >> fb->go) & 0xFF);
                    int gb = (int)((gp >> fb->bo) & 0xFF);
                    int pr = (int)((bt->paper[0] * 0.86f + gr * 0.14f) * lit);
                    int pg = (int)((bt->paper[1] * 0.86f + gg * 0.14f) * lit);
                    int pb = (int)((bt->paper[2] * 0.86f + gb * 0.14f) * lit);
                    if (pr > 255) pr = 255;
                    if (pg > 255) pg = 255;
                    if (pb > 255) pb = 255;
                    dst[x] = pack_rgb(fb, (uint8_t)pr, (uint8_t)pg, (uint8_t)pb);
                } else if (x >= s0 && x < s1) {
                    float d = (dir > 0)
                        ? (float)(x - s0) / (float)(shad_w > 0 ? shad_w : 1)
                        : (float)(s1 - 1 - x) / (float)(shad_w > 0 ? shad_w : 1);
                    float dark = 0.56f + 0.44f * sqrtf(d);
                    uint32_t sp = (dir > 0) ? rs[x] : ls[x];
                    uint8_t sr = (uint8_t)(((sp >> fb->ro) & 0xFF) * dark);
                    uint8_t sg = (uint8_t)(((sp >> fb->go) & 0xFF) * dark);
                    uint8_t sb = (uint8_t)(((sp >> fb->bo) & 0xFF) * dark);
                    dst[x] = pack_rgb(fb, sr, sg, sb);
                } else if (x < fold_x) {
                    dst[x] = ls[x];
                } else {
                    dst[x] = rs[x];
                }
            }
        }
        fb_present(fb);
        usleep(10000);
    }
}

static void bible_init(void) {
    if (g_bible_ready) return;
    static const char *PATHS[4] = {
        "/mnt/sd/rp2os/niv.bin",
        "/mnt/sd/rp2os/bible.bin",
        "/usr/share/bible/bible.bin",
        "/work/os/usr/share/bible/bible.bin"
    };
    FILE *f = NULL;
    for (int i = 0; i < 4; i++) {
        f = fopen(PATHS[i], "rb");
        if (f) {
            snprintf(g_bible_path, sizeof(g_bible_path), "%s", PATHS[i]);
            break;
        }
    }
    if (!f) {
        snprintf(g_bible_text, sizeof(g_bible_text),
                 "Bible database not found.\n\nCopy bible.bin or niv.bin to /mnt/sd/rp2os/ to read all 66 books offline.");
        return;
    }
    uint8_t hdr[64];
    if (fread(hdr, 1, 64, f) != 64 || memcmp(hdr, "RP2B", 4) != 0) {
        fclose(f);
        return;
    }
    uint32_t bcnt = 0, ccnt = 0;
    memcpy(&bcnt, hdr + 4, 4);
    memcpy(&ccnt, hdr + 8, 4);
    if (bcnt == 0 || bcnt > BIBLE_MAX_BOOKS || ccnt == 0 || ccnt > BIBLE_MAX_CHAPS) {
        fclose(f);
        return;
    }
    memcpy(g_bible_trans, hdr + 12, 52);
    g_bible_trans[52] = '\0';
    for (uint32_t i = 0; i < bcnt; i++) {
        uint8_t rec[32];
        if (fread(rec, 1, 32, f) != 32) { fclose(f); return; }
        memcpy(g_bible_books[i].name, rec, 24);
        g_bible_books[i].name[23] = '\0';
        memcpy(&g_bible_books[i].chap_start, rec + 24, 2);
        memcpy(&g_bible_books[i].chap_cnt, rec + 26, 2);
        memcpy(&g_bible_books[i].testament, rec + 28, 4);
    }
    for (uint32_t i = 0; i < ccnt; i++) {
        uint8_t rec[8];
        if (fread(rec, 1, 8, f) != 8) { fclose(f); return; }
        memcpy(&g_bible_chaps[i].offset, rec, 4);
        memcpy(&g_bible_chaps[i].length, rec + 4, 4);
    }
    fclose(f);
    g_bible_book_cnt = (int)bcnt;
    g_bible_chap_total = (int)ccnt;
    g_bible_ready = 1;

    int saved_page = 0;
    FILE *sf = fopen("/mnt/internal/bible_state.dat", "r");
    if (sf) {
        int sb = 0, sc = 0, sp = 0, sth = 0, sfi = 1, bmb = 18, bmc = 22, bmp = 1;
        if (fscanf(sf, "%d %d %d %d %d %d %d %d", &sb, &sc, &sp, &sth, &sfi, &bmb, &bmc, &bmp) == 8) {
            if (sb >= 0 && sb < g_bible_book_cnt) { g_bible_book = sb; g_bible_chap = sc; saved_page = sp; }
            if (sth >= 0 && sth < 3) g_bible_theme = sth;
            if (sfi >= 0 && sfi < 3) g_bible_font_idx = sfi;
            if (bmb >= 0 && bmb < g_bible_book_cnt) { g_bible_bm_book = bmb; g_bible_bm_chap = bmc; g_bible_bm_page = bmp; }
        }
        fclose(sf);
    } else {
        FILE *bf = fopen("/mnt/internal/bible_bm.dat", "r");
        if (bf) {
            int bb = 0, bc = 0, bp = 1;
            int r = fscanf(bf, "%d %d %d", &bb, &bc, &bp);
            if (r >= 2 && bb >= 0 && bb < g_bible_book_cnt) {
                g_bible_bm_book = bb;
                g_bible_bm_chap = bc;
                g_bible_bm_page = (r >= 3) ? bp : 1;
            }
            fclose(bf);
        }
    }
    bible_load_chapter(g_bible_book, g_bible_chap);
    if (saved_page >= 0 && saved_page < g_bible_page_cnt) g_bible_page = saved_page;
}

static void sanitize_ascii(char *s) {
    char *r = s, *w = s;
    while (*r) {
        unsigned char c = (unsigned char)*r;
        if (c >= 32 && c <= 126) {
            *w++ = (char)c;
            r++;
        } else if ((c & 0xE0) == 0xC0 && r[1]) {
            r += 2;
        } else if ((c & 0xF0) == 0xE0 && r[1] && r[2]) {
            r += 3;
        } else if ((c & 0xF8) == 0xF0 && r[1] && r[2] && r[3]) {
            r += 4;
        } else {
            r++;
        }
    }
    *w = '\0';
}

static int extract_json_double(const char *json, const char *key, double *out) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *p = strstr(json, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    char *end = NULL;
    double v = strtod(p, &end);
    if (end == p) return 0;
    *out = v;
    return 1;
}

static int extract_json_num_array(const char *sec, const char *key, double *out, int max_n) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":[", key);
    const char *p = strstr(sec, pat);
    if (!p) return 0;
    p += strlen(pat);
    int n = 0;
    while (*p && *p != ']' && n < max_n) {
        while (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r') p++;
        if (*p == ']') break;
        if (strncmp(p, "null", 4) == 0) {
            out[n++] = 0.0;
            p += 4;
            continue;
        }
        char *end = NULL;
        double v = strtod(p, &end);
        if (end == p) break;
        out[n++] = v;
        p = end;
    }
    return n;
}

static int extract_json_str_array(const char *sec, const char *key, char out[][20], int max_n) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":[", key);
    const char *p = strstr(sec, pat);
    if (!p) return 0;
    p += strlen(pat);
    int n = 0;
    while (*p && *p != ']' && n < max_n) {
        while (*p && *p != '"' && *p != ']') p++;
        if (*p != '"') break;
        p++;
        int i = 0;
        while (*p && *p != '"' && i < 19) out[n][i++] = *p++;
        out[n][i] = '\0';
        if (*p == '"') p++;
        n++;
    }
    return n;
}

typedef struct {
    char label[8];
    int hour24;
    int temp;
    int code;
    int pop;
    int is_day;
} WxHour;

typedef struct {
    char day[8];
    int code;
    int hi;
    int lo;
    int pop;
} WxDay;

static int g_local_tz_synced = 0;
static int g_local_tz_custom = 0;
static int g_local_loc_loaded = 0;
static char g_local_city[48] = "Local";
static char g_clock_msg[48] = "";

static char g_wx_city[64] = "";
static char g_wx_loc[64] = "San Francisco, CA";
static int g_wx_cur_temp = 61;
static int g_wx_cur_feels = 59;
static int g_wx_cur_hum = 64;
static int g_wx_cur_wind = 8;
static int g_wx_cur_code = 2;
static int g_wx_cur_is_day = 1;
static int g_wx_today_hi = 65;
static int g_wx_today_lo = 51;
static char g_wx_cond[48] = "Partly Cloudy";
static char g_wx_status[64] = "Press Y to fetch live weather";
static int g_wx_loaded = 0;
static int g_wx_auto_loc = 1;
static int g_wx_hour_scroll = 0;

static WxHour g_wx_hours[24];
static int g_wx_hour_cnt = 0;
static WxDay g_wx_days[6];
static int g_wx_day_cnt = 0;

static const char *wx_wmo_desc(int code) {
    if (code == 0) return "Clear Sky";
    if (code == 1) return "Mostly Clear";
    if (code == 2) return "Partly Cloudy";
    if (code == 3) return "Overcast";
    if (code == 45 || code == 48) return "Foggy";
    if (code >= 51 && code <= 57) return "Drizzle";
    if (code >= 61 && code <= 67) return "Rain";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "Snow";
    if (code >= 80 && code <= 82) return "Rain Showers";
    if (code >= 95) return "Thunderstorm";
    return "Cloudy";
}

static int wx_weekday_from_ymd(int y, int m, int d) {
    static const int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3) y--;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static void wx_format_hour(int h24, char out[8]) {
    int h = ((h24 % 24) + 24) % 24;
    if (h == 0) snprintf(out, 8, "12AM");
    else if (h < 12) snprintf(out, 8, "%dAM", h);
    else if (h == 12) snprintf(out, 8, "12PM");
    else snprintf(out, 8, "%dPM", h - 12);
}

static void wx_populate_defaults(void) {
    if (g_wx_hour_cnt > 0 && g_wx_day_cnt > 0) return;
    static const int ht[12] = { 61, 63, 64, 65, 64, 62, 59, 57, 55, 54, 53, 52 };
    static const int hc[12] = { 2, 1, 0, 1, 2, 2, 2, 1, 0, 0, 1, 2 };
    static const int hp[12] = { 10, 5, 0, 0, 10, 15, 20, 10, 0, 0, 5, 10 };
    g_wx_hour_cnt = 12;
    for (int i = 0; i < 12; i++) {
        int h = (12 + i) % 24;
        if (i == 0) snprintf(g_wx_hours[i].label, 8, "Now");
        else wx_format_hour(h, g_wx_hours[i].label);
        g_wx_hours[i].hour24 = h;
        g_wx_hours[i].temp = ht[i];
        g_wx_hours[i].code = hc[i];
        g_wx_hours[i].pop = hp[i];
        g_wx_hours[i].is_day = (h >= 6 && h < 19) ? 1 : 0;
    }
    static const char *dn[6] = { "Today", "Fri", "Sat", "Sun", "Mon", "Tue" };
    static const int dc[6] = { 2, 61, 80, 1, 0, 2 };
    static const int dhi[6] = { 65, 61, 59, 64, 67, 63 };
    static const int dlo[6] = { 51, 49, 48, 50, 52, 50 };
    static const int dpop[6] = { 20, 75, 60, 10, 0, 25 };
    g_wx_day_cnt = 6;
    for (int i = 0; i < 6; i++) {
        snprintf(g_wx_days[i].day, 8, "%s", dn[i]);
        g_wx_days[i].code = dc[i];
        g_wx_days[i].hi = dhi[i];
        g_wx_days[i].lo = dlo[i];
        g_wx_days[i].pop = dpop[i];
    }
}

static void wx_draw_icon(Framebuffer *fb, float cx, float cy, float sz, int code, int is_day) {
    const uint8_t sun_c[3] = { 255, 212, 58 };
    const uint8_t sun_g[3] = { 255, 180, 40 };
    const uint8_t moon_c[3] = { 226, 234, 252 };
    const uint8_t cloud_hi[3] = { 244, 248, 255 };
    const uint8_t cloud_lo[3] = { 202, 214, 232 };
    const uint8_t rain_c[3] = { 96, 198, 255 };
    const uint8_t snow_c[3] = { 235, 246, 255 };
    const uint8_t bolt_c[3] = { 255, 218, 66 };
    const uint8_t fog_c[3] = { 205, 218, 234 };

    int is_clear = (code == 0 || code == 1);
    int is_partly = (code == 2);
    int is_fog = (code == 45 || code == 48);
    int is_rain = (code >= 51 && code <= 67) || (code >= 80 && code <= 82);
    int is_snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    int is_storm = (code >= 95);

    if (is_clear || is_partly) {
        float scx = is_partly ? (cx - sz * 0.22f) : cx;
        float scy = is_partly ? (cy - sz * 0.20f) : cy;
        float sr = is_partly ? (sz * 0.26f) : (sz * 0.34f);
        if (is_day) {
            fb_fill_circle_f(fb, scx, scy, sr * 1.38f, sun_g, 55);
            for (int i = 0; i < 8; i++) {
                float ang = (float)i * 0.785398f;
                float r0 = sr * 1.24f;
                float r1 = sr * 1.62f;
                fb_draw_thick_line_aa(fb, scx + cosf(ang) * r0, scy + sinf(ang) * r0,
                                      scx + cosf(ang) * r1, scy + sinf(ang) * r1,
                                      sz * 0.08f, sun_c, 225);
            }
            fb_fill_circle_f(fb, scx, scy, sr, sun_c, 255);
        } else {
            fb_fill_circle_f(fb, scx, scy, sr * 1.28f, moon_c, 45);
            fb_fill_circle_f(fb, scx, scy, sr, moon_c, 245);
            const uint8_t cut[3] = { 22, 34, 68 };
            fb_fill_circle_f(fb, scx + sr * 0.48f, scy - sr * 0.22f, sr * 0.84f, cut, 240);
        }
    }

    if (!is_clear) {
        float cyc = (is_rain || is_snow || is_storm) ? (cy - sz * 0.14f) : (is_partly ? (cy + sz * 0.12f) : cy);
        float cxc = is_partly ? (cx + sz * 0.10f) : cx;
        const uint8_t *cc = (is_storm || is_rain) ? cloud_lo : cloud_hi;
        fb_fill_circle_f(fb, cxc - sz * 0.26f, cyc + sz * 0.08f, sz * 0.24f, cc, 250);
        fb_fill_circle_f(fb, cxc + sz * 0.26f, cyc + sz * 0.10f, sz * 0.22f, cc, 250);
        fb_fill_circle_f(fb, cxc - sz * 0.04f, cyc - sz * 0.08f, sz * 0.30f, cloud_hi, 252);
        fb_fill_rect_alpha(fb, (int)(cxc - sz * 0.28f), (int)(cyc + sz * 0.08f),
                           (int)(sz * 0.56f), (int)(sz * 0.24f), cc, 248);
    }

    if (is_rain) {
        for (int i = -1; i <= 1; i++) {
            float rx = cx + (float)i * sz * 0.22f;
            float ry = cy + sz * 0.24f;
            fb_draw_thick_line_aa(fb, rx, ry, rx - sz * 0.08f, ry + sz * 0.22f, sz * 0.09f, rain_c, 240);
        }
    } else if (is_snow) {
        for (int i = -1; i <= 1; i++) {
            float rx = cx + (float)i * sz * 0.23f;
            float ry = cy + sz * 0.30f + ((i == 0) ? sz * 0.09f : 0.0f);
            fb_fill_circle_f(fb, rx, ry, sz * 0.08f, snow_c, 245);
        }
    } else if (is_storm) {
        fb_draw_thick_line_aa(fb, cx + sz * 0.02f, cy + sz * 0.14f, cx - sz * 0.10f, cy + sz * 0.34f, sz * 0.11f, bolt_c, 255);
        fb_draw_thick_line_aa(fb, cx - sz * 0.10f, cy + sz * 0.34f, cx + sz * 0.06f, cy + sz * 0.34f, sz * 0.10f, bolt_c, 255);
        fb_draw_thick_line_aa(fb, cx + sz * 0.06f, cy + sz * 0.34f, cx - sz * 0.08f, cy + sz * 0.54f, sz * 0.11f, bolt_c, 255);
    } else if (is_fog) {
        for (int i = 0; i < 2; i++) {
            float fy = cy + sz * 0.26f + (float)i * sz * 0.15f;
            fb_draw_thick_line_aa(fb, cx - sz * 0.34f, fy, cx + sz * 0.34f, fy, sz * 0.08f, fog_c, 200);
        }
    }
}

static int geolocate_wifi_ip(char *city_out, size_t city_sz, double *lat_out, double *lon_out, int *tz_out) {
    static char geo[4096];
    run_curl_capture("curl -s -m 6 \"http://ip-api.com/json/?fields=status,city,regionName,lat,lon,offset\" 2>/dev/null", geo, sizeof(geo));
    double lat = 0.0, lon = 0.0, off = 0.0;
    char city[64] = "", reg[64] = "";
    if (strstr(geo, "\"success\"") && extract_json_double(geo, "lat", &lat) && extract_json_double(geo, "lon", &lon)) {
        extract_json_str(geo, "city", city, sizeof(city));
        extract_json_str(geo, "regionName", reg, sizeof(reg));
        sanitize_ascii(city);
        sanitize_ascii(reg);
        if (city[0] && reg[0]) snprintf(city_out, city_sz, "%s, %s", city, reg);
        else if (city[0]) snprintf(city_out, city_sz, "%s", city);
        else snprintf(city_out, city_sz, "Current Location");
        *lat_out = lat;
        *lon_out = lon;
        if (tz_out && extract_json_double(geo, "offset", &off)) *tz_out = (int)off;
        if (city[0] && !g_local_tz_custom) snprintf(g_local_city, sizeof(g_local_city), "%s", city);
        return 1;
    }
    run_curl_capture("curl -s -m 6 \"https://ipwho.is/\" 2>/dev/null", geo, sizeof(geo));
    if (extract_json_double(geo, "latitude", &lat) && extract_json_double(geo, "longitude", &lon)) {
        extract_json_str(geo, "city", city, sizeof(city));
        extract_json_str(geo, "region", reg, sizeof(reg));
        sanitize_ascii(city);
        sanitize_ascii(reg);
        if (city[0] && reg[0]) snprintf(city_out, city_sz, "%s, %s", city, reg);
        else if (city[0]) snprintf(city_out, city_sz, "%s", city);
        else snprintf(city_out, city_sz, "Current Location");
        *lat_out = lat;
        *lon_out = lon;
        if (tz_out && extract_json_double(geo, "offset", &off)) *tz_out = (int)off;
        if (city[0] && !g_local_tz_custom) snprintf(g_local_city, sizeof(g_local_city), "%s", city);
        return 1;
    }
    return 0;
}

static void clock_save_loc(void) {
    FILE *f = fopen("/mnt/internal/clock_loc.conf", "w");
    if (f) {
        fprintf(f, "%d\t%s\n", g_local_tz_offset_sec, g_local_city);
        fclose(f);
    }
}

static void clock_load_saved_loc(void) {
    if (g_local_loc_loaded) return;
    g_local_loc_loaded = 1;
    FILE *f = fopen("/mnt/internal/clock_loc.conf", "r");
    if (!f) return;
    char line[128];
    if (fgets(line, sizeof(line), f)) {
        char *tab = strchr(line, '\t');
        if (tab) {
            *tab = '\0';
            int off = atoi(line);
            char *nm = tab + 1;
            size_t nl = strlen(nm);
            while (nl > 0 && (nm[nl - 1] == '\n' || nm[nl - 1] == '\r')) nm[--nl] = '\0';
            if (nm[0] && off >= -12 * 3600 && off <= 14 * 3600) {
                g_local_tz_offset_sec = off;
                snprintf(g_local_city, sizeof(g_local_city), "%s", nm);
                g_local_tz_custom = 1;
                g_local_tz_synced = 1;
            }
        }
    }
    fclose(f);
}

static void clock_sync_local_tz(void) {
    clock_load_saved_loc();
    if (g_local_tz_synced) return;
    char loc[64] = "";
    double lat = 0.0, lon = 0.0;
    int off = g_local_tz_offset_sec;
    if (geolocate_wifi_ip(loc, sizeof(loc), &lat, &lon, &off)) {
        g_local_tz_offset_sec = off;
        g_local_tz_synced = 1;
    }
}

static void clock_reset_auto_loc(void) {
    unlink("/mnt/internal/clock_loc.conf");
    g_local_tz_custom = 0;
    g_local_tz_synced = 0;
    snprintf(g_local_city, sizeof(g_local_city), "Local");
    clock_sync_local_tz();
    g_clock_msg[0] = '\0';
}

static int clock_set_city(const char *raw_query) {
    if (!raw_query) return 0;
    while (*raw_query == ' ' || *raw_query == '\t') raw_query++;
    char query[64];
    snprintf(query, sizeof(query), "%s", raw_query);
    size_t qlen = strlen(query);
    while (qlen > 0 && (query[qlen - 1] == ' ' || query[qlen - 1] == '\t')) query[--qlen] = '\0';
    if (!query[0]) return 0;

    char enc[128];
    size_t j = 0;
    for (const char *p = query; *p && j + 4 < sizeof(enc); p++) {
        if (*p == ' ') enc[j++] = '+';
        else if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == ',') enc[j++] = *p;
    }
    enc[j] = '\0';

    char gcmd[320];
    snprintf(gcmd, sizeof(gcmd),
             "curl -s -m 8 \"https://geocoding-api.open-meteo.com/v1/search?name=%s&count=1&language=en&format=json\" 2>/dev/null",
             enc);
    static char gresp[4096];
    run_curl_capture(gcmd, gresp, sizeof(gresp));
    double lat = 0.0, lon = 0.0;
    if (extract_json_double(gresp, "latitude", &lat) && extract_json_double(gresp, "longitude", &lon)) {
        char nm[48] = "";
        extract_json_str(gresp, "name", nm, sizeof(nm));
        sanitize_ascii(nm);
        char tcmd[320];
        snprintf(tcmd, sizeof(tcmd),
                 "curl -s -m 8 \"https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=is_day&timezone=auto&forecast_days=1\" 2>/dev/null",
                 lat, lon);
        static char tresp[4096];
        run_curl_capture(tcmd, tresp, sizeof(tresp));
        double utc_off = 0.0;
        if (extract_json_double(tresp, "utc_offset_seconds", &utc_off)) {
            g_local_tz_offset_sec = (int)lround(utc_off);
            snprintf(g_local_city, sizeof(g_local_city), "%s", nm[0] ? nm : query);
            g_local_tz_custom = 1;
            g_local_tz_synced = 1;
            g_clock_msg[0] = '\0';
            clock_save_loc();
            return 1;
        }
    }

    int match = -1;
    for (int i = 0; i < CLOCK_CITY_PRESET_CNT; i++) {
        if (strcasecmp(CLOCK_CITY_PRESETS[i].name, query) == 0) { match = i; break; }
    }
    if (match < 0) {
        for (int i = 0; i < CLOCK_CITY_PRESET_CNT; i++) {
            if (strncasecmp(CLOCK_CITY_PRESETS[i].name, query, qlen) == 0) { match = i; break; }
        }
    }
    if (match < 0) {
        for (int i = 0; i < CLOCK_CITY_PRESET_CNT; i++) {
            if (strcasestr(CLOCK_CITY_PRESETS[i].name, query)) { match = i; break; }
        }
    }
    if (match >= 0) {
        g_local_tz_offset_sec = CLOCK_CITY_PRESETS[match].off_sec;
        snprintf(g_local_city, sizeof(g_local_city), "%s", CLOCK_CITY_PRESETS[match].name);
        g_local_tz_custom = 1;
        g_local_tz_synced = 1;
        g_clock_msg[0] = '\0';
        clock_save_loc();
        return 1;
    }

    snprintf(g_clock_msg, sizeof(g_clock_msg), "CITY NOT FOUND");
    return 0;
}

static void weather_fetch(void) {
    wx_populate_defaults();
    snprintf(g_wx_status, sizeof(g_wx_status), "FETCHING LIVE FORECAST...");
    double lat = 37.7749, lon = -122.4194;
    int got_loc = 0;
    int tz_off = g_local_tz_offset_sec;

    if (g_wx_city[0]) {
        g_wx_auto_loc = 0;
        char enc[128];
        size_t j = 0;
        for (const char *p = g_wx_city; *p && j + 4 < sizeof(enc); p++) {
            if (*p == ' ') enc[j++] = '+';
            else if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == ',') enc[j++] = *p;
        }
        enc[j] = '\0';
        char gcmd[320];
        snprintf(gcmd, sizeof(gcmd),
                 "curl -s -m 8 \"https://geocoding-api.open-meteo.com/v1/search?name=%s&count=1&language=en&format=json\" 2>/dev/null",
                 enc);
        static char gresp[4096];
        run_curl_capture(gcmd, gresp, sizeof(gresp));
        if (extract_json_double(gresp, "latitude", &lat) && extract_json_double(gresp, "longitude", &lon)) {
            char nm[48] = "", ad[48] = "";
            extract_json_str(gresp, "name", nm, sizeof(nm));
            extract_json_str(gresp, "admin1", ad, sizeof(ad));
            sanitize_ascii(nm);
            sanitize_ascii(ad);
            if (nm[0] && ad[0] && strcasecmp(nm, ad) != 0) snprintf(g_wx_loc, sizeof(g_wx_loc), "%s, %s", nm, ad);
            else if (nm[0]) snprintf(g_wx_loc, sizeof(g_wx_loc), "%s", nm);
            else snprintf(g_wx_loc, sizeof(g_wx_loc), "%s", g_wx_city);
            got_loc = 1;
        }
    } else {
        g_wx_auto_loc = 1;
        if (geolocate_wifi_ip(g_wx_loc, sizeof(g_wx_loc), &lat, &lon, &tz_off)) {
            if (!g_local_tz_custom) {
                g_local_tz_offset_sec = tz_off;
                g_local_tz_synced = 1;
            }
            got_loc = 1;
        }
    }

    if (!got_loc) {
        snprintf(g_wx_status, sizeof(g_wx_status), "OFFLINE | CACHED SAMPLE");
        return;
    }

    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "curl -s -m 10 \"https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
             "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,is_day"
             "&hourly=temperature_2m,weather_code,precipitation_probability"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
             "&temperature_unit=fahrenheit&wind_speed_unit=mph&timezone=auto&forecast_days=6\" 2>/dev/null",
             lat, lon);
    static char resp[32768];
    run_curl_capture(cmd, resp, sizeof(resp));

    double utc_off = 0.0;
    if (g_wx_auto_loc && !g_local_tz_custom && extract_json_double(resp, "utc_offset_seconds", &utc_off)) {
        g_local_tz_offset_sec = (int)utc_off;
        g_local_tz_synced = 1;
    }

    const char *cur_sec = strstr(resp, "\"current\":{");
    const char *hr_sec = strstr(resp, "\"hourly\":{");
    const char *dy_sec = strstr(resp, "\"daily\":{");
    if (!cur_sec || !hr_sec || !dy_sec) {
        snprintf(g_wx_status, sizeof(g_wx_status), "OFFLINE | CACHED SAMPLE");
        return;
    }

    double v = 0.0;
    int cur_hour = 12;
    char cur_time[24] = "";
    if (extract_json_str(cur_sec, "time", cur_time, sizeof(cur_time))) {
        const char *tp = strchr(cur_time, 'T');
        if (tp) cur_hour = atoi(tp + 1);
        if (cur_hour < 0 || cur_hour > 23) cur_hour = 12;
    }
    if (extract_json_double(cur_sec, "temperature_2m", &v)) g_wx_cur_temp = (int)lround(v);
    if (extract_json_double(cur_sec, "apparent_temperature", &v)) g_wx_cur_feels = (int)lround(v);
    if (extract_json_double(cur_sec, "relative_humidity_2m", &v)) g_wx_cur_hum = (int)lround(v);
    if (extract_json_double(cur_sec, "wind_speed_10m", &v)) g_wx_cur_wind = (int)lround(v);
    if (extract_json_double(cur_sec, "weather_code", &v)) g_wx_cur_code = (int)lround(v);
    if (extract_json_double(cur_sec, "is_day", &v)) g_wx_cur_is_day = ((int)lround(v) != 0);
    snprintf(g_wx_cond, sizeof(g_wx_cond), "%s", wx_wmo_desc(g_wx_cur_code));

    static double h_temps[64], h_codes[64], h_pops[64];
    int n_ht = extract_json_num_array(hr_sec, "temperature_2m", h_temps, 64);
    int n_hc = extract_json_num_array(hr_sec, "weather_code", h_codes, 64);
    int n_hp = extract_json_num_array(hr_sec, "precipitation_probability", h_pops, 64);
    int n_hr = n_ht < n_hc ? n_ht : n_hc;
    g_wx_hour_cnt = 0;
    g_wx_hour_scroll = 0;
    for (int i = 0; i < 24 && (cur_hour + i) < n_hr; i++) {
        int idx = cur_hour + i;
        int h24 = idx % 24;
        if (i == 0) snprintf(g_wx_hours[i].label, 8, "Now");
        else wx_format_hour(h24, g_wx_hours[i].label);
        g_wx_hours[i].hour24 = h24;
        g_wx_hours[i].temp = (i == 0) ? g_wx_cur_temp : (int)lround(h_temps[idx]);
        g_wx_hours[i].code = (i == 0) ? g_wx_cur_code : (int)lround(h_codes[idx]);
        g_wx_hours[i].pop = (idx < n_hp) ? (int)lround(h_pops[idx]) : 0;
        g_wx_hours[i].is_day = (i == 0) ? g_wx_cur_is_day : ((h24 >= 6 && h24 < 19) ? 1 : 0);
        g_wx_hour_cnt++;
    }

    char d_times[6][20];
    double d_codes[6], d_hi[6], d_lo[6], d_pop[6];
    int n_dt = extract_json_str_array(dy_sec, "time", d_times, 6);
    int n_dc = extract_json_num_array(dy_sec, "weather_code", d_codes, 6);
    int n_dhi = extract_json_num_array(dy_sec, "temperature_2m_max", d_hi, 6);
    int n_dlo = extract_json_num_array(dy_sec, "temperature_2m_min", d_lo, 6);
    int n_dpop = extract_json_num_array(dy_sec, "precipitation_probability_max", d_pop, 6);
    int n_d = n_dt;
    if (n_dc < n_d) n_d = n_dc;
    if (n_dhi < n_d) n_d = n_dhi;
    if (n_dlo < n_d) n_d = n_dlo;
    static const char *WDAYS[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    g_wx_day_cnt = 0;
    for (int i = 0; i < n_d && i < 6; i++) {
        if (i == 0) {
            snprintf(g_wx_days[i].day, 8, "Today");
        } else {
            int yy = 2026, mm = 1, dd = 1;
            if (sscanf(d_times[i], "%d-%d-%d", &yy, &mm, &dd) == 3 && mm >= 1 && mm <= 12) {
                snprintf(g_wx_days[i].day, 8, "%s", WDAYS[wx_weekday_from_ymd(yy, mm, dd)]);
            } else {
                snprintf(g_wx_days[i].day, 8, "Day%d", i + 1);
            }
        }
        g_wx_days[i].code = (int)lround(d_codes[i]);
        g_wx_days[i].hi = (int)lround(d_hi[i]);
        g_wx_days[i].lo = (int)lround(d_lo[i]);
        g_wx_days[i].pop = (i < n_dpop) ? (int)lround(d_pop[i]) : 0;
        g_wx_day_cnt++;
    }
    if (g_wx_day_cnt > 0) {
        g_wx_today_hi = g_wx_days[0].hi;
        g_wx_today_lo = g_wx_days[0].lo;
    }

    snprintf(g_wx_status, sizeof(g_wx_status), "%s | LIVE", g_wx_auto_loc ? "WI-FI LOCATION" : "CUSTOM CITY");
    g_wx_loaded = 1;
}

static int g_clock_sel = 0;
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
static double g_met_start_mono = 0.0;
static struct timeval g_met_tap_last = { 0, 0 };

#define MAX_PHOTOS 64
static char g_photo_paths[MAX_PHOTOS][256];
static char g_photo_names[MAX_PHOTOS][96];
static int g_photo_count = 0;
static int g_photo_idx = 0;
static int g_photo_slide = 0;
static int g_photo_fill = 0;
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
    for (int i = 0; i < g_photo_count; i++) {
        for (int j = i + 1; j < g_photo_count; j++) {
            if (strcmp(g_photo_names[i], g_photo_names[j]) > 0) {
                char tn[96], tp[256];
                memcpy(tn, g_photo_names[i], sizeof(tn));
                memcpy(g_photo_names[i], g_photo_names[j], sizeof(tn));
                memcpy(g_photo_names[j], tn, sizeof(tn));
                memcpy(tp, g_photo_paths[i], sizeof(tp));
                memcpy(g_photo_paths[i], g_photo_paths[j], sizeof(tp));
                memcpy(g_photo_paths[j], tp, sizeof(tp));
            }
        }
    }
    g_photo_idx = 0;
    g_photo_loaded_idx = -1;
    if (g_photo_rgba) { stbi_image_free(g_photo_rgba); g_photo_rgba = NULL; }
    gettimeofday(&g_photo_tick, NULL);
}

static void photos_ensure_loaded(int idx) {
    if (idx == g_photo_loaded_idx || g_photo_count == 0) return;
    if (g_photo_rgba) { stbi_image_free(g_photo_rgba); g_photo_rgba = NULL; }
    int comp = 0;
    g_photo_rgba = stbi_load(g_photo_paths[idx], &g_photo_w, &g_photo_h, &comp, 4);
    g_photo_loaded_idx = idx;
}

static int g_art_idx = 0;
static int g_art_hud = 0;
static int g_art_fill = 0;
static int g_art_slide = 0;
static struct timeval g_art_tick = { 0, 0 };
static uint8_t *g_art_rgba = NULL;
static int g_art_w = 0, g_art_h = 0;
static int g_art_loaded_idx = -1;

static void art_ensure_loaded(int idx) {
    if (idx < 0 || idx >= ART_MASTERPIECE_COUNT) idx = 0;
    if (idx == g_art_loaded_idx && g_art_rgba) return;
    if (g_art_rgba) { stbi_image_free(g_art_rgba); g_art_rgba = NULL; }
    static const char *DIRS[3] = { "/usr/share/art", "/mnt/sd/rp2os/art", "/work/os/usr/share/art" };
    char path[256];
    int comp = 0;
    for (int i = 0; i < 3; i++) {
        snprintf(path, sizeof(path), "%s/%s", DIRS[i], ART_MASTERPIECES[idx].file);
        if (access(path, R_OK) == 0) {
            g_art_rgba = stbi_load(path, &g_art_w, &g_art_h, &comp, 4);
            if (g_art_rgba) break;
        }
    }
    g_art_loaded_idx = idx;
}

static void fb_blit_rgba_cover(Framebuffer *fb, int dx, int dy, int dw, int dh,
                               const uint8_t *src, int sw, int sh) {
    if (fb->headless || !fb->mem || !src || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    float s_ar = (float)sw / (float)sh;
    float d_ar = (float)dw / (float)dh;
    int sx0 = 0, sy0 = 0, cw = sw, ch = sh;
    if (s_ar > d_ar) {
        cw = (int)((float)sh * d_ar + 0.5f);
        if (cw > sw) cw = sw;
        sx0 = (sw - cw) / 2;
    } else {
        ch = (int)((float)sw / d_ar + 0.5f);
        if (ch > sh) ch = sh;
        sy0 = (sh - ch) / 2;
    }
    for (int y = 0; y < dh; y++) {
        int ty = dy + y;
        if (ty < 0 || ty >= fb->height) continue;
        int py = ty + fb->y_off;
        if (py < 0 || py >= fb->phys_height) continue;
        int sy = sy0 + (y * ch) / dh;
        const uint8_t *srow = src + (size_t)sy * (size_t)sw * 4;
        uint32_t *dst = (uint32_t *)(fb->mem + (size_t)py * (size_t)fb->line_len) + dx;
        for (int x = 0; x < dw; x++) {
            int sx = sx0 + (x * cw) / dw;
            const uint8_t *px = srow + (size_t)sx * 4;
            dst[x] = pack_rgb(fb, px[0], px[1], px[2]);
        }
    }
}

static void draw_art_wall(Framebuffer *fb) {
    app_set_hint("ART WALL", "L/R: Painting   L1/R1: +/-10   A: Slide   B: Stop   X: Fit/Fill   Y: Placard   HOME: Exit");
    const uint8_t bg_top[3] = { 10, 10, 12 };
    const uint8_t bg_bot[3] = { 18, 17, 20 };
    const uint8_t gold[3] = { 226, 198, 134 };
    const uint8_t white[3] = { 246, 245, 240 };
    const uint8_t glass[3] = { 10, 11, 15 };
    const uint8_t mat_bd[3] = { 82, 74, 58 };

    fb_fill_grad_v(fb, 0, 0, fb->width, fb->height, bg_top, bg_bot);
    art_ensure_loaded(g_art_idx);

    if (g_art_rgba && g_art_w > 0 && g_art_h > 0) {
        if (g_art_fill) {
            fb_blit_rgba_cover(fb, 0, 0, fb->width, fb->height, g_art_rgba, g_art_w, g_art_h);
        } else {
            int max_w = fb->width - 28;
            int max_h = (g_art_hud != 2) ? (fb->height - 76) : (fb->height - 20);
            float sx = (float)max_w / (float)g_art_w;
            float sy = (float)max_h / (float)g_art_h;
            float sc = sx < sy ? sx : sy;
            int dw = (int)((float)g_art_w * sc + 0.5f);
            int dh = (int)((float)g_art_h * sc + 0.5f);
            if (dw < 1) dw = 1;
            if (dh < 1) dh = 1;
            int dx = (fb->width - dw) / 2;
            int area_h = (g_art_hud != 2) ? (fb->height - 58) : fb->height;
            int dy = (area_h - dh) / 2;
            if (dy < 8) dy = 8;
            fb_draw_rrect(fb, dx - 3, dy - 3, dw + 6, dh + 6, 0, mat_bd);
            fb_blit_rgba_scaled(fb, dx, dy, dw, dh, g_art_rgba, g_art_w, g_art_h, 255);
        }
    }

    if (g_art_hud == 0) {
        time_t now = time(NULL) + g_local_tz_offset_sec;
        struct tm *tm = gmtime(&now);
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", tm ? tm->tm_hour : 12, tm ? tm->tm_min : 0);
        fb_fill_rrect_alpha(fb, fb->width - 102, 12, 88, 34, 8, glass, 192);
        fb_draw_rrect_alpha(fb, fb->width - 102, 12, 88, 34, 8, gold, 130);
        int tw = hd_text_width(&FONT_MD, tbuf);
        fb_draw_hd_text(fb, &FONT_MD, fb->width - 102 + (88 - tw) / 2, 12 + (34 - FONT_MD.line_h) / 2, 80, tbuf, white);
    }

    if (g_art_hud != 2) {
        const ArtPiece *ap = &ART_MASTERPIECES[g_art_idx];
        int py = fb->height - 54;
        fb_fill_rect_alpha(fb, 0, py, fb->width, 54, glass, 212);
        fb_fill_rect_alpha(fb, 0, py, fb->width, 1, gold, 110);

        char idx_s[24];
        snprintf(idx_s, sizeof(idx_s), "%03d / %d%s", g_art_idx + 1, ART_MASTERPIECE_COUNT, g_art_slide ? "  SLIDE" : "");
        int iw = hd_text_width(&FONT_XS, idx_s);
        fb_draw_hd_text(fb, &FONT_MD, 16, py + 7, fb->width - iw - 40, ap->title, white);
        fb_draw_hd_text(fb, &FONT_XS, fb->width - iw - 16, py + 11, iw + 4, idx_s, gold);

        char meta[128];
        snprintf(meta, sizeof(meta), "%s, %s", ap->artist, ap->year);
        fb_draw_hd_text(fb, &FONT_SM, 16, py + 30, fb->width - 32, meta, gold);
    }
}

#define TERM_BUF_SZ 16384
#define TERM_HIST_MAX 16
#define TERM_PRESET_CNT 12
#define TERM_COLS 86

typedef struct {
    const char *label;
    const char *cmd;
} TermPreset;

static const TermPreset TERM_PRESETS[TERM_PRESET_CNT] = {
    { "System Info", "uname -a && uptime" },
    { "Memory & Disk", "free -m && df -h" },
    { "Running Processes", "ps" },
    { "Wi-Fi & IP Address", "ip -4 -o addr show; iw dev wlan0 link 2>/dev/null" },
    { "Battery & Voltage", "for f in capacity status voltage_now temp; do [ -r /sys/class/power_supply/battery/$f ] && printf '%-12s %s\\n' \"$f:\" \"$(cat /sys/class/power_supply/battery/$f)\"; done" },
    { "List Current Dir", "ls -la" },
    { "Browse microSD", "cd /mnt/sd && ls -la" },
    { "Kernel Log (dmesg)", "dmesg | tail -n 20" },
    { "Boot Log", "tail -n 25 /mnt/sd/rp2os/boot.log 2>&1 || ls -la /mnt/sd/rp2os" },
    { "Audio Controls", "amixer scontrols 2>&1 || ls -la /dev/snd" },
    { "Clear Screen", "clear" },
    { "Reboot RP2", "sync && reboot" }
};

static char g_term_cwd[256] = "/root";
static char g_term_buf[TERM_BUF_SZ];
static size_t g_term_len = 0;
static char g_term_cmd[128] = "";
static char g_term_hist[TERM_HIST_MAX][128];
static int g_term_hist_cnt = 0;
static int g_term_hist_pos = -1;
static int g_term_scroll = 0;
static int g_term_menu = 0;
static int g_term_menu_sel = 0;
static int g_term_inited = 0;
static int g_term_last_rc = 0;
static pid_t g_term_pid = -1;
static int g_term_fd = -1;
static int g_term_esc = 0;
static int g_term_ctrl = 0;
static char g_term_ctrl_buf[320];
static size_t g_term_ctrl_len = 0;

static void term_trim_if_needed(size_t add) {
    if (g_term_len + add + 1 < TERM_BUF_SZ) return;
    size_t cut = g_term_len / 2;
    while (cut < g_term_len && g_term_buf[cut] != '\n') cut++;
    if (cut < g_term_len) cut++;
    if (cut >= g_term_len) {
        g_term_len = 0;
        g_term_buf[0] = '\0';
        return;
    }
    size_t rem = g_term_len - cut;
    memmove(g_term_buf, g_term_buf + cut, rem);
    g_term_len = rem;
    g_term_buf[g_term_len] = '\0';
}

static void term_append_char(char c) {
    term_trim_if_needed(1);
    g_term_buf[g_term_len++] = c;
    g_term_buf[g_term_len] = '\0';
}

static void term_append_str(const char *s) {
    if (!s) return;
    size_t n = strlen(s);
    if (n == 0) return;
    if (n >= TERM_BUF_SZ - 1) {
        s += n - (TERM_BUF_SZ - 2);
        n = TERM_BUF_SZ - 2;
    }
    term_trim_if_needed(n);
    memcpy(g_term_buf + g_term_len, s, n);
    g_term_len += n;
    g_term_buf[g_term_len] = '\0';
}

static void term_clear(void) {
    g_term_len = 0;
    g_term_buf[0] = '\0';
    g_term_scroll = 0;
}

static void term_init(void) {
    if (g_term_inited) return;
    g_term_inited = 1;
    if (access("/root", R_OK | X_OK) == 0) {
        snprintf(g_term_cwd, sizeof(g_term_cwd), "/root");
    } else if (!getcwd(g_term_cwd, sizeof(g_term_cwd))) {
        snprintf(g_term_cwd, sizeof(g_term_cwd), "/");
    }
    term_clear();
    term_append_str("PocketOS Linux Terminal  (root@rp2, /bin/sh)\n\n");
}

static void term_push_hist(const char *cmd) {
    if (!cmd || !cmd[0]) return;
    if (g_term_hist_cnt > 0 && strcmp(g_term_hist[g_term_hist_cnt - 1], cmd) == 0) {
        g_term_hist_pos = g_term_hist_cnt;
        return;
    }
    if (g_term_hist_cnt >= TERM_HIST_MAX) {
        memmove(g_term_hist[0], g_term_hist[1], sizeof(g_term_hist[0]) * (TERM_HIST_MAX - 1));
        g_term_hist_cnt = TERM_HIST_MAX - 1;
    }
    snprintf(g_term_hist[g_term_hist_cnt], sizeof(g_term_hist[0]), "%s", cmd);
    g_term_hist_cnt++;
    g_term_hist_pos = g_term_hist_cnt;
}

static void term_stop_cmd(void) {
    if (g_term_pid > 0) {
        kill(-g_term_pid, SIGINT);
        usleep(25000);
        if (waitpid(g_term_pid, NULL, WNOHANG) == 0) {
            kill(-g_term_pid, SIGTERM);
            usleep(25000);
            if (waitpid(g_term_pid, NULL, WNOHANG) == 0) {
                kill(-g_term_pid, SIGKILL);
                waitpid(g_term_pid, NULL, 0);
            }
        }
        g_term_pid = -1;
        g_term_last_rc = 130;
        if (g_term_len > 0 && g_term_buf[g_term_len - 1] != '\n') term_append_char('\n');
        term_append_str("^C\n");
    }
    if (g_term_fd >= 0) {
        close(g_term_fd);
        g_term_fd = -1;
    }
    g_term_esc = 0;
    g_term_ctrl = 0;
    g_term_ctrl_len = 0;
}

static void term_start_cmd(const char *raw_cmd) {
    term_init();
    if (!raw_cmd) return;
    while (*raw_cmd == ' ' || *raw_cmd == '\t') raw_cmd++;
    if (!*raw_cmd) return;

    char cmd[256];
    snprintf(cmd, sizeof(cmd), "%s", raw_cmd);
    size_t clen = strlen(cmd);
    while (clen > 0 && (cmd[clen - 1] == ' ' || cmd[clen - 1] == '\t' || cmd[clen - 1] == '\r' || cmd[clen - 1] == '\n')) {
        cmd[--clen] = '\0';
    }
    if (!cmd[0]) return;

    if (g_term_pid > 0) term_stop_cmd();
    term_push_hist(cmd);
    g_term_scroll = 0;

    if (strcmp(cmd, "clear") == 0) {
        term_clear();
        g_term_last_rc = 0;
        g_term_cmd[0] = '\0';
        return;
    }

    if (g_term_len > 0 && g_term_buf[g_term_len - 1] != '\n') term_append_char('\n');
    char hdr[320];
    snprintf(hdr, sizeof(hdr), "# %s\n", cmd);
    term_append_str(hdr);

    int pfd[2];
    if (pipe(pfd) != 0) {
        term_append_str("[error: pipe failed]\n");
        return;
    }
    pid_t pid = fork();
    if (pid == 0) {
        setpgid(0, 0);
        close(pfd[0]);
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) { dup2(dn, STDIN_FILENO); close(dn); }
        dup2(pfd[1], STDOUT_FILENO);
        dup2(pfd[1], STDERR_FILENO);
        close(pfd[1]);
        if (chdir(g_term_cwd) != 0) (void)chdir("/");
        setenv("HOME", "/root", 1);
        setenv("TERM", "dumb", 1);
        setenv("COLUMNS", "84", 1);
        setenv("PATH", "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin", 1);
        const char *wrap = "eval \"$1\"\n__rc=$?\nprintf '\\037RP2CWD:%s:%d\\n' \"$PWD\" \"$__rc\"";
        execl("/bin/sh", "sh", "-c", wrap, "sh", cmd, (char *)NULL);
        _exit(127);
    }
    close(pfd[1]);
    if (pid < 0) {
        close(pfd[0]);
        term_append_str("[error: fork failed]\n");
        return;
    }
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    g_term_pid = pid;
    g_term_fd = pfd[0];
    g_term_esc = 0;
    g_term_ctrl = 0;
    g_term_ctrl_len = 0;
    g_term_cmd[0] = '\0';
}

static void term_process_ctrl(void) {
    g_term_ctrl_buf[g_term_ctrl_len] = '\0';
    if (strncmp(g_term_ctrl_buf, "RP2CWD:", 7) == 0) {
        char *body = g_term_ctrl_buf + 7;
        char *colon = strrchr(body, ':');
        if (colon) {
            *colon = '\0';
            if (body[0] == '/') snprintf(g_term_cwd, sizeof(g_term_cwd), "%s", body);
            g_term_last_rc = atoi(colon + 1);
            if (g_term_len > 0 && g_term_buf[g_term_len - 1] != '\n') term_append_char('\n');
            if (g_term_last_rc != 0) {
                char msg[48];
                snprintf(msg, sizeof(msg), "[exit %d]\n", g_term_last_rc);
                term_append_str(msg);
            }
        }
    }
    g_term_ctrl_len = 0;
    g_term_ctrl = 0;
}

static int term_poll_output(void) {
    if (g_term_fd < 0 && g_term_pid <= 0) return 0;
    int changed = 0;
    char raw[512];
    ssize_t n = 0;
    while (g_term_fd >= 0 && (n = read(g_term_fd, raw, sizeof(raw))) > 0) {
        changed = 1;
        for (ssize_t i = 0; i < n; i++) {
            unsigned char c = (unsigned char)raw[i];
            if (g_term_ctrl) {
                if (c == '\n') term_process_ctrl();
                else if (c != '\r' && g_term_ctrl_len + 1 < sizeof(g_term_ctrl_buf)) {
                    g_term_ctrl_buf[g_term_ctrl_len++] = (char)c;
                }
                continue;
            }
            if (g_term_esc == 1) {
                if (c == '[') g_term_esc = 2;
                else if (c == ']') g_term_esc = 3;
                else g_term_esc = 0;
                continue;
            }
            if (g_term_esc == 2) {
                if (c >= 0x40 && c <= 0x7E) g_term_esc = 0;
                continue;
            }
            if (g_term_esc == 3) {
                if (c == 0x07 || c == '\\') g_term_esc = 0;
                continue;
            }
            if (c == 0x1B) { g_term_esc = 1; continue; }
            if (c == 0x1F) { g_term_ctrl = 1; g_term_ctrl_len = 0; continue; }
            if (c == '\r') continue;
            if (c == '\t') {
                term_append_str("    ");
            } else if (c == '\n' || (c >= 32 && c <= 126)) {
                term_append_char((char)c);
            }
        }
    }
    if (g_term_fd >= 0 && (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK))) {
        close(g_term_fd);
        g_term_fd = -1;
        changed = 1;
    }
    if (g_term_pid > 0) {
        int st = 0;
        pid_t w = waitpid(g_term_pid, &st, WNOHANG);
        if (w == g_term_pid) {
            g_term_pid = -1;
            if (g_term_len > 0 && g_term_buf[g_term_len - 1] != '\n') term_append_char('\n');
            changed = 1;
        }
    }
    return changed;
}

static int term_count_rows(void) {
    int rows = 0;
    const char *p = g_term_buf;
    if (!*p) return 0;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t llen = nl ? (size_t)(nl - p) : strlen(p);
        int r = (llen == 0) ? 1 : (int)((llen + TERM_COLS - 1) / TERM_COLS);
        rows += r;
        if (!nl) break;
        p = nl + 1;
    }
    return rows;
}

#endif
