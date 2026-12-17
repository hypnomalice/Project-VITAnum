#!/usr/bin/env python3
"""
Project VITAnum — Kainé (NieR: Replicant) Complete Platinum DS Sprite Pipeline
Produces all 5 official-spec 16-color indexed PNGs under K:\Platinum Vita\assets\custom\kaine\:
  1. kaine_overworld_sheet_32x32.png  (96x128 P, 16 colors, exact Platinum female height 26px + crisp 1px outline)
  2. kaine_anim_strip_400x80.png      (400x80 P, 16 colors, 5 valley-split frames, crisp Platinum outline)
  3. kaine_trainer_80x80.png          (80x80 P, 16 colors, iconic Frame 5 battle pose)
  4. kaine_vs_mugshot_96x64.png       (96x64 P, 16 colors, fierce left-glancing VS portrait)
  5. kaine_vs_banner_192x64.png       (192x64 P, 16 colors, moonlit ice-blue/silver Platinum VS speedlines)
"""
import os
import sys
import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, r"K:\Platinum Vita\tools")
import adapt_gorgeous_sprites_to_platinum as ag

BRAIN = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a"
OUT   = r"K:\Platinum Vita\assets\custom\kaine"
SCR   = os.path.join(BRAIN, "scratch")
os.makedirs(OUT, exist_ok=True)
os.makedirs(SCR, exist_ok=True)

OW_SRC = os.path.join(BRAIN, "kaine_platinum_overworld_sheet_v3_1797297940366.jpg")
BT_SRC = os.path.join(BRAIN, "kaine_platinum_5frame_strip_1797297424304.jpg")
VS_SRC = os.path.join(BRAIN, "kaine_platinum_vs_mugshot_1797297485438.jpg")
ZERO_BANNER = r"K:\Platinum Vita\assets\custom\zero\zero_vs_banner_192x64.png"

# Handcrafted crisp official Pokémon Platinum 16-color RGB555 palette for Kainé
PAL16 = [ag.snap_rgb555(c) for c in [
    (0, 255, 0),       # 0: transparent
    (24, 24, 34),      # 1: crisp dark ink outline
    (70, 78, 96),      # 2: cool slate hair/blade contour
    (255, 255, 255),   # 3: snow white (Lunar Tear & bright bandages)
    (232, 238, 248),   # 4: silver-white hair highlight
    (190, 200, 218),   # 5: silver hair mid / bandage mid / steel hi
    (136, 148, 170),   # 6: silver hair shadow / steel mid
    (152, 200, 224),   # 7: pale ice-blue dress/sleeve highlight
    (106, 154, 184),   # 8: slate ice-blue dress midtone
    (68, 102, 132),    # 9: ice-blue dress shadow
    (252, 224, 202),   # 10: warm fair skin highlight
    (234, 188, 160),   # 11: warm skin midtone
    (190, 136, 114),   # 12: warm skin shadow
    (216, 152, 44),    # 13: fierce golden-amber eyes
    (80, 84, 98),      # 14: charcoal blade / lace / boot mid
    (42, 42, 56),      # 15: deep charcoal gloves / bow / boot shadow
]]


def save_indexed_p(idx_arr: np.ndarray, pal: list, path: str) -> Image.Image:
    im = Image.fromarray(idx_arr.astype(np.uint8), mode="P")
    fp = []
    for c in pal:
        fp.extend(c)
    fp.extend([0] * (768 - len(fp)))
    im.putpalette(fp)
    im.info["transparency"] = 0
    im.save(path, transparency=0)
    return im


def premul_resize(sub_rgba: np.ndarray, out_w: int, out_h: int) -> np.ndarray:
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


