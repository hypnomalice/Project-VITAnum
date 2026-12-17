#!/usr/bin/env python3
"""
Extract authentic official Game Freak 32x32 overworld sprites for Birth Island
directly from the read-only Emerald ROM (BPEE) and compile into Platinum mmodel.nsbtx:
  1. deoxys_rock_mmodel.nsbtx (donor: socialite mmodel[35]):
     Uses Emerald's exact OBJ_EVENT_GFX_DEOXYS_TRIANGLE (gfxId=233) 32x32 pixel art,
     recolored across 4 escalating crimson resonance stages mapped to the 4 directions:
       Row 0 (DIR_SOUTH): Stage 0 — Cool obsidian/slate (stages 0..2)
       Row 1 (DIR_NORTH): Stage 1 — Smoldering dark maroon (stages 3..5)
       Row 2 (DIR_WEST):  Stage 2 — Glowing crimson red (stages 6..8)
       Row 3 (DIR_EAST):  Stage 3 — Blazing incandescent scarlet (stages 9..10)
  2. deoxys_mmodel.nsbtx (donor: lady mmodel[61]):
     Uses Emerald's exact OBJ_EVENT_GFX_DEOXYS (gfxId=232) 32x32 pixel art & palette!
"""
import os
import sys
import struct
from pathlib import Path
import numpy as np
from PIL import Image

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import build_accord_celebi_assets as baca

ROM_PATH = Path(r"c:\Users\Sophie\Desktop\Pokemon - Emerald Version (USA, Europe).gba")
SRC_MMODEL = r"K:\Platinum Vita\local-data\platinum\assets\data\mmodel\mmodel.narc"
OUT_DIR = Path(r"K:\Platinum Vita\assets\custom\maps\birth_island")
QA_DIR  = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\maps\birth_island")
SCRATCH = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch")

# Emerald BPEE verified addresses
GFX_INFO_PTRS = 0x505620
PAL_DEOXYS_OFF = 0x5008D8
PAL_TRIANGLE_OFF = 0x5006B8


def read_emerald_4bpp_frame(rom: bytes, fp: int, w: int = 32, h: int = 32) -> np.ndarray:
    arr = np.zeros((h, w), dtype=np.uint8)
    tw, th = w // 8, h // 8
    for ty in range(th):
        for tx in range(tw):
            t_off = fp + (ty * tw + tx) * 32
            for y in range(8):
                for x in range(0, 8, 2):
                    b = rom[t_off + y * 4 + (x >> 1)]
                    arr[ty * 8 + y, tx * 8 + x] = b & 0xF
                    arr[ty * 8 + y, tx * 8 + x + 1] = (b >> 4) & 0xF
    return arr


def read_gba_pal16(rom: bytes, off: int):
    cols = []
    for i in range(16):
        c = struct.unpack_from("<H", rom, off + i * 2)[0]
        r = (c & 31) << 3
        g = ((c >> 5) & 31) << 3
        b = ((c >> 10) & 31) << 3
        cols.append(baca.snap_rgb555((r | (r >> 5), g | (g >> 5), b | (b >> 5))))
    return cols


def get_gfx_frames(rom: bytes, gid: int):
    def u32(o): return struct.unpack_from("<I", rom, o)[0]
    def u16(o): return struct.unpack_from("<H", rom, o)[0]
    def ptr(o):
        v = u32(o)
        return v - 0x08000000 if 0x08000000 <= v < 0x09000000 else None

    info = ptr(GFX_INFO_PTRS + gid * 4)
    size = u16(info + 6)
    w, h = struct.unpack_from("<hh", rom, info + 8)
    imgs_ptr = ptr(info + 28)
    frames = []
    for fi in range(16):
        fp = ptr(imgs_ptr + fi * 8)
        fs = u16(imgs_ptr + fi * 8 + 4)
        if fp is None or fs != size:
            break
        frames.append(read_emerald_4bpp_frame(rom, fp, w, h))
    return frames


