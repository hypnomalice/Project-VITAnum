#!/usr/bin/env python3
"""
Compile & archive complete Nintendo DS Pokémon Platinum assets for Pokémon Reborn Gym Leaders:
  1. Victoria Marlow (Reserve Fighting-type Gym Leader, Apophyll Academy) -> assets/custom/victoria/
  2. Serra Voclain   (Ice-type Gym Leader, Voclain Estate)                -> assets/custom/serra/

Each character receives:
  - <name>_overworld_sheet_32x32.png  (96x128 4x3 indexed 16-color Platinum overworld sheet)
  - <name>_overworld_walk.gif         (4x magnified animated walk cycle preview)
  - <name>_trainer_80x80.png          (exact 1x native 80x80 indexed 16-color Platinum battle sprite)
  - <name>_anim_strip_400x80.png      (5-frame lowkey Platinum entrance animation strip)
  - <name>_entrance_anim.gif          (3x magnified animated battle entrance preview)
  - <name>_vs_mugshot_96x64.png       (exact 1x native 96x64 indexed 16-color VS mugshot)
  - <name>_vs_banner_192x64.png       (Platinum VS speedline banner + mugshot preview)
  - encounter_spec.json               (Post-Elite 4 Lv. 70-76 Gen 4-legal team, movesets & dialogue)
  - bin/
      <name>_mmodel.nsbtx             (6,760B 12-frame 32x32 4bpp NSBTX cloned from Cynthia mmodel[117])
      <name>_trfgra_tiles.ncgr        (16,048B 5-frame 80x80 OAM trainer battle sprite)
      <name>_trfgra_pal.nclr          (trainer battle 16-color RGB555 palette)
      <name>_trfgra_scan.ncgr         (6,448B 160x80 scan fallback)
      <name>_mugshot_tiles.ncgr       (3,120B 96x64 VS mugshot tiles)
      <name>_mugshot_pal.nclr         (VS mugshot 16-color RGB555 palette)
      <name>_banner_pal.nclr          (12-slot cycling VS speedline banner palette)

Also renders a side-by-side verification showcase comparing both characters against official
Pokémon Platinum Cynthia (`mmodel[117]`). Zero patching of platinum.nds or vanilla assets.
"""
import json
import os
import struct
import sys
import numpy as np
from PIL import Image, ImageDraw

ROOT       = r"K:\Platinum Vita"
ASSETS_ROM = os.path.join(ROOT, "local-data", "platinum", "assets")
BRAIN      = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
UPLOADS    = os.path.join(BRAIN, ".user_uploaded")
SCRATCH    = os.path.join(BRAIN, "scratch")

VICTORIA_BATTLE_SRC  = os.path.join(UPLOADS, "media_1797444889202_dc10ed75.png")
VICTORIA_MUGSHOT_SRC = os.path.join(UPLOADS, "media_1797444893480_eab490f0.png")
VICTORIA_OW_RAW      = os.path.join(BRAIN,   "victoria_platinum_overworld_raw_1797445387004.jpg")

SERRA_BATTLE_SRC     = os.path.join(UPLOADS, "media_1797444900751_99cdad8c.png")
SERRA_MUGSHOT_SRC    = os.path.join(UPLOADS, "media_1797444904854_0b3fa4a7.png")
SERRA_OW_RAW         = os.path.join(BRAIN,   "serra_platinum_overworld_raw_1797445394745.jpg")


def snap_rgb555(rgb):
    return tuple((int(c) & 0xF8) | (int(c) >> 5) for c in rgb)


def rgb_to_rgb555(r, g, b):
    return ((int(r) >> 3) & 31) | (((int(g) >> 3) & 31) << 5) | (((int(b) >> 3) & 31) << 10)


def pack_pal16(cols):
    return b"".join(struct.pack("<H", rgb_to_rgb555(*c)) for c in cols[:16])


def read_narc(path):
    with open(path, "rb") as f:
        data = f.read()
    pos = 16
    fatb = []
    fimg_off = 0
    while pos < len(data):
        tag = data[pos : pos + 4]
        sz = struct.unpack_from("<I", data, pos + 4)[0]
        if tag == b"BTAF":
            cnt = struct.unpack_from("<I", data, pos + 8)[0]
            for i in range(cnt):
                fatb.append(struct.unpack_from("<II", data, pos + 12 + i * 8))
        elif tag == b"GMIF":
            fimg_off = pos + 8
        pos += sz
    return [data[fimg_off + s : fimg_off + e] for s, e in fatb]