def quantize_to_pal(rgba: np.ndarray, pal: list, outline_mode: str = "none", cell_h: int = 32) -> np.ndarray:
    h, w, _ = rgba.shape
    fg = rgba[:, :, 3] >= 128
    pal_arr = np.array(pal[1:], dtype=np.float32)
    weights = np.array([2.0, 4.0, 3.0], dtype=np.float32)
    idx = np.zeros((h, w), dtype=np.uint8)
    if np.any(fg):
        pts = rgba[fg, :3].astype(np.float32)
        d = np.sum(((pts[:, None, :] - pal_arr[None, :, :]) ** 2) * weights[None, None, :], axis=2)
        # Prevent neutral silver-white hair/bandages (low R-B chroma) from snapping to warm peach skin (pal idx 10,11,12 -> col 9,10,11)!
        neutral = (pts[:, 0] - pts[:, 2]) < 18.0
        d[neutral, 9]  += 1e6  # block skin highlight on neutral silver/white
        d[neutral, 10] += 1e6  # block skin mid on neutral silver/white
        d[neutral, 11] += 1e6  # block skin shadow on neutral silver/white
        idx[fg] = (np.argmin(d, axis=1) + 1).astype(np.uint8)

    if outline_mode != "none":
        dil = np.zeros_like(fg)
        dil[1:, :] |= fg[:-1, :]
        dil[:-1, :] |= fg[1:, :]
        dil[:, 1:] |= fg[:, :-1]
        dil[:, :-1] |= fg[:, 1:]
        ring = dil & (~fg)
        if outline_mode == "overworld":
            ys_mod = np.arange(h)[:, None] % cell_h
            idx[ring & (ys_mod < 13)] = 2
            idx[ring & (ys_mod >= 13)] = 1
        elif outline_mode == "battle":
            # Crisp subtle Platinum battle outline: cool slate around bright silver hair, dark ink elsewhere
            # Check nearest foreground neighbor brightness to tint hair outline softly!
            near_hair = np.zeros_like(fg)
            hair_px = np.isin(idx, [3, 4, 5])
            near_hair[1:, :] |= hair_px[:-1, :]
            near_hair[:-1, :] |= hair_px[1:, :]
            near_hair[:, 1:] |= hair_px[:, :-1]
            near_hair[:, :-1] |= hair_px[:, 1:]
            ys_top = np.arange(h)[:, None] < 32
            idx[ring & near_hair & ys_top] = 2
            idx[ring & (~(near_hair & ys_top))] = 1
    return idx


def build_overworld():
    cells = ag.split_sheet_3x4(OW_SRC)
    ow_rgba = np.zeros((128, 96, 4), dtype=np.uint8)
    # Match official Platinum Dawn/Lucas exact 22px tall x ~19-20px wide chunky chibi proportions!
    for r in range(4):
        # Platinum mmodel 3-col layout: col0=WalkL, col1=Idle (center!), col2=WalkR
        for dst_c, src_c in [(0, 0), (1, 1), (2, 2)]:
            cell = cells[r][src_c]
            sh, sw, _ = cell.shape
            th = 22  # Exact official Platinum Dawn/Lucas interior height (+1px outline -> 23px, y=7..29!)
            tw = max(16, min(22, int(round((sw / float(sh)) * th * 1.06))))
            sub_im = Image.fromarray(cell, "RGBA").resize((tw, th), Image.Resampling.NEAREST)
            sub = np.array(sub_im, dtype=np.uint8)
            ox = dst_c * 32 + (32 - tw) // 2
            oy = r * 32 + (29 - th)  # feet + 1px bottom black sole sit cleanly on y=29 matching Lucas/Dawn!
            ow_rgba[oy : oy + th, ox : ox + tw] = sub

    idx = quantize_to_pal(ow_rgba, PAL16, outline_mode="none", cell_h=32)

    # Ensure 100% continuous official Platinum dark outline around hair sides, hands, and shoe soles
    # (never leaves bare un-outlined bright hair/skin pixels next to transparency like Dawn/Lucas!)
    fg = idx > 0
    dil = np.zeros_like(fg)
    dil[1:, :] |= fg[:-1, :]
    dil[:-1, :] |= fg[1:, :]
    dil[:, 1:] |= fg[:, :-1]
    dil[:, :-1] |= fg[:, 1:]
    # Only add missing outline pixels where an adjacent foreground pixel is NOT already dark outline (1, 2, 15)!
    non_dark = fg & (~np.isin(idx, [1, 2, 15]))
    dil_nd = np.zeros_like(fg)
    dil_nd[1:, :] |= non_dark[:-1, :]
    dil_nd[:-1, :] |= non_dark[1:, :]
    dil_nd[:, 1:] |= non_dark[:, :-1]
    dil_nd[:, :-1] |= non_dark[:, 1:]
    missing_ring = dil_nd & (~fg)
    ys_mod = np.arange(128)[:, None] % 32
    idx[missing_ring & (ys_mod < 12)] = 2  # cool slate crown outline (matching Dawn's white hat crown!)
    idx[missing_ring & (ys_mod >= 12)] = 1  # crisp pure-black lower/face/boot outline (matching Dawn/Lucas!)

    out_p = os.path.join(OUT, "kaine_overworld_sheet_32x32.png")
    im = save_indexed_p(idx, PAL16, out_p)
    print("1) Saved authentic Gen 4 Platinum overworld:", out_p, im.size, im.mode)
    return im


