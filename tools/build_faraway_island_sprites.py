#!/usr/bin/env python3
"""
Extract authentic official Game Freak Mew overworld sprite (OBJ_EVENT_GFX_MEW, gfxId=229,
pal @ 0x4AD8B8) directly from the read-only Pokemon Emerald ROM (BPEE) and compile into
Platinum mmodel.nsbtx (donor: lady mmodel[61], 32x32 cells, 4 directions x 3 frames).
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
import build_birth_island_sprites as bbis

ROM_PATH = Path(r"c:\Users\Sophie\Desktop\Pokemon - Emerald Version (USA, Europe).gba")
SRC_MMODEL = r"K:\Platinum Vita\local-data\platinum\assets\data\mmodel\mmodel.narc"
OUT_DIR = Path(r"K:\Platinum Vita\assets\custom\maps\faraway_island")
QA_DIR  = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\maps\faraway_island")
SCRATCH = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch")

PAL_MEW_OFF = 0x4AD8B8


def place_16x32_in_32x32(frame16x32: np.ndarray, hflip: bool = False, y_shift: int = 0) -> np.ndarray:
    """Center Emerald's 16x32 Mew sprite cleanly inside Platinum's 32x32 overworld cell."""
    src = frame16x32[:, ::-1] if hflip else frame16x32
    out = np.zeros((32, 32), dtype=np.uint8)
    for y in range(32):
        dy = y + y_shift
        if 0 <= dy < 32:
            out[dy, 8:24] = src[y, :]
    return out


def main():
    rom = ROM_PATH.read_bytes()
    mmodel = baca.read_narc(SRC_MMODEL)

    frames = bbis.get_gfx_frames(rom, 229)
    pal = bbis.read_gba_pal16(rom, PAL_MEW_OFF)
    print(f"Extracted {len(frames)} Mew 16x32 frames from Emerald ROM (gfxId=229)")

    # Save contact sheet of all extracted Emerald Mew frames so we can verify exact frame indices
    contact = Image.new("RGBA", (len(frames) * 16, 32), (0, 0, 0, 0))
    for i, fr in enumerate(frames):
        rgba = np.zeros((32, 16, 4), dtype=np.uint8)
        for ci in range(1, 16):
            m = (fr == ci)
            if m.any():
                rgba[m, 0] = pal[ci][0]
                rgba[m, 1] = pal[ci][1]
                rgba[m, 2] = pal[ci][2]
                rgba[m, 3] = 255
        contact.paste(Image.fromarray(rgba, "RGBA"), (i * 16, 0))
    contact.resize((len(frames) * 48, 96), Image.NEAREST).save(SCRATCH / "emerald_mew_raw_frames_3x.png")

    # Standard Emerald 9-frame NPC/Pokemon layout (first 9 frames):
    #   0: South idle, 1: North idle, 2: West idle
    #   3: South step1, 4: South step2, 5: North step1, 6: North step2, 7: West step1, 8: West step2
    # Platinum lady mmodel[61] 96x128 (3 cols x 4 rows of 32x32):
    #   Row 0: South (idle, step1, step2)
    #   Row 1: North (idle, step1, step2)
    #   Row 2: West  (idle, step1, step2)
    #   Row 3: East  (idle, step1, step2) -> H-flipped West!
    f_s0 = frames[0]
    f_n0 = frames[1] if len(frames) > 1 else frames[0]
    f_w0 = frames[2] if len(frames) > 2 else frames[0]
    f_s1 = frames[3] if len(frames) > 3 else f_s0
    f_s2 = frames[4] if len(frames) > 4 else f_s0
    f_n1 = frames[5] if len(frames) > 5 else f_n0
    f_n2 = frames[6] if len(frames) > 6 else f_n0
    f_w1 = frames[7] if len(frames) > 7 else f_w0
    f_w2 = frames[8] if len(frames) > 8 else f_w0

    sheet = np.zeros((128, 96), dtype=np.uint8)
    rows = [
        (f_s0, f_s1, f_s2, False),  # Row 0: South
        (f_n0, f_n1, f_n2, False),  # Row 1: North
        (f_w0, f_w1, f_w2, False),  # Row 2: West
        (f_w0, f_w1, f_w2, True),   # Row 3: East (H-flipped West)
    ]
    # Platinum mmodel[61] 96x128 (3 cols x 4 rows of 32x32):
    #   Col 0 = step1, Col 1 = idle, Col 2 = step2
    for r, (c_idle, c_s1, c_s2, hflip) in enumerate(rows):
        sheet[r*32:(r+1)*32, 0:32]  = place_16x32_in_32x32(c_s1, hflip, y_shift=-1)
        sheet[r*32:(r+1)*32, 32:64] = place_16x32_in_32x32(c_idle, hflip, y_shift=0)
        sheet[r*32:(r+1)*32, 64:96] = place_16x32_in_32x32(c_s2, hflip, y_shift=-1)

    # Save visual preview of final Platinum Mew sheet
    prev = np.zeros((128, 96, 4), dtype=np.uint8)
    for ci in range(1, 16):
        m = (sheet == ci)
        if m.any():
            prev[m, 0] = pal[ci][0]
            prev[m, 1] = pal[ci][1]
            prev[m, 2] = pal[ci][2]
            prev[m, 3] = 255
    Image.fromarray(prev, "RGBA").resize((288, 384), Image.NEAREST).save(SCRATCH / "mew_mmodel_preview_3x.png")

    for d in (OUT_DIR, QA_DIR):
        os.makedirs(d, exist_ok=True)
        baca.compile_mmodel(mmodel[61], sheet, pal, str(d / "mew_mmodel.nsbtx"))
    print(f"Saved mew_mmodel.nsbtx to {OUT_DIR} & synced to Vita3K QA!")


if __name__ == "__main__":
    main()
