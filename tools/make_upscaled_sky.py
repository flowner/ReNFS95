#!/usr/bin/env python3
"""Generate upscaled horizon sky assets (.hsky) for all 14 tracks.

Binary format (.hsky, little-endian):
  0..3    "HSKY"
  4..5    u16 w        upscaled width
  6..7    u16 h        upscaled height
  8..9    i16 cx       orig_cx * scale
  10..11  i16 cy       orig_cy * scale
  12..13  u16 orig_w   original horz width
  14..15  u16 orig_h   original horz height
  16..783 256*3 bytes  6-bit RGB palette (0..63, matching EA !pal)
  784..   PackBits RLE stream decoding to w * h bytes:
            b < 128 : copy next (b + 1) literal bytes
            b > 128 : repeat next 1 byte (257 - b) times
            b == 128: no-op
"""
import argparse
import os
import struct
import numpy as np
from PIL import Image, ImageFilter

STRIP_TRACKS = {"AL1", "AL2", "CL1", "CL2", "CY1", "CY2", "CY3"}
ALL_TRACKS = [
    "AL1", "AL2", "AL3",
    "CL1", "CL2", "CL3",
    "CY1", "CY2", "CY3",
    "TR1", "TR2", "TR3", "TR4", "TR5",
]


def packbits_encode(data: bytes) -> bytes:
    """Standard PackBits RLE encoder."""
    out = bytearray()
    n = len(data)
    i = 0
    while i < n:
        # Check for run of identical bytes (length >= 3 is worthwhile)
        run_len = 1
        while i + run_len < n and run_len < 128 and data[i + run_len] == data[i]:
            run_len += 1
        if run_len >= 3:
            out.append(257 - run_len)
            out.append(data[i])
            i += run_len
            continue

        # Collect literal bytes until next run of >= 3 or limit 128
        lit_start = i
        lit_len = 0
        while i < n and lit_len < 128:
            if i + 2 < n and data[i] == data[i + 1] == data[i + 2]:
                break
            i += 1
            lit_len += 1
        out.append(lit_len - 1)
        out.extend(data[lit_start:lit_start + lit_len])
    return bytes(out)


def packbits_decode(data: bytes, expected_len: int) -> bytes:
    """Verify helper matching the C decoder."""
    out = bytearray()
    i = 0
    n = len(data)
    while i < n and len(out) < expected_len:
        b = data[i]
        i += 1
        if b < 128:
            cnt = b + 1
            out.extend(data[i:i + cnt])
            i += cnt
        elif b > 128:
            cnt = 257 - b
            val = data[i]
            i += 1
            out.extend(bytes([val]) * cnt)
    if len(out) != expected_len:
        raise RuntimeError(f"PackBits decode mismatch: got {len(out)}, expected {expected_len}")
    return bytes(out)


def extract_horz_from_fam(fam_path: str):
    with open(fam_path, "rb") as f:
        data = f.read()
    if data[:4] != b"wwww":
        raise RuntimeError(f"{fam_path}: not a wwww container")
    off2 = struct.unpack_from("<I", data, 8 + 8)[0]
    bank = data[off2:]
    if bank[:4] != b"SHPI":
        raise RuntimeError(f"{fam_path}: entry 2 is not SHPI")
    n = struct.unpack_from("<I", bank, 8)[0]
    horz = None
    pal = None
    pal_type = None
    for i in range(n):
        nm = bank[16 + 8 * i:20 + 8 * i].decode("latin1")
        o = struct.unpack_from("<I", bank, 20 + 8 * i)[0]
        if nm == "horz":
            w, h, cx, cy = struct.unpack_from("<HHhh", bank, o + 4)
            pix = bank[o + 16:o + 16 + w * h]
            horz = (w, h, cx, cy, pix)
        elif nm.lower() == "!pal":
            pal_type = bank[o]
            pal = bank[o + 16:o + 16 + 768]
    if horz is None or pal is None:
        raise RuntimeError(f"{fam_path}: missing horz or !pal")

    rgb_pal = np.zeros((256, 3), dtype=np.uint8)
    for i in range(256):
        r, g, b = int(pal[3 * i]), int(pal[3 * i + 1]), int(pal[3 * i + 2])
        if pal_type == 0x22:
            r = (r << 2) | (r >> 4)
            g = (g << 2) | (g >> 4)
            b = (b << 2) | (b >> 4)
        rgb_pal[i] = (r, g, b)

    w, h, cx, cy, pix = horz
    idx = np.frombuffer(pix, dtype=np.uint8).reshape((h, w))
    rgb = rgb_pal[idx]
    return w, h, cx, cy, rgb, idx


