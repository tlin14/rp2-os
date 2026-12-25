#!/usr/bin/env python3
import math
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
import wave
from PIL import Image, ImageDraw, ImageFont

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIM_DIR = os.path.join(ROOT_DIR, "build", "sim")
OUT_DIR = os.path.join(ROOT_DIR, "docs", "media")
DEMO_SD = os.path.join(SIM_DIR, "demo_sdcard.ext4")
SOCK_PATH = "/tmp/rp2_demo_mon.sock"
SERIAL_LOG = "/tmp/rp2_demo_serial.log"
DUMP_PPM = "/tmp/rp2_demo_frame.ppm"


def generate_wav(path, freqs, duration_s=8.0, rate=48000):
    n_frames = int(rate * duration_s)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        frames = bytearray()
        for i in range(n_frames):
            t = i / rate
            note_idx = int(t * 2.0) % len(freqs)
            f = freqs[note_idx]
            lt = (t * 2.0) - int(t * 2.0)
            env = min(1.0, lt * 16.0) * math.exp(-2.2 * lt)
            s = (
                0.55 * math.sin(2.0 * math.pi * f * t)
                + 0.25 * math.sin(2.0 * math.pi * f * 2.0 * t)
                + 0.15 * math.sin(2.0 * math.pi * (f * 0.5) * t)
            ) * env
            v = max(-32767, min(32767, int(s * 22000)))
            frames.extend(struct.pack("<hh", v, v))
        wf.writeframes(frames)


def generate_cover(path, title, subtitle, c_top, c_bot, accent, motif):
    w, h = 220, 220
    im = Image.new("RGB", (w, h), c_top)
    d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / (h - 1)
        r = int(c_top[0] * (1 - t) + c_bot[0] * t)
        g = int(c_top[1] * (1 - t) + c_bot[1] * t)
        b = int(c_top[2] * (1 - t) + c_bot[2] * t)
        d.line([(0, y), (w, y)], fill=(r, g, b))

    for gx in range(0, w, 16):
        d.line([(gx, 0), (gx, h)], fill=(min(255, c_bot[0] + 18), min(255, c_bot[1] + 18), min(255, c_bot[2] + 24)))
    for gy in range(0, h, 16):
        d.line([(0, gy), (w, gy)], fill=(min(255, c_bot[0] + 18), min(255, c_bot[1] + 18), min(255, c_bot[2] + 24)))

    if motif == "blocks":
        cols = [(244, 86, 96), (64, 210, 140), (248, 202, 72), (72, 186, 255)]
        cells = [(2, 3), (3, 3), (4, 3), (3, 4), (5, 4), (6, 4), (5, 5), (6, 5), (1, 5), (2, 5), (2, 6), (3, 6)]
        for idx, (cx, cy) in enumerate(cells):
            x0, y0 = 26 + cx * 22, 16 + cy * 22
            d.rectangle([x0, y0, x0 + 19, y0 + 19], fill=cols[idx % 4], outline=(245, 248, 255))
    elif motif == "planet":
        d.ellipse([54, 34, 166, 146], fill=accent, outline=(248, 250, 255), width=3)
        d.arc([24, 72, 196, 118], 180, 360, fill=(248, 220, 120), width=4)
        d.arc([24, 72, 196, 118], 0, 180, fill=(248, 220, 120), width=4)
        for sx, sy in [(28, 28), (186, 44), (44, 152), (174, 148), (110, 18)]:
            d.ellipse([sx - 2, sy - 2, sx + 2, sy + 2], fill=(255, 255, 255))
    elif motif == "mountain":
        d.polygon([(14, 156), (76, 62), (138, 156)], fill=(46, 58, 112), outline=accent)
        d.polygon([(82, 156), (146, 48), (208, 156)], fill=(68, 86, 156), outline=(240, 246, 255))
        d.ellipse([26, 24, 58, 56], fill=(250, 224, 130))
    else:
        for i in range(5):
            r = 22 + i * 16
            d.ellipse([110 - r, 96 - r, 110 + r, 96 + r], outline=accent, width=2)
        d.polygon([(110, 62), (138, 122), (82, 122)], fill=accent, outline=(250, 252, 255))

    d.rectangle([0, h - 62, w, h], fill=(10, 14, 22))
    d.rectangle([0, h - 62, w, h - 60], fill=accent)
    try:
        font_lg = ImageFont.truetype("/System/Library/Fonts/Menlo.ttc", 18)
        font_sm = ImageFont.truetype("/System/Library/Fonts/Menlo.ttc", 11)
    except Exception:
        font_lg = ImageFont.load_default()
        font_sm = ImageFont.load_default()
    d.text((12, h - 50), title, fill=(246, 248, 252), font=font_lg)
    d.text((12, h - 24), subtitle, fill=accent, font=font_sm)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path, "JPEG", quality=92)


