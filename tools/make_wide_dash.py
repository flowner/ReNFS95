#!/usr/bin/env python3
"""Prepare outpaint templates and pack widescreen dashboard wing overlays (.wdsh).

Header (16 bytes, little-endian):
  4s magic      "WDSH"
  u16 width     total width (e.g. 854 or 768)
  u16 height    480
  u16 pad_l     left wing width
  u16 pad_r     right wing width
  u16 max_win_y lowest window y+1 across original and wings
  u16 mirror_ext_w  extra live rear-view mirror width extending into right wing

Wing pixel values:
  0..253  palette index from <CAR>DH.FSH (remapped at race load by dash_remap_wide)
  254     live extended rear-view mirror glass (right wing)
  255     live 3D window (transparent)
"""
import argparse
import math
import os
import struct
from collections import deque
from PIL import Image

W_ORIG = 640
H_ORIG = 480
HUD_TOP_Y = 32
CHROMA_CYAN = (0, 180, 255)
MIRROR_PREVIEW_MAGENTA = (255, 0, 255)


def load_dash_and_palette(fsh_path):
    with open(fsh_path, "rb") as f:
        data = f.read()
    n = struct.unpack_from("<I", data, 8)[0]
    dash_off = None
    pal_global = None
    for i in range(n):
        name = data[16 + i * 8 : 20 + i * 8].decode("latin1")
        off = struct.unpack_from("<I", data, 20 + i * 8)[0]
        if name == "dash":
            dash_off = off
        elif name == "!pal":
            pal_global = off
    if dash_off is None:
        raise RuntimeError(f"No 'dash' shape in {fsh_path}")

    nxt = data[dash_off + 1] | (data[dash_off + 2] << 8) | (data[dash_off + 3] << 16)
    w, h = struct.unpack_from("<HH", data, dash_off + 4)
    pix = data[dash_off + 16 : dash_off + 16 + w * h]

    # Read mirror rect from attachment block (type 0x7c)
    cur = dash_off
    while data[cur] != 0x7C:
        step = data[cur + 1] | (data[cur + 2] << 8) | (data[cur + 3] << 16)
        if not step:
            cur = None
            break
        cur += step
    if cur is not None:
        cx, cy, px, py = struct.unpack_from("<hhhh", data, dash_off + 8)
        mx0 = cx + struct.unpack_from("<i", data, cur + 8)[0] + px
        my0 = cy + struct.unpack_from("<i", data, cur + 12)[0] + py
        mx1 = cx + struct.unpack_from("<i", data, cur + 16)[0] + px
        my1 = cy + struct.unpack_from("<i", data, cur + 20)[0] + py
        mirror_rect = (mx0, my0, mx1, my1)
    else:
        mirror_rect = (546, 91, 639, 133)

    poff = pal_global if pal_global is not None else (dash_off + nxt)
    pcode = data[poff]
    pal_raw = data[poff + 16 : poff + 16 + 768]
    pal = []
    for i in range(256):
        r, g, b = pal_raw[3 * i], pal_raw[3 * i + 1], pal_raw[3 * i + 2]
        if pcode == 0x24:
            r >>= 2
            g >>= 2
            b >>= 2
        pal.append(((r << 2) | (r >> 4), (g << 2) | (g >> 4), (b << 2) | (b >> 4)))
    return w, h, pix, pal, mirror_rect


def load_fmm_mask(fmm_path, w=W_ORIG, h=H_ORIG):
    with open(fmm_path, "rb") as f:
        fmm = f.read()
    l0_off = struct.unpack_from("<I", fmm, 8)[0]
    bamf = fmm[l0_off:]
    banks = struct.unpack_from("<H", bamf, 8)[0]
    p = 0x14
    mask = bytearray(w * h)
    for b in range(banks):
        nn = struct.unpack_from("<H", bamf, p)[0]
        p += 2
        for _ in range(nn):
            _so, d16, ln = struct.unpack_from("<IHH", bamf, p)
            p += 8
            d = (b << 16) | d16
            for k in range(ln):
                if d + k < w * h:
                    mask[d + k] = 1
    return mask


def compute_auto_mirror_ext_w(mirror_rect, mask, w=W_ORIG):
    x0, y0, x1, _y1 = mirror_rect
    if x1 < 638:
        return 0
    stalk_xs = [x for x in range(x0, min(x1 + 1, w)) if not mask[(y0 - 6) * w + x]]
    if not stalk_xs:
        return 0
    stalk_mid = (min(stalk_xs) + max(stalk_xs)) // 2
    ideal_x1 = stalk_mid + (stalk_mid - x0)
    return max(0, ideal_x1 - 639)