def build_battle_strip_and_trainer():
    bt_rgba = ag.remove_bg_clean(Image.open(BT_SRC).convert("RGB"), tol=62)
    alpha = bt_rgba[:, :, 3] > 0
    col_sum = alpha.sum(axis=0)

    # Split cleanly into 5 exact frames using the 4 deepest valleys between frames!
    xs_nz = np.where(col_sum > 2)[0]
    lo, hi = int(xs_nz[0]), int(xs_nz[-1]) + 1
    span = hi - lo
    cuts = [lo]
    for k in range(1, 5):
        approx = lo + int(round(span * (k / 5.0)))
        win_lo = max(lo + 20, approx - 65)
        win_hi = min(hi - 20, approx + 65)
        valley = win_lo + int(np.argmin(col_sum[win_lo:win_hi]))
        cuts.append(valley)
    cuts.append(hi)
    segs = [(cuts[i], cuts[i + 1]) for i in range(5)]
    print("   Valley-split 5 battle frames:", segs, "valley counts:", [int(col_sum[c]) for c in cuts[1:-1]])

    # Remove tiny isolated stray fragments (<25 px) inside each frame crop via 4-connected components!
    def clean_stray_dots(sub_rgba):
        a = sub_rgba[:, :, 3] > 128
        h, w = a.shape
        vis = np.zeros_like(a)
        keep = np.zeros_like(a)
        for y in range(h):
            for x in range(w):
                if a[y, x] and not vis[y, x]:
                    stack = [(y, x)]
                    vis[y, x] = True
                    comp = []
                    while stack:
                        cy, cx = stack.pop()
                        comp.append((cy, cx))
                        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                            ny, nx = cy + dy, cx + dx
                            if 0 <= ny < h and 0 <= nx < w and a[ny, nx] and not vis[ny, nx]:
                                vis[ny, nx] = True
                                stack.append((ny, nx))
                    if len(comp) >= 25:
                        for cy, cx in comp:
                            keep[cy, cx] = True
        out = sub_rgba.copy()
        out[~keep, 3] = 0
        return out

    cleaned_crops = []
    ys_all = np.where(alpha)[0]
    g_y0, g_y1 = int(ys_all.min()), int(ys_all.max()) + 1
    g_h = g_y1 - g_y0

    for x0, x1 in segs:
        sub = clean_stray_dots(bt_rgba[g_y0:g_y1, x0:x1])
        ys, xs = np.where(sub[:, :, 3] > 0)
        # Preserve exact distance to bottom baseline g_h so all 5 frames share identical foot level!
        crop = sub[ys.min() : g_h, xs.min() : xs.max() + 1]
        cleaned_crops.append(crop)

    max_fw = max(c.shape[1] for c in cleaned_crops)
    # Leave 2px margin for crisp 1px Platinum exterior outline inside 80x80!
    scale = min(74.0 / g_h, 74.0 / max_fw)

    strip_rgba = np.zeros((80, 400, 4), dtype=np.uint8)
    for i, crop in enumerate(cleaned_crops):
        ch, cw, _ = crop.shape
        th = max(8, min(76, int(round(ch * scale))))
        tw = max(8, min(76, int(round(cw * scale))))
        res = premul_resize(crop, tw, th)
        ox = i * 80 + (80 - tw) // 2
        oy = 78 - th  # feet + 1px bottom outline sit cleanly on y=79 baseline across all 5 frames!
        strip_rgba[oy : oy + th, ox : ox + tw] = res

    strip_idx = quantize_to_pal(strip_rgba, PAL16, outline_mode="battle")
    p_strip = os.path.join(OUT, "kaine_anim_strip_400x80.png")
    p_tr    = os.path.join(OUT, "kaine_trainer_80x80.png")
    im_strip = save_indexed_p(strip_idx, PAL16, p_strip)
    im_tr    = save_indexed_p(strip_idx[:, 320:400], PAL16, p_tr)
    print("2) Saved 5-frame battle strip & 80x80 trainer:", p_strip, p_tr)
    return im_strip, im_tr