def build_demo_sdcard():
    stage = tempfile.mkdtemp(prefix="rp2_demo_sd_")
    try:
        for rel in [
            "Models",
            "Games/NES",
            "Games/SNES",
            "Games/GBC",
            "Games/GBA",
            "Games/PS1",
            "Games/BIOS",
            "Games/Covers",
            "Games/Saves",
            "Games/States",
            "Videos",
            "Music",
            "Photos",
            "rp2os",
        ]:
            os.makedirs(os.path.join(stage, rel), exist_ok=True)

        models_dir = os.path.join(ROOT_DIR, "models")
        for m in ["nejtron-50m.rp2m", "qwen3-0.6b.rp2m", "SmolLM2-135M-Instruct-Q4_K_M.gguf"]:
            src = os.path.join(models_dir, m)
            if os.path.exists(src):
                shutil.copy2(src, os.path.join(stage, "Models", m))

        demo_roms = [
            ("Games/NES/Block_Drop_Homebrew.nes", 49152),
            ("Games/SNES/Star_Voyager_Demo.sfc", 524288),
            ("Games/GBC/Pocket_Quest_DX.gbc", 262144),
            ("Games/GBA/Alpine_Climb_Homebrew.gba", 1048576),
            ("Games/PS1/Solar_Drift_Demo.m3u", 48),
        ]
        for rel, sz in demo_roms:
            p = os.path.join(stage, rel)
            if rel.endswith(".m3u"):
                with open(p, "w") as f:
                    f.write("Solar_Drift_Disc1.cue\nSolar_Drift_Disc2.cue\n")
            else:
                with open(p, "wb") as f:
                    f.write(b"\x00" * sz)

        generate_cover(
            os.path.join(stage, "Games/Covers/Block_Drop_Homebrew.jpg"),
            "BLOCK DROP",
            "NES HOMEBREW  |  60 FPS",
            (116, 20, 34),
            (28, 8, 16),
            (244, 86, 96),
            "blocks",
        )
        generate_cover(
            os.path.join(stage, "Games/Covers/Star_Voyager_Demo.jpg"),
            "STAR VOYAGER",
            "SNES HOMEBREW  |  60 FPS",
            (54, 38, 128),
            (16, 12, 42),
            (162, 140, 255),
            "planet",
        )
        generate_cover(
            os.path.join(stage, "Games/Covers/Alpine_Climb_Homebrew.jpg"),
            "ALPINE CLIMB",
            "GBA HOMEBREW  |  1X-8X FF",
            (32, 48, 126),
            (12, 16, 44),
            (126, 178, 255),
            "mountain",
        )
        generate_cover(
            os.path.join(stage, "Games/Covers/Solar_Drift_Demo.jpg"),
            "SOLAR DRIFT",
            "PS1 MULTI-DISC  |  60 FPS",
            (14, 64, 122),
            (8, 20, 44),
            (72, 192, 255),
            "rings",
        )

        generate_wav(
            os.path.join(stage, "Music/01_Starlight_Nocturne.wav"),
            [261.63, 329.63, 392.00, 523.25, 440.00, 392.00, 329.63, 293.66],
            duration_s=12.0,
        )
        generate_wav(
            os.path.join(stage, "Music/02_Neon_Horizon.wav"),
            [220.00, 261.63, 329.63, 392.00, 329.63, 293.66, 261.63, 246.94],
            duration_s=10.0,
        )
        generate_wav(
            os.path.join(stage, "Music/03_Midnight_Rain.wav"),
            [196.00, 246.94, 293.66, 392.00, 349.23, 329.63, 293.66, 246.94],
            duration_s=10.0,
        )

        art_dir = os.path.join(ROOT_DIR, "os", "usr", "share", "art")
        for idx, fn in enumerate(["002.jpg", "004.jpg", "009.jpg"], start=1):
            src = os.path.join(art_dir, fn)
            if os.path.exists(src):
                shutil.copy2(src, os.path.join(stage, "Photos", f"Gallery_{idx:02d}.jpg"))

        subprocess.check_call(
            [
                "docker",
                "run",
                "--rm",
                "--platform=linux/arm/v7",
                "-v",
                f"{stage}:/sd_stage:ro",
                "-v",
                f"{SIM_DIR}:/out",
                "alpine:3.21",
                "sh",
                "-euc",
                "apk add --no-cache e2fsprogs >/dev/null && rm -f /out/demo_sdcard.ext4 && mke2fs -t ext4 -d /sd_stage -L RP2DEMO -m 0 /out/demo_sdcard.ext4 640M >/dev/null",
            ]
        )
    finally:
        shutil.rmtree(stage, ignore_errors=True)


