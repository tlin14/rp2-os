#ifndef POCKET_BOOT_H
#define POCKET_BOOT_H

static void hsv_to_rgb_u8(float h, uint8_t out[3]) {
    h = fmodf(h, 360.0f);
    if (h < 0.0f) h += 360.0f;
    float c = 1.0f;
    float x = 1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f);
    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (h < 60.0f) { r = c; g = x; }
    else if (h < 120.0f) { r = x; g = c; }
    else if (h < 180.0f) { g = c; b = x; }
    else if (h < 240.0f) { g = x; b = c; }
    else if (h < 300.0f) { r = x; b = c; }
    else { r = c; b = x; }
    out[0] = (uint8_t)(r * 255.0f);
    out[1] = (uint8_t)(g * 255.0f);
    out[2] = (uint8_t)(b * 255.0f);
}

static void play_pcm_async_tones(const float *freqs, const float *starts, const float *durs,
                                 const float *amps, int count, float total_sec) {
    if (access("/dev/snd/pcmC0D0p", W_OK) != 0 || access("/usr/bin/rp2-pcm-play", X_OK) != 0) return;
    pid_t pid = fork();
    if (pid != 0) return;
    int pfd[2];
    if (pipe(pfd) != 0) _exit(0);
    pid_t play = fork();
    if (play == 0) {
        close(pfd[1]);
        dup2(pfd[0], STDIN_FILENO);
        close(pfd[0]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, STDOUT_FILENO); dup2(dn, STDERR_FILENO); close(dn); }
        execl("/usr/bin/rp2-pcm-play", "rp2-pcm-play", "48000", (char *)NULL);
        _exit(127);
    }
    close(pfd[0]);
    if (play > 0) {
        const int sr = 48000;
        int total_frames = (int)(total_sec * (float)sr);
        int16_t buf[1024];
        int frame = 0;
        while (frame < total_frames) {
            int n = total_frames - frame;
            if (n > 512) n = 512;
            for (int i = 0; i < n; i++) {
                float t = (float)(frame + i) / (float)sr;
                float s = 0.0f;
                for (int k = 0; k < count; k++) {
                    float lt = t - starts[k];
                    if (lt >= 0.0f && lt < durs[k]) {
                        float env = (lt < 0.012f) ? (lt / 0.012f) : expf(-5.2f * (lt - 0.012f) / durs[k]);
                        float ph = fmodf(freqs[k] * lt, 1.0f);
                        float tri = 4.0f * fabsf(ph - 0.5f) - 1.0f;
                        s += tri * env * amps[k];
                    }
                }
                if (s > 0.95f) s = 0.95f;
                if (s < -0.95f) s = -0.95f;
                int16_t v = (int16_t)(s * 24000.0f);
                buf[i * 2] = v;
                buf[i * 2 + 1] = v;
            }
            ssize_t w = write(pfd[1], buf, (size_t)n * 4);
            if (w <= 0) break;
            frame += n;
        }
        close(pfd[1]);
        waitpid(play, NULL, 0);
    } else {
        close(pfd[1]);
    }
    _exit(0);
}

static void play_boot_chime_async(void) {
    const float freqs[3] = { 659.25f, 1318.51f, 1975.53f };
    const float starts[3] = { 0.42f, 0.54f, 0.54f };
    const float durs[3] = { 0.22f, 0.72f, 0.58f };
    const float amps[3] = { 0.32f, 0.42f, 0.18f };
    play_pcm_async_tones(freqs, starts, durs, amps, 3, 1.35f);
}

static pid_t g_met_audio_pid = -1;

static void metronome_audio_stop(void) {
    if (g_met_audio_pid > 0) {
        kill(-g_met_audio_pid, SIGTERM);
        kill(g_met_audio_pid, SIGTERM);
        usleep(15000);
        kill(-g_met_audio_pid, SIGKILL);
        kill(g_met_audio_pid, SIGKILL);
        waitpid(g_met_audio_pid, NULL, 0);
        g_met_audio_pid = -1;
    }
}

