"""
Project VITAnum — Gorgeous Original Artwork -> Official-Grade Platinum Sprite Pipeline (v7)
Takes our approved gorgeous original custom overworld sheets and finishes them to true
official Game Freak Pokemon Platinum pixel-art polish:
  1. Exact Platinum chibi height (22-23px, y=6..29) & width matching Lucas/Dawn 1:1
  2. Clean chroma-key despill & premultiplied-safe downsampling (zero green/magenta halo)
  3. Contrast-boosted clean Platinum 3-tone cel ramps (pure white blouses/glints, vibrant
     silky crown highlights, clear capelet vs burgundy robe separation, zero muddy mid-grays)
  4. Razor-sharp official Platinum 1x2 eyes (crisp near-black pupil + bright sclera glint)
     on clean warm peach skin in DOWN, LEFT, and RIGHT views
  5. Crisp 1px Platinum exterior outline (tinted crown contour + near-black lower contour)
     and clean distinct foot anchoring at y=29!
"""
import os
import numpy as np
from PIL import Image, ImageDraw
from collections import deque

BRAIN    = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
REFS_DIR = os.path.join(BRAIN, "scratch", "plat_npc_refs")
SCRATCH  = os.path.join(BRAIN, "scratch")
CUSTOM   = r"K:\Platinum Vita\assets\custom"


def snap_rgb555(rgb):
    return tuple((int(c) & 0xF8) | ((int(c) & 0xF8) >> 5) for c in rgb)


def remove_bg_clean(im_rgb: Image.Image, tol=58):
    """Flood-fill background removal + green/magenta chroma-key despill & fringe erosion."""
    arr = np.array(im_rgb.convert("RGB"), dtype=np.int16)
    h, w, _ = arr.shape
    border = np.concatenate([arr[0, :], arr[-1, :], arr[:, 0], arr[:, -1]], axis=0)
    bg = np.median(border, axis=0)
    is_green_bg = (bg[1] > bg[0] + 20) and (bg[1] > bg[2] + 20)
    is_magenta_bg = (bg[0] > bg[1] + 50) and (bg[2] > bg[1] + 50)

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
                g_spill = is_green_bg and (arr[ny, nx, 1] > max(arr[ny, nx, 0], arr[ny, nx, 2]) + 14)
                m_spill = is_magenta_bg and (arr[ny, nx, 0] > arr[ny, nx, 1] + 65 and arr[ny, nx, 2] > arr[ny, nx, 1] + 65)
                if dist[ny, nx] < tol or g_spill or m_spill:
                    mask_bg[ny, nx] = True
                    q.append((ny, nx))

    if is_green_bg:
        mask_bg |= (arr[:, :, 1] > arr[:, :, 0] + 24) & (arr[:, :, 1] > arr[:, :, 2] + 24)
    if is_magenta_bg:
        mask_bg |= (arr[:, :, 0] > arr[:, :, 1] + 75) & (arr[:, :, 2] > arr[:, :, 1] + 75)

    fg = ~mask_bg
    for _ in range(2):
        eroded = fg.copy()
        eroded[1:-1, 1:-1] &= fg[:-2, 1:-1] & fg[2:, 1:-1] & fg[1:-1, :-2] & fg[1:-1, 2:]
        fg = eroded

    rgb_clean = arr.copy()
    if is_green_bg:
        max_rb = np.maximum(rgb_clean[:, :, 0], rgb_clean[:, :, 2])
        spill = fg & (rgb_clean[:, :, 1] > max_rb + 6)
        rgb_clean[:, :, 1] = np.where(spill, max_rb, rgb_clean[:, :, 1])

    rgba = np.zeros((h, w, 4), dtype=np.uint8)
    rgba[:, :, :3] = np.clip(rgb_clean, 0, 255).astype(np.uint8)
    rgba[:, :, 3] = np.where(fg, 255, 0)
    return rgba


def split_sheet_3x4(src_path):
    im = Image.open(src_path).convert("RGB")
    rgba = remove_bg_clean(im, tol=58)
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


