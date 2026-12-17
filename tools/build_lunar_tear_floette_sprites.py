"""
Build authentic Gen 4 Pokemon Platinum sprites for Lunar Tear Eternal Flower Floette:
  - floette_lunar_tear_front_160x80.png       (160x80, mode 'P', 2 frames, 16-color RGB555)
  - floette_lunar_tear_back_160x80.png        (160x80, mode 'P', 2 frames, SAME 16-color palette)
  - floette_lunar_tear_icon_32x64.png         (32x64,  mode 'P', 2 frames, Platinum shared icon pal0)
  - floette_lunar_tear_shiny_front_160x80.png (160x80, mode 'P', Shiny lunar-lavender palette)

Also renders a crisp side-by-side Platinum showcase comparing Lunar Tear Floette directly
against official Pokemon Platinum sprites (Bellossom, Celebi, Kirlia, Jirachi, Cherrim).
"""
import os
import struct
import numpy as np
from PIL import Image, ImageDraw

ROOT = r"K:\Platinum Vita"
OUT_DIR = os.path.join(ROOT, "assets", "custom", "floette_lunar_tear")
BRAIN = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
SRC_V3 = os.path.join(BRAIN, "lunar_tear_floette_platinum_v3_1797299143826.jpg")
os.makedirs(OUT_DIR, exist_ok=True)

# Clean, hand-tuned 14-color Gen 4 Platinum RGB555 palette (index 0 = transparent)
# Matches Bellossom (13 colors) / Celebi (14 colors) / Cherrim (12 colors)
PAL_NORMAL = [
    (248, 0, 248),    # 0: transparent
    (24, 24, 48),     # 1: crisp dark twilight-navy outline (Gen 4 tinted black)
    (64, 72, 112),    # 2: deep twilight slate-blue shadow (lower body/tail/brows)
    (96, 112, 152),   # 3: twilight slate-blue mid (tail/brows)
    (128, 152, 192),  # 4: cool moonlit blue highlight (tail/ear-ring mid)
    (168, 200, 232),  # 5: pale ice-blue (ear-ring highlight / strong shadow on white)
    (208, 224, 240),  # 6: soft cool white shadow (head / Lunar Tear petals)
    (248, 248, 255),  # 7: pure moonlight white (head / petals / ears)
    (88, 112, 72),    # 8: sage-green stem shadow / calyx dark
    (128, 160, 104),  # 9: sage-green stem mid / calyx
    (176, 200, 136),  # 10: pale sage stem highlight
    (208, 168, 64),   # 11: warm pale-gold Lunar Tear stamen shadow
    (248, 224, 104),  # 12: glowing pale-gold Lunar Tear center
    (48, 48, 80),     # 13: dark inner eye / deep crease
    (24, 24, 48),     # 14: unused
    (24, 24, 48),     # 15: unused
]

# Shiny: Moonlit Amethyst / Violet Lunar Tear (nod to Kainé's shade / lavender moon)
PAL_SHINY = [
    (248, 0, 248),    # 0: transparent
    (32, 16, 48),     # 1: deep plum-black outline
    (88, 56, 128),    # 2: deep amethyst shadow (lower body/tail/brows)
    (128, 88, 176),   # 3: lavender-violet mid
    (168, 136, 216),  # 4: pale amethyst highlight
    (200, 184, 240),  # 5: soft lilac ice
    (224, 216, 248),  # 6: lavender-white petal shadow
    (248, 248, 255),  # 7: pure moonlight white
    (80, 104, 96),    # 8: silver-teal stem shadow
    (120, 152, 136),  # 9: silver-teal stem mid
    (168, 200, 184),  # 10: silver-teal stem highlight
    (224, 168, 112),  # 11: rose-gold stamen shadow
    (248, 224, 168),  # 12: warm champagne center
    (56, 32, 80),     # 13: dark plum crease
    (32, 16, 48),     # 14: unused
    (32, 16, 48),     # 15: unused
]