static void metronome_audio_start(int bpm, int beats_per_bar) {
    metronome_audio_stop();
    if (bpm < 40) bpm = 40;
    if (bpm > 240) bpm = 240;
    if (beats_per_bar < 2) beats_per_bar = 4;
    if (access("/dev/snd/pcmC0D0p", F_OK) != 0 || access("/usr/bin/rp2-pcm-play", X_OK) != 0) return;

    pid_t pid = fork();
    if (pid < 0) return;
    if (pid > 0) {
        g_met_audio_pid = pid;
        return;
    }

    setpgid(0, 0);
    (void)system("/usr/bin/rp2-audio init >/dev/null 2>&1");
    char vcmd[64];
    snprintf(vcmd, sizeof(vcmd), "/usr/bin/rp2-audio vol %d >/dev/null 2>&1", g_audio_vol);
    (void)system(vcmd);

    int pfd[2];
    if (pipe(pfd) != 0) _exit(0);
    pid_t play = fork();
    if (play == 0) {
        close(pfd[1]);
        dup2(pfd[0], STDIN_FILENO);
        close(pfd[0]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) { dup2(dn, STDOUT_FILENO); dup2(dn, STDERR_FILENO); close(dn); }
        execl("/usr/bin/rp2-pcm-play", "rp2-pcm-play", "48000", (char *)NULL);
        _exit(127);
    }
    close(pfd[0]);
    if (play > 0) {
        const int sr = 48000;
        int spb = (sr * 60) / bpm;
        int click_len = (sr * 32) / 1000;
        int16_t accent_buf[1600];
        int16_t normal_buf[1600];
        if (click_len > 1600) click_len = 1600;
        for (int i = 0; i < click_len; i++) {
            float t = (float)i / (float)sr;
            float env = (t < 0.0015f) ? (t / 0.0015f) : expf(-7.5f * (t - 0.0015f) / 0.032f);
            float sa = (0.72f * sinf(6.2831853f * 1760.0f * t) + 0.28f * sinf(6.2831853f * 3520.0f * t)) * env;
            float sn = (0.75f * sinf(6.2831853f * 1046.5f * t) + 0.25f * sinf(6.2831853f * 2093.0f * t)) * env;
            accent_buf[i] = (int16_t)(sa * 30000.0f);
            normal_buf[i] = (int16_t)(sn * 24000.0f);
        }

        int16_t out[1024];
        int beat = 0;
        int pos = 0;
        while (1) {
            for (int i = 0; i < 512; i++) {
                int16_t v = 0;
                if (pos < click_len) {
                    v = (beat == 0) ? accent_buf[pos] : normal_buf[pos];
                }
                out[i * 2] = v;
                out[i * 2 + 1] = v;
                pos++;
                if (pos >= spb) {
                    pos = 0;
                    beat = (beat + 1) % beats_per_bar;
                }
            }
            ssize_t w = write(pfd[1], out, sizeof(out));
            if (w <= 0) break;
        }
        close(pfd[1]);
        kill(play, SIGTERM);
        waitpid(play, NULL, 0);
    } else {
        close(pfd[1]);
    }
    _exit(0);
}

static int point_in_spark(float x, float y, float r_outer, float r_inner) {
    float ax = fabsf(x);
    float ay = fabsf(y);
    if (ax + ay <= r_inner * 1.4142f) return 1;
    if (ax <= r_outer && ay <= r_outer) {
        float t1 = ax / r_outer + ay / (r_inner * 0.62f);
        float t2 = ay / r_outer + ax / (r_inner * 0.62f);
        if (t1 <= 1.0f || t2 <= 1.0f) return 1;
    }
    return 0;
}