def render_ref_image(w, h, pix, pal, mask):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        for x in range(w):
            idx = y * w + x
            if y < HUD_TOP_Y:
                px[x, y] = (0, 0, 0)
            elif mask[idx]:
                px[x, y] = CHROMA_CYAN
            else:
                px[x, y] = pal[pix[idx]]
    return img


def cmd_prepare(args):
    os.makedirs(args.out_dir, exist_ok=True)
    w, h, pix, pal, mirror_rect = load_dash_and_palette(args.fsh)
    mask = load_fmm_mask(args.fmm, w, h)
    ref = render_ref_image(w, h, pix, pal, mask)
    prefix = args.car if args.car else "dash"
    ref_path = os.path.join(args.out_dir, f"{prefix}_ref_640x480.png")
    ref.save(ref_path)

    tw = 854
    pad_l = (tw - w) // 2  # 107
    tmpl = Image.new("RGB", (tw, h), (128, 128, 128))
    tpx = tmpl.load()
    for y in range(HUD_TOP_Y):
        for x in range(tw):
            tpx[x, y] = (0, 0, 0)
    tmpl.paste(ref, (pad_l, 0))
    tmpl_path = os.path.join(args.out_dir, f"{prefix}_template_854x480.png")
    tmpl.save(tmpl_path)

    auto_ext = compute_auto_mirror_ext_w(mirror_rect, mask, w)
    print(f"Saved {ref_path}")
    print(f"Saved {tmpl_path}")
    print(f"{prefix}: mirror_rect={mirror_rect}, auto_mirror_ext_w={auto_ext}")


def is_cyan_pixel(r, g, b):
    if b > 140 and g > 100 and r < 110 and (b - r) > 80 and (g - r) > 50:
        return True
    if b > 180 and g > 150 and r < 140 and (b - r) > 65:
        return True
    return False


def is_cyan_fringe(r, g, b):
    return b > r + 35 and g > r + 20 and b > 70


def nearest_pal_index(r, g, b, pal_entries):
    best_idx = 0
    best_d = 10**18
    for idx, (pr, pg, pb) in pal_entries:
        dr = r - pr
        dg = g - pg
        db = b - pb
        rm = (r + pr) * 0.5
        d = (2.0 + rm / 256.0) * dr * dr + 4.0 * dg * dg + (2.0 + (255.0 - rm) / 256.0) * db * db
        if d < best_d:
            best_d = d
            best_idx = idx
    return best_idx


def segment_and_quantize_wing(img_rgb, x0, x1, pal_entries, black_idx, orig_pix=None, orig_pal=None, side=None):
    w_wing = x1 - x0
    h = H_ORIG
    px = img_rgb.load()
    is_win = bytearray(w_wing * h)

    for y in range(HUD_TOP_Y, h):
        for lx in range(w_wing):
            r, g, b = px[x0 + lx, y]
            if is_cyan_pixel(r, g, b):
                is_win[y * w_wing + lx] = 1

    for _ in range(2):
        to_add = []
        for y in range(HUD_TOP_Y, h):
            for lx in range(w_wing):
                idx = y * w_wing + lx
                if is_win[idx]:
                    continue
                adj = (
                    (lx > 0 and is_win[idx - 1])
                    or (lx + 1 < w_wing and is_win[idx + 1])
                    or (y > HUD_TOP_Y and is_win[idx - w_wing])
                    or (y + 1 < h and is_win[idx + w_wing])
                )
                if adj:
                    r, g, b = px[x0 + lx, y]
                    if is_cyan_fringe(r, g, b):
                        to_add.append(idx)
        for idx in to_add:
            is_win[idx] = 1

    # Remove tiny isolated non-window specks (< 6 px)
    visited = bytearray(w_wing * h)
    for y in range(HUD_TOP_Y, h):
        for lx in range(w_wing):
            idx = y * w_wing + lx
            if is_win[idx] or visited[idx]:
                continue
            q = deque([(lx, y)])
            visited[idx] = 1
            comp = [(lx, y)]
            touches_border = False
            while q:
                cx, cy = q.popleft()
                if cx == 0 or cx == w_wing - 1 or cy == HUD_TOP_Y or cy == h - 1:
                    touches_border = True
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    nx, ny = cx + dx, cy + dy
                    if 0 <= nx < w_wing and HUD_TOP_Y <= ny < h:
                        nidx = ny * w_wing + nx
                        if not is_win[nidx] and not visited[nidx]:
                            visited[nidx] = 1
                            q.append((nx, ny))
                            comp.append((nx, ny))
            if not touches_border and len(comp) < 6:
                for cx, cy in comp:
                    is_win[cy * w_wing + cx] = 1

    out = bytearray(w_wing * h)
    for y in range(h):
        for lx in range(w_wing):
            idx = y * w_wing + lx
            if y < HUD_TOP_Y:
                out[idx] = black_idx
            elif is_win[idx]:
                out[idx] = 255
            else:
                r, g, b = px[x0 + lx, y]
                adj_win = (
                    (lx > 0 and is_win[idx - 1])
                    or (lx + 1 < w_wing and is_win[idx + 1])
                    or (y > HUD_TOP_Y and is_win[idx - w_wing])
                    or (y + 1 < h and is_win[idx + w_wing])
                )
                if adj_win and b > r + 15 and g > r + 10:
                    lum = min(int(0.299 * r + 0.587 * g + 0.114 * b), 90)
                    r = g = b = lum
                out[idx] = nearest_pal_index(r, g, b, pal_entries)
    return out


