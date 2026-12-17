"""
Project VITAnum — Full 12-Character Official-Grade Platinum Overworld Cast Builder (v8)
Preserves our approved v8 Rina (Shy), Devola, and Popola sheets and converts ALL 9 remaining
custom cast members using the EXACT same v8 Official-Grade Platinum pipeline:
  - Exact Platinum 22-23px chibi height (y=6..29, centered on x=15, -1px walk bob)
  - Clean green / magenta / cyan chroma-key despill & premultiplied-safe downsampling
  - Handcrafted high-contrast 15+1 RGB555 cel palettes per character
  - Exact Game Freak Lucas/Dawn 1x2 eye formula (3px gap x=13/x=17, sclera top, white sparkle
    bottom beside pure black pupil), respecting Zero's right-eye flower, Aizen's right-eye
    eyepatch, and Rina Idol's glowing digital LED visor!
"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
from collections import deque

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

BRAIN    = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
REFS_DIR = os.path.join(BRAIN, "scratch", "plat_npc_refs")
SCRATCH  = os.path.join(BRAIN, "scratch")
CUSTOM   = r"K:\Platinum Vita\assets\custom"


def snap_rgb555(rgb):
    return tuple((int(c) & 0xF8) | ((int(c) & 0xF8) >> 5) for c in rgb)


def remove_bg_clean_any(im_rgb: Image.Image, bg_kind: str, tol=58):
    """Flood-fill background removal + green/magenta/cyan chroma-key despill & fringe erosion."""
    arr = np.array(im_rgb.convert("RGB"), dtype=np.int16)
    h, w, _ = arr.shape
    border = np.concatenate([arr[0, :], arr[-1, :], arr[:, 0], arr[:, -1]], axis=0)
    bg = np.median(border, axis=0)

    is_green   = (bg_kind == "green")   or ((bg[1] > bg[0] + 20) and (bg[1] > bg[2] + 20))
    is_magenta = (bg_kind == "magenta") or ((bg[0] > bg[1] + 50) and (bg[2] > bg[1] + 50))
    is_cyan    = (bg_kind == "cyan")    or ((bg[1] > bg[0] + 40) and (bg[2] > bg[0] + 40))

    dist = np.sqrt(np.sum((arr - bg) ** 2, axis=2))
    mask_bg = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            if dist[y, x] < tol and not mask_bg[y, x]:
                mask_bg[y, x] = True; q.append((y, x))
    for y in range(h):
        for x in (0, w - 1):
            if dist[y, x] < tol and not mask_bg[y, x]:
                mask_bg[y, x] = True; q.append((y, x))

    while q:
        cy, cx = q.popleft()
        for dy, dx in ((-1,0),(1,0),(0,-1),(0,1)):
            ny, nx = cy + dy, cx + dx
            if 0 <= ny < h and 0 <= nx < w and not mask_bg[ny, nx]:
                r, g, b = arr[ny, nx, 0], arr[ny, nx, 1], arr[ny, nx, 2]
                spill = (is_green   and g > max(r, b) + 14) or \
                        (is_magenta and r > g + 65 and b > g + 65) or \
                        (is_cyan    and g > r + 55 and b > r + 55)
                if dist[ny, nx] < tol or spill:
                    mask_bg[ny, nx] = True
                    q.append((ny, nx))

    if is_green:
        mask_bg |= (arr[:, :, 1] > arr[:, :, 0] + 26) & (arr[:, :, 1] > arr[:, :, 2] + 26)
    elif is_magenta:
        mask_bg |= (arr[:, :, 0] > arr[:, :, 1] + 80) & (arr[:, :, 2] > arr[:, :, 1] + 80)
    elif is_cyan:
        mask_bg |= (arr[:, :, 1] > arr[:, :, 0] + 65) & (arr[:, :, 2] > arr[:, :, 0] + 65)

    fg = ~mask_bg
    for _ in range(2):
        eroded = fg.copy()
        eroded[1:-1, 1:-1] &= fg[:-2, 1:-1] & fg[2:, 1:-1] & fg[1:-1, :-2] & fg[1:-1, 2:]
        fg = eroded

    rgb_clean = arr.copy()
    if is_green:
        max_rb = np.maximum(rgb_clean[:, :, 0], rgb_clean[:, :, 2])
        spill = fg & (rgb_clean[:, :, 1] > max_rb + 6)
        rgb_clean[:, :, 1] = np.where(spill, max_rb, rgb_clean[:, :, 1])

    rgba = np.zeros((h, w, 4), dtype=np.uint8)
    rgba[:, :, :3] = np.clip(rgb_clean, 0, 255).astype(np.uint8)
    rgba[:, :, 3] = np.where(fg, 255, 0)
    return rgba


def split_sheet_3x4(src_path, bg_kind):
    im = Image.open(src_path).convert("RGB")
    rgba = remove_bg_clean_any(im, bg_kind, tol=58)
    alpha = rgba[:, :, 3] > 0

    def find_bands(proj, n_want):
        idx = np.where(proj > 2)[0]
        if len(idx) == 0:
            return [(i * len(proj) // n_want, (i + 1) * len(proj) // n_want) for i in range(n_want)]
        lo, hi = int(idx[0]), int(idx[-1]) + 1
        step = (hi - lo) / n_want
        return [(max(0, int(round(lo + i * step))), min(len(proj), int(round(lo + (i + 1) * step)))) for i in range(n_want)]

    row_bands = find_bands(alpha.sum(axis=1), 4)
    col_bands = find_bands(alpha.sum(axis=0), 3)

    cells = []
    for r0, r1 in row_bands:
        row_cells = []
        for c0, c1 in col_bands:
            sub = rgba[r0:r1, c0:c1]
            ys, xs = np.where(sub[:, :, 3] > 0)
            if len(ys) == 0:
                row_cells.append(np.zeros((16, 16, 4), dtype=np.uint8))
            else:
                row_cells.append(sub[ys.min():ys.max()+1, xs.min():xs.max()+1])
        cells.append(row_cells)
    return cells


def adapt_cell(cell_rgba, target_h=22, width_boost=1.20, head_split=0.45, head_ratio=0.56, max_w=20):
    sh, sw, _ = cell_rgba.shape
    if sh < 4 or sw < 4:
        return np.zeros((target_h, 16, 4), dtype=np.uint8)
    sy = max(2, min(sh - 2, int(round(sh * head_split))))
    th_head = max(4, int(round(target_h * head_ratio)))
    th_body = max(4, target_h - th_head)
    tw = max(11, min(max_w, int(round((sw / sh) * target_h * width_boost))))

    def safe_resize(sub_rgba, out_w, out_h):
        a = sub_rgba[:, :, 3] > 128
        rgb = sub_rgba[:, :, :3].copy()
        filled = a.copy()
        for _ in range(4):
            for dy, dx in ((-1,0),(1,0),(0,-1),(0,1)):
                sh_f = np.roll(filled, (dy, dx), axis=(0, 1))
                sh_c = np.roll(rgb, (dy, dx), axis=(0, 1))
                take = (~filled) & sh_f
                rgb[take] = sh_c[take]
                filled |= take
        im_c = Image.fromarray(rgb, mode="RGB").resize((out_w, out_h), Image.Resampling.BOX)
        im_a = Image.fromarray((a.astype(np.uint8) * 255), mode="L").resize((out_w, out_h), Image.Resampling.BOX)
        out = np.zeros((out_h, out_w, 4), dtype=np.uint8)
        out[:, :, :3] = np.array(im_c)
        out[:, :, 3] = np.where(np.array(im_a) >= 125, 255, 0)
        return out

    comb = np.zeros((target_h, tw, 4), dtype=np.uint8)
    comb[:th_head] = safe_resize(cell_rgba[:sy], tw, th_head)
    comb[th_head:] = safe_resize(cell_rgba[sy:], tw, th_body)
    return comb


def quantize_to_fixed_palette(canvas_rgba, outline_mask, pal16):
    h, w, _ = canvas_rgba.shape
    interior = canvas_rgba[:, :, 3] >= 128
    pal_int = np.array(pal16[3:], dtype=np.float32)
    weights = np.array([2.0, 4.0, 3.0], dtype=np.float32)
    idx_sheet = np.zeros((h, w), dtype=np.uint8)

    rgb = canvas_rgba[:, :, :3].astype(np.float32)
    ys, xs = np.where(interior)
    pts = rgb[ys, xs]
    diff = pts[:, None, :] - pal_int[None, :, :]
    dist = np.sum((diff ** 2) * weights[None, None, :], axis=2)
    idx_sheet[ys, xs] = np.argmin(dist, axis=1).astype(np.uint8) + 3
    idx_sheet[outline_mask == 1] = 1
    idx_sheet[outline_mask == 2] = 2
    return idx_sheet


def save_4bpp(idx_sheet, pal16, out_path):
    im_out = Image.fromarray(idx_sheet, mode="P")
    flat = []
    for i in range(16):
        flat.extend(snap_rgb555(pal16[i]))
    flat.extend([0] * (768 - len(flat)))
    im_out.putpalette(flat)
    im_out.info["transparency"] = 0
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    im_out.save(out_path, transparency=0)
    return im_out.convert("RGBA")


def build_char_v8(src_path, bg_kind, out_path, pal16, target_h=22, width_boost=1.20,
                  head_split=0.45, head_ratio=0.56, max_w=20, pre_hook=None, post_hook=None):
    cells = split_sheet_3x4(src_path, bg_kind)
    canvas = np.zeros((128, 96, 4), dtype=np.uint8)
    outline_mask = np.zeros((128, 96), dtype=np.uint8)

    for r in range(4):
        for c in range(3):
            chibi = adapt_cell(cells[r][c], target_h=target_h, width_boost=width_boost,
                               head_split=head_split, head_ratio=head_ratio, max_w=max_w)
            ch, cw, _ = chibi.shape
            bob = -1 if c != 1 else 0
            x0 = 15 - ((cw - 1) // 2)
            y0 = 29 - ch + bob

            tile = np.zeros((32, 32, 4), dtype=np.uint8)
            for yy in range(ch):
                for xx in range(cw):
                    if chibi[yy, xx, 3] >= 128:
                        ty, tx = y0 + yy, x0 + xx
                        if 1 <= ty <= 30 and 1 <= tx <= 30:
                            tile[ty, tx] = chibi[yy, xx]

            if pre_hook is not None:
                pre_hook(tile, r, c, bob)

            opaque = tile[:, :, 3] >= 128
            for ty in range(1, 31):
                for tx in range(1, 31):
                    if opaque[ty, tx]:
                        nbrs = int(opaque[ty-1, tx]) + int(opaque[ty+1, tx]) + int(opaque[ty, tx-1]) + int(opaque[ty, tx+1])
                        if nbrs == 0:
                            tile[ty, tx] = (0, 0, 0, 0); opaque[ty, tx] = False

            ys_op = np.where(opaque)[0]
            top_y = int(ys_op.min()) if len(ys_op) else 7
            om = np.zeros((32, 32), dtype=np.uint8)
            for ty in range(1, 31):
                for tx in range(1, 31):
                    if not opaque[ty, tx]:
                        if opaque[ty-1, tx] or opaque[ty+1, tx] or opaque[ty, tx-1] or opaque[ty, tx+1]:
                            om[ty, tx] = 2 if ty <= top_y + 3 else 1

            canvas[r*32:(r+1)*32, c*32:(c+1)*32] = tile
            outline_mask[r*32:(r+1)*32, c*32:(c+1)*32] = om

    idx_sheet = quantize_to_fixed_palette(canvas, outline_mask, pal16)
    if post_hook is not None:
        for r in range(4):
            for c in range(3):
                bob = -1 if c != 1 else 0
                t = idx_sheet[r*32:(r+1)*32, c*32:(c+1)*32]
                post_hook(t, r, c, bob)

    return save_4bpp(idx_sheet, pal16, out_path)


def make_standard_eye_hook(skin_hi=6, skin_sh=7, white_idx=8, sclera_idx=9, iris_idx=15,
                           hair_keep=(3, 4, 5), ey_base=16, left_eye=True, right_eye=True,
                           clean_feet=True, extra_fn=None):
    """Universal Game Freak Lucas/Dawn exact 1x2 Platinum eye hook (x=12..13 & x=17..18, 3px gap!)."""
    def hook(t, r, c, bob):
        ey = ey_base + bob
        if r == 0:  # DOWN
            for y in range(ey, ey + 3):
                for x in range(12, 19):
                    if t[y, x] not in hair_keep and t[y, x] != 0:
                        t[y, x] = skin_hi if y < ey + 2 else (skin_sh if x in (12, 18) else skin_hi)
            if left_eye:
                t[ey,     12] = sclera_idx; t[ey,     13] = iris_idx
                t[ey + 1, 12] = white_idx;  t[ey + 1, 13] = 1
            if right_eye:
                t[ey,     17] = iris_idx;   t[ey,     18] = sclera_idx
                t[ey + 1, 17] = 1;          t[ey + 1, 18] = white_idx
            if clean_feet and c == 1:
                t[29, 15] = 0
        elif r == 2 and left_eye:  # LEFT profile
            skin_xs = [x for x in range(9, 16) if t[ey + 1, x] in (skin_hi, skin_sh) or t[ey, x] in (skin_hi, skin_sh)]
            if skin_xs:
                ex = min(skin_xs) + 1
                t[ey,     ex] = iris_idx; t[ey,     ex + 1] = sclera_idx
                t[ey + 1, ex] = 1;        t[ey + 1, ex + 1] = white_idx
        elif r == 3 and right_eye:  # RIGHT profile
            skin_xs = [x for x in range(15, 22) if t[ey + 1, x] in (skin_hi, skin_sh) or t[ey, x] in (skin_hi, skin_sh)]
            if skin_xs:
                ex = max(skin_xs) - 1
                t[ey,     ex] = iris_idx; t[ey,     ex - 1] = sclera_idx
                t[ey + 1, ex] = 1;        t[ey + 1, ex - 1] = white_idx
        if extra_fn is not None:
            extra_fn(t, r, c, bob, ey)
    return hook


# =============================================================================
# Build All 9 Remaining Custom Overworld Sprites in Exact v8 Official Platinum Style!
# =============================================================================
def build_all_remaining():
    results = {}

    # 1. ZERO (Drakengard 3 — Pure cool silver-white hair/cape, black bow, Intoner flower over RIGHT eye, PINK left eye!)
    pal_zero = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & black bow/boots/prosthetic
        (104, 108, 128),  # 2: cool silver-slate crown outline
        (164, 168, 184),  # 3: silver-white hair & cape shadow
        (220, 224, 236),  # 4: cool silver-white hair & dress mid (zero peach bleed on back hair!)
        (252, 252, 255),  # 5: pure snow-white hair/cape/flower highlight!
        (255, 212, 188),  # 6: warm peach skin light (cleanly distinct from cool white hair!)
        (216, 152, 128),  # 7: warm peach skin shade
        (248, 248, 255),  # 8: eye white sparkle
        (156, 164, 192),  # 9: eye sclera
        (44, 42, 56),     # 10 (A): dark charcoal metallic prosthetic arm & ribbon shadow
        (88, 86, 104),    # 11 (B): gunmetal prosthetic highlight & dress filigree
        (196, 192, 198),  # 12 (C): silver-pearl dress trim
        (244, 148, 184),  # 13 (D): soft rose-pink Intoner flower petal center!
        (140, 142, 158),  # 14 (E): cool slate cape underside
        (216, 48, 128),   # 15 (F): Zero's iconic vibrant PINK left eye!
    ]
    def zero_pre(tile, r, c, bob):
        # Keep Zero's back hair & cape cool snow-white (prevent warm JPEG yellowing on UP frames!)
        if r == 1:
            for y in range(6 + bob, 28 + bob):
                for x in range(4, 28):
                    if tile[y, x, 3] >= 128:
                        R, G, B = int(tile[y, x, 0]), int(tile[y, x, 1]), int(tile[y, x, 2])
                        if (R + G + B) / 3.0 >= 165:
                            lum = min(252, int((R + G + B) / 3.0))
                            tile[y, x] = (lum, lum, min(255, lum + 6), 255)

    def zero_extra(t, r, c, bob, ey):
        if r == 0:
            # Crisp iconic Intoner white flower w/ soft pink center over RIGHT eye (viewer's left x=11..14)
            t[ey - 1, 12] = 5;  t[ey - 1, 13] = 5
            t[ey,     11] = 5;  t[ey,     12] = 13; t[ey,     13] = 5
            t[ey + 1, 11] = 3;  t[ey + 1, 12] = 5;  t[ey + 1, 13] = 3
            # Make Zero's visible PINK left eye (viewer's right x=17..18) crisp and unmistakable!
            t[ey,     17] = 15; t[ey,     18] = 9
            t[ey + 1, 17] = 1;  t[ey + 1, 18] = 8
        elif r == 2:  # LEFT profile (showing her LEFT side = visible PINK eye!)
            skin_xs = [x for x in range(9, 16) if t[ey + 1, x] in (6, 7) or t[ey, x] in (6, 7)]
            ex = (min(skin_xs) + 1) if skin_xs else 12
            t[ey,     ex] = 15; t[ey,     ex + 1] = 9
            t[ey + 1, ex] = 1;  t[ey + 1, ex + 1] = 8
        elif r == 3:  # RIGHT profile (showing her RIGHT side = iconic white/pink Intoner flower!)
            t[ey - 1, 18] = 5; t[ey, 18] = 13; t[ey, 19] = 5; t[ey + 1, 18] = 5

    results["Zero"] = build_char_v8(
        os.path.join(BRAIN, "zero_platinum_chibi_sheet_v3_1797178913313.jpg"), "magenta",
        os.path.join(CUSTOM, "zero", "zero_overworld_sheet_32x32.png"),
        pal_zero, target_h=22, width_boost=1.22, head_split=0.45, head_ratio=0.55,
        pre_hook=zero_pre,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5), left_eye=False, right_eye=False, extra_fn=zero_extra)
    )

    # 2. AIZEN SOSUKE (TYBW Out of Chair — Brown swept hair, black eyepatch over RIGHT eye, black/white coat!)
    pal_aizen = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & black TYBW robe/eyepatch
        (68, 40, 28),     # 2: deep chestnut hair crown outline
        (104, 62, 44),    # 3: Aizen chestnut-brown hair shadow
        (144, 88, 60),    # 4: Aizen chestnut-brown hair mid
        (188, 126, 92),   # 5: warm hair crown highlight
        (255, 222, 200),  # 6: fair skin light
        (216, 160, 132),  # 7: skin shade
        (248, 248, 255),  # 8: pure white TYBW shoulder shroud/stripe & eye sparkle
        (156, 164, 184),  # 9: sclera & shroud shadow
        (40, 42, 54),     # 10 (A): charcoal-black TYBW seal coat highlight
        (68, 72, 92),     # 11 (B): coat fold highlight
        (204, 208, 224),  # 12 (C): light cool gray shroud mid
        (116, 120, 140),  # 13 (D): cool gray shroud fold
        (80, 44, 32),     # 14 (E): deep warm brown shadow
        (112, 68, 44),    # 15 (F): Aizen's sharp amber-brown visible eye!
    ]
    def aizen_extra(t, r, c, bob, ey):
        if r == 0:
            # Crisp TYBW black eyepatch covering right eye (viewer's left x=11..14)!
            t[ey,     11] = 10; t[ey,     12] = 1; t[ey,     13] = 1; t[ey,     14] = 10
            t[ey + 1, 12] = 1;  t[ey + 1, 13] = 1
        elif r == 2:  # LEFT profile: black eyepatch side!
            t[ey, 11] = 1; t[ey, 12] = 1; t[ey + 1, 11] = 1; t[ey + 1, 12] = 10

    results["Aizen"] = build_char_v8(
        os.path.join(BRAIN, "aizen_platinum_overworld_v4_refined_1797179731454.jpg"), "magenta",
        os.path.join(CUSTOM, "aizen", "aizen_overworld_sheet_32x32.png"),
        pal_aizen, target_h=22, width_boost=1.20, head_split=0.44, head_ratio=0.55,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5), left_eye=False, right_eye=True, extra_fn=aizen_extra)
    )

    # 3. RUKIA KUCHIKI (Lt. 13 — Jet-black bob w/ indigo highlight + signature center strand + black shihakusho + white armband!)
    pal_rukia = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & pupil
        (32, 34, 52),     # 2: deep blue-black hair crown outline
        (44, 48, 72),     # 3: jet-black hair shadow (distinct from pure black outline!)
        (64, 70, 102),    # 4: blue-black hair mid
        (100, 108, 148),  # 5: silky blue-indigo Platinum hair crown highlight!
        (255, 222, 206),  # 6: pale fair skin light
        (216, 160, 140),  # 7: fair skin shade
        (248, 248, 255),  # 8: pure white juban collar, Lt. armband, obi & eye glint!
        (164, 172, 204),  # 9: soft sclera & white cloth shade
        (32, 32, 42),     # 10 (A): black shihakusho dark
        (56, 56, 72),     # 11 (B): black shihakusho fold highlight
        (84, 86, 108),    # 12 (C): shihakusho edge highlight
        (188, 196, 220),  # 13 (D): pale silver-blue armband/tabi shade
        (140, 100, 88),   # 14 (E): warm sandal strap accent
        (88, 76, 152),    # 15 (F): Rukia's iconic deep violet-indigo eyes!
    ]
    def rukia_extra(t, r, c, bob, ey):
        if r == 0:
            # Iconic single center hair strand hanging down between Rukia's eyes (x=15)!
            t[ey - 1, 15] = 3
            t[ey,     15] = 3

    results["Rukia"] = build_char_v8(
        os.path.join(BRAIN, "rukia_platinum_overworld_v4_1797179744967.jpg"), "magenta",
        os.path.join(CUSTOM, "rukia", "rukia_overworld_sheet_32x32.png"),
        pal_rukia, target_h=22, width_boost=1.20, head_split=0.45, head_ratio=0.55,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5), extra_fn=rukia_extra)
    )

    # 4. RINA TENNOJI (IDOL LED FORM — Sakura-pink hair + glowing cyan/pink digital LED visor + white/cyan/pink idol costume!)
    pal_rina_idol = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline
        (124, 48, 84),    # 2: sakura-plum hair crown outline
        (192, 88, 136),   # 3: sakura-pink hair shadow
        (240, 144, 184),  # 4: sakura-pink hair mid
        (255, 204, 228),  # 5: bright sakura-pink crown highlight
        (255, 222, 204),  # 6: fair skin light
        (220, 160, 136),  # 7: fair skin shade
        (248, 250, 255),  # 8: pure white idol dress & LED visor housing!
        (172, 188, 216),  # 9: cool white dress shadow & visor trim
        (48, 64, 108),    # 10 (A): dark cyber-navy LED screen backing!
        (64, 212, 244),   # 11 (B): GLOWING NEON CYAN digital Rina-chan LED & idol trim!
        (148, 244, 255),  # 12 (C): bright cyan LED highlight!
        (244, 88, 164),   # 13 (D): glowing neon pink LED blush & idol bow!
        (108, 124, 188),  # 14 (E): idol skirt periwinkle-blue mid
        (68, 88, 152),    # 15 (F): idol skirt blue shade
    ]
    def rina_idol_post(t, r, c, bob):
        # Crisp glowing digital LED Rina-chan Board visor on DOWN frames (keeping her iconic idol mask!)
        if r == 0:
            ey = 15 + bob
            for y in range(ey, ey + 4):
                for x in range(12, 19):
                    t[y, x] = 8  # crisp bright white digital visor faceplate
            # Glowing cyan LED eyes + cute pink LED blush + cyan LED smile!
            t[ey + 1, 13] = 11; t[ey + 1, 17] = 11
            t[ey + 2, 12] = 13; t[ey + 2, 14] = 11; t[ey + 2, 15] = 10; t[ey + 2, 16] = 11; t[ey + 2, 18] = 13
            # Thin cyan top rim of digital visor
            for x in range(12, 19):
                t[ey, x] = 11 if x in (12, 18) else 12
            if c == 1:
                t[29, 15] = 0

    results["Rina Idol"] = build_char_v8(
        os.path.join(BRAIN, "rina_idol_overworld_v4_1797179849727.jpg"), "green",
        os.path.join(CUSTOM, "rina", "rina_idol_overworld_sheet_32x32.png"),
        pal_rina_idol, target_h=22, width_boost=1.22, head_split=0.45, head_ratio=0.56,
        post_hook=rina_idol_post
    )

    # 5. YOHANE / YOSHIKO TSUSHIMA (Parhelion — Dark indigo-blue hair w/ side bun + dark/crimson/gold Parhelion outfit!)
    pal_yohane = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & pupil
        (32, 40, 68),     # 2: deep midnight-indigo hair crown outline
        (48, 64, 98),     # 3: Yohane slate-blue hair shadow
        (72, 96, 136),    # 4: Yohane iconic slate-indigo hair mid
        (116, 144, 188),  # 5: silky slate-blue Platinum crown highlight!
        (255, 222, 204),  # 6: fair skin light
        (216, 158, 136),  # 7: fair skin shade
        (248, 248, 255),  # 8: pure white collar/frills & eye sparkle
        (164, 172, 200),  # 9: soft sclera & frill shadow
        (36, 36, 52),     # 10 (A): dark navy-black Parhelion cloak/boots
        (68, 60, 88),     # 11 (B): dark cloak fold highlight
        (156, 36, 64),    # 12 (C): Parhelion crimson-red trim & ribbon!
        (212, 168, 76),   # 13 (D): Parhelion antique gold clasps & trim!
        (244, 212, 128),  # 14 (E): bright gold accent
        (184, 48, 92),    # 15 (F): Yohane's iconic crimson-magenta eyes!
    ]
    results["Yohane"] = build_char_v8(
        os.path.join(BRAIN, "yohane_platinum_overworld_v4_1797179871591.jpg"), "green",
        os.path.join(CUSTOM, "yohane", "yohane_overworld_sheet_32x32.png"),
        pal_yohane, target_h=22, width_boost=1.22, head_split=0.45, head_ratio=0.55,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5))
    )

    # 6. SUISEI HOSHIMACHI (Default — Comet-blue hair + dark beret + gold stars + blue/white plaid idol outfit!)
    pal_suisei = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & pupil
        (36, 68, 128),    # 2: deep comet-blue crown/beret outline
        (56, 108, 184),   # 3: Suisei comet-blue hair shadow
        (92, 156, 232),   # 4: Suisei bright comet-blue hair mid!
        (156, 208, 255),  # 5: silky sky-blue Platinum crown highlight!
        (255, 222, 204),  # 6: fair skin light
        (218, 160, 136),  # 7: skin shade
        (248, 250, 255),  # 8: crisp white blouse/gloves & eye sparkle!
        (172, 184, 216),  # 9: cool sclera & blouse shade
        (36, 44, 72),     # 10 (A): dark navy beret, jacket & boots
        (64, 78, 120),    # 11 (B): navy jacket/plaid highlight
        (232, 188, 72),   # 12 (C): Suisei signature gold star brooch & trim!
        (255, 228, 128),  # 13 (D): bright gold star highlight
        (132, 148, 196),  # 14 (E): plaid skirt steel-blue mid
        (44, 116, 212),   # 15 (F): Suisei's vibrant sapphire-blue eyes!
    ]
    results["Suisei"] = build_char_v8(
        os.path.join(BRAIN, "suisei_platinum_overworld_v4_1797179963177.jpg"), "magenta",
        os.path.join(CUSTOM, "suisei", "suisei_overworld_sheet_32x32.png"),
        pal_suisei, target_h=22, width_boost=1.22, head_split=0.46, head_ratio=0.56,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5,10,11))
    )

    # 7. MAYA FEY (Ace Attorney T&T — Jet-black hair w/ topknot + purple/lavender Kurain robes + pink/green magatama!)
    pal_maya = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & pupil
        (32, 32, 48),     # 2: deep blue-black hair crown outline
        (48, 48, 68),     # 3: jet-black hair shadow
        (72, 72, 98),     # 4: charcoal-black hair mid
        (108, 108, 140),  # 5: silky dark Platinum hair highlight!
        (255, 220, 200),  # 6: warm skin light
        (218, 158, 132),  # 7: skin shade
        (248, 248, 255),  # 8: crisp white collar/socks & eye sparkle
        (164, 168, 196),  # 9: sclera & white shade
        (88, 44, 116),    # 10 (A): Kurain deep royal purple robe dark
        (136, 72, 168),   # 11 (B): Kurain purple acolyte robe mid!
        (184, 120, 212),  # 12 (C): lavender robe highlight & sleeve trim!
        (228, 112, 156),  # 13 (D): Maya's iconic pink/magenta sash & hair beads!
        (80, 188, 128),   # 14 (E): glowing jade-green Magatama bead!
        (56, 56, 92),     # 15 (F): Maya's bright dark-indigo eyes!
    ]
    results["Maya"] = build_char_v8(
        os.path.join(BRAIN, "maya_platinum_overworld_v4_1797179963968.jpg"), "green",
        os.path.join(CUSTOM, "maya", "maya_overworld_sheet_32x32.png"),
        pal_maya, target_h=23, width_boost=1.28, head_split=0.49, head_ratio=0.58,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5), ey_base=17)
    )

    # 8. LIVE☆TWIN KI-SIKIL (Hot-pink twin-tails + cream-gold devil horns + pink hoodie + crimson top + bright GREEN eyes!)
    pal_kisikil = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & pupil
        (140, 32, 84),    # 2: deep hot-pink crown outline
        (196, 52, 116),   # 3: vibrant pink hair/jacket shadow
        (244, 96, 156),   # 4: Ki-sikil signature vibrant pink hair & hoodie!
        (255, 168, 204),  # 5: silky bright pink highlight!
        (255, 222, 204),  # 6: fair skin light
        (220, 160, 134),  # 7: skin shade
        (248, 248, 255),  # 8: pure white wing-clips/trim & eye sparkle
        (168, 180, 204),  # 9: sclera & white shade
        (232, 196, 116),  # 10 (A): Ki-sikil's signature cream-gold devil horn clips!
        (255, 232, 164),  # 11 (B): bright gold hair streak & horn highlight!
        (188, 28, 52),    # 12 (C): crimson red crop top & sneaker accent!
        (48, 44, 60),     # 13 (D): dark shorts & collar
        (112, 224, 104),  # 14 (E): neon lime-green zipper/sneaker accent!
        (48, 176, 88),    # 15 (F): Ki-sikil's iconic bright EMERALD-GREEN eyes!
    ]
    results["Ki-sikil"] = build_char_v8(
        os.path.join(BRAIN, "livetwin_kisikil_overworld_v4_1797179919352.jpg"), "cyan",
        os.path.join(CUSTOM, "twins", "livetwin_kisikil_overworld_32x32.png"),
        pal_kisikil, target_h=22, width_boost=1.24, head_split=0.47, head_ratio=0.56, max_w=22,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5,10,11))
    )

    # 9. LIVE☆TWIN LIL-LA (Aqua-blue hair w/ gold streaks + big white beret + royal blue jacket + white dress + violet eyes!)
    pal_lilla = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: Platinum near-black outline & pupil
        (44, 96, 136),    # 2: deep aqua-blue crown/beret outline
        (68, 152, 204),   # 3: aqua hair shadow
        (116, 204, 240),  # 4: Lil-la signature bright aqua-cyan hair!
        (184, 236, 255),  # 5: pale sky-aqua highlight!
        (255, 222, 206),  # 6: fair skin light
        (220, 160, 138),  # 7: skin shade
        (250, 250, 255),  # 8: pure white big beret, frilled dress & eye sparkle!
        (172, 184, 212),  # 9: cool beret/dress shadow & sclera
        (40, 72, 164),    # 10 (A): royal blue oversized jacket dark
        (68, 116, 220),   # 11 (B): royal blue jacket mid!
        (244, 208, 84),   # 12 (C): Lil-la's signature golden-yellow hair streaks!
        (44, 46, 72),     # 13 (D): dark navy beret band & bow
        (124, 188, 196),  # 14 (E): shark plushie teal accent!
        (116, 76, 168),   # 15 (F): Lil-la's iconic lavender-violet eyes!
    ]
    results["Lil-la"] = build_char_v8(
        os.path.join(BRAIN, "livetwin_lilla_overworld_v4_1797179921626.jpg"), "magenta",
        os.path.join(CUSTOM, "twins", "livetwin_lilla_overworld_32x32.png"),
        pal_lilla, target_h=22, width_boost=1.22, head_split=0.47, head_ratio=0.56, max_w=21,
        post_hook=make_standard_eye_hook(iris_idx=15, hair_keep=(3,4,5,8,12))
    )

    # Also load our already-approved v8 Rina (Shy), Devola, Popola for the full 12-character audit sheets!
    results["Rina (Shy)"] = Image.open(os.path.join(CUSTOM, "rina", "rina_shy_overworld_sheet_32x32.png")).convert("RGBA")
    results["Devola"]     = Image.open(os.path.join(CUSTOM, "devola_popola", "devola_overworld_sheet_32x32.png")).convert("RGBA")
    results["Popola"]     = Image.open(os.path.join(CUSTOM, "devola_popola", "popola_overworld_sheet_32x32.png")).convert("RGBA")

    # Render TWO clean 4x zoomed visual audit boards (Part 1 & Part 2) beside REAL Lucas & Dawn!
    real_lucas = Image.open(os.path.join(REFS_DIR, "90_pl_boy01c.png")).convert("RGBA")
    real_dawn  = Image.open(os.path.join(REFS_DIR, "91_pl_girl01c.png")).convert("RGBA")

    def render_board(rows_list, out_png):
        scale = 4
        picks = [(0,1),(0,0),(1,1),(1,0),(2,1),(2,0),(3,1),(3,0)]
        W = 150 + len(picks) * 32 * scale
        H = 28 + len(rows_list) * 32 * scale
        board = Image.new("RGBA", (W, H), (44, 52, 62, 255))
        draw = ImageDraw.Draw(board)
        labels = ["D-Idle", "D-Walk", "U-Idle", "U-Walk", "L-Idle", "L-Walk", "R-Idle", "R-Walk"]
        for i, lb in enumerate(labels):
            draw.text((150 + i*32*scale + 36, 8), lb, fill=(210, 220, 235, 255))
        for r, (title, sheet) in enumerate(rows_list):
            y0 = 28 + r * 32 * scale
            col_txt = (225, 225, 235, 255) if title.startswith("REAL") else (120, 235, 180, 255)
            draw.text((10, y0 + 50), title, fill=col_txt)
            for c, (sr, sc) in enumerate(picks):
                x0 = 150 + c * 32 * scale
                bg_c = (120, 214, 124, 255) if c < 4 else (176, 134, 92, 255)
                draw.rectangle([x0+2, y0+2, x0+32*scale-3, y0+32*scale-3], fill=bg_c)
                draw.line([x0+2, y0+29*scale, x0+32*scale-3, y0+29*scale], fill=(96, 160, 100, 255))
                crop = sheet.crop((sc*32, sr*32, (sc+1)*32, (sr+1)*32)).resize((32*scale, 32*scale), Image.Resampling.NEAREST)
                board.paste(crop, (x0, y0), crop)
        board.save(out_png)
        print("Saved:", out_png)

    part1 = [
        ("REAL: Lucas",  real_lucas),
        ("REAL: Dawn",   real_dawn),
        ("v8: Zero",     results["Zero"]),
        ("v8: Aizen",    results["Aizen"]),
        ("v8: Rukia",    results["Rukia"]),
        ("v8: Rina Idol",results["Rina Idol"]),
        ("v8: Yohane",   results["Yohane"]),
    ]
    part2 = [
        ("REAL: Lucas",  real_lucas),
        ("v8: Suisei",   results["Suisei"]),
        ("v8: Maya",     results["Maya"]),
        ("v8: Ki-sikil", results["Ki-sikil"]),
        ("v8: Lil-la",   results["Lil-la"]),
        ("v8: Rina Shy", results["Rina (Shy)"]),
        ("v8: Devola",   results["Devola"]),
        ("v8: Popola",   results["Popola"]),
    ]
    render_board(part1, os.path.join(SCRATCH, "all_cast_platinum_v8_part1.png"))
    render_board(part2, os.path.join(SCRATCH, "all_cast_platinum_v8_part2.png"))
    print("ALL 12/12 CUSTOM OVERWORLD SHEETS BUILT IN v8 OFFICIAL-GRADE PLATINUM FORMAT!")


if __name__ == "__main__":
    build_all_remaining()