static void draw_rainbow_boot_intro(Framebuffer *fb, int in_fds[MAX_EVENTS], int in_cnt) {
    const Theme *th = &THEMES[g_theme_idx];
    int is_light = (g_theme_idx == 1);
    int cx = fb->width / 2;
    int cy = fb->height / 2;
    play_boot_chime_async();

    const int total_frames = 96;
    for (int f = 0; f < total_frames; f++) {
        UiButton b = poll_button_nowait(in_fds, in_cnt);
        if (b != UI_NONE) break;

        float t = (float)f / (float)(total_frames - 1);
        float pop = (t < 0.28f) ? (t / 0.28f) : 1.0f;
        float ease_pop = 1.0f - powf(1.0f - pop, 3.0f);
        float scale = 0.28f + 0.72f * ease_pop;
        if (t > 0.22f && t < 0.36f) {
            scale += 0.07f * sinf((t - 0.22f) / 0.14f * 3.14159f);
        }

        float fade = 1.0f;
        if (t < 0.10f) fade = t / 0.10f;
        else if (t > 0.84f) fade = (1.0f - t) / 0.16f;
        if (fade < 0.0f) fade = 0.0f;

        float ring_rot = t * 360.0f;
        float spark_rad = (1.0f - powf(1.0f - (t < 0.82f ? t / 0.82f : 1.0f), 2.4f)) * 540.0f * (3.14159265f / 180.0f);
        float cs = cosf(-spark_rad);
        float sn = sinf(-spark_rad);

        fb_fill_rect_rgb(fb, 0, 0, fb->width, fb->height, th->bg);

        float outer_r = 52.0f * scale;
        float inner_r = 47.5f * scale;
        float spark_r = 29.0f * scale;
        float spark_in = 7.2f * scale;
        int bound = (int)(outer_r + 14.0f);

        for (int dy = -bound; dy <= bound; dy++) {
            for (int dx = -bound; dx <= bound; dx++) {
                float dist = sqrtf((float)(dx * dx + dy * dy));
                if (dist > outer_r + 10.0f) continue;

                float ang = atan2f((float)dy, (float)dx) * (180.0f / 3.14159265f) + ring_rot;
                if (dist >= inner_r - 1.0f && dist <= outer_r + 1.0f) {
                    float a = 1.0f;
                    if (dist < inner_r) a = 1.0f - (inner_r - dist);
                    else if (dist > outer_r) a = 1.0f - (dist - outer_r);
                    if (a > 0.0f) {
                        uint8_t col[3];
                        hsv_to_rgb_u8(ang, col);
                        fb_blend_pixel(fb, cx + dx, cy + dy, col[0], col[1], col[2], (uint8_t)(a * fade * 255.0f));
                    }
                } else if (dist > outer_r + 1.0f && dist < outer_r + 10.0f) {
                    float g = (1.0f - (dist - outer_r) / 10.0f);
                    uint8_t col[3];
                    hsv_to_rgb_u8(ang, col);
                    fb_blend_pixel(fb, cx + dx, cy + dy, col[0], col[1], col[2], (uint8_t)(g * g * fade * (is_light ? 34.0f : 56.0f)));
                } else if (dist < spark_r + 2.0f) {
                    float rx = (float)dx * cs - (float)dy * sn;
                    float ry = (float)dx * sn + (float)dy * cs;
                    if (point_in_spark(rx, ry, spark_r, spark_in)) {
                        if (is_light) {
                            float diag = ((float)dx + (float)dy) / (2.0f * spark_r) + 0.5f;
                            if (diag < 0.0f) diag = 0.0f;
                            if (diag > 1.0f) diag = 1.0f;
                            uint8_t col[3];
                            hsv_to_rgb_u8(diag * 300.0f, col);
                            fb_blend_pixel(fb, cx + dx, cy + dy, col[0], col[1], col[2], (uint8_t)(fade * 255.0f));
                        } else {
                            fb_blend_pixel(fb, cx + dx, cy + dy, 255, 248, 214, (uint8_t)(fade * 255.0f));
                        }
                    }
                }
            }
        }
        fb_present(fb);
        usleep(16600);
    }
    while (waitpid(-1, NULL, WNOHANG) > 0) {}
}

#endif