def stamp_mirror_extension(right_buf, pad_r, mirror_rect, ext_w, orig_pix, orig_mask):
    """Clear AI-drawn mirror overhang and copy the exact original 3px bezel and rounded corner."""
    if ext_w <= 0:
        return
    mx0, y0, _mx1, y1 = mirror_rect
    # Clear entire right-wing overhang band to transparent 3D window (255)
    for y in range(max(HUD_TOP_Y, y0 - 8), min(H_ORIG, y1 + 9)):
        for x in range(0, pad_r):
            right_buf[y * pad_r + x] = 255

    bezel = 3
    cap_in = 4  # columns from inside the left edge (mx0 .. mx0+3) to preserve corner bevel
    straight_end = max(0, ext_w - cap_in)
    ref_x = 635  # straight horizontal bezel sample column

    # Straight horizontal extension: exact original 3px top/bottom bezel indices
    for x in range(0, min(pad_r, straight_end)):
        for y in range(max(HUD_TOP_Y, y0 - bezel), min(H_ORIG, y1 + bezel + 1)):
            if y0 <= y <= y1:
                right_buf[y * pad_r + x] = 254
            else:
                orig_idx = orig_pix[y * W_ORIG + ref_x]
                if not orig_mask[y * W_ORIG + ref_x] and orig_idx < 254:
                    right_buf[y * pad_r + x] = orig_idx

    # Rounded right end-cap: horizontally mirror original left side (mx0-3 .. mx0+3)
    cap_w = cap_in + bezel
    for dx in range(cap_w):
        wx = straight_end + dx
        if wx < 0 or wx >= pad_r:
            continue
        ox = mx0 + (cap_in - 1) - dx
        if ox < 0 or ox >= W_ORIG:
            continue
        for y in range(max(HUD_TOP_Y, y0 - bezel), min(H_ORIG, y1 + bezel + 1)):
            oidx = y * W_ORIG + ox
            if orig_mask[oidx]:
                right_buf[y * pad_r + wx] = 255
            elif ox >= mx0 and y0 <= y <= y1 and orig_pix[oidx] == orig_pix[((y0 + y1) // 2) * W_ORIG + (mx0 + 6)]:
                right_buf[y * pad_r + wx] = 254
            else:
                p = orig_pix[oidx]
                if p < 254:
                    right_buf[y * pad_r + wx] = p
                elif ox >= mx0 and y0 <= y <= y1:
                    right_buf[y * pad_r + wx] = 254
                else:
                    right_buf[y * pad_r + wx] = 255


def write_wdsh(path, pad_l, pad_r, left_buf, right_buf, orig_max_win_y, mirror_ext_w):
    w = pad_l + W_ORIG + pad_r
    h = H_ORIG
    max_win_y = orig_max_win_y
    for y in range(h):
        row_l = left_buf[y * pad_l : (y + 1) * pad_l]
        row_r = right_buf[y * pad_r : (y + 1) * pad_r]
        if 255 in row_l or 255 in row_r:
            if y + 1 > max_win_y:
                max_win_y = y + 1
    header = struct.pack("<4sHHHHHH", b"WDSH", w, h, pad_l, pad_r, max_win_y, mirror_ext_w)
    with open(path, "wb") as f:
        f.write(header)
        f.write(left_buf)
        f.write(right_buf)
    print(
        f"Wrote {path}: {w}x{h}, pad_l={pad_l}, pad_r={pad_r}, "
        f"max_win_y={max_win_y}, mirror_ext_w={mirror_ext_w}, bytes={16 + len(left_buf) + len(right_buf)}"
    )


def save_preview(path, orig_pix, orig_mask, pal, pad_l, pad_r, left_buf, right_buf):
    w = pad_l + W_ORIG + pad_r
    h = H_ORIG
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        for x in range(pad_l):
            v = left_buf[y * pad_l + x]
            px[x, y] = CHROMA_CYAN if v == 255 else (MIRROR_PREVIEW_MAGENTA if v == 254 else pal[v])
        for x in range(W_ORIG):
            idx = y * W_ORIG + x
            if y < HUD_TOP_Y:
                px[pad_l + x, y] = (0, 0, 0)
            elif orig_mask[idx]:
                px[pad_l + x, y] = CHROMA_CYAN
            else:
                px[pad_l + x, y] = pal[orig_pix[idx]]
        for x in range(pad_r):
            v = right_buf[y * pad_r + x]
            px[pad_l + W_ORIG + x, y] = CHROMA_CYAN if v == 255 else (MIRROR_PREVIEW_MAGENTA if v == 254 else pal[v])
    img.save(path)


def cmd_pack(args):
    os.makedirs(args.out_dir, exist_ok=True)
    if args.preview_dir:
        os.makedirs(args.preview_dir, exist_ok=True)

    w, h, orig_pix, pal, mirror_rect = load_dash_and_palette(args.fsh)
    orig_mask = load_fmm_mask(args.fmm, w, h)

    # Use 0..47 plus any indices >= 48 (excluding 254, 255) actually used in this car's dash shape
    used_hi = sorted({v for v in orig_pix if 48 <= v < 254})
    pal_ids = list(range(48)) + used_hi
    pal_entries = [(i, pal[i]) for i in pal_ids]
    black_idx = nearest_pal_index(0, 0, 0, pal_entries)

    if args.mirror_ext_w is not None:
        ext_w = max(0, args.mirror_ext_w)
    else:
        ext_w = compute_auto_mirror_ext_w(mirror_rect, orig_mask, w)

    gen = Image.open(args.in_image).convert("RGB")
    if gen.size != (854, 480):
        gen = gen.resize((854, 480), Image.Resampling.LANCZOS)

    pad_l = 107
    pad_r = 107
    left_orig_pix = None if args.no_left_seam_blend else orig_pix
    left_16x9 = segment_and_quantize_wing(gen, 0, pad_l, pal_entries, black_idx, left_orig_pix, pal, "left")
    right_16x9 = segment_and_quantize_wing(gen, pad_l + W_ORIG, 854, pal_entries, black_idx, orig_pix, pal, "right")

    if ext_w > 0:
        stamp_mirror_extension(right_16x9, pad_r, mirror_rect, ext_w, orig_pix, orig_mask)

    orig_max_win_y = 0
    for y in range(h):
        if any(orig_mask[y * w : (y + 1) * w]):
            orig_max_win_y = y + 1

    write_wdsh(
        os.path.join(args.out_dir, f"{args.car}_16x9.wdsh"),
        pad_l, pad_r, left_16x9, right_16x9, orig_max_win_y, ext_w,
    )

    pad_10 = 64
    crop_l = pad_l - pad_10
    left_16x10 = bytearray(pad_10 * h)
    right_16x10 = bytearray(pad_10 * h)
    for y in range(h):
        left_16x10[y * pad_10 : (y + 1) * pad_10] = left_16x9[y * pad_l + crop_l : y * pad_l + pad_l]
        right_16x10[y * pad_10 : (y + 1) * pad_10] = right_16x9[y * pad_r : y * pad_r + pad_10]

    ext_w_10 = min(ext_w, pad_10 - 3) if ext_w > 0 else 0
    write_wdsh(
        os.path.join(args.out_dir, f"{args.car}_16x10.wdsh"),
        pad_10, pad_10, left_16x10, right_16x10, orig_max_win_y, ext_w_10,
    )

    if args.preview_dir:
        save_preview(
            os.path.join(args.preview_dir, f"{args.car}_preview_16x9.png"),
            orig_pix, orig_mask, pal, pad_l, pad_r, left_16x9, right_16x9,
        )
        save_preview(
            os.path.join(args.preview_dir, f"{args.car}_preview_16x10.png"),
            orig_pix, orig_mask, pal, pad_10, pad_10, left_16x10, right_16x10,
        )


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_prep = sub.add_parser("prepare")
    p_prep.add_argument("--fsh", required=True)
    p_prep.add_argument("--fmm", required=True)
    p_prep.add_argument("--out-dir", required=True)
    p_prep.add_argument("--car", default="")
    p_prep.set_defaults(func=cmd_prepare)

    p_pack = sub.add_parser("pack")
    p_pack.add_argument("--fsh", required=True)
    p_pack.add_argument("--fmm", required=True)
    p_pack.add_argument("--in-image", required=True)
    p_pack.add_argument("--out-dir", required=True)
    p_pack.add_argument("--car", required=True)
    p_pack.add_argument("--preview-dir", default="")
    p_pack.add_argument("--mirror-ext-w", type=int, default=None)
    p_pack.add_argument("--no-left-seam-blend", action="store_true")
    p_pack.set_defaults(func=cmd_pack)

    args = ap.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