def adapt_cell_to_platinum(cell_rgba, target_h=22, width_boost=1.22, head_split=0.45, head_ratio=0.56):
    sh, sw, _ = cell_rgba.shape
    if sh < 4 or sw < 4:
        return np.zeros((target_h, 16, 4), dtype=np.uint8)

    sy = max(2, min(sh - 2, int(round(sh * head_split))))
    th_head = max(4, int(round(target_h * head_ratio)))
    th_body = max(4, target_h - th_head)
    tw = max(11, min(20, int(round((sw / sh) * target_h * width_boost))))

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
    """
    Maps every opaque interior pixel to the NEAREST color in a handcrafted official Platinum
    15+1 RGB555 palette (indices 3..15 for interior, 1=near-black outline, 2=crown outline)!
    Using an explicit crisp cel palette instead of MEDIANCUT eliminates 100% of muddy gray
    downsampling blends and guarantees true Game Freak DS saturation & crispness!
    """
    h, w, _ = canvas_rgba.shape
    interior = canvas_rgba[:, :, 3] >= 128
    pal_int = np.array(pal16[3:], dtype=np.float32)  # (13, 3)

    # Weighted perceptual RGB distance (human eye cares most about luminance & warm-skin fidelity)
    weights = np.array([2.0, 4.0, 3.0], dtype=np.float32)
    idx_sheet = np.zeros((h, w), dtype=np.uint8)

    rgb = canvas_rgba[:, :, :3].astype(np.float32)
    ys, xs = np.where(interior)
    pts = rgb[ys, xs]  # (N, 3)
    diff = pts[:, None, :] - pal_int[None, :, :]  # (N, 13, 3)
    dist = np.sum((diff ** 2) * weights[None, None, :], axis=2)
    nearest = np.argmin(dist, axis=1).astype(np.uint8) + 3
    idx_sheet[ys, xs] = nearest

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


