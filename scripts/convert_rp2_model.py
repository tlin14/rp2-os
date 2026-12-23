#!/usr/bin/env python3
import math
import struct
import sys
import numpy as np

GGUF_TYPES = {
    0: "B", 1: "b", 2: "H", 3: "h", 4: "I", 5: "i", 6: "f", 7: "?",
    10: "Q", 11: "q", 12: "d"
}

MAGIC = b"RP2M"
VERSION = 1
BLOCK_Q4 = 64


def read_str(f):
    n = struct.unpack("<Q", f.read(8))[0]
    return f.read(n).decode("utf-8", "replace")


def read_val(f, t):
    if t == 8:
        return read_str(f)
    if t == 9:
        et, n = struct.unpack("<IQ", f.read(12))
        if et == 8:
            return [read_str(f) for _ in range(n)]
        fmt = "<" + GGUF_TYPES[et]
        sz = struct.calcsize(fmt)
        raw = f.read(sz * n)
        return list(struct.unpack(f"<{n}{GGUF_TYPES[et]}", raw))
    fmt = "<" + GGUF_TYPES[t]
    return struct.unpack(fmt, f.read(struct.calcsize(fmt)))[0]


def dequant_tensor(raw, ggml_type, n_elem):
    if ggml_type == 0:
        return np.frombuffer(raw, dtype=np.float32, count=n_elem).copy()
    if ggml_type == 1:
        return np.frombuffer(raw, dtype=np.float16, count=n_elem).astype(np.float32)
    if ggml_type == 2:
        nb = n_elem // 32
        arr = np.frombuffer(raw, dtype=np.uint8, count=nb * 18).reshape(nb, 18)
        d = arr[:, :2].view(np.float16).astype(np.float32)
        qs = arr[:, 2:]
        lo = (qs & 0x0F).astype(np.int8) - 8
        hi = (qs >> 4).astype(np.int8) - 8
        out = np.concatenate([lo, hi], axis=1).astype(np.float32) * d
        return out.reshape(n_elem)
    if ggml_type == 3:
        nb = n_elem // 32
        arr = np.frombuffer(raw, dtype=np.uint8, count=nb * 20).reshape(nb, 20)
        d = arr[:, :2].view(np.float16).astype(np.float32)
        m = arr[:, 2:4].view(np.float16).astype(np.float32)
        qs = arr[:, 4:]
        lo = (qs & 0x0F).astype(np.float32)
        hi = (qs >> 4).astype(np.float32)
        out = np.concatenate([lo, hi], axis=1) * d + m
        return out.reshape(n_elem)
    if ggml_type == 14:
        nb = n_elem // 256
        arr = np.frombuffer(raw, dtype=np.uint8, count=nb * 210).reshape(nb, 210)
        ql = arr[:, 0:128]
        qh = arr[:, 128:192]
        sc = arr[:, 192:208].view(np.int8).astype(np.float32)
        d = arr[:, 208:210].view(np.float16).astype(np.float32)
        out = np.empty((nb, 256), dtype=np.float32)
        for n_idx in range(2):
            ql_s = ql[:, n_idx * 64:(n_idx + 1) * 64]
            qh_s = qh[:, n_idx * 32:(n_idx + 1) * 32]
            sc_s = sc[:, n_idx * 8:(n_idx + 1) * 8]
            q1 = ((ql_s[:, 0:32] & 0x0F) | (((qh_s >> 0) & 3) << 4)).astype(np.int8) - 32
            q2 = ((ql_s[:, 32:64] & 0x0F) | (((qh_s >> 2) & 3) << 4)).astype(np.int8) - 32
            q3 = ((ql_s[:, 0:32] >> 4) | (((qh_s >> 4) & 3) << 4)).astype(np.int8) - 32
            q4 = ((ql_s[:, 32:64] >> 4) | (((qh_s >> 6) & 3) << 4)).astype(np.int8) - 32
            base = n_idx * 128
            out[:, base + 0:base + 16]   = d * sc_s[:, 0:1] * q1[:, 0:16]
            out[:, base + 16:base + 32]  = d * sc_s[:, 1:2] * q1[:, 16:32]
            out[:, base + 32:base + 48]  = d * sc_s[:, 2:3] * q2[:, 0:16]
            out[:, base + 48:base + 64]  = d * sc_s[:, 3:4] * q2[:, 16:32]
            out[:, base + 64:base + 80]  = d * sc_s[:, 4:5] * q3[:, 0:16]
            out[:, base + 80:base + 96]  = d * sc_s[:, 5:6] * q3[:, 16:32]
            out[:, base + 96:base + 112] = d * sc_s[:, 6:7] * q4[:, 0:16]
            out[:, base + 112:base + 128]= d * sc_s[:, 7:8] * q4[:, 16:32]
        return out.reshape(n_elem)
    raise ValueError(f"Unsupported ggml type {ggml_type}")


def quantize_q4_64(w_f32):
    n = w_f32.size
    nb = n // BLOCK_Q4
    blk = w_f32.reshape(nb, BLOCK_Q4)
    amax = np.max(np.abs(blk), axis=1, keepdims=True)
    scale = np.where(amax > 0, amax / 7.0, 1.0).astype(np.float32)
    q = np.clip(np.round(blk / scale), -8, 7).astype(np.int8) + 8
    q_u8 = q.astype(np.uint8)
    lo = q_u8[:, 0:32]
    hi = q_u8[:, 32:64]
    packed = lo | (hi << 4)
    scale_f16 = scale.astype(np.float16).view(np.uint8).reshape(nb, 2)
    out = np.concatenate([scale_f16, packed], axis=1)
    return out.tobytes()