class QemuSession:
    def __init__(self):
        if os.path.exists(SOCK_PATH):
            os.unlink(SOCK_PATH)
        cmd = [
            "qemu-system-arm",
            "-M", "virt",
            "-cpu", "cortex-a7",
            "-smp", "4",
            "-m", "1024",
            "-kernel", os.path.join(SIM_DIR, "vmlinuz-virt"),
            "-initrd", os.path.join(SIM_DIR, "sim-initramfs.cpio.gz"),
            "-append", "console=ttyAMA0 quiet loglevel=3",
            "-drive", f"file={os.path.join(ROOT_DIR, 'build', 'rootfs.ext4')},format=raw,if=none,id=hd0,snapshot=on",
            "-device", "virtio-blk-pci,drive=hd0",
            "-drive", f"file={DEMO_SD},format=raw,if=none,id=hd1,snapshot=on",
            "-device", "virtio-blk-pci,drive=hd1",
            "-device", "virtio-gpu-pci,xres=640,yres=480",
            "-device", "virtio-keyboard-pci",
            "-netdev", "user,id=net0",
            "-device", "virtio-net-pci,netdev=net0",
            "-display", "none",
            "-monitor", f"unix:{SOCK_PATH},server,nowait",
            "-serial", f"file:{SERIAL_LOG}",
        ]
        self.proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            if os.path.exists(SOCK_PATH):
                break
            time.sleep(0.1)
        self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.sock.connect(SOCK_PATH)
        self.sock.settimeout(2.0)
        self._drain()

    def _drain(self):
        try:
            while True:
                chunk = self.sock.recv(4096)
                if not chunk or b"(qemu) " in chunk:
                    break
        except socket.timeout:
            pass

    def cmd(self, text):
        self.sock.sendall((text + "\n").encode("ascii"))
        buf = b""
        deadline = time.time() + 4.0
        while time.time() < deadline:
            try:
                chunk = self.sock.recv(4096)
                if not chunk:
                    break
                buf += chunk
                if b"(qemu) " in buf:
                    break
            except socket.timeout:
                break
        return buf.decode("utf-8", "ignore")

    def key(self, keyname, wait=0.28):
        self.cmd(f"sendkey {keyname}")
        if wait > 0:
            time.sleep(wait)

    def grab(self):
        self.cmd(f"screendump {DUMP_PPM}")
        for _ in range(30):
            if os.path.exists(DUMP_PPM) and os.path.getsize(DUMP_PPM) > 10000:
                try:
                    im = Image.open(DUMP_PPM).convert("RGB")
                    im.load()
                    return im
                except Exception:
                    pass
            time.sleep(0.03)
        raise RuntimeError("Failed to capture QEMU framebuffer")

    def close(self):
        try:
            self.cmd("quit")
        except Exception:
            pass
        try:
            self.sock.close()
        except Exception:
            pass
        try:
            self.proc.wait(timeout=5)
        except Exception:
            self.proc.kill()