def encode_block_4bpp_tiles(arr, bx, by, bw, bh):
    out = bytearray()
    for ty in range(bh // 8):
        for tx in range(bw // 8):
            for py in range(8):
                y = by + ty * 8 + py
                for px in range(0, 8, 2):
                    x = bx + tx * 8 + px
                    p0 = int(arr[y, x]) & 0xF
                    p1 = int(arr[y, x + 1]) & 0xF
                    out.append(p0 | (p1 << 4))
    return bytes(out)


def save_indexed_p(arr: np.ndarray, pal: list, out_path: str):
    im = Image.fromarray(arr.astype(np.uint8), mode="P")
    fp = []
    for c in pal:
        fp.extend(c)
    fp.extend([0] * (768 - len(fp)))
    im.putpalette(fp)
    im.info["transparency"] = 0
    im.save(out_path, transparency=0)


def indexed_to_rgba(arr: np.ndarray, pal: list) -> Image.Image:
    h, w = arr.shape
    out = np.zeros((h, w, 4), dtype=np.uint8)
    lut = np.array([(c[0], c[1], c[2], 0 if i == 0 else 255) for i, c in enumerate(pal[:16])], dtype=np.uint8)
    out = lut[arr]
    return Image.fromarray(out, "RGBA")


def remove_magenta_bg_safe(rgba: np.ndarray) -> np.ndarray:
    """Remove pure #FF00FF magenta background while strictly preserving pastel lilac-pink hair (G >= 115)."""
    r = rgba[:, :, 0].astype(np.int32)
    g = rgba[:, :, 1].astype(np.int32)
    b = rgba[:, :, 2].astype(np.int32)
    is_mag = (r > 170) & (b > 170) & (g < 85) & ((r + b - 2 * g) > 220)
    out = rgba.copy()
    out[is_mag, 3] = 0
    # 1-pixel fringe cleanup (strict g < 75 so pastel pink hair is NEVER touched!)
    bg = out[:, :, 3] == 0
    adj = np.zeros_like(bg)
    adj[1:, :] |= bg[:-1, :]
    adj[:-1, :] |= bg[1:, :]
    adj[:, 1:] |= bg[:, :-1]
    adj[:, :-1] |= bg[:, 1:]
    fringe = adj & (~bg) & (r > 155) & (b > 155) & (g < 75) & ((r + b - 2 * g) > 190)
    out[fringe, 3] = 0
    return out


def split_4x3_cells(src_path: str):
    im = Image.open(src_path).convert("RGBA")
    arr = remove_magenta_bg_safe(np.array(im))
    fg = arr[:, :, 3] > 0

    def find_bands(proj, count):
        nz = np.where(proj > max(3, proj.max() * 0.02))[0]
        gaps = np.where(np.diff(nz) > 8)[0]
        starts = np.r_[nz[0], nz[gaps + 1]]
        ends = np.r_[nz[gaps], nz[-1]]
        bands = sorted(zip(starts, ends), key=lambda p: p[0])
        if len(bands) > count:
            bands = sorted(bands, key=lambda p: -(p[1] - p[0]))[:count]
            bands.sort(key=lambda p: p[0])
        assert len(bands) == count, f"Expected {count} bands, got {len(bands)}: {bands}"
        return bands

    row_bands = find_bands(fg.sum(axis=1), 4)
    col_bands = find_bands(fg.sum(axis=0), 3)

    cells = []
    for r0, r1 in row_bands:
        row_cells = []
        for c0, c1 in col_bands:
            sub = arr[r0 : r1 + 1, c0 : c1 + 1]
            ys, xs = np.where(sub[:, :, 3] > 0)
            row_cells.append(sub[ys.min() : ys.max() + 1, xs.min() : xs.max() + 1])
        cells.append(row_cells)
    return cells


def premul_resize_box(sub_rgba: np.ndarray, out_w: int, out_h: int) -> np.ndarray:
    a = sub_rgba[:, :, 3] > 128
    rgb = sub_rgba[:, :, :3].copy()
    filled = a.copy()
    for _ in range(4):
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            sf = np.roll(filled, (dy, dx), axis=(0, 1))
            sc = np.roll(rgb, (dy, dx), axis=(0, 1))
            tk = (~filled) & sf
            rgb[tk] = sc[tk]
            filled |= tk
    im_c = Image.fromarray(rgb, "RGB").resize((out_w, out_h), Image.Resampling.BOX)
    im_a = Image.fromarray((a.astype(np.uint8) * 255), "L").resize((out_w, out_h), Image.Resampling.BOX)
    out = np.zeros((out_h, out_w, 4), dtype=np.uint8)
    out[:, :, :3] = np.array(im_c)
    out[:, :, 3] = np.where(np.array(im_a) >= 120, 255, 0)
    return out


def quantize_to_pal(rgba: np.ndarray, pal: list) -> np.ndarray:
    h, w, _ = rgba.shape
    fg = rgba[:, :, 3] >= 128
    pal_arr = np.array(pal[1:], dtype=np.float32)
    weights = np.array([2.2, 4.0, 2.8], dtype=np.float32)
    idx = np.zeros((h, w), dtype=np.uint8)
    if np.any(fg):
        pts = rgba[fg, :3].astype(np.float32)
        d = np.sum(((pts[:, None, :] - pal_arr[None, :, :]) ** 2) * weights[None, None, :], axis=2)
        idx[fg] = (np.argmin(d, axis=1) + 1).astype(np.uint8)
    return idx


def quantize_rgba_exact_15(rgba: np.ndarray, must_keep=()):
    """Quantize clean 1x pixel-art RGBA image to 15 RGB555 colors + index 0 transparent,
    guaranteeing any critical accent colors (e.g. Poké Ball red, blue eyes) are preserved."""
    fg = rgba[:, :, 3] >= 128
    pts = rgba[fg, :3]
    # Build tiny strip of opaque pixels for PIL median-cut quantization
    n_want = 15 - len(must_keep)
    tmp = Image.fromarray(pts.reshape(1, -1, 3), "RGB")
    q = tmp.quantize(colors=n_want, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    raw_pal = q.getpalette()[: n_want * 3]
    cols = [snap_rgb555((raw_pal[i * 3], raw_pal[i * 3 + 1], raw_pal[i * 3 + 2])) for i in range(n_want)]
    for mc in must_keep:
        c555 = snap_rgb555(mc)
        if c555 not in cols:
            cols.append(c555)
    # Deduplicate and pad to 15 colors
    uniq = []
    for c in cols:
        if c not in uniq:
            uniq.append(c)
    while len(uniq) < 15:
        uniq.append((16, 16, 24))
    pal = [(255, 0, 255)] + uniq[:15]
    idx = quantize_to_pal(rgba, pal)
    return idx, pal


# Handcrafted 16-color RGB555 Platinum overworld palettes
VICTORIA_OW_PAL16 = [snap_rgb555(c) for c in [
    (255, 0, 255),    # 0: transparent
    (16, 16, 24),     # 1: crisp black ink outline
    (36, 38, 52),     # 2: deep charcoal-navy hair shadow / sash
    (58, 62, 78),     # 3: dark slate-navy hair midtone
    (88, 94, 114),    # 4: cool slate hair highlight
    (124, 132, 148),  # 5: bright slate-grey hair sheen
    (224, 232, 232),  # 6: pale silver-grey martial tunic highlight
    (184, 196, 198),  # 7: silver-grey tunic midtone
    (136, 148, 152),  # 8: silver-grey tunic shadow
    (255, 224, 196),  # 9: fair skin highlight
    (238, 188, 154),  # 10: warm skin midtone
    (194, 138, 108),  # 11: skin shadow
    (248, 248, 252),  # 12: pure white eye sclera / yin-yang white
    (68, 72, 86),     # 13: dark charcoal trouser midtone
    (102, 106, 120),  # 14: trouser highlight
    (46, 48, 62),     # 15: dark shoe / robe shadow
]]

SERRA_OW_PAL16 = [snap_rgb555(c) for c in [
    (255, 0, 255),    # 0: transparent
    (16, 16, 28),     # 1: crisp dark indigo-black outline
    (244, 212, 248),  # 2: pastel orchid-pink hair highlight
    (216, 164, 228),  # 3: pastel lilac-pink hair midtone
    (168, 112, 184),  # 4: orchid-pink hair shadow
    (208, 246, 248),  # 5: ice-cyan hair highlight
    (148, 224, 232),  # 6: pastel ice-cyan hair midtone
    (88, 172, 186),   # 7: ice-cyan hair shadow
    (40, 176, 198),   # 8: vibrant teal vest & cyan boot highlight
    (24, 124, 152),   # 9: deep teal vest shadow
    (176, 86, 184),   # 10: magenta-purple waist sash & choker
    (112, 52, 124),   # 11: purple sash shadow
    (255, 224, 200),  # 12: fair skin highlight
    (234, 186, 158),  # 13: fair skin midtone
    (184, 134, 112),  # 14: skin shadow
    (52, 48, 72),     # 15: dark charcoal-indigo leggings
]]


def build_overworld_sheet(src_path: str, pal: list, target_h: int = 24):
    cells = split_4x3_cells(src_path)
    idle_h = cells[0][1].shape[0]
    scale = target_h / float(idle_h)
    bottom_y_by_col = [29, 29, 29]

    sheet = np.zeros((128, 96), dtype=np.uint8)
    for r in range(4):
        for c in range(3):
            crop = cells[r][c]
            ch, cw = crop.shape[:2]
            nw = max(10, min(30, int(round(cw * scale))))
            nh = max(12, min(30, int(round(ch * scale))))
            resized = premul_resize_box(crop, nw, nh)
            q = quantize_to_pal(resized, pal)
            x0 = (32 - nw) // 2
            y0 = max(1, bottom_y_by_col[c] - nh + 1)
            if y0 + nh > 31:
                y0 = 31 - nh
            sheet[r * 32 + y0 : r * 32 + y0 + nh, c * 32 + x0 : c * 32 + x0 + nw] = q
    return sheet


def compile_mmodel_nsbtx(sheet_arr: np.ndarray, pal: list, mmodel_base: bytes) -> bytes:
    base = bytearray(mmodel_base)
    assert len(base) == 6760
    frame_map = [
        (1, 1),  # 0: North idle
        (1, 2),  # 1: West idle
        (0, 2),  # 2: West walk1
        (2, 2),  # 3: West walk2
        (1, 3),  # 4: East idle
        (0, 3),  # 5: East walk1
        (2, 3),  # 6: East walk2
        (0, 1),  # 7: North walk1
        (2, 1),  # 8: North walk2
        (1, 0),  # 9: South idle
        (0, 0),  # 10: South walk1
        (2, 0),  # 11: South walk2
    ]
    tex_base = 20 + 564
    pal_base = 20 + 6708
    for fi, (col, row) in enumerate(frame_map):
        sub = sheet_arr[row * 32 : (row + 1) * 32, col * 32 : (col + 1) * 32]
        frame_bytes = bytearray(512)
        for y in range(32):
            for x in range(0, 32, 2):
                frame_bytes[y * 16 + (x >> 1)] = (int(sub[y, x]) & 0xF) | ((int(sub[y, x + 1]) & 0xF) << 4)
        base[tex_base + fi * 512 : tex_base + (fi + 1) * 512] = frame_bytes
    base[pal_base : pal_base + 32] = pack_pal16(pal)
    return bytes(base)


def build_lowkey_5frame_strip(base_80: np.ndarray, pal: list, mode: str) -> np.ndarray:
    """Craft a subtle, tasteful 5-frame Platinum entrance animation strip (400x80) directly from
    the exact uploaded 80x80 Reborn sprite — zero chibifying or off-model distortion!"""
    frames = [base_80.copy() for _ in range(5)]

    # Find skin-midtone / dark-eye palette indices for delicate blink frame
    pal_np = np.array(pal[1:], dtype=np.float32)
    def nearest_idx(rgb):
        d = np.sum((pal_np - np.array(rgb, dtype=np.float32)) ** 2, axis=1)
        return int(np.argmin(d)) + 1

    if mode == "victoria":
        # Victoria (bbox x=21..54, y=4..77): calm martial-arts ready lift + subtle sash breeze + blink
        skin_idx = nearest_idx((232, 184, 148))
        lid_idx  = nearest_idx((96, 68, 56))
        # Frame 1: subtle 1px ready poise on upper body (y=4..42) + sash tail flutter (x=18..32, y=30..42)
        f1 = base_80.copy()
        f1[3:39, 20:56] = base_80[4:40, 20:56]
        f1[39, 20:56] = base_80[39, 20:56]
        # Slight Poké Ball hand raise (+1px up on right hand x=45..55, y=18..31)
        f1[17:30, 45:55] = base_80[18:31, 45:55]
        frames[1] = f1

        # Frame 2: poised eye blink + sash breeze shift 1px left
        f2 = f1.copy()
        # Eyes sit around y=14..18, x=35..44 on 80x80 Victoria
        for y in range(13, 19):
            for x in range(35, 45):
                ci = int(f2[y, x])
                if ci > 0:
                    r, g, b = pal[ci]
                    if (r < 95 and g < 105 and b < 130) or (r > 215 and g > 215 and b > 220):
                        # Only replace interior eye pixels bordered by skin
                        nbr_skin = any(
                            pal[int(f2[ny, nx])][0] > 180 and pal[int(f2[ny, nx])][1] > 130
                            for ny in range(max(0, y - 1), min(80, y + 2))
                            for nx in range(max(0, x - 1), min(80, x + 2))
                            if f2[ny, nx] > 0
                        )
                        if nbr_skin:
                            f2[y, x] = lid_idx if y == 16 else skin_idx
        frames[2] = f2

        # Frame 3: eyes open + determined Poké Ball ready lift
        f3 = base_80.copy()
        f3[17:30, 45:55] = base_80[18:31, 45:55]
        frames[3] = f3
        # Frame 4: returns cleanly to steady stance
        frames[4] = base_80.copy()

    elif mode == "serra":
        # Serra (reclining model pose, bbox x=1..77, y=32..78): serene poise lift + graceful blink + icy shimmer
        skin_idx = nearest_idx((232, 188, 166))
        lid_idx  = nearest_idx((112, 82, 98))
        # Frame 1: subtle graceful breath/posture lift on head & hair (y=32..55, x=10..35)
        f1 = base_80.copy()
        f1[31:54, 10:36] = base_80[32:55, 10:36]
        frames[1] = f1

        # Frame 2: serene slow eye blink (eyes around y=40..45, x=18..28)
        f2 = f1.copy()
        for y in range(39, 46):
            for x in range(18, 29):
                ci = int(f2[y, x])
                if ci > 0:
                    r, g, b = pal[ci]
                    # Serra's deep sapphire-blue eye pixels
                    if b > r + 25 and b > 90 and r < 110:
                        f2[y, x] = lid_idx if y == 42 else skin_idx
        frames[2] = f2

        # Frame 3: serene gaze returns, slight soft hair sway
        f3 = base_80.copy()
        f3[48:64, 11:18] = base_80[48:64, 12:19]
        frames[3] = f3
        # Frame 4: returns cleanly to graceful reclining idle
        frames[4] = base_80.copy()

    strip = np.zeros((80, 400), dtype=np.uint8)
    for i, fr in enumerate(frames):
        strip[:, i * 80 : (i + 1) * 80] = fr
    return strip


def build_vs_mugshot_96x64(src_256x128_path: str, must_keep=()):
    """Downscale exact 2x 256x128 Reborn mugshot -> 128x64 nearest-neighbor, center-crop to 96x64."""
    im = Image.open(src_256x128_path).convert("RGBA")
    im1x = im.resize((128, 64), Image.Resampling.NEAREST)
    arr = np.array(im1x)
    ys, xs = np.where(arr[:, :, 3] > 128)
    cx = (int(xs.min()) + int(xs.max())) // 2
    x0 = max(0, min(128 - 96, cx - 48))
    crop = arr[:, x0 : x0 + 96]
    idx, pal = quantize_rgba_exact_15(crop, must_keep=must_keep)
    return idx, pal


def make_vs_banner_preview(mug_arr, mug_pal, cycle_12, accent_hi, accent_dark, out_path):
    """Render a 192x64 Platinum VS speedline banner preview with the 96x64 mugshot composited."""
    ban = np.zeros((64, 192, 3), dtype=np.uint8)
    for y in range(64):
        # Diagonal Platinum VS speedlines
        for x in range(192):
            band = ((x + y * 2) // 6) % 12
            if y < 3 or y >= 61:
                ban[y, x] = accent_dark
            elif y == 3 or y == 60:
                ban[y, x] = accent_hi
            else:
                ban[y, x] = cycle_12[band]
    im = Image.fromarray(ban, "RGB").convert("RGBA")
    mug_rgba = indexed_to_rgba(mug_arr, mug_pal)
    im.alpha_composite(mug_rgba, (48, 0))
    im.convert("RGB").save(out_path)


def compile_character(cfg, trfgra, enc, mmodel_base):
    name = cfg["slug"]
    out_dir = os.path.join(ROOT, "assets", "custom", name)
    bin_dir = os.path.join(out_dir, "bin")
    os.makedirs(bin_dir, exist_ok=True)

    # 1. Overworld 96x128 indexed PNG + mmodel.nsbtx + animated walk GIF
    ow_arr = build_overworld_sheet(cfg["ow_raw"], cfg["ow_pal"], target_h=24)
    ow_png = os.path.join(out_dir, f"{name}_overworld_sheet_32x32.png")
    save_indexed_p(ow_arr, cfg["ow_pal"], ow_png)
    nsbtx = compile_mmodel_nsbtx(ow_arr, cfg["ow_pal"], mmodel_base)
    with open(os.path.join(bin_dir, f"{name}_mmodel.nsbtx"), "wb") as f:
        f.write(nsbtx)

    # Animated walk GIF (4x zoom, cycling Down -> Left -> Up -> Right!)
    walk_frames = []
    for row in (0, 2, 1, 3):
        for col in (1, 0, 1, 2):
            sub = ow_arr[row * 32 : (row + 1) * 32, col * 32 : (col + 1) * 32]
            fr = indexed_to_rgba(sub, cfg["ow_pal"])
            bg = Image.new("RGBA", (32, 32), (104, 184, 128, 255))
            bg.alpha_composite(fr)
            walk_frames.append(bg.convert("RGB").resize((128, 128), Image.Resampling.NEAREST))
    walk_frames[0].save(
        os.path.join(out_dir, f"{name}_overworld_walk.gif"),
        save_all=True, append_images=walk_frames[1:], duration=170, loop=0,
    )

    # 2. Exact 1x 80x80 Battle Sprite + 400x80 5-Frame Entrance Strip + DS trfgra binaries
    im_b = Image.open(cfg["battle_src"]).convert("RGBA").resize((80, 80), Image.Resampling.NEAREST)
    b_arr, b_pal = quantize_rgba_exact_15(np.array(im_b), must_keep=cfg["battle_keep"])
    save_indexed_p(b_arr, b_pal, os.path.join(out_dir, f"{name}_trainer_80x80.png"))

    strip_arr = build_lowkey_5frame_strip(b_arr, b_pal, cfg["slug"])
    save_indexed_p(strip_arr, b_pal, os.path.join(out_dir, f"{name}_anim_strip_400x80.png"))

    # Animated entrance GIF (3x zoom)
    anim_frames = []
    for fi in range(5):
        fr = indexed_to_rgba(strip_arr[:, fi * 80 : (fi + 1) * 80], b_pal)
        bg = Image.new("RGBA", (80, 80), (232, 238, 246, 255))
        bg.alpha_composite(fr)
        anim_frames.append(bg.convert("RGB").resize((240, 240), Image.Resampling.NEAREST))
    anim_frames[0].save(
        os.path.join(out_dir, f"{name}_entrance_anim.gif"),
        save_all=True, append_images=anim_frames[1:], duration=[320, 220, 180, 260, 420], loop=0,
    )

    oam_blocks = [
        (0, 0, 64, 64), (64, 0, 16, 32), (64, 32, 16, 32),
        (0, 64, 32, 16), (32, 64, 32, 16), (64, 64, 16, 16),
    ]
    tiles_ncgr = bytearray(trfgra[345])
    payload = bytearray()
    for fi in range(5):
        fr = strip_arr[:, fi * 80 : (fi + 1) * 80]
        for bx, by, bw, bh in oam_blocks:
            payload.extend(encode_block_4bpp_tiles(fr, bx, by, bw, bh))
    assert len(payload) == 16000
    tiles_ncgr[48:] = payload

    pal_nclr = bytearray(trfgra[346])
    pal_nclr[40:72] = pack_pal16(b_pal)

    scan_ncgr = bytearray(trfgra[349])
    scan_canvas = np.zeros((80, 160), dtype=np.uint8)
    scan_canvas[:, 0:80] = strip_arr[:, 0:80]
    scan_canvas[:, 80:160] = strip_arr[:, 320:400]
    scan_ncgr[48:] = encode_block_4bpp_tiles(scan_canvas, 0, 0, 160, 80)

    # 3. Exact 1x 96x64 VS Mugshot + 192x64 VS Speedline Banner + DS field_encounteffect binaries
    mug_arr, mug_pal = build_vs_mugshot_96x64(cfg["mugshot_src"], must_keep=cfg["mugshot_keep"])
    save_indexed_p(mug_arr, mug_pal, os.path.join(out_dir, f"{name}_vs_mugshot_96x64.png"))
    make_vs_banner_preview(
        mug_arr, mug_pal, cfg["banner_cycle"], cfg["banner_hi"], cfg["banner_dark"],
        os.path.join(out_dir, f"{name}_vs_banner_192x64.png"),
    )

    mug_ncgr = bytearray(enc[104])
    mug_payload = bytearray()
    mug_payload.extend(encode_block_4bpp_tiles(mug_arr, 0, 0, 64, 64))
    mug_payload.extend(encode_block_4bpp_tiles(mug_arr, 64, 0, 32, 64))
    assert len(mug_payload) == 3072
    mug_ncgr[48:] = mug_payload

    mug_nclr = bytearray(enc[103])
    mug_nclr[40:72] = pack_pal16(mug_pal)

    banner_nclr = bytearray(enc[46])
    c12 = cfg["banner_cycle"]
    for slot in range(12):
        rot = [c12[(i - slot) % 12] for i in range(12)]
        slot_cols = [(0, 0, 0)] + rot + [cfg["banner_hi"], (255, 255, 255), cfg["banner_dark"]]
        banner_nclr[40 + slot * 32 : 40 + (slot + 1) * 32] = pack_pal16(slot_cols)

    for fn, blob in {
        f"{name}_trfgra_tiles.ncgr": tiles_ncgr,
        f"{name}_trfgra_pal.nclr":   pal_nclr,
        f"{name}_trfgra_scan.ncgr":  scan_ncgr,
        f"{name}_mugshot_tiles.ncgr": mug_ncgr,
        f"{name}_mugshot_pal.nclr":   mug_nclr,
        f"{name}_banner_pal.nclr":    banner_nclr,
    }.items():
        with open(os.path.join(bin_dir, fn), "wb") as f:
            f.write(blob)

    # 4. Write archived Post-Elite 4 Encounter Spec JSON (ready to wire into custom_encounters.c!)
    with open(os.path.join(out_dir, "encounter_spec.json"), "w", encoding="utf-8") as f:
        json.dump(cfg["spec"], f, indent=2, ensure_ascii=False)

    print(f"Compiled & archived {cfg['title']} -> {out_dir} (7 DS binaries + PNG/GIF previews + encounter_spec.json)")
    return ow_arr, b_arr, b_pal, mug_arr, mug_pal


def decode_mmodel_frame(raw_nsbtx: bytes, frame_idx: int) -> Image.Image:
    tex_base = 20 + 564 + frame_idx * 512
    pal_base = 20 + 6708
    pal = []
    for i in range(16):
        v = struct.unpack_from("<H", raw_nsbtx, pal_base + i * 2)[0]
        pal.append(((v & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, ((v >> 10) & 31) * 255 // 31, 0 if i == 0 else 255))
    im = Image.new("RGBA", (32, 32))
    px = im.load()
    for y in range(32):
        for x in range(0, 32, 2):
            b = raw_nsbtx[tex_base + y * 16 + (x >> 1)]
            px[x, y] = pal[b & 0xF]
            px[x + 1, y] = pal[(b >> 4) & 0xF]
    return im


def main():
    trfgra = read_narc(os.path.join(ASSETS_ROM, "poketool", "trgra", "trfgra.narc"))
    enc    = read_narc(os.path.join(ASSETS_ROM, "graphic", "field_encounteffect.narc"))
    mmodel = read_narc(os.path.join(ASSETS_ROM, "data", "mmodel", "mmodel.narc"))
    cynthia_btx = mmodel[117]

    configs = [
        {
            "slug": "victoria",
            "title": "Victoria Marlow",
            "ow_raw": VICTORIA_OW_RAW,
            "ow_pal": VICTORIA_OW_PAL16,
            "battle_src": VICTORIA_BATTLE_SRC,
            "battle_keep": [
                (248, 212, 178), (224, 172, 136), (176, 120, 88),  # warm peach skin hi/mid/shadow!
                (208, 72, 72), (144, 48, 48),                       # Poké Ball red hi/shadow
                (248, 248, 252), (24, 24, 32),                      # crisp white & ink outline
            ],
            "mugshot_src": VICTORIA_MUGSHOT_SRC,
            "mugshot_keep": [(248, 212, 178), (224, 172, 136), (176, 120, 88), (248, 248, 252), (24, 24, 32)],
            "banner_cycle": [
                (28, 32, 44), (44, 50, 66), (66, 74, 92), (96, 106, 124),
                (144, 154, 168), (236, 240, 246), (188, 198, 208), (124, 134, 148),
                (82, 90, 106), (56, 62, 78), (38, 42, 56), (22, 26, 36),
            ],
            "banner_hi": (216, 224, 232),
            "banner_dark": (18, 20, 28),
            "spec": {
                "name": "Victoria",
                "full_name": "Victoria Marlow",
                "title": "Reserve Leader",
                "source": "Pokémon Reborn (Apophyll Academy)",
                "status": "archived_ready_to_place",
                "unlock_tier": "post_elite_4",
                "level_range": "70-75",
                "bgm_target": "reborn_gym_leader_platinum_sf (pending MIDI/audio source)",
                "team": [
                    {"species": "SPECIES_HARIYAMA",  "level": 70, "item": "ITEM_FLAME_ORB",   "moves": ["MOVE_FAKE_OUT", "MOVE_CLOSE_COMBAT", "MOVE_BULLET_PUNCH", "MOVE_PAYBACK"]},
                    {"species": "SPECIES_POLIWRATH", "level": 71, "item": "ITEM_LEFTOVERS",   "moves": ["MOVE_WATERFALL", "MOVE_BRICK_BREAK", "MOVE_ICE_PUNCH", "MOVE_BULK_UP"]},
                    {"species": "SPECIES_HERACROSS", "level": 72, "item": "ITEM_CHOICE_SCARF","moves": ["MOVE_MEGAHORN", "MOVE_CLOSE_COMBAT", "MOVE_STONE_EDGE", "MOVE_NIGHT_SLASH"]},
                    {"species": "SPECIES_MEDICHAM",  "level": 73, "item": "ITEM_EXPERT_BELT", "moves": ["MOVE_HI_JUMP_KICK", "MOVE_ZEN_HEADBUTT", "MOVE_ICE_PUNCH", "MOVE_THUNDER_PUNCH"]},
                    {"species": "SPECIES_LUCARIO",   "level": 74, "item": "ITEM_LIFE_ORB",    "moves": ["MOVE_AURA_SPHERE", "MOVE_FLASH_CANNON", "MOVE_EXTREME_SPEED", "MOVE_DARK_PULSE"]},
                    {"species": "SPECIES_GALLADE",   "level": 75, "item": "ITEM_SITRUS_BERRY","moves": ["MOVE_SWORDS_DANCE", "MOVE_CLOSE_COMBAT", "MOVE_PSYCHO_CUT", "MOVE_LEAF_BLADE"], "ace": True},
                ],
                "dialogue": {
                    "pre_battle": [
                        "Wait—hold on! You're not from\nApophyll, are you?",
                        "This isn't Reborn at all...\nSensei Kiki and the academy...",
                        "Look, I don't know what pulled me\nhere, or if you're mixed up in it.",
                        "I'd really rather not jump to\nconclusions, so show me your strength.\nIf you're trustworthy, prove it!"
                    ],
                    "ace_callout": "Alright—no holding back now!\nGallade, show them Apophyll's resolve!",
                    "defeat": [
                        "...Okay. You're definitely not\nwith Team Meteor.",
                        "Sorry if I got in your way.\nI have a bad habit of doing that\nwhen I'm worried about people.",
                        "Until I figure out a way back\nto Kiki and the students, I'll keep\ntraining here. Take care of yourself!"
                    ]
                }
            },
        },
        {
            "slug": "serra",
            "title": "Serra Voclain",
            "ow_raw": SERRA_OW_RAW,
            "ow_pal": SERRA_OW_PAL16,
            "battle_src": SERRA_BATTLE_SRC,
            "battle_keep": [(64, 208, 224), (216, 152, 224), (168, 72, 184), (40, 104, 208)],  # cyan, pink, purple, blue eyes
            "mugshot_src": SERRA_MUGSHOT_SRC,
            "mugshot_keep": [(64, 208, 224), (216, 152, 224), (168, 72, 184), (40, 104, 208)],
            "banner_cycle": [
                (44, 58, 92), (64, 112, 156), (92, 172, 206), (144, 220, 236),
                (216, 246, 252), (244, 214, 248), (212, 156, 228), (164, 104, 196),
                (112, 86, 162), (76, 84, 144), (54, 72, 122), (36, 48, 80),
            ],
            "banner_hi": (216, 244, 252),
            "banner_dark": (28, 32, 56),
            "spec": {
                "name": "Serra",
                "full_name": "Serra Voclain",
                "title": "Leader",
                "source": "Pokémon Reborn (Voclain Estate / Spinel Town)",
                "status": "archived_ready_to_place",
                "unlock_tier": "post_elite_4",
                "level_range": "71-76",
                "bgm_target": "reborn_gym_leader_platinum_sf (pending MIDI/audio source)",
                "team": [
                    {"species": "SPECIES_ABOMASNOW", "level": 71, "item": "ITEM_ICY_ROCK",    "moves": ["MOVE_BLIZZARD", "MOVE_WOOD_HAMMER", "MOVE_ICE_SHARD", "MOVE_PROTECT"]},
                    {"species": "SPECIES_JYNX",      "level": 72, "item": "ITEM_FOCUS_SASH",  "moves": ["MOVE_LOVELY_KISS", "MOVE_BLIZZARD", "MOVE_PSYCHIC", "MOVE_ENERGY_BALL"]},
                    {"species": "SPECIES_WALREIN",   "level": 73, "item": "ITEM_LEFTOVERS",   "moves": ["MOVE_SURF", "MOVE_BLIZZARD", "MOVE_PROTECT", "MOVE_TOXIC"]},
                    {"species": "SPECIES_WEAVILE",   "level": 74, "item": "ITEM_LIFE_ORB",    "moves": ["MOVE_ICE_PUNCH", "MOVE_NIGHT_SLASH", "MOVE_BRICK_BREAK", "MOVE_ICE_SHARD"]},
                    {"species": "SPECIES_FROSLASS",  "level": 75, "item": "ITEM_BRIGHTPOWDER","moves": ["MOVE_BLIZZARD", "MOVE_SHADOW_BALL", "MOVE_THUNDERBOLT", "MOVE_DESTINY_BOND"]},
                    {"species": "SPECIES_GLACEON",   "level": 76, "item": "ITEM_WISE_GLASSES","moves": ["MOVE_BLIZZARD", "MOVE_SIGNAL_BEAM", "MOVE_SHADOW_BALL", "MOVE_WATER_PULSE"], "ace": True},
                ],
                "dialogue": {
                    "pre_battle": [
                        "...How quiet it is here.\nIt reminds me of the old estate,\nback before everything changed.",
                        "Bennett... Luna...\nI do hope the two of them are\ngetting along without me.",
                        "Oh—forgive me. I was lost in\nthe past again. You have the eyes\nof a seasoned Challenger.",
                        "Very well. Even without my mirrors,\nlet us see how you fare against\nthe frost."
                    ],
                    "ace_callout": "Beauty fades, yet frost endures.\nCome, Glaceon—show them true poise.",
                    "defeat": [
                        "So you've found success.\nHold on to it while you can.",
                        "You remind me of someone who\nnever gave up, even when everything\naround them felt fractured.",
                        "Until somebody proves otherwise,\nmaybe it doesn't hurt to believe\nwe'll all find our way home."
                    ]
                }
            },
        },
    ]

    compiled = {}
    for cfg in configs:
        compiled[cfg["slug"]] = compile_character(cfg, trfgra, enc, cynthia_btx)

    # Render side-by-side verification showcase comparing Victoria & Serra against official Platinum Cynthia!
    W, H = 960, 560
    canvas = Image.new("RGB", (W, H), (26, 30, 42))
    draw = ImageDraw.Draw(canvas)

    # Row 1 (y=12..196): Overworld proportion comparison (3x zoom: Cynthia vs Victoria vs Serra, Down/Up/Left/Right)
    draw.text((16, 8), "PLATINUM OVERWORLD PROPORTION AUDIT (3x ZOOM - CYNTHIA REF vs VICTORIA vs SERRA)", fill=(230, 236, 248))
    cyn_frames = [decode_mmodel_frame(cynthia_btx, fi) for fi in (9, 0, 1, 4)]  # Down, Up, Left, Right idle
    vic_btx = open(os.path.join(ROOT, "assets", "custom", "victoria", "bin", "victoria_mmodel.nsbtx"), "rb").read()
    ser_btx = open(os.path.join(ROOT, "assets", "custom", "serra", "bin", "serra_mmodel.nsbtx"), "rb").read()
    vic_frames = [decode_mmodel_frame(vic_btx, fi) for fi in (9, 0, 1, 4)]
    ser_frames = [decode_mmodel_frame(ser_btx, fi) for fi in (9, 0, 1, 4)]

    for gi, (lbl, frs) in enumerate([("Cynthia (Official)", cyn_frames), ("Victoria Marlow", vic_frames), ("Serra Voclain", ser_frames)]):
        gx = 16 + gi * 314
        draw.rectangle([gx, 28, gx + 300, 152], fill=(92, 168, 114), outline=(180, 195, 210))
        draw.text((gx + 8, 32), lbl, fill=(18, 26, 20))
        for fi, fr in enumerate(frs):
            big = fr.resize((72, 72), Image.Resampling.NEAREST)
            canvas.paste(big, (gx + 6 + fi * 72, 58), big)
            draw.line([(gx + 6 + fi * 72, 58 + 29 * 3 - 8), (gx + 76 + fi * 72, 58 + 29 * 3 - 8)], fill=(255, 255, 0))

    # Row 2 (y=170..545): Battle Sprites (2x = 160x160) + VS Banners (2x = 384x128)
    for ci, slug in enumerate(("victoria", "serra")):
        bx = 16 + ci * 474
        draw.rectangle([bx, 168, bx + 458, 544], fill=(38, 44, 60), outline=(140, 154, 178))
        title = "VICTORIA MARLOW - Reserve Fighting Leader (Lv. 70-75)" if slug == "victoria" else "SERRA VOCLAIN - Ice Gym Leader (Lv. 71-76)"
        draw.text((bx + 12, 176), title, fill=(240, 245, 255))

        # Battle sprite 2x (160x160)
        _, b_arr, b_pal, _, _ = compiled[slug]
        b_im = indexed_to_rgba(b_arr, b_pal).resize((160, 160), Image.Resampling.NEAREST)
        bg_b = Image.new("RGBA", (160, 160), (226, 234, 244, 255))
        bg_b.alpha_composite(b_im)
        canvas.paste(bg_b.convert("RGB"), (bx + 14, 202))

        # VS Banner 1.4x (268x90)
        ban_im = Image.open(os.path.join(ROOT, "assets", "custom", slug, f"{slug}_vs_banner_192x64.png"))
        ban_big = ban_im.resize((264, 88), Image.Resampling.NEAREST)
        canvas.paste(ban_big, (bx + 184, 202))
        draw.text((bx + 184, 296), "VS Cut-In Banner (96x64 Mugshot)", fill=(195, 208, 224))
        draw.text((bx + 184, 314), "5-Frame Lowkey Entrance Strip:", fill=(195, 208, 224))

        # 5-frame animation strip (1.0x = 400x80 scaled to 430x86? Keep exact 400x80!)
        strip_im = Image.open(os.path.join(ROOT, "assets", "custom", slug, f"{slug}_anim_strip_400x80.png")).convert("RGBA")
        bg_s = Image.new("RGBA", (400, 80), (226, 234, 244, 255))
        bg_s.alpha_composite(strip_im)
        canvas.paste(bg_s.convert("RGB"), (bx + 28, 372))
        draw.text((bx + 28, 458), "F0: Idle    F1: Poise    F2: Blink    F3: Ready    F4: Settle", fill=(200, 212, 226))
        draw.text((bx + 28, 480), "Compiled DS binaries: mmodel.nsbtx + trfgra + mugshot + banner", fill=(155, 220, 175))
        draw.text((bx + 28, 500), f"Archived: assets/custom/{slug}/  (ready to place later)", fill=(180, 198, 220))

    showcase_path = os.path.join(BRAIN, "reborn_victoria_serra_showcase.png")
    canvas.save(showcase_path)
    print(f"Saved showcase -> {showcase_path}")


if __name__ == "__main__":
    main()