# Exact Platinum pl_poke_icon.narc shared palette 0 (used by party/box icons)
PLATINUM_ICON_PAL0 = [
    (74, 156, 57), (131, 131, 115), (189, 189, 189), (255, 255, 255),
    (189, 164, 65), (246, 246, 41), (213, 98, 65), (246, 148, 41),
    (139, 123, 255), (98, 74, 205), (238, 115, 156), (255, 180, 164),
    (164, 197, 255), (106, 172, 156), (98, 98, 90), (65, 65, 65),
]


def snap555(rgb):
    return tuple((c // 8) * 8 for c in rgb)


def sample_native_grid(img_rgb, pitch=8):
    """Extract clean 128x128 native DS pixels from 1024x1024 8x-upscaled sheet using inner 4x4 median."""
    arr = np.array(img_rgb, dtype=np.uint8)
    H, W, _ = arr.shape
    gw, gh = W // pitch, H // pitch
    out = np.zeros((gh, gw, 3), dtype=np.uint8)
    for gy in range(gh):
        y0 = gy * pitch + 2
        y1 = gy * pitch + pitch - 2
        for gx in range(gw):
            x0 = gx * pitch + 2
            x1 = gx * pitch + pitch - 2
            patch = arr[y0:y1, x0:x1].reshape(-1, 3)
            out[gy, gx] = np.median(patch, axis=0).astype(np.uint8)
    return out


def is_magenta_bg(rgb_arr):
    r = rgb_arr[..., 0].astype(np.int16)
    g = rgb_arr[..., 1].astype(np.int16)
    b = rgb_arr[..., 2].astype(np.int16)
    # Catch pure magenta and slight JPEG-fringe magenta near borders
    return (r > 155) & (b > 155) & (g < 115) & ((r - g) > 55) & ((b - g) > 55)


def map_cell_to_palette(cell_rgb, pal_rgb, is_front=False):
    """Map a 64x64 native RGB cell into exact clean 14-color Platinum palette indices."""
    bg = is_magenta_bg(cell_rgb)
    h, w, _ = cell_rgb.shape
    idx_map = np.zeros((h, w), dtype=np.uint8)

    # Active palette entries 1..13
    pal_arr = np.array([snap555(c) for c in pal_rgb[1:14]], dtype=np.float32)

    for y in range(h):
        for x in range(w):
            if bg[y, x]:
                continue
            r, g, b = [int(v) for v in cell_rgb[y, x]]
            # Eliminate subtle magenta spill on outer dark outlines
            if r > 90 and b > 90 and g < 60 and (r + b) > 200:
                # Edge fringe: if neighbor is dark outline, clamp to outline; else transparent
                if (r + b) > 290 and g < 80:
                    continue
                idx_map[y, x] = 1
                continue

            # Map nearest color in perceptually weighted RGB space
            diff = pal_arr - np.array([r, g, b], dtype=np.float32)
            dist = diff[:, 0] ** 2 * 1.1 + diff[:, 1] ** 2 * 1.3 + diff[:, 2] ** 2 * 1.0
            best = int(np.argmin(dist)) + 1
            idx_map[y, x] = best

    # Fix front-view Lunar Tear flower center: replace upper green calyx cluster (y <= 21)
    # inside the white blossom with the canonical pale-gold Lunar Tear center (indices 11, 12),
    # while keeping the green stem below the blossom intact!
    if is_front:
        # Find green pixels (8, 9, 10) inside the blossom (above Floette's head, y <= 20)
        # Only convert those surrounded mostly by petals/green (inside the flower head, not the neck stem)
        green_mask = np.isin(idx_map, [8, 9, 10])
        # Find blossom center: median (x, y) of upper green pixels in y <= 19
        ys, xs = np.where(green_mask & (np.arange(h)[:, None] <= 20))
        if len(ys) > 0:
            cy = int(round(np.mean(ys)))
            cx = int(round(np.mean(xs)))
            # Replace calyx cluster near blossom center with clean pale-gold stamen + white petal bridges
            for y in range(max(0, cy - 4), min(h, cy + 4)):
                for x in range(max(0, cx - 5), min(w, cx + 5)):
                    if idx_map[y, x] in (8, 9, 10, 11, 12):
                        d2 = (x - cx) ** 2 + (y - cy) ** 2
                        if d2 <= 2.5:
                            idx_map[y, x] = 12  # bright pale gold center
                        elif d2 <= 6.5 and y <= cy + 1:
                            idx_map[y, x] = 11  # warm gold stamen ring
                        elif y <= cy + 1:
                            idx_map[y, x] = 6   # cool white petal base shadow
            # Keep the short stem segment immediately below the flower connecting behind her head clean
            # (indices 8,9,10 at y >= cy+2 remain intact!)

    # Clean isolated 1px speckles of magenta-remnant or stray dots
    cleaned = idx_map.copy()
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            if idx_map[y, x] != 0:
                nb = (
                    (idx_map[y - 1, x] != 0)
                    + (idx_map[y + 1, x] != 0)
                    + (idx_map[y, x - 1] != 0)
                    + (idx_map[y, x + 1] != 0)
                )
                if nb == 0:
                    cleaned[y, x] = 0
    return cleaned


def place_in_80x80(cell_idx, bottom_y=64, center_x=40):
    """Place a 64x64 sprite cleanly inside an 80x80 Platinum sprite frame."""
    ys, xs = np.where(cell_idx > 0)
    y0, y1 = int(ys.min()), int(ys.max()) + 1
    x0, x1 = int(xs.min()), int(xs.max()) + 1
    crop = cell_idx[y0:y1, x0:x1]
    ch, cw = crop.shape
    canvas = np.zeros((80, 80), dtype=np.uint8)
    dx = center_x - cw // 2
    dy = bottom_y - ch
    dx = max(0, min(80 - cw, dx))
    dy = max(0, min(80 - ch, dy))
    canvas[dy : dy + ch, dx : dx + cw] = crop
    return canvas, (dx, dy, cw, ch)


def save_indexed_png(arr_u8, pal_rgb, path):
    im = Image.fromarray(arr_u8, mode="P")
    flat = []
    for r, g, b in [snap555(c) for c in pal_rgb]:
        flat.extend([r, g, b])
    flat.extend([0] * (768 - len(flat)))
    im.putpalette(flat)
    im.save(path, transparency=0)


def make_party_icon(front_f0_idx, pal_rgb):
    """Build crisp 32x64 2-frame party/box icon matching official Platinum icon style (shared pal0)."""
    ys, xs = np.where(front_f0_idx > 0)
    crop = front_f0_idx[ys.min() : ys.max() + 1, xs.min() : xs.max() + 1]
    ch, cw = crop.shape

    # Render WITHOUT outer outline pixels first so downsampling preserves clean bright fills (flower, head, ears, tail)
    fill_rgba = np.zeros((ch, cw, 4), dtype=np.uint8)
    mask_all = (crop > 0).astype(np.uint8) * 255
    for i in range(2, 16):  # skip index 1 (dark outline) for fill sampling
        m = crop == i
        fill_rgba[m, :3] = snap555(pal_rgb[i])
        fill_rgba[m, 3] = 255

    scale = min(22.0 / cw, 24.0 / ch)
    nw, nh = max(1, int(round(cw * scale))), max(1, int(round(ch * scale)))

    # Box-downsample silhouette & fill separately so no stray dark outline pixels pepper the white flower/head
    sil_small = np.array(Image.fromarray(mask_all, mode="L").resize((nw, nh), Image.BILINEAR)) > 110
    fill_small = np.array(Image.fromarray(fill_rgba, mode="RGBA").resize((nw, nh), Image.BILINEAR))

    # Map every interior silhouette pixel cleanly to PLATINUM_ICON_PAL0 (1..15)
    # Pal0 key indices: 3=white, 2=silver, 12=pale ice-blue, 8=indigo-blue, 9=deep slate-blue,
    # 5=gold center, 13=sage stem, 14=mid-dark, 15=dark outline
    p0_candidates = [2, 3, 4, 5, 8, 9, 12, 13, 14, 15]
    p0_arr = np.array([PLATINUM_ICON_PAL0[idx] for idx in p0_candidates], dtype=np.float32)

    icon_crop = np.zeros((nh + 2, nw + 2), dtype=np.uint8)
    for y in range(nh):
        for x in range(nw):
            if not sil_small[y, x]:
                continue
            a = fill_small[y, x, 3]
            if a < 40:
                icon_crop[y + 1, x + 1] = 15  # outline-only pixel
                continue
            rgb = fill_small[y, x, :3].astype(np.float32) * (255.0 / max(a, 1))
            rgb = np.clip(rgb, 0, 255)
            diff = p0_arr - rgb
            dist = diff[:, 0] ** 2 * 1.1 + diff[:, 1] ** 2 * 1.3 + diff[:, 2] ** 2
            icon_crop[y + 1, x + 1] = p0_candidates[int(np.argmin(dist))]

    # Stamp a clean 1px Platinum dark outline (index 15) strictly on the exterior 4-connected border
    H2, W2 = icon_crop.shape
    outlined = icon_crop.copy()
    for y in range(H2):
        for x in range(W2):
            if icon_crop[y, x] == 0:
                has_fg = (
                    (y > 0 and icon_crop[y - 1, x] != 0)
                    or (y + 1 < H2 and icon_crop[y + 1, x] != 0)
                    or (x > 0 and icon_crop[y, x - 1] != 0)
                    or (x + 1 < W2 and icon_crop[y, x + 1] != 0)
                )
                if has_fg:
                    outlined[y, x] = 15

    canvas = np.zeros((64, 32), dtype=np.uint8)
    ox = (32 - W2) // 2
    oy0 = 31 - H2
    oy1 = 32 + (30 - H2)  # 1px bounce up on frame 2
    canvas[oy0 : oy0 + H2, ox : ox + W2] = outlined
    canvas[oy1 : oy1 + H2, ox : ox + W2] = outlined
    return canvas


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


def decrypt_pt(raw):
    arr = list(struct.unpack("<" + "H" * (len(raw) // 2), raw))
    seed = arr[0]
    for i in range(len(arr)):
        arr[i] ^= seed & 0xFFFF
        seed = (seed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
    return struct.pack("<" + "H" * len(arr), *arr)


def decode_platinum_sprite(pokegra, sp, back=False):
    base = sp * 6
    idx = (base + 1 if len(pokegra[base + 1]) > 48 else base) if back else (base + 3 if len(pokegra[base + 3]) > 48 else base + 2)
    raw = decrypt_pt(pokegra[idx][48 : 48 + 6400])
    nclr = pokegra[base + 4]
    pal = [((v & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, ((v >> 10) & 31) * 255 // 31)
           for v in struct.unpack_from("<16H", nclr, 40)]
    im = Image.new("RGBA", (80, 80), (0, 0, 0, 0))
    for y in range(80):
        for x in range(40):
            b = raw[y * 80 + x]
            i0, i1 = b & 0xF, (b >> 4) & 0xF
            if i0:
                im.putpixel((x * 2, y), pal[i0] + (255,))
            if i1:
                im.putpixel((x * 2 + 1, y), pal[i1] + (255,))
    return im


def idx_to_rgba(arr, pal_rgb):
    h, w = arr.shape
    out = np.zeros((h, w, 4), dtype=np.uint8)
    for i in range(1, 16):
        m = arr == i
        out[m, :3] = snap555(pal_rgb[i])
        out[m, 3] = 255
    return Image.fromarray(out, mode="RGBA")


def main():
    src = Image.open(SRC_V3).convert("RGB")
    grid = sample_native_grid(src, pitch=8)  # 128x128 native DS pixels!
    assert grid.shape == (128, 128, 3)

    q_f0 = grid[0:64, 0:64]
    q_f1 = grid[0:64, 64:128]
    q_b0 = grid[64:128, 0:64]
    q_b1 = grid[64:128, 64:128]

    i_f0 = map_cell_to_palette(q_f0, PAL_NORMAL, is_front=True)
    i_f1 = map_cell_to_palette(q_f1, PAL_NORMAL, is_front=True)
    i_b0 = map_cell_to_palette(q_b0, PAL_NORMAL, is_front=False)
    i_b1 = map_cell_to_palette(q_b1, PAL_NORMAL, is_front=False)

    # Place cleanly in Platinum 80x80 frames:
    # Front sits centered floating nicely (bottom at y=67, frame 2 hovers 2px higher at y=65)
    # Back sits near bottom battle bar (bottom at y=76, frame 2 hovers 2px higher at y=74)
    f0_80, bb_f0 = place_in_80x80(i_f0, bottom_y=67, center_x=40)
    f1_80, bb_f1 = place_in_80x80(i_f1, bottom_y=65, center_x=40)
    b0_80, bb_b0 = place_in_80x80(i_b0, bottom_y=76, center_x=40)
    b1_80, bb_b1 = place_in_80x80(i_b1, bottom_y=74, center_x=40)

    front_160 = np.concatenate([f0_80, f1_80], axis=1)
    back_160 = np.concatenate([b0_80, b1_80], axis=1)
    icon_32x64 = make_party_icon(f0_80, PAL_NORMAL)

    save_indexed_png(front_160, PAL_NORMAL, os.path.join(OUT_DIR, "floette_lunar_tear_front_160x80.png"))
    save_indexed_png(back_160, PAL_NORMAL, os.path.join(OUT_DIR, "floette_lunar_tear_back_160x80.png"))
    save_indexed_png(front_160, PAL_SHINY, os.path.join(OUT_DIR, "floette_lunar_tear_shiny_front_160x80.png"))
    save_indexed_png(icon_32x64, PLATINUM_ICON_PAL0, os.path.join(OUT_DIR, "floette_lunar_tear_icon_32x64.png"))

    used_colors = len(set(np.unique(front_160)) | set(np.unique(back_160))) - 1
    print(f"Front F0 bbox={bb_f0}, F1 bbox={bb_f1}")
    print(f"Back  B0 bbox={bb_b0}, B1 bbox={bb_b1}")
    print(f"Total active colors (excl. transp): {used_colors}")

    # Build direct side-by-side comparison against official Platinum sprites!
    pokegra = read_narc(os.path.join(ROOT, "local-data", "platinum", "assets", "poketool", "pokegra", "pl_pokegra.narc"))
    refs = [
        ("Bellossom", decode_platinum_sprite(pokegra, 182)),
        ("Celebi", decode_platinum_sprite(pokegra, 251)),
        ("FLOETTE (Lunar Tear)", idx_to_rgba(f0_80, PAL_NORMAL)),
        ("Kirlia", decode_platinum_sprite(pokegra, 281)),
        ("Jirachi", decode_platinum_sprite(pokegra, 385)),
        ("Cherrim", decode_platinum_sprite(pokegra, 421)),
    ]

    # Top strip: 1:1 scale comparison on light Platinum battle bg (3x nearest)
    # Bottom section: Front 2-frame, Back 2-frame, Shiny 2-frame, Party Icon (3x nearest) on both light & dark bg
    W = 1280
    H = 740
    bg_dark = (30, 36, 48, 255)
    bg_light = (240, 244, 250, 255)
    canvas = Image.new("RGBA", (W, H), bg_dark)
    draw = ImageDraw.Draw(canvas)

    draw.text((24, 16), "LUNAR TEAR ETERNAL FLOWER FLOETTE — DIRECT GEN 4 POKEMON PLATINUM COMPARISON (3x NEAREST)", fill=(235, 242, 255, 255))

    # Row 1: Light Platinum battle-style comparison strip (exact same 80x80 frame scale!)
    strip_y = 48
    draw.rectangle([20, strip_y, W - 20, strip_y + 286], fill=bg_light, outline=(90, 110, 140, 255), width=2)
    cell_w = (W - 60) // len(refs)
    for i, (label, im80) in enumerate(refs):
        cx = 30 + i * cell_w + (cell_w - 240) // 2
        if i == 2:
            draw.rectangle([cx - 6, strip_y + 10, cx + 246, strip_y + 274], fill=(224, 236, 252, 255), outline=(72, 118, 196, 255), width=3)
        im3x = im80.resize((240, 240), Image.NEAREST)
        canvas.alpha_composite(im3x, (cx, strip_y + 14))
        col = (28, 64, 140, 255) if i == 2 else (45, 52, 68, 255)
        draw.text((cx + 12, strip_y + 258), label, fill=col)

    # Row 2: Full Floette Sprite Suite (Front 2F, Back 2F, Shiny 2F, Party Icon)
    row2_y = 356
    panels = [
        ("Front Battle Sprite (160x80, 2-Frame)", idx_to_rgba(front_160, PAL_NORMAL), 24, row2_y, 2),
        ("Back Battle Sprite (160x80, 2-Frame)", idx_to_rgba(back_160, PAL_NORMAL), 400, row2_y, 2),
        ("Shiny Front (160x80, Amethyst)", idx_to_rgba(front_160, PAL_SHINY), 776, row2_y, 2),
        ("Party Icon (32x64, Pal0)", idx_to_rgba(icon_32x64, PLATINUM_ICON_PAL0), 1152, row2_y, 3),
    ]
    for title, im, px, py, sc in panels:
        draw.text((px, py), title, fill=(185, 210, 245, 255))
        bw, bh = im.width * sc, im.height * sc
        draw.rectangle([px, py + 20, px + bw + 16, py + 20 + bh + 16], fill=(236, 240, 248, 255), outline=(90, 110, 140, 255))
        canvas.alpha_composite(im.resize((bw, bh), Image.NEAREST), (px + 8, py + 28))

    # Row 3: Back sprite comparison right next to Celebi & Bellossom back sprites (exact Platinum scale)
    row3_y = 560
    draw.text((24, row3_y), "Back Sprite Comparison (2x Nearest — Bellossom, Celebi, Floette, Jirachi)", fill=(185, 210, 245, 255))
    brefs = [
        ("Bellossom Back", decode_platinum_sprite(pokegra, 182, back=True)),
        ("Celebi Back", decode_platinum_sprite(pokegra, 251, back=True)),
        ("Floette Back", idx_to_rgba(b0_80, PAL_NORMAL)),
        ("Jirachi Back", decode_platinum_sprite(pokegra, 385, back=True)),
    ]
    for i, (label, im80) in enumerate(brefs):
        px = 24 + i * 210
        py = row3_y + 20
        box_bg = (224, 236, 252, 255) if i == 2 else (236, 240, 248, 255)
        draw.rectangle([px, py, px + 160, py + 152], fill=box_bg, outline=(72, 118, 196, 255) if i == 2 else (90, 110, 140, 255), width=2 if i == 2 else 1)
        canvas.alpha_composite(im80.resize((160, 160), Image.NEAREST).crop((0, 8, 160, 160)), (px, py))

    out_showcase = os.path.join(BRAIN, "floette_lunar_tear_showcase_v4.png")
    canvas.save(out_showcase)
    print("Saved showcase:", out_showcase)


if __name__ == "__main__":
    main()