def build_vs_mugshot_and_banner():
    vs_rgba = ag.remove_bg_clean(Image.open(VS_SRC).convert("RGB"), tol=62)
    ys, xs = np.where(vs_rgba[:, :, 3] > 0)
    # Trim top/left/right slightly while anchoring bottom edge flush to y=64 (exact Platinum VS mugshot framing!)
    crop = vs_rgba[max(0, ys.min() - 4) : ys.max() + 1, max(0, xs.min() - 4) : xs.max() + 1]
    ch, cw, _ = crop.shape
    th = 62  # fills 62 of 64 vertical pixels, anchored flush at bottom!
    tw = min(94, int(round((cw / float(ch)) * th)))
    res = premul_resize(crop, tw, th)

    mug_rgba = np.zeros((64, 96, 4), dtype=np.uint8)
    ox = (96 - tw) // 2 + 2  # Slightly right-biased so left-facing gaze has breathing room!
    ox = max(0, min(96 - tw, ox))
    oy = 64 - th
    mug_rgba[oy : oy + th, ox : ox + tw] = res

    mug_idx = quantize_to_pal(mug_rgba, PAL16, outline_mode="none")
    p_mug = os.path.join(OUT, "kaine_vs_mugshot_96x64.png")
    im_mug = save_indexed_p(mug_idx, PAL16, p_mug)

    # Recolor official Platinum 192x64 VS speedline banner into Kainé's moonlit ice-blue / Lunar Tear silver palette!
    zb = Image.open(ZERO_BANNER)
    zb_idx = np.array(zb, dtype=np.uint8)
    z_pal = zb.getpalette()
    # Map each used index by luminance into Kainé's moonlit slate-ice-blue ramp!
    ramp = [
        (14, 18, 30),     # darkest deep twilight border
        (28, 38, 62),
        (46, 66, 98),
        (72, 104, 142),
        (106, 148, 186),
        (150, 194, 224),
        (206, 230, 246),
        (248, 252, 255),  # crisp snow-white Lunar Tear speedline flash!
    ]
    k_pal = []
    for i in range(16):
        r, g, b = z_pal[i * 3], z_pal[i * 3 + 1], z_pal[i * 3 + 2]
        lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0
        pos = lum * (len(ramp) - 1)
        lo_i = min(len(ramp) - 2, int(pos))
        frac = pos - lo_i
        c0, c1 = ramp[lo_i], ramp[lo_i + 1]
        col = tuple(int(round(c0[k] + (c1[k] - c0[k]) * frac)) for k in range(3))
        k_pal.append(ag.snap_rgb555(col))
    p_ban = os.path.join(OUT, "kaine_vs_banner_192x64.png")
    im_ban = save_indexed_p(zb_idx, k_pal, p_ban)
    print("3) Saved VS mugshot & banner:", p_mug, p_ban)
    return im_mug, im_ban


def build_showcase(im_ow, im_strip, im_tr, im_mug, im_ban):
    """Build a crisp high-res inspection showcase sheet combining all 5 sprites + composed VS preview."""
    W, H = 1280, 760
    card = Image.new("RGB", (W, H), (22, 26, 36))
    dr = ImageDraw.Draw(card)

    def paste_alpha(dst, im_p, x, y, scale=1, bg=(34, 42, 58)):
        rgba = im_p.convert("RGBA").resize((im_p.width * scale, im_p.height * scale), Image.Resampling.NEAREST)
        if bg is not None:
            dr.rectangle([x - 4, y - 4, x + rgba.width + 4, y + rgba.height + 4], fill=bg, outline=(74, 92, 120))
        dst.paste(rgba, (x, y), rgba)

    dr.text((24, 16), "PROJECT VITANUM — KAINÉ (NieR: Replicant) PLATINUM DS SPRITE SUITE (16-Color RGB555)", fill=(238, 246, 255))

    # Left: Overworld 3x4 sheet (3x zoom = 288x384)
    dr.text((28, 52), "Overworld Sheet (96x128, 32x32 cells, 3x)", fill=(168, 204, 232))
    paste_alpha(card, im_ow, 28, 76, scale=3)

    # Top-Right: Composed VS Encounter Banner (192x64 + 96x64 mugshot @ 3x = 576x192)
    dr.text((356, 52), "VS Encounter Banner + Mugshot (192x64 + 96x64, 3x)", fill=(168, 204, 232))
    vs_comp = im_ban.convert("RGBA").copy()
    mug_rgba = im_mug.convert("RGBA")
    vs_comp.paste(mug_rgba, (86, 0), mug_rgba)
    vs_big = vs_comp.resize((192 * 3, 64 * 3), Image.Resampling.NEAREST)
    dr.rectangle([352, 72, 352 + 584, 72 + 200], outline=(94, 124, 162))
    card.paste(vs_big, (356, 76))

    # Right of VS banner: Standalone 80x80 Trainer Sprite @ 3x = 240x240
    dr.text((968, 52), "Battle Sprite (80x80, 3x)", fill=(168, 204, 232))
    paste_alpha(card, im_tr, 968, 76, scale=3, bg=(42, 52, 68))

    # Bottom: Full 5-Frame Animated Battle Strip (400x80 @ 3x = 1200x240)
    dr.text((28, 484), "5-Frame Animated Platinum Battle Entrance Strip (400x80, 3x)", fill=(168, 204, 232))
    paste_alpha(card, im_strip, 28, 508, scale=3, bg=(40, 48, 64))

    out_art = os.path.join(BRAIN, "kaine_v3_sprite_showcase.png")
    out_cus = os.path.join(OUT, "kaine_sprite_showcase.png")
    card.save(out_art)
    card.save(out_cus)
    print("4) Saved cache-busted v3 sprite showcase:", out_art)


if __name__ == "__main__":
    im_ow = build_overworld()
    im_strip, im_tr = build_battle_strip_and_trainer()
    im_mug, im_ban = build_vs_mugshot_and_banner()
    build_showcase(im_ow, im_strip, im_tr, im_mug, im_ban)