def bilateral_filter_5x5(img: np.ndarray, sigma_s: float = 1.5, sigma_r: float = 18.0) -> np.ndarray:
    """Fast vectorized 5x5 bilateral filter on float32 RGB image (H, W, 3)."""
    h, w, _ = img.shape
    src = img.astype(np.float32)
    padded = np.pad(src, ((2, 2), (2, 2), (0, 0)), mode="edge")
    center = src

    acc = np.zeros_like(src, dtype=np.float32)
    wsum = np.zeros((h, w, 1), dtype=np.float32)
    inv_2ss = 1.0 / (2.0 * sigma_s * sigma_s)
    inv_2sr = 1.0 / (2.0 * sigma_r * sigma_r)

    for dy in range(-2, 3):
        for dx in range(-2, 3):
            ws = np.exp(-(dx * dx + dy * dy) * inv_2ss)
            neigh = padded[2 + dy:2 + dy + h, 2 + dx:2 + dx + w, :]
            diff = neigh - center
            dist2 = np.sum(diff * diff, axis=2, keepdims=True)
            wr = np.exp(-dist2 * inv_2sr)
            wt = ws * wr
            acc += neigh * wt
            wsum += wt

    return np.clip(acc / np.maximum(wsum, 1e-6), 0.0, 255.0).astype(np.uint8)


def local_minmax_3x3(arr: np.ndarray):
    """Return (lo, hi) 3x3 neighborhood min/max for uint8/float32 (H, W, 3)."""
    padded = np.pad(arr, ((1, 1), (1, 1), (0, 0)), mode="edge")
    h, w, _ = arr.shape
    lo = np.full_like(arr, np.inf if arr.dtype.kind == "f" else 255)
    hi = np.full_like(arr, -np.inf if arr.dtype.kind == "f" else 0)
    for dy in range(3):
        for dx in range(3):
            sl = padded[dy:dy + h, dx:dx + w, :]
            lo = np.minimum(lo, sl)
            hi = np.maximum(hi, sl)
    return lo, hi


def halo_free_unsharp(img: Image.Image, radius: float = 1.2, amount: float = 0.55) -> Image.Image:
    """Unsharp mask clamped to local 3x3 min/max of the Lanczos input."""
    base = np.asarray(img, dtype=np.float32)
    blurred = np.asarray(img.filter(ImageFilter.GaussianBlur(radius=radius)), dtype=np.float32)
    sharp = base + (base - blurred) * amount
    lo, hi = local_minmax_3x3(base)
    clamped = np.clip(sharp, lo, hi)
    return Image.fromarray(np.clip(np.round(clamped), 0, 255).astype(np.uint8), mode="RGB")


def upscale_sky(rgb: np.ndarray, idx: np.ndarray, is_strip: bool, scale: int) -> np.ndarray:
    h, w, _ = rgb.shape
    top_rgb = rgb[0, 0].copy()
    bot_rgb = rgb[h - 1, w - 1].copy()
    top_uniform = len(np.unique(idx[0, :])) == 1

    pad_x = 32
    pad_y = 8
    h_mode = "wrap" if is_strip else "reflect"
    padded = np.pad(rgb, ((pad_y, pad_y), (pad_x, pad_x), (0, 0)), mode=h_mode)
    # Apply edge vertical padding over the horizontal-padded image
    padded[:pad_y, :, :] = padded[pad_y:pad_y + 1, :, :]
    padded[-pad_y:, :, :] = padded[-pad_y - 1:-pad_y, :, :]

    filtered = bilateral_filter_5x5(padded, sigma_s=1.5, sigma_r=18.0)
    cur = Image.fromarray(filtered, mode="RGB")

    stages = 2 if scale == 4 else 1
    for _ in range(stages):
        nw, nh = cur.width * 2, cur.height * 2
        cur = cur.resize((nw, nh), resample=Image.Resampling.LANCZOS)
        cur = halo_free_unsharp(cur, radius=1.2, amount=0.55)

    arr = np.asarray(cur, dtype=np.uint8)
    sx0, sx1 = pad_x * scale, (pad_x + w) * scale
    sy0, sy1 = pad_y * scale, (pad_y + h) * scale
    out = arr[sy0:sy1, sx0:sx1, :].copy()

    # Exact border continuity with original top/bottom fill colors
    if top_uniform:
        out[0, :, :] = top_rgb
        if out.shape[0] > 1:
            out[1, :, :] = np.round(out[1, :, :].astype(np.float32) * 0.5 + top_rgb.astype(np.float32) * 0.5).astype(np.uint8)
    out[0, 0, :] = top_rgb
    out[-1, -1, :] = bot_rgb
    return out