def convert(gguf_path, out_path):
    with open(gguf_path, "rb") as f:
        if f.read(4) != b"GGUF":
            raise ValueError("Not a GGUF file")
        ver, n_tensors, n_kv = struct.unpack("<IQQ", f.read(20))
        kv = {}
        for _ in range(n_kv):
            k = read_str(f)
            t = struct.unpack("<I", f.read(4))[0]
            kv[k] = read_val(f, t)

        tensors = {}
        for _ in range(n_tensors):
            name = read_str(f)
            nd = struct.unpack("<I", f.read(4))[0]
            dims = struct.unpack(f"<{nd}Q", f.read(8 * nd))
            tt, off = struct.unpack("<IQ", f.read(12))
            tensors[name] = (dims, tt, off)

        align = kv.get("general.alignment", 32)
        data_start = (f.tell() + align - 1) // align * align

        def load_f32(name):
            dims, tt, off = tensors[name]
            n_elem = 1
            for d in dims:
                n_elem *= d
            bsz = {0: 4, 1: 2, 2: 18, 3: 20, 14: 210}[tt]
            bdiv = {0: 1, 1: 1, 2: 32, 3: 32, 14: 256}[tt]
            nbytes = (n_elem // bdiv) * bsz
            f.seek(data_start + off)
            raw = f.read(nbytes)
            return dequant_tensor(raw, tt, n_elem)

        arch = kv["general.architecture"]
        arch_id = 1 if arch == "qwen3" else 0
        n_layers = int(kv[f"{arch}.block_count"])
        dim = int(kv[f"{arch}.embedding_length"])
        hidden_dim = int(kv[f"{arch}.feed_forward_length"])
        n_heads = int(kv[f"{arch}.attention.head_count"])
        n_kv_heads = int(kv[f"{arch}.attention.head_count_kv"])
        head_dim = int(kv.get(f"{arch}.attention.key_length", dim // n_heads))
        rope_theta = float(kv.get(f"{arch}.rope.freq_base", 10000.0))
        rms_eps = float(kv.get(f"{arch}.attention.layer_norm_rms_epsilon", 1e-5))
        tokens = kv["tokenizer.ggml.tokens"]
        vocab_size = len(tokens)
        bos_id = int(kv.get("tokenizer.ggml.bos_token_id", 1))
        eos_id = int(kv.get("tokenizer.ggml.eos_token_id", 2))
        has_qk_norm = 1 if "blk.0.attn_q_norm.weight" in tensors else 0
        has_rope_freqs = 1 if "rope_freqs.weight" in tensors else 0

        print(f"Converting {arch}: L={n_layers} D={dim} H={hidden_dim} nh={n_heads} nkv={n_kv_heads} hd={head_dim} V={vocab_size}")

        with open(out_path, "wb") as out:
            hdr = struct.pack(
                "<4s11I2f2I",
                MAGIC, VERSION, arch_id, n_layers, dim, hidden_dim,
                n_heads, n_kv_heads, head_dim, vocab_size, bos_id, eos_id,
                rope_theta, rms_eps, has_qk_norm, has_rope_freqs
            )
            out.write(hdr)

            vocab_blob = bytearray()
            for tok in tokens:
                tb = tok.encode("utf-8")
                vocab_blob.extend(struct.pack("<H", len(tb)))
                vocab_blob.extend(tb)
            out.write(struct.pack("<I", len(vocab_blob)))
            out.write(vocab_blob)

            pad = (64 - (out.tell() % 64)) % 64
            if pad:
                out.write(b"\x00" * pad)

            if has_rope_freqs:
                out.write(load_f32("rope_freqs.weight").astype(np.float32).tobytes())

            out.write(load_f32("output_norm.weight").astype(np.float32).tobytes())
            for l in range(n_layers):
                out.write(load_f32(f"blk.{l}.attn_norm.weight").astype(np.float32).tobytes())
                out.write(load_f32(f"blk.{l}.ffn_norm.weight").astype(np.float32).tobytes())
                if has_qk_norm:
                    out.write(load_f32(f"blk.{l}.attn_q_norm.weight").astype(np.float32).tobytes())
                    out.write(load_f32(f"blk.{l}.attn_k_norm.weight").astype(np.float32).tobytes())

            pad = (64 - (out.tell() % 64)) % 64
            if pad:
                out.write(b"\x00" * pad)

            emb = load_f32("token_embd.weight")
            out.write(quantize_q4_64(emb))

            for l in range(n_layers):
                for suffix in ("attn_q", "attn_k", "attn_v", "attn_output", "ffn_gate", "ffn_up", "ffn_down"):
                    w = load_f32(f"blk.{l}.{suffix}.weight")
                    out.write(quantize_q4_64(w))
                if (l + 1) % 4 == 0 or l + 1 == n_layers:
                    print(f"  packed layer {l + 1}/{n_layers}")

    print(f"Wrote {out_path}")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <input.gguf> <output.rp2m>")
        sys.exit(1)
    convert(sys.argv[1], sys.argv[2])
