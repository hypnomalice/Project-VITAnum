#!/usr/bin/env python3
"""
Compile authentic Gen 4 Platinum overworld NSBTX sprites for:
  - Accord (Drakengard 3) -> assets/custom/accord/bin/accord_mmodel.nsbtx (cloned from socialite_nsbtx[35])
  - Celebi (Pokemon #251) -> assets/custom/accord/bin/celebi_mmodel.nsbtx (cloned from lady_nsbtx[61])

Also renders a magnified comparison showcase against official Platinum Cynthia & Socialite sprites.
"""
import os
import struct
import numpy as np
from PIL import Image, ImageDraw

ROOT = r"K:\Platinum Vita"
ASSETS_ROM = os.path.join(ROOT, "local-data", "platinum", "assets")
ACCORD_DIR = os.path.join(ROOT, "assets", "custom", "accord")
ACCORD_BIN = os.path.join(ACCORD_DIR, "bin")
BRAIN = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
SCRATCH = os.path.join(BRAIN, "scratch")
os.makedirs(ACCORD_BIN, exist_ok=True)
os.makedirs(SCRATCH, exist_ok=True)

ACCORD_SRC = os.path.join(BRAIN, "accord_platinum_overworld_v1_1797356157033.jpg")
CELEBI_SRC = os.path.join(BRAIN, "celebi_platinum_overworld_v2_1797356167634.jpg")


def snap_rgb555(rgb):
    return tuple((c & 0xF8) | (c >> 5) for c in rgb)


def rgb_to_rgb555(r, g, b):
    return ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10)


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


# Handcrafted official-spec 16-color RGB555 palette for Accord
ACCORD_PAL16 = [snap_rgb555(c) for c in [
    (255, 0, 255),    # 0: transparent
    (16, 16, 24),     # 1: crisp black ink outline
    (32, 34, 44),     # 2: jet-black hair / boot midtone
    (56, 60, 74),     # 3: sleek cool black hair sheen
    (86, 90, 106),    # 4: soft cool hair highlight
    (248, 244, 224),  # 5: crisp ivory blouse highlight
    (226, 218, 186),  # 6: warm cream blouse midtone
    (176, 164, 134),  # 7: blouse shadow
    (255, 218, 188),  # 8: fair skin highlight
    (234, 182, 152),  # 9: fair skin midtone
    (190, 134, 110),  # 10: skin shadow
    (44, 176, 120),   # 11: bright emerald eyes
    (204, 160, 68),   # 12: gold glasses rims & belt buckle
    (140, 104, 44),   # 13: antique bronze / dark gold
    (44, 42, 50),     # 14: dark charcoal-black plaid skirt
    (74, 68, 76),     # 15: charcoal plaid highlight
]]

# Handcrafted official-spec 16-color RGB555 palette for Celebi
CELEBI_PAL16 = [snap_rgb555(c) for c in [
    (255, 0, 255),    # 0: transparent
    (24, 32, 24),     # 1: crisp dark olive-black outline
    (232, 246, 174),  # 2: pale yellow-green highlight
    (204, 226, 132),  # 3: bright mint-lime head midtone
    (158, 188, 96),   # 4: leaf-green mid-shadow
    (112, 144, 64),   # 5: deeper olive-green body shadow
    (72, 100, 42),    # 6: dark forest-green shading
    (40, 176, 232),   # 7: bright cyan-blue antennae tip & eye hi
    (24, 116, 196),   # 8: rich azure eye & antennae mid
    (18, 68, 128),    # 9: deep sapphire eye shadow
    (248, 252, 255),  # 10: pure white wing & eye glint
    (206, 232, 252),  # 11: translucent pale-blue wing hi
    (152, 196, 236),  # 12: pale-blue wing mid
    (106, 152, 206),  # 13: wing shadow
    (184, 204, 108),  # 14: warm yellow-green transition
    (90, 120, 56),    # 15: limb shadow
]]