def main():
    rom = ROM_PATH.read_bytes()
    mmodel = baca.read_narc(SRC_MMODEL)

    # --- 1. Authentic Birth Island Triangle (gfxId=233) ---
    tri_raw = get_gfx_frames(rom, 233)[0]
    # Inspect unique palette indices used by the triangle sprite!
    used = sorted(int(v) for v in np.unique(tri_raw))
    tri_pal_src = read_gba_pal16(rom, PAL_TRIANGLE_OFF)
    print("Triangle used indices:", [(u, tri_pal_src[u]) for u in used])

    # In Emerald, triangle uses:
    #   0 = transparent
    #   1 = brightest sheen (181,181,181)
    #   2 = mid-light stone (148,148,148)
    #   3 = mid-dark stone (90,90,99)
    #   4 = dark base bevel (57,57,74)
    #   15 (or black index) = outline (0,0,0) -> let's detect black index dynamically!
    black_idx = None
    shades = []
    for u in used:
        if u == 0:
            continue
        r, g, b = tri_pal_src[u]
        if r < 24 and g < 24 and b < 24:
            black_idx = u
        else:
            shades.append(u)
    # Sort shades brightest -> darkest
    shades.sort(key=lambda u: -(tri_pal_src[u][0] + tri_pal_src[u][1] + tri_pal_src[u][2]))
    print("Triangle black_idx:", black_idx, "shades (hi->lo):", shades)

    # Build a crisp 16-color palette for all 4 escalating stages (exact Emerald color ramp: obsidian -> maroon -> crimson -> blazing red)
    # Index 0: transparent, 1: crisp black outline
    # Stage 0 (DIR_SOUTH, obsidian/dark slate): 2 (hi), 3 (mid), 4 (dark), 5 (base)
    # Stage 1 (DIR_NORTH, smoldering maroon):   6 (hi), 7 (mid), 8 (dark)  [base reuses 4]
    # Stage 2 (DIR_WEST, glowing crimson):      9 (hi), 10 (mid), 11 (dark) [base reuses 8]
    # Stage 3 (DIR_EAST, blazing scarlet):     12 (hi), 13 (mid), 14 (dark), 15 (base)
    rock_pal = [baca.snap_rgb555(c) for c in [
        (255, 0, 255),    # 0: transparent
        (16, 16, 24),     # 1: crisp black outline
        # Stage 0: Authentic dark obsidian triangle (slightly darker than grey, matching Emerald start)
        (176, 178, 186),  # 2: s0 sheen
        (118, 120, 132),  # 3: s0 mid
        (72, 74, 88),     # 4: s0 dark
        (44, 44, 58),     # 5: s0 base
        # Stage 1: Dark smoldering maroon
        (182, 92, 96),    # 6: s1 sheen
        (132, 46, 54),    # 7: s1 mid
        (84, 26, 36),     # 8: s1 dark
        # Stage 2: Glowing crimson red
        (238, 114, 96),   # 9: s2 sheen
        (196, 40, 44),    # 10: s2 mid
        (134, 22, 30),    # 11: s2 dark
        # Stage 3: Blazing incandescent red-orange (stage 9-10 final heat!)
        (255, 224, 152),  # 12: s3 white-hot sheen
        (252, 82, 52),    # 13: s3 blazing red
        (206, 28, 28),    # 14: s3 crimson shadow
        (128, 16, 20),    # 15: s3 dark base
    ]]
    stage_maps = [
        [2, 3, 4, 5],     # Stage 0
        [6, 7, 8, 5],     # Stage 1
        [9, 10, 11, 8],   # Stage 2
        [12, 13, 14, 15], # Stage 3
    ]

    # Shift triangle up 1px so its bottom sits cleanly at y=29 (matching Platinum mmodel foot baseline!)
    tri_shifted = np.zeros((32, 32), dtype=np.uint8)
    tri_shifted[0:30, :] = tri_raw[2:32, :]

    rock_sheet = np.zeros((128, 96), dtype=np.uint8)
    for row in range(4):
        frame = np.zeros((32, 32), dtype=np.uint8)
        if black_idx is not None:
            frame[tri_shifted == black_idx] = 1
        sm = stage_maps[row]
        for si, src_idx in enumerate(shades):
            dst_idx = sm[min(si, len(sm) - 1)]
            frame[tri_shifted == src_idx] = dst_idx
        for col in range(3):
            rock_sheet[row * 32 : (row + 1) * 32, col * 32 : (col + 1) * 32] = frame

    # --- 2. Authentic Deoxys (gfxId=232) ---
    deoxys_frames = get_gfx_frames(rom, 232)
    deoxys_pal = read_gba_pal16(rom, PAL_DEOXYS_OFF)
    # Emerald Deoxys frames: 0..3 idle/step, 4..5 animated DNA arms! Use frames 0, 4, 5 for dynamic floating animation!
    f_idle = deoxys_frames[0]
    f_w1 = deoxys_frames[4] if len(deoxys_frames) > 4 else deoxys_frames[0]
    f_w2 = deoxys_frames[5] if len(deoxys_frames) > 5 else deoxys_frames[0]
    deoxys_sheet = np.zeros((128, 96), dtype=np.uint8)
    for row in range(4):
        deoxys_sheet[row * 32 : (row + 1) * 32, 0:32] = f_w1
        deoxys_sheet[row * 32 : (row + 1) * 32, 32:64] = f_idle
        deoxys_sheet[row * 32 : (row + 1) * 32, 64:96] = f_w2

    # Compile to Platinum mmodel NSBTX and save to both assets/custom and VITAnumQA!
    for d in (OUT_DIR, QA_DIR):
        d.mkdir(parents=True, exist_ok=True)
        baca.compile_mmodel(mmodel[35], rock_sheet, rock_pal, str(d / "deoxys_rock_mmodel.nsbtx"))
        baca.compile_mmodel(mmodel[61], deoxys_sheet, deoxys_pal, str(d / "deoxys_mmodel.nsbtx"))

    # Save visual verification preview sheets (4x nearest)
    rock_im = baca.save_indexed_p(rock_sheet, rock_pal, str(SCRATCH / "birth_rock_sheet.png")).convert("RGBA")
    deox_im = baca.save_indexed_p(deoxys_sheet, deoxys_pal, str(SCRATCH / "birth_deoxys_sheet.png")).convert("RGBA")
    combo = Image.new("RGBA", (96 * 4 * 2 + 24, 128 * 4 + 16), (34, 40, 52, 255))
    combo.alpha_composite(rock_im.resize((96 * 4, 128 * 4), Image.Resampling.NEAREST), (8, 8))
    combo.alpha_composite(deox_im.resize((96 * 4, 128 * 4), Image.Resampling.NEAREST), (96 * 4 + 16, 8))
    combo.convert("RGB").save(SCRATCH / "birth_sprites_preview.png")
    print("SUCCESS: Saved compiled NSBTX files + birth_sprites_preview.png")


if __name__ == "__main__":
    main()