def is_ui_ready(im):
    px = im.getpixel((14, 12))
    return px[1] > 180 and px[0] < 80


def is_boot_spark(im):
    cx, cy = 320, 240
    for dx in (-49, 0, 49):
        for dy in (-49, 0, 49):
            r, g, b = im.getpixel((cx + dx, cy + dy))
            if max(r, g, b) > 90:
                return True
    return False


def save_gif(frames, durations_ms, out_path, resize=None):
    out_frames = []
    for im in frames:
        f = im.resize(resize, Image.Resampling.LANCZOS) if resize else im.copy()
        out_frames.append(f.quantize(colors=128, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))
    out_frames[0].save(
        out_path,
        save_all=True,
        append_images=out_frames[1:],
        duration=durations_ms,
        loop=0,
        optimize=True,
    )
    kb = os.path.getsize(out_path) / 1024.0
    print(f"Saved GIF {out_path}: {len(out_frames)} frames ({kb:.1f} KB)")


def save_png(im, name):
    p = os.path.join(OUT_DIR, name)
    im.save(p, "PNG", optimize=True)
    kb = os.path.getsize(p) / 1024.0
    print(f"Saved PNG {p} ({kb:.1f} KB)")


def frames_differ(a, b):
    return a.tobytes() != b.tobytes()


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    print("Building clean demo virtual microSD image...")
    build_demo_sdcard()

    print("Booting PocketOS ARMv7 in QEMU...")
    q = QemuSession()
    tour_frames = []
    tour_durs = []
    llm_frames = []
    llm_durs = []

    try:
        boot_frames = []
        t0 = time.time()
        while time.time() - t0 < 40.0:
            im = q.grab()
            if is_ui_ready(im):
                print(f"PocketOS UI ready in {time.time() - t0:.1f}s")
                break
            if is_boot_spark(im) and len(boot_frames) < 12:
                boot_frames.append(im)
            time.sleep(0.14)
        else:
            raise RuntimeError("Timed out waiting for PocketOS UI in QEMU")

        if boot_frames:
            step = max(1, len(boot_frames) // 6)
            for bf in boot_frames[::step][:6]:
                tour_frames.append(bf)
                tour_durs.append(140)

        time.sleep(0.4)
        home_im = q.grab()
        tour_frames.append(home_im)
        tour_durs.append(900)
        llm_frames.append(home_im)
        llm_durs.append(900)

        q.key("s", 0.35)
        models_im = q.grab()
        save_png(models_im, "models-picker.png")
        llm_frames.append(models_im)
        llm_durs.append(900)
        tour_frames.append(models_im)
        tour_durs.append(800)

        q.key("z", 0.35)
        q.key("z", 0.35)
        q.key("down", 0.22)
        q.key("down", 0.22)
        q.key("down", 0.22)
        starter_im = q.grab()
        llm_frames.append(starter_im)
        llm_durs.append(750)
        tour_frames.append(starter_im)
        tour_durs.append(650)

        q.key("z", 0.15)
        prev = starter_im
        last_change = time.time()
        gen_start = time.time()
        thinking_kept = 0
        token_frames = 0
        body_prev = starter_im.crop((16, 130, 624, 390)).tobytes()
        while time.time() - gen_start < 120.0:
            cur = q.grab()
            body_cur = cur.crop((16, 130, 624, 390)).tobytes()
            if body_cur != body_prev:
                body_prev = body_cur
                last_change = time.time()
                prev = cur
                if token_frames < 18:
                    llm_frames.append(cur)
                    llm_durs.append(240)
                    if token_frames % 3 == 0 and len(tour_frames) < 20:
                        tour_frames.append(cur)
                        tour_durs.append(260)
                    token_frames += 1
            elif frames_differ(cur, prev):
                prev = cur
                if token_frames == 0 and thinking_kept < 4 and (time.time() - gen_start) > thinking_kept * 1.5:
                    llm_frames.append(cur)
                    llm_durs.append(300)
                    if thinking_kept == 1:
                        tour_frames.append(cur)
                        tour_durs.append(350)
                    thinking_kept += 1
            if token_frames >= 3 and (time.time() - last_change) > 5.0:
                break
            time.sleep(0.35)

        ai_done = q.grab()
        save_png(ai_done, "ai-agents.png")
        llm_frames.append(ai_done)
        llm_durs.append(2200)
        tour_frames.append(ai_done)
        tour_durs.append(1500)

        q.key("x", 0.35)
        q.key("w", 0.50)
        games_im = q.grab()
        save_png(games_im, "games-carousel.png")
        tour_frames.append(games_im)
        tour_durs.append(900)

        games_gif_frames = [games_im]
        games_gif_durs = [950]
        for _ in range(5):
            q.key("right", 0.04)
            for _ in range(4):
                time.sleep(0.05)
                gf = q.grab()
                games_gif_frames.append(gf)
                games_gif_durs.append(90)
            time.sleep(0.28)
            settled = q.grab()
            games_gif_frames.append(settled)
            games_gif_durs.append(850)
            if len(tour_frames) < 26:
                tour_frames.append(settled)
                tour_durs.append(620)
        save_gif(games_gif_frames, games_gif_durs, os.path.join(OUT_DIR, "games-gallery.gif"), resize=(560, 420))

        q.key("w", 0.45)
        apps_im = q.grab()
        save_png(apps_im, "apps-grid.png")
        tour_frames.append(apps_im)
        tour_durs.append(1000)

        q.key("down", 0.22)
        q.key("right", 0.22)
        q.key("right", 0.22)
        q.key("right", 0.22)
        q.key("z", 0.65)
        bible_plate = q.grab()
        tour_frames.append(bible_plate)
        tour_durs.append(900)
        q.key("right", 0.70)
        bible_text = q.grab()
        save_png(bible_text, "bible-reader.png")
        tour_frames.append(bible_text)
        tour_durs.append(1000)

        q.key("h", 0.40)
        q.key("left", 0.22)
        q.key("left", 0.22)
        q.key("z", 0.50)
        q.key("z", 0.55)
        for _ in range(3):
            time.sleep(0.25)
            viz_im = q.grab()
            tour_frames.append(viz_im)
            tour_durs.append(220)
        q.key("right", 0.35)
        viz_aurora = q.grab()
        save_png(viz_aurora, "music-visualizer.png")
        tour_frames.append(viz_aurora)
        tour_durs.append(750)
        q.key("right", 0.35)
        tour_frames.append(q.grab())
        tour_durs.append(650)

        q.key("h", 0.45)
        q.key("down", 0.22)
        q.key("right", 0.22)
        q.key("right", 0.22)
        q.key("z", 0.60)
        art_im = q.grab()
        save_png(art_im, "art-wall.png")
        tour_frames.append(art_im)
        tour_durs.append(1000)

        q.key("h", 0.40)
        q.key("right", 0.22)
        q.key("z", 0.45)
        q.key("s", 0.35)
        q.key("z", 0.90)
        q.key("s", 0.35)
        q.key("down", 0.22)
        q.key("z", 0.90)
        term_im = q.grab()
        save_png(term_im, "terminal.png")
        tour_frames.append(term_im)
        tour_durs.append(1000)

        q.key("h", 0.40)
        q.key("w", 0.45)
        tour_frames.append(q.grab())
        tour_durs.append(700)
        q.key("s", 0.45)
        sys_light = q.grab()
        save_png(sys_light, "system-light.png")
        tour_frames.append(sys_light)
        tour_durs.append(1200)

        save_gif(llm_frames, llm_durs, os.path.join(OUT_DIR, "local-llm.gif"), resize=(560, 420))
        save_gif(tour_frames, tour_durs, os.path.join(OUT_DIR, "pocketos-demo.gif"), resize=(520, 390))
        build_showcase_boards()
    finally:
        q.close()


def build_showcase_boards():
    def load_font(sz):
        for p in [
            "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
            "/System/Library/Fonts/Menlo.ttc",
        ]:
            if os.path.exists(p):
                try:
                    return ImageFont.truetype(p, sz)
                except Exception:
                    pass
        return ImageFont.load_default()

    def build_board(items, cols, cell_w, cell_h, out_path):
        rows = (len(items) + cols - 1) // cols
        pad, gap, hdr = 20, 18, 34
        w = pad * 2 + cols * cell_w + (cols - 1) * gap
        h = pad * 2 + rows * (cell_h + hdr) + (rows - 1) * gap
        canvas = Image.new("RGB", (w, h), (10, 14, 12))
        draw = ImageDraw.Draw(canvas)
        font = load_font(17)
        for idx, (label, fn) in enumerate(items):
            r, c = idx // cols, idx % cols
            x = pad + c * (cell_w + gap)
            y = pad + r * (cell_h + hdr + gap)
            im = Image.open(os.path.join(OUT_DIR, fn)).convert("RGB").resize((cell_w, cell_h), Image.Resampling.LANCZOS)
            draw.rectangle([x - 2, y + hdr - 2, x + cell_w + 1, y + hdr + cell_h + 1], outline=(32, 92, 42), width=2)
            draw.text((x + 2, y + 6), label, fill=(216, 255, 214), font=font)
            canvas.paste(im, (x, y + hdr))
        canvas.save(out_path, "PNG", optimize=True)
        print(f"Saved PNG {out_path} ({os.path.getsize(out_path) / 1024.0:.1f} KB)")

    build_board(
        [("LOCAL AI CHAT (OFFLINE)", "ai-agents.png"), ("INSTANT MODEL SWITCHER", "models-picker.png")],
        2, 540, 405, os.path.join(OUT_DIR, "ai-showcase.png"),
    )
    build_board(
        [
            ("NATIVE APPS GRID", "apps-grid.png"),
            ("MUSIC + 6 LIVE VISUALIZERS", "music-visualizer.png"),
            ("ILLUSTRATED 66-BOOK BIBLE", "bible-reader.png"),
            ("ART WALL (100 MASTERPIECES)", "art-wall.png"),
            ("ROOT LINUX TERMINAL", "terminal.png"),
            ("INSTANT DARK & LIGHT THEMES", "system-light.png"),
        ],
        3, 400, 300, os.path.join(OUT_DIR, "apps-showcase.png"),
    )


def render_smooth_games_gif(steps=16, custom_sd_dir=None, resize=(560, 420), settle_ms=900, frame_ms=33):
    stage = tempfile.mkdtemp(prefix="rp2_games_anim_")
    frames_dir = os.path.join(stage, "frames")
    sd_dir = custom_sd_dir if custom_sd_dir else os.path.join(stage, "sd")
    os.makedirs(frames_dir, exist_ok=True)
    if not custom_sd_dir:
        for rel in ["Games/NES", "Games/SNES", "Games/GBC", "Games/GBA", "Games/PS1", "Games/Covers"]:
            os.makedirs(os.path.join(sd_dir, rel), exist_ok=True)

        demo_roms = [
            ("Games/NES/Block_Drop_Homebrew.nes", 49152),
            ("Games/SNES/Star_Voyager_Demo.sfc", 524288),
            ("Games/GBC/Pocket_Quest_DX.gbc", 262144),
            ("Games/GBA/Alpine_Climb_Homebrew.gba", 1048576),
            ("Games/PS1/Solar_Drift_Demo.m3u", 48),
        ]
        for rel, sz in demo_roms:
            p = os.path.join(sd_dir, rel)
            if rel.endswith(".m3u"):
                with open(p, "w") as f:
                    f.write("Solar_Drift_Disc1.cue\nSolar_Drift_Disc2.cue\n")
            else:
                with open(p, "wb") as f:
                    f.write(b"\x00" * sz)

        generate_cover(
            os.path.join(sd_dir, "Games/Covers/Block_Drop_Homebrew.jpg"),
            "BLOCK DROP", "NES HOMEBREW  |  60 FPS",
            (116, 20, 34), (28, 8, 16), (244, 86, 96), "blocks",
        )
        generate_cover(
            os.path.join(sd_dir, "Games/Covers/Star_Voyager_Demo.jpg"),
            "STAR VOYAGER", "SNES HOMEBREW  |  60 FPS",
            (54, 38, 128), (16, 12, 42), (162, 140, 255), "planet",
        )
        generate_cover(
            os.path.join(sd_dir, "Games/Covers/Alpine_Climb_Homebrew.jpg"),
            "ALPINE CLIMB", "GBA HOMEBREW  |  1X-8X FF",
            (32, 48, 126), (12, 16, 44), (126, 178, 255), "mountain",
        )
        generate_cover(
            os.path.join(sd_dir, "Games/Covers/Solar_Drift_Demo.jpg"),
            "SOLAR DRIFT", "PS1 MULTI-DISC  |  60 FPS",
            (14, 64, 122), (8, 20, 44), (72, 192, 255), "rings",
        )

    try:
        cmd_str = f"/work/build/pocket-ui --preview games_anim /out_frames {steps}"
        if not custom_sd_dir:
            cmd_str += " && /work/build/pocket-ui --preview apps /out_frames/apps_grid.ppm 4"
        subprocess.check_call(
            [
                "docker", "run", "--rm", "--platform=linux/arm/v7",
                "-v", f"{ROOT_DIR}:/work",
                "-v", f"{sd_dir}:/mnt/sd:ro",
                "-v", f"{frames_dir}:/out_frames",
                "rp2os-builder",
                "sh", "-euc",
                cmd_str,
            ]
        )

        apps_ppm = os.path.join(frames_dir, "apps_grid.ppm")
        if not custom_sd_dir and os.path.exists(apps_ppm):
            save_png(Image.open(apps_ppm).convert("RGB"), "apps-grid.png")

        ppm_files = sorted(f for f in os.listdir(frames_dir) if f.startswith("f_") and f.endswith(".ppm"))
        frames = []
        durs = []
        for idx, fn in enumerate(ppm_files):
            im = Image.open(os.path.join(frames_dir, fn)).convert("RGB")
            frames.append(im)
            durs.append(settle_ms if (idx % steps == 0) else frame_ms)
        if frames:
            save_png(frames[0], "games-carousel.png")
            save_gif(frames, durs, os.path.join(OUT_DIR, "games-gallery.gif"), resize=resize)
        if not custom_sd_dir:
            build_showcase_boards()
    finally:
        shutil.rmtree(stage, ignore_errors=True)


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "--games-only":
        os.makedirs(OUT_DIR, exist_ok=True)
        render_smooth_games_gif(16)
    elif len(sys.argv) >= 3 and sys.argv[1] == "--games-dir":
        os.makedirs(OUT_DIR, exist_ok=True)
        steps = int(sys.argv[3]) if len(sys.argv) >= 4 else 12
        settle = int(sys.argv[4]) if len(sys.argv) >= 5 else 650
        render_smooth_games_gif(steps=steps, custom_sd_dir=os.path.abspath(sys.argv[2]), resize=(480, 360), settle_ms=settle, frame_ms=33)
    else:
        main()