def remove_magenta_bg(rgba: np.ndarray) -> np.ndarray:
    r = rgba[:, :, 0].astype(np.int32)
    g = rgba[:, :, 1].astype(np.int32)
    b = rgba[:, :, 2].astype(np.int32)
    # Strong magenta detector tolerant of JPEG chroma ringing around #FF00FF
    is_mag = (r > 165) & (b > 165) & (g < 115) & ((r + b - 2 * g) > 190)
    # Also strip pinkish halo pixels adjacent to magenta
    out = rgba.copy()
    out[is_mag, 3] = 0
    # 1-pixel fringe cleanup where magenta bled into outline
    bg = out[:, :, 3] == 0
    adj = np.zeros_like(bg)
    adj[1:, :] |= bg[:-1, :]
    adj[:-1, :] |= bg[1:, :]
    adj[:, 1:] |= bg[:, :-1]
    adj[:, :-1] |= bg[:, 1:]
    fringe = adj & (~bg) & (r > 135) & (b > 135) & (g < 105) & ((r - g) > 55) & ((b - g) > 55)
    out[fringe, 3] = 0
    return out


def split_4x3_cells(src_path: str):
    im = Image.open(src_path).convert("RGBA")
    arr = remove_magenta_bg(np.array(im))
    h, w, _ = arr.shape
    fg = arr[:, :, 3] > 0

    # Find 4 row bands and 3 column bands via projection valleys
    def find_bands(proj, count):
        nz = np.where(proj > max(3, proj.max() * 0.02))[0]
        # Group contiguous intervals
        gaps = np.where(np.diff(nz) > 8)[0]
        starts = np.r_[nz[0], nz[gaps + 1]]
        ends = np.r_[nz[gaps], nz[-1]]
        bands = sorted(zip(starts, ends), key=lambda p: p[0])
        # Merge or select largest `count` bands if noise exists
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
            sfg = sub[:, :, 3] > 0
            ys, xs = np.where(sfg)
            crop = sub[ys.min() : ys.max() + 1, xs.min() : xs.max() + 1]
            row_cells.append(crop)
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


def quantize_cell(rgba: np.ndarray, pal: list, is_accord: bool) -> np.ndarray:
    h, w, _ = rgba.shape
    fg = rgba[:, :, 3] >= 128
    pal_arr = np.array(pal[1:], dtype=np.float32)
    weights = np.array([2.0, 4.0, 3.0], dtype=np.float32)
    idx = np.zeros((h, w), dtype=np.uint8)
    if np.any(fg):
        pts = rgba[fg, :3].astype(np.float32)
        d = np.sum(((pts[:, None, :] - pal_arr[None, :, :]) ** 2) * weights[None, None, :], axis=2)
        if is_accord:
            # Keep dark neutral pixels from snapping to green eyes or gold
            luma = 0.299 * pts[:, 0] + 0.587 * pts[:, 1] + 0.114 * pts[:, 2]
            not_green = (pts[:, 1] - np.maximum(pts[:, 0], pts[:, 2])) < 14.0
            d[not_green, 10] += 1e6  # pal idx 11 (emerald eyes) only for genuinely greenish pixels
            # Keep neutral ivory/cream from snapping to peach skin when R-G is small
            ivory = (luma > 180) & ((pts[:, 0] - pts[:, 1]) < 14.0)
            d[ivory, 7] += 1e5
            d[ivory, 8] += 1e5
        idx[fg] = (np.argmin(d, axis=1) + 1).astype(np.uint8)
    return idx


def build_sheet(src_path: str, pal: list, target_h: int, bottom_y_by_col: list, is_accord: bool):
    cells = split_4x3_cells(src_path)
    # Determine consistent scale factor from Row 0 Idle (col 1) so all 12 frames keep exact relative proportions
    idle_h = cells[0][1].shape[0]
    scale = target_h / float(idle_h)

    sheet = np.zeros((128, 96), dtype=np.uint8)
    for r in range(4):
        for c in range(3):
            crop = cells[r][c]
            ch, cw = crop.shape[:2]
            nw = max(8, min(30, int(round(cw * scale))))
            nh = max(8, min(30, int(round(ch * scale))))
            resized = premul_resize_box(crop, nw, nh)
            q = quantize_cell(resized, pal, is_accord=is_accord)
            # Center horizontally, place feet/base cleanly on bottom_y_by_col[c]
            x0 = (32 - nw) // 2
            y0 = max(1, bottom_y_by_col[c] - nh + 1)
            if y0 + nh > 31:
                y0 = 31 - nh
            sheet[r * 32 + y0 : r * 32 + y0 + nh, c * 32 + x0 : c * 32 + x0 + nw] = q
    return sheet


def save_indexed_p(arr: np.ndarray, pal: list, out_path: str):
    im = Image.fromarray(arr.astype(np.uint8), mode="P")
    fp = []
    for c in pal:
        fp.extend(c)
    fp.extend([0] * (768 - len(fp)))
    im.putpalette(fp)
    im.info["transparency"] = 0
    im.save(out_path, transparency=0)
    return im