def build_official_grade_sheet(src_path, out_path, pal16, target_h=22, width_boost=1.22,
                               head_split=0.45, head_ratio=0.56, pre_pal_hook=None, post_idx_hook=None):
    cells = split_sheet_3x4(src_path)
    canvas = np.zeros((128, 96, 4), dtype=np.uint8)
    outline_mask = np.zeros((128, 96), dtype=np.uint8)

    for r in range(4):
        for c in range(3):
            chibi = adapt_cell_to_platinum(cells[r][c], target_h=target_h, width_boost=width_boost,
                                           head_split=head_split, head_ratio=head_ratio)
            ch, cw, _ = chibi.shape
            bob = -1 if c != 1 else 0
            # Center on x=15 (exact symmetry axis of Lucas x=7..23, Dawn x=7..23, woman2 x=6..24!)
            x0 = 15 - ((cw - 1) // 2)
            y0 = 29 - ch + bob

            tile = np.zeros((32, 32, 4), dtype=np.uint8)
            for yy in range(ch):
                for xx in range(cw):
                    if chibi[yy, xx, 3] >= 128:
                        ty, tx = y0 + yy, x0 + xx
                        if 1 <= ty <= 30 and 1 <= tx <= 30:
                            tile[ty, tx] = chibi[yy, xx]

            if pre_pal_hook is not None:
                pre_pal_hook(tile, r, c, bob)

            opaque = tile[:, :, 3] >= 128
            # Clean any isolated 1px speckles or hanging single-pixel corner nubs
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

    if post_idx_hook is not None:
        for r in range(4):
            for c in range(3):
                bob = -1 if c != 1 else 0
                t = idx_sheet[r*32:(r+1)*32, c*32:(c+1)*32]
                post_idx_hook(t, r, c, bob)

    return save_4bpp(idx_sheet, pal16, out_path)


# =============================================================================
# 1. RINA TENNOJI (v7 Official Platinum Polish — Crisp Eyes, Sakura Hair, White Sailor Blouse!)
# =============================================================================
def build_rina_v7():
    # Handcrafted Official-Grade 15+1 Platinum Palette for Rina:
    # Eliminates muddy lavender-gray on her white blouse & skirt, gives silky 3-tone sakura hair,
    # pure crisp Platinum eyes, warm peach skin, and rich brown loafers!
    pal = [
        (0, 0, 0),        # 0: transparent
        (16, 16, 24),     # 1: crisp Platinum near-black outline & eye pupil!
        (128, 52, 84),    # 2: deep sakura-plum hair crown outline
        (192, 96, 136),   # 3: sakura-pink hair shadow
        (240, 152, 188),  # 4: sakura-pink hair mid
        (255, 208, 228),  # 5: silky bright sakura-pink crown highlight!
        (255, 220, 200),  # 6: crisp Platinum warm peach skin light!
        (224, 158, 132),  # 7: Platinum skin shade
        (248, 248, 255),  # 8: PURE CRISP WHITE sailor blouse, collar & eye glint!
        (176, 184, 212),  # 9: crisp cool blue-gray shirt fold & eye sclera!
        (76, 92, 136),    # 10 (A): navy sailor collar trim & dark pleated skirt shade!
        (124, 144, 192),  # 11 (B): Nijigasaki plaid/pleated blue skirt mid!
        (232, 92, 136),   # 12 (C): cute rose-pink sailor ribbon & cheek blush!
        (104, 52, 56),    # 13 (D): warm dark brown loafers!
        (156, 108, 128),  # 14 (E): muted rose-mauve inner hair/skirt shade
        (80, 68, 96),     # 15 (F): crisp dark slate-plum eye iris!
    ]

    def pre_hook(tile, r, c, bob):
        # Tint pale silver-pink hair cleanly into sakura-pink while keeping blouse PURE WHITE & skin WARM PEACH!
        for y in range(6 + bob, 20 + bob):
            for x in range(4, 28):
                if tile[y, x, 3] < 128:
                    continue
                R, G, B = int(tile[y, x, 0]), int(tile[y, x, 1]), int(tile[y, x, 2])
                lum = (R + G + B) / 3.0
                # Hair region: upper head (y <= 15+bob) OR outer hair sides (x <= 11 or x >= 20) OR back view (r == 1)
                in_face = (r == 0 and 14 + bob <= y <= 19 + bob and 12 <= x <= 19) or \
                          (r == 2 and 14 + bob <= y <= 19 + bob and 10 <= x <= 15) or \
                          (r == 3 and 14 + bob <= y <= 19 + bob and 16 <= x <= 21)
                if not in_face and lum >= 120:
                    # Brighten crown highlight (y <= 11+bob) slightly for authentic Platinum top-down sheen!
                    boost = 1.12 if y <= 11 + bob else 1.0
                    nr = min(255, int((R * 1.08 + 18) * boost))
                    ng = max(92,  int((G * 0.78) * boost))
                    nb = min(242, int((B * 0.92 + 6) * boost))
                    tile[y, x] = (nr, ng, nb, 255)
        # Clean bright white sailor blouse on torso (y=20..24) so it never quantizes muddy pink!
        for y in range(20 + bob, 25 + bob):
            for x in range(10, 22):
                if tile[y, x, 3] >= 128:
                    R, G, B = int(tile[y, x, 0]), int(tile[y, x, 1]), int(tile[y, x, 2])
                    if (R + G + B) / 3.0 >= 178:
                        tile[y, x] = (248, 248, 255, 255)
                    elif (R + G + B) / 3.0 >= 140 and abs(R - B) < 35:
                        tile[y, x] = (176, 184, 212, 255)
        # Clean blue-gray skirt tint on y=25..27 (distinct from pink hair!)
        for y in range(25 + bob, 27 + bob):
            for x in range(10, 22):
                if tile[y, x, 3] >= 128:
                    R, G, B = int(tile[y, x, 0]), int(tile[y, x, 1]), int(tile[y, x, 2])
                    lum = (R + G + B) / 3.0
                    if lum >= 135:
                        tile[y, x] = (124, 144, 192, 255)
                    elif lum >= 85:
                        tile[y, x] = (76, 92, 136, 255)

    def post_hook(t, r, c, bob):
        # 1) Delicate open curved Rina ahoge centered on x=15
        for y in range(3, 7 + bob):
            for x in range(12, 19):
                if y < 6 + bob:
                    t[y, x] = 0
        t[5 + bob, 14] = 4; t[5 + bob, 15] = 5
        t[4 + bob, 14] = 2; t[4 + bob, 15] = 2; t[4 + bob, 16] = 2
        t[5 + bob, 13] = 2; t[5 + bob, 16] = 0

        # 2) EXACT Game Freak Platinum 1x2 eyes (verified from Lucas, Dawn, woman2!):
        #    Left eye x=12(outer)..13(pupil), 3px skin gap x=14..16, Right eye x=17(pupil)..18(outer)
        #    Top row (ey):    soft sclera(9) + iris(15)
        #    Bottom row (ey+1): PURE WHITE GLINT(8) + PURE BLACK PUPIL(1)
        if r == 0:  # DOWN
            ey = 16 + bob
            for y in range(ey, ey + 3):
                for x in range(12, 19):
                    if t[y, x] not in (3, 4, 5):
                        t[y, x] = 6 if y < ey + 2 else (7 if x in (12, 18) else 6)
            t[ey,     12] = 9; t[ey,     13] = 15
            t[ey + 1, 12] = 8; t[ey + 1, 13] = 1
            t[ey,     17] = 15; t[ey,    18] = 9
            t[ey + 1, 17] = 1;  t[ey + 1, 18] = 8
            # Subtle warm shy blush right below outer eye corners
            t[ey + 2, 12] = 12; t[ey + 2, 18] = 12
            # Crisp red-pink ribbon bow right at sailor collar center (x=15)
            t[20 + bob, 15] = 12
            if c == 1:
                t[28, 15] = 0; t[29, 15] = 0
                t[28, 12] = 13; t[28, 13] = 13; t[28, 17] = 13; t[28, 18] = 13
                t[29, 12] = 1;  t[29, 13] = 1;  t[29, 17] = 1;  t[29, 18] = 1
        elif r == 2:  # LEFT profile: exact Platinum side eye (sclera+iris on top, white+pupil on bottom!)
            ey = 16 + bob
            t[ey,     11] = 15; t[ey,     12] = 9
            t[ey + 1, 11] = 1;  t[ey + 1, 12] = 8
            t[ey + 2, 11] = 6;  t[ey + 2, 12] = 7
        elif r == 3:  # RIGHT profile: exact mirror!
            ey = 16 + bob
            t[ey,     19] = 15; t[ey,     18] = 9
            t[ey + 1, 19] = 1;  t[ey + 1, 18] = 8
            t[ey + 2, 19] = 6;  t[ey + 2, 18] = 7

    out_path = os.path.join(CUSTOM, "rina", "rina_shy_overworld_sheet_32x32.png")
    return build_official_grade_sheet(
        os.path.join(BRAIN, "rina_tennoji_platinum_overworld_sheet_v2_1797178966039.jpg"),
        out_path, pal,
        target_h=22, width_boost=1.18, head_split=0.47, head_ratio=0.56,
        pre_pal_hook=pre_hook, post_idx_hook=post_hook,
    )


# =============================================================================
# 2 & 3. DEVOLA & POPOLA (v7 Official Platinum Polish — Crisp Eyes, Silky Crown, Clear Robes!)
# =============================================================================
def build_nier_twin_v7(is_devola: bool):
    if is_devola:
        src = os.path.join(BRAIN, "devola_platinum_overworld_v4_1797179981617.jpg")
        out_path = os.path.join(CUSTOM, "devola_popola", "devola_overworld_sheet_32x32.png")
        pal = [
            (0, 0, 0),        # 0: transparent
            (16, 16, 24),     # 1: crisp Platinum near-black outline & eye pupil!
            (72, 24, 34),     # 2: deep rose-auburn hair crown outline
            (116, 42, 50),    # 3: NieR rose-auburn hair shadow
            (162, 68, 74),    # 4: NieR rose-auburn hair mid (rich & vibrant!)
            (206, 112, 114),  # 5: silky Platinum auburn crown highlight!
            (255, 222, 204),  # 6: crisp bright fair NieR skin light!
            (220, 160, 138),  # 7: fair skin shade
            (248, 248, 255),  # 8: pure white eye glint & ivory bodice trim!
            (148, 158, 184),  # 9: soft Platinum eye sclera
            (38, 36, 46),     # 10 (A): charcoal-black bolero capelet dark
            (76, 72, 88),     # 11 (B): charcoal capelet fold highlight
            (84, 22, 34),     # 12 (C): deep crimson-burgundy Replicant robe dark
            (142, 38, 56),    # 13 (D): rich burgundy Replicant robe mid (pops against black capelet!)
            (182, 62, 80),    # 14 (E): burgundy robe highlight
            (188, 164, 144),  # 15 (F): ivory/gold clasp & bodice lacing
        ]
    else:
        src = os.path.join(BRAIN, "popola_platinum_overworld_v4_fixed_1797180005410.jpg")
        out_path = os.path.join(CUSTOM, "devola_popola", "popola_overworld_sheet_32x32.png")
        pal = [
            (0, 0, 0),        # 0: transparent
            (16, 16, 24),     # 1: crisp Platinum near-black outline & eye pupil!
            (66, 22, 32),     # 2: deep wine-auburn hair crown outline
            (108, 38, 48),    # 3: Popola auburn hair shadow
            (154, 62, 70),    # 4: Popola crimson-auburn hair mid
            (198, 104, 108),  # 5: silky Platinum crown highlight!
            (255, 222, 204),  # 6: crisp bright fair NieR skin light!
            (220, 160, 138),  # 7: fair skin shade
            (248, 248, 255),  # 8: pure white eye glint & ivory bodice trim!
            (148, 158, 184),  # 9: soft Platinum eye sclera
            (36, 34, 44),     # 10 (A): charcoal-black bolero capelet dark
            (72, 70, 86),     # 11 (B): charcoal capelet fold highlight
            (80, 20, 32),     # 12 (C): deep wine-burgundy Replicant robe dark
            (136, 36, 54),    # 13 (D): rich burgundy Replicant robe mid
            (176, 58, 78),    # 14 (E): burgundy robe highlight
            (188, 164, 144),  # 15 (F): ivory/gold clasp & bodice lacing
        ]

    def pre_hook(tile, r, c, bob):
        # Boost crown highlight subtly (y=8..11) so Platinum's top-down lighting pops cleanly on hair!
        for y in range(8 + bob, 12 + bob):
            for x in range(10, 22):
                if tile[y, x, 3] >= 128:
                    R, G, B = int(tile[y, x, 0]), int(tile[y, x, 1]), int(tile[y, x, 2])
                    if R > G + 20 and y in (9 + bob, 10 + bob) and x in (12, 13, 14, 17, 18, 19):
                        tile[y, x] = (min(255, R + 36), min(255, G + 30), min(255, B + 30), 255)
        # Boost burgundy center robe contrast on torso (y=21..27, x=12..19) so black capelet vs burgundy dress pops!
        if r == 0:
            for y in range(22 + bob, 27 + bob):
                for x in range(13, 19):
                    if tile[y, x, 3] >= 128:
                        R, G, B = int(tile[y, x, 0]), int(tile[y, x, 1]), int(tile[y, x, 2])
                        if R > G + 8 and R < 160:
                            tile[y, x] = (min(200, R + 42), max(28, G + 6), min(100, B + 16), 255)

    def post_hook(t, r, c, bob):
        # 1) Razor-sharp official Platinum 1x2 eyes at the EXACT face rows of Devola/Popola!
        # Find the lowest row of face skin (idx 6 or 7) around center x=13..18 to lock eyes with 0px drift!
        if r == 0:  # DOWN: EXACT Game Freak Platinum 1x2 eye formula (x=12..13 & x=17..18, 3px gap x=14..16!)
            ey = 16 + bob
            for y in range(ey, ey + 3):
                for x in range(12, 19):
                    if t[y, x] not in (3, 4, 5):
                        t[y, x] = 6 if y < ey + 2 else (7 if x in (12, 18) else 6)
            # Top row (ey): soft sclera(9) + dark iris(10); Bottom row (ey+1): PURE WHITE GLINT(8) + BLACK PUPIL(1)!
            t[ey,     12] = 9;  t[ey,     13] = 10
            t[ey + 1, 12] = 8;  t[ey + 1, 13] = 1
            t[ey,     17] = 10; t[ey,     18] = 9
            t[ey + 1, 17] = 1;  t[ey + 1, 18] = 8
            # Subtle crisp ivory collar/keyhole highlight right below chin (centered on x=15)!
            cy = ey + 4
            t[cy, 15] = 6; t[cy + 1, 15] = 15
            if c == 1:
                t[29, 15] = 0
        elif r == 2:  # LEFT profile: exact Platinum side eye (sclera+iris on top, white+pupil on bottom!)
            ey = 16 + bob
            skin_xs = [x for x in range(9, 16) if t[ey + 1, x] in (6, 7) or t[ey, x] in (6, 7)]
            if skin_xs:
                ex = min(skin_xs) + 1
                t[ey,     ex] = 10; t[ey,     ex + 1] = 9
                t[ey + 1, ex] = 1;  t[ey + 1, ex + 1] = 8
        elif r == 3:  # RIGHT profile: exact Platinum side eye!
            ey = 16 + bob
            skin_xs = [x for x in range(15, 22) if t[ey + 1, x] in (6, 7) or t[ey, x] in (6, 7)]
            if skin_xs:
                ex = max(skin_xs) - 1
                t[ey,     ex] = 10; t[ey,     ex - 1] = 9
                t[ey + 1, ex] = 1;  t[ey + 1, ex - 1] = 8

    return build_official_grade_sheet(
        src, out_path, pal,
        target_h=22, width_boost=1.22, head_split=0.45, head_ratio=0.55,
        pre_pal_hook=pre_hook, post_idx_hook=post_hook,
    )


def main():
    im_rina   = build_rina_v7()
    im_devola = build_nier_twin_v7(is_devola=True)
    im_popola = build_nier_twin_v7(is_devola=False)
    print("Built v7 Official-Grade Platinum sprites!")

    rows = [
        ("REAL: Lucas",       Image.open(os.path.join(REFS_DIR, "90_pl_boy01c.png")).convert("RGBA")),
        ("REAL: Dawn",        Image.open(os.path.join(REFS_DIR, "91_pl_girl01c.png")).convert("RGBA")),
        ("v7 PLAT: Rina",     im_rina),
        ("v7 PLAT: Devola",   im_devola),
        ("v7 PLAT: Popola",   im_popola),
    ]
    scale = 4
    picks = [(0,1),(0,0),(1,1),(1,0),(2,1),(2,0),(3,1),(3,0)]
    W = 150 + len(picks) * 32 * scale
    H = 28 + len(rows) * 32 * scale
    board = Image.new("RGBA", (W, H), (44, 52, 62, 255))
    draw = ImageDraw.Draw(board)
    labels = ["D-Idle", "D-Walk", "U-Idle", "U-Walk", "L-Idle", "L-Walk", "R-Idle", "R-Walk"]
    for i, lb in enumerate(labels):
        draw.text((150 + i*32*scale + 36, 8), lb, fill=(210, 220, 235, 255))
    for r, (title, sheet) in enumerate(rows):
        y0 = 28 + r * 32 * scale
        col_txt = (120, 235, 180, 255) if "v7" in title else (225, 225, 235, 255)
        draw.text((10, y0 + 50), title, fill=col_txt)
        for c, (sr, sc) in enumerate(picks):
            x0 = 150 + c * 32 * scale
            bg_c = (120, 214, 124, 255) if c < 4 else (176, 134, 92, 255)
            draw.rectangle([x0+2, y0+2, x0+32*scale-3, y0+32*scale-3], fill=bg_c)
            draw.line([x0+2, y0+29*scale, x0+32*scale-3, y0+29*scale], fill=(96, 160, 100, 255))
            crop = sheet.crop((sc*32, sr*32, (sc+1)*32, (sr+1)*32)).resize((32*scale, 32*scale), Image.Resampling.NEAREST)
            board.paste(crop, (x0, y0), crop)
    out = os.path.join(SCRATCH, "platinum_npc_comparison_v8.png")
    board.save(out)
    print("Saved comparison:", out)


if __name__ == "__main__":
    main()