def quantize_to_hsky(rgb_up: np.ndarray, top_rgb: np.ndarray, bot_rgb: np.ndarray):
    """Quantize to 254 colors (no dither) and preserve exact border palette entries."""
    pil_up = Image.fromarray(rgb_up, mode="RGB")
    q = pil_up.quantize(colors=254, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal_raw = q.getpalette()
    n_pal = min(256, len(pal_raw) // 3)
    pal6 = bytearray(768)
    for i in range(n_pal):
        pal6[3 * i + 0] = pal_raw[3 * i + 0] >> 2
        pal6[3 * i + 1] = pal_raw[3 * i + 1] >> 2
        pal6[3 * i + 2] = pal_raw[3 * i + 2] >> 2

    q_arr = np.asarray(q, dtype=np.uint8).copy()
    top_idx = int(q_arr[0, 0])
    bot_idx = int(q_arr[-1, -1])
    pal6[3 * top_idx + 0] = int(top_rgb[0]) >> 2
    pal6[3 * top_idx + 1] = int(top_rgb[1]) >> 2
    pal6[3 * top_idx + 2] = int(top_rgb[2]) >> 2
    pal6[3 * bot_idx + 0] = int(bot_rgb[0]) >> 2
    pal6[3 * bot_idx + 1] = int(bot_rgb[1]) >> 2
    pal6[3 * bot_idx + 2] = int(bot_rgb[2]) >> 2

    return bytes(pal6), q_arr.tobytes(), q_arr.shape[1], q_arr.shape[0]


def save_preview(orig_rgb: np.ndarray, up_rgb: np.ndarray, track: str, preview_dir: str):
    os.makedirs(preview_dir, exist_ok=True)
    # Show a centered 1280px crop (or full width if smaller) stacked top=nearest orig, bottom=upscaled
    oh, ow, _ = orig_rgb.shape
    uh, uw, _ = up_rgb.shape
    scale = uw // ow
    orig_nn = np.asarray(Image.fromarray(orig_rgb, mode="RGB").resize((uw, uh), resample=Image.Resampling.NEAREST))

    crop_w = min(uw, 1280)
    x0 = (uw - crop_w) // 2
    x1 = x0 + crop_w
    gap = 6
    canvas = np.full((uh * 2 + gap, crop_w, 3), 32, dtype=np.uint8)
    canvas[:uh, :, :] = orig_nn[:, x0:x1, :]
    canvas[uh + gap:, :, :] = up_rgb[:, x0:x1, :]
    out_path = os.path.join(preview_dir, f"{track}_preview_{scale}x.png")
    Image.fromarray(canvas, mode="RGB").save(out_path)


def main():
    ap = argparse.ArgumentParser(description="Generate .hsky upscaled sky assets for ReNFS95.")
    ap.add_argument("--data", default="/home/pavel/NFS/cd_1995", help="Game data directory")
    ap.add_argument("--out", default="/home/pavel/NFS/release/assets/sky", help="Output directory")
    ap.add_argument("--preview", default=None, help="Optional directory for before/after PNG previews")
    args = ap.parse_args()

    os.makedirs(args.out, exist_ok=True)
    trackfam_dir = os.path.join(args.data, "SIMDATA", "TRACKFAM")
    total_bytes = 0

    for track in ALL_TRACKS:
        fam_path = os.path.join(trackfam_dir, f"{track}_001.FAM")
        orig_w, orig_h, orig_cx, orig_cy, orig_rgb, orig_idx = extract_horz_from_fam(fam_path)
        is_strip = track in STRIP_TRACKS
        scale = 4 if (is_strip or orig_w <= 640) else 2

        top_rgb = orig_rgb[0, 0].copy()
        bot_rgb = orig_rgb[orig_h - 1, orig_w - 1].copy()

        up_rgb = upscale_sky(orig_rgb, orig_idx, is_strip, scale)
        pal6, raw_pix, uw, uh = quantize_to_hsky(up_rgb, top_rgb, bot_rgb)
        rle = packbits_encode(raw_pix)

        # Round-trip sanity check
        decoded = packbits_decode(rle, uw * uh)
        assert decoded == raw_pix

        header = struct.pack(
            "<4sHHhhHH",
            b"HSKY",
            uw,
            uh,
            orig_cx * scale,
            orig_cy * scale,
            orig_w,
            orig_h,
        )
        out_path = os.path.join(args.out, f"{track}.hsky")
        payload = header + pal6 + rle
        with open(out_path, "wb") as f:
            f.write(payload)
        total_bytes += len(payload)

        if args.preview:
            save_preview(orig_rgb, up_rgb, track, args.preview)

        mode_str = "strip" if is_strip else "ring "
        print(
            f"{track} [{mode_str}] {orig_w:3d}x{orig_h:3d} -> {uw:4d}x{uh:3d} ({scale}x)  "
            f"raw={len(raw_pix):7d}  hsky={len(payload):6d} ({100.0 * len(payload) / len(raw_pix):4.1f}%)"
        )

    print(f"Total: {len(ALL_TRACKS)} files, {total_bytes / 1024.0:.1f} KB")


if __name__ == "__main__":
    main()