def compile_mmodel(base_blob: bytes, sheet_arr: np.ndarray, pal: list, out_path: str):
    base = bytearray(base_blob)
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
    tex_base = 584
    pal_base = 6728
    for fi, (col, row) in enumerate(frame_map):
        sub = sheet_arr[row * 32 : (row + 1) * 32, col * 32 : (col + 1) * 32]
        fb = bytearray(512)
        for y in range(32):
            for x in range(0, 32, 2):
                fb[y * 16 + (x >> 1)] = (int(sub[y, x]) & 0xF) | ((int(sub[y, x + 1]) & 0xF) << 4)
        base[tex_base + fi * 512 : tex_base + (fi + 1) * 512] = fb
    base[pal_base : pal_base + 32] = pack_pal16(pal)
    with open(out_path, "wb") as f:
        f.write(base)
    print(f"Wrote {out_path} ({len(base)} B)")


def main():
    mmodel = read_narc(os.path.join(ASSETS_ROM, "data", "mmodel", "mmodel.narc"))

    # Accord: exact Platinum female height 24px (matches Cynthia 24px / Socialite 23px), grounded at y=29
    accord_arr = build_sheet(ACCORD_SRC, ACCORD_PAL16, target_h=24, bottom_y_by_col=[29, 29, 29], is_accord=True)
    accord_png = os.path.join(ACCORD_DIR, "accord_overworld_sheet_32x32.png")
    accord_im = save_indexed_p(accord_arr, ACCORD_PAL16, accord_png)
    compile_mmodel(mmodel[35], accord_arr, ACCORD_PAL16, os.path.join(ACCORD_BIN, "accord_mmodel.nsbtx"))

    # Celebi: 22px floating fairy sprite with gentle hover bob across frames (y=25 / 26 / 27)
    celebi_arr = build_sheet(CELEBI_SRC, CELEBI_PAL16, target_h=22, bottom_y_by_col=[25, 26, 27], is_accord=False)
    celebi_png = os.path.join(ACCORD_DIR, "celebi_overworld_sheet_32x32.png")
    celebi_im = save_indexed_p(celebi_arr, CELEBI_PAL16, celebi_png)
    compile_mmodel(mmodel[61], celebi_arr, CELEBI_PAL16, os.path.join(ACCORD_BIN, "celebi_mmodel.nsbtx"))

    # Render side-by-side 5x comparison preview against official Platinum Cynthia & Socialite!
    ref_cynthia = Image.open(os.path.join(SCRATCH, "ref_cynthia_sheet.png")).convert("RGBA")
    ref_social = Image.open(os.path.join(SCRATCH, "ref_socialite_sheet.png")).convert("RGBA")
    acc_rgba = accord_im.convert("RGBA")
    cel_rgba = celebi_im.convert("RGBA")

    scale = 4
    pad = 16
    w_sheet = 96 * scale
    h_sheet = 128 * scale
    canvas = Image.new("RGBA", (w_sheet * 4 + pad * 5, h_sheet + 56), (34, 38, 48, 255))
    draw = ImageDraw.Draw(canvas)
    items = [
        ("Accord (Custom)", acc_rgba),
        ("Celebi (Custom)", cel_rgba),
        ("Socialite (Official Pt)", ref_social),
        ("Cynthia (Official Pt)", ref_cynthia),
    ]
    for i, (label, img) in enumerate(items):
        x = pad + i * (w_sheet + pad)
        y = 40
        # Subtle checker backdrop
        for cy in range(0, h_sheet, 16):
            for cx in range(0, w_sheet, 16):
                col = (54, 60, 74, 255) if ((cx // 16 + cy // 16) % 2 == 0) else (46, 52, 64, 255)
                draw.rectangle([x + cx, y + cy, x + cx + 15, y + cy + 15], fill=col)
        up = img.resize((w_sheet, h_sheet), Image.Resampling.NEAREST)
        canvas.alpha_composite(up, (x, y))
        draw.text((x + 8, 12), label, fill=(235, 240, 250, 255))

    prev_path = os.path.join(BRAIN, "accord_celebi_overworld_preview_v2.png")
    canvas.convert("RGB").save(prev_path)
    print(f"Saved preview: {prev_path}")


if __name__ == "__main__":
    main()
