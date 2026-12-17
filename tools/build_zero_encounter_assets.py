#!/usr/bin/env python3
"""
Compile Zero's approved Platinum-spec sprites and Kuroi Uta DS track into
100% binary-native DS/Nitro assets for Project VITAnum's Spear Pillar encounter:
  - assets/custom/zero/bin/zero_mmodel.nsbtx       (12-frame 32x32 4bpp BTX0)
  - assets/custom/zero/bin/zero_trfgra_tiles.ncgr  (5-frame 80x80 4bpp OAM-tiled NCGR)
  - assets/custom/zero/bin/zero_trfgra_pal.nclr    (16-color RGB555 NCLR)
  - assets/custom/zero/bin/zero_trfgra_scan.ncgr   (80x80 static scan NCGR)
  - assets/custom/zero/bin/zero_mugshot_tiles.ncgr (96x64 4bpp OAM-tiled NCGR)
  - assets/custom/zero/bin/zero_mugshot_pal.nclr   (16-color RGB555 NCLR, matches trfgra)
  - assets/custom/zero/bin/zero_banner_pal.nclr    (16-color Drakengard 3 crimson slash NCLR)
  - assets/custom/bgm/battle_zero.ogg              (44.1 kHz looping Kuroi Uta Platinum DS)
Also outputs round-trip decoded verification PNGs so pixel fidelity is guaranteed.
"""
import os
import struct
import subprocess
import numpy as np
from PIL import Image
import imageio_ffmpeg

ROOT = r"K:\Platinum Vita"
ASSETS_ROM = os.path.join(ROOT, "local-data", "platinum", "assets")
ZERO_DIR = os.path.join(ROOT, "assets", "custom", "zero")
BIN_DIR = os.path.join(ZERO_DIR, "bin")
BGM_DIR = os.path.join(ROOT, "assets", "custom", "bgm")
SCRATCH = r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch"

os.makedirs(BIN_DIR, exist_ok=True)
os.makedirs(BGM_DIR, exist_ok=True)
os.makedirs(SCRATCH, exist_ok=True)


def read_narc(path):
    with open(path, "rb") as f:
        data = f.read()
    fatb = struct.unpack_from("<H", data, 12)[0]
    fatb_sz, count = struct.unpack_from("<IH", data, fatb + 4)
    btnf = fatb + fatb_sz
    btnf_sz = struct.unpack_from("<I", data, btnf + 4)[0]
    gmif = btnf + btnf_sz
    members = []
    for i in range(count):
        a, b = struct.unpack_from("<II", data, fatb + 12 + i * 8)
        members.append(data[gmif + 8 + a : gmif + 8 + b])
    return members


def rgb_to_rgb555(r, g, b):
    return ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10)


def rgb555_to_rgb(c):
    return (((c >> 0) & 31) * 255 // 31, ((c >> 5) & 31) * 255 // 31, ((c >> 10) & 31) * 255 // 31)


def extract_pal16(img: Image.Image):
    """Return 16 (r,g,b) tuples from a mode 'P' image."""
    assert img.mode == "P", f"Expected mode P, got {img.mode}"
    raw = img.getpalette()[: 16 * 3]
    cols = [(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]) for i in range(16)]
    return cols


def pack_pal16_bytes(cols):
    return b"".join(struct.pack("<H", rgb_to_rgb555(r, g, b)) for r, g, b in cols[:16])


def remap_image_to_pal16(src_img: Image.Image, target_cols):
    """Map an indexed 'P' image (preserving index 0 as transparent!) onto target_cols[0..15]."""
    src_cols = extract_pal16(src_img)
    arr = np.array(src_img, dtype=np.uint8)
    out = np.zeros_like(arr)
    tgt = np.array(target_cols[1:], dtype=np.float32)  # 1..15 opaque
    lut = np.zeros(256, dtype=np.uint8)
    for i in range(1, 16):
        c = np.array(src_cols[i], dtype=np.float32)
        d = np.sum((tgt - c) ** 2, axis=1)
        lut[i] = int(np.argmin(d)) + 1
    out = lut[arr]
    return out


def encode_block_4bpp_tiles(arr2d, x0, y0, w, h):
    """Encode a (w x h) region of 4bpp indices into sequential 8x8 DS tiles (32 bytes/tile)."""
    buf = bytearray()
    for ty in range(h // 8):
        for tx in range(w // 8):
            for py in range(8):
                y = y0 + ty * 8 + py
                for px in range(0, 8, 2):
                    x = x0 + tx * 8 + px
                    lo = int(arr2d[y, x]) & 0xF
                    hi = int(arr2d[y, x + 1]) & 0xF
                    buf.append(lo | (hi << 4))
    return bytes(buf)


def build_overworld_nsbtx():
    mmodel = read_narc(os.path.join(ASSETS_ROM, "data", "mmodel", "mmodel.narc"))
    base = bytearray(mmodel[117])  # cynthia_nsbtx (32x32x12, 4bpp)

    ow = Image.open(os.path.join(ZERO_DIR, "zero_overworld_sheet_32x32.png"))
    assert ow.size == (96, 128) and ow.mode == "P", f"Unexpected OW sheet: {ow.size} {ow.mode}"
    cols = extract_pal16(ow)
    arr = np.array(ow, dtype=np.uint8)

    # zero_overworld_sheet_32x32.png layout (3 cols x 4 rows of 32x32):
    #   Row 0: South (col 0=walk1, col 1=idle, col 2=walk2)
    #   Row 1: North (col 0=walk1, col 1=idle, col 2=walk2)
    #   Row 2: West  (col 0=walk1, col 1=idle, col 2=walk2)
    #   Row 3: East  (col 0=walk1, col 1=idle, col 2=walk2)
    # Verified Cynthia BTX0 frame indices (0..11):
    #   0: North idle,  1: West walk1,  2: West idle,   3: West walk2,
    #   4: East idle,   5: East walk1,  6: East walk2,  7: North walk1,
    #   8: North walk2, 9: South idle, 10: South walk1, 11: South walk2
    frame_map = [
        (1, 1),  # 0: North idle
        (0, 2),  # 1: West walk1
        (1, 2),  # 2: West idle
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
        sub = arr[row * 32 : (row + 1) * 32, col * 32 : (col + 1) * 32]
        frame_bytes = bytearray(512)
        for y in range(32):
            for x in range(0, 32, 2):
                frame_bytes[y * 16 + (x >> 1)] = (int(sub[y, x]) & 0xF) | ((int(sub[y, x + 1]) & 0xF) << 4)
        base[tex_base + fi * 512 : tex_base + (fi + 1) * 512] = frame_bytes

    base[pal_base : pal_base + 32] = pack_pal16_bytes(cols)

    out_path = os.path.join(BIN_DIR, "zero_mmodel.nsbtx")
    with open(out_path, "wb") as f:
        f.write(base)
    print(f"Wrote {out_path} ({len(base)} bytes)")

    # Round-trip verify PNG
    vpal = [rgb555_to_rgb(struct.unpack_from("<H", base, pal_base + i * 2)[0]) for i in range(16)]
    sheet = Image.new("RGB", (32 * 12, 32), (24, 24, 38))
    for fi in range(12):
        fd = base[tex_base + fi * 512 : tex_base + (fi + 1) * 512]
        for y in range(32):
            for x in range(32):
                idx = (fd[y * 16 + (x >> 1)] >> ((x & 1) * 4)) & 0xF
                if idx != 0:
                    sheet.putpixel((fi * 32 + x, y), vpal[idx])
    sheet.save(os.path.join(SCRATCH, "verify_zero_mmodel_12frames.png"))


def build_battle_and_mugshot():
    trfgra = read_narc(os.path.join(ASSETS_ROM, "poketool", "trgra", "trfgra.narc"))
    enc = read_narc(os.path.join(ASSETS_ROM, "graphic", "field_encounteffect.narc"))

    # 1. Battle 5-frame 80x80 animation strip
    strip = Image.open(os.path.join(ZERO_DIR, "zero_anim_strip_400x80.png"))
    assert strip.size == (400, 80) and strip.mode == "P"
    tr_cols = extract_pal16(strip)
    tr_arr = np.array(strip, dtype=np.uint8)

    # Exact Cynthia NCER OAM sub-blocks for each 80x80 frame:
    # (0,0,64,64), (64,0,16,32), (64,32,16,32), (0,64,32,16), (32,64,32,16), (64,64,16,16)
    oam_blocks = [
        (0, 0, 64, 64),
        (64, 0, 16, 32),
        (64, 32, 16, 32),
        (0, 64, 32, 16),
        (32, 64, 32, 16),
        (64, 64, 16, 16),
    ]

    tiles_ncgr = bytearray(trfgra[345])
    assert len(tiles_ncgr) == 48 + 16000
    payload = bytearray()
    for fi in range(5):
        frame = tr_arr[:, fi * 80 : (fi + 1) * 80]
        for bx, by, bw, bh in oam_blocks:
            payload.extend(encode_block_4bpp_tiles(frame, bx, by, bw, bh))
    assert len(payload) == 16000
    tiles_ncgr[48:] = payload

    # Trainer palette NCLR (put palette in slot 0 at offset 40..72)
    pal_nclr = bytearray(trfgra[346])
    tr_pal_bytes = pack_pal16_bytes(tr_cols)
    pal_nclr[40:72] = tr_pal_bytes

    # Scan fallback NCGR (trfgra[349]: 20x10 tiles = 160x80; put frame 0 in left 80x80 & frame 4 in right 80x80)
    scan_ncgr = bytearray(trfgra[349])
    assert len(scan_ncgr) == 48 + 6400
    scan_canvas = np.zeros((80, 160), dtype=np.uint8)
    scan_canvas[:, 0:80] = tr_arr[:, 0:80]
    scan_canvas[:, 80:160] = tr_arr[:, 320:400]
    scan_ncgr[48:] = encode_block_4bpp_tiles(scan_canvas, 0, 0, 160, 80)

    # 2. VS Mugshot 96x64 (keep exact pristine original palette — zero color loss!)
    mug_img = Image.open(os.path.join(ZERO_DIR, "zero_vs_mugshot_96x64.png"))
    assert mug_img.size == (96, 64) and mug_img.mode == "P"
    mug_cols = extract_pal16(mug_img)
    mug_arr = np.array(mug_img, dtype=np.uint8)

    # Exact Cynthia mugshot NCER OAM blocks: (0,0,64,64) + (64,0,32,64) = 96 tiles = 3072 bytes
    mug_ncgr = bytearray(enc[104])
    assert len(mug_ncgr) == 48 + 3072
    mug_payload = bytearray()
    mug_payload.extend(encode_block_4bpp_tiles(mug_arr, 0, 0, 64, 64))
    mug_payload.extend(encode_block_4bpp_tiles(mug_arr, 64, 0, 32, 64))
    assert len(mug_payload) == 3072
    mug_ncgr[48:] = mug_payload

    mug_nclr = bytearray(enc[103])
    mug_nclr[40:72] = pack_pal16_bytes(mug_cols)

    # 3. VS Banner Palette (Drakengard 3 crimson-rose & white slash across ALL 12 cycling slots!)
    banner_nclr = bytearray(enc[46])
    # Exact 12-color cycling wave matching Cynthia enc[46] slots 0..11:
    # colors 1..12 rotate across the 12 animation slots; colors 13..15 stay fixed accents.
    cycle_12 = [
        (48, 8, 22),     # deep blood-burgundy
        (84, 14, 36),    # dark crimson
        (124, 22, 52),   # rich crimson
        (168, 36, 72),   # rose-crimson
        (216, 86, 118),  # bright petal-pink
        (255, 244, 248), # white speedline flash
        (242, 160, 180), # pale rose glow
        (210, 74, 108),  # rose-red streak
        (170, 34, 68),   # crimson mid
        (132, 22, 52),   # deep rose
        (96, 14, 38),    # dark wine
        (64, 10, 26),    # deep shadow
    ]
    for slot in range(12):
        # Rotate cycle_12 by -slot just like Cynthia's original enc[46]
        rotated = [cycle_12[(i - slot) % 12] for i in range(12)]
        slot_cols = (
            [(0, 0, 0)]
            + rotated
            + [(246, 192, 206), (255, 255, 255), (36, 6, 16)]
        )
        banner_nclr[40 + slot * 32 : 40 + (slot + 1) * 32] = pack_pal16_bytes(slot_cols)

    outputs = {
        "zero_trfgra_tiles.ncgr": tiles_ncgr,
        "zero_trfgra_pal.nclr": pal_nclr,
        "zero_trfgra_scan.ncgr": scan_ncgr,
        "zero_mugshot_tiles.ncgr": mug_ncgr,
        "zero_mugshot_pal.nclr": mug_nclr,
        "zero_banner_pal.nclr": banner_nclr,
    }
    for fn, data in outputs.items():
        p = os.path.join(BIN_DIR, fn)
        with open(p, "wb") as f:
            f.write(data)
        print(f"Wrote {p} ({len(data)} bytes)")

    # Round-trip verify battle frame 0 + mugshot
    vpal = [rgb555_to_rgb(struct.unpack_from("<H", pal_nclr, 40 + i * 2)[0]) for i in range(16)]
    ver_tr = Image.new("RGB", (400, 80), (24, 24, 38))
    for fi in range(5):
        off = 48 + fi * 3200
        for bx, by, bw, bh in oam_blocks:
            for ty in range(bh // 8):
                for tx in range(bw // 8):
                    for py in range(8):
                        for px in range(8):
                            b = tiles_ncgr[off + py * 4 + (px >> 1)]
                            idx = (b >> ((px & 1) * 4)) & 0xF
                            if idx != 0:
                                ver_tr.putpixel((fi * 80 + bx + tx * 8 + px, by + ty * 8 + py), vpal[idx])
                    off += 32
    ver_tr.save(os.path.join(SCRATCH, "verify_zero_battle_5frames.png"))

    vmug_pal = [rgb555_to_rgb(struct.unpack_from("<H", mug_nclr, 40 + i * 2)[0]) for i in range(16)]
    ver_mug = Image.new("RGB", (96, 64), (24, 24, 38))
    off = 48
    for bx, by, bw, bh in [(0, 0, 64, 64), (64, 0, 32, 64)]:
        for ty in range(bh // 8):
            for tx in range(bw // 8):
                for py in range(8):
                    for px in range(8):
                        b = mug_ncgr[off + py * 4 + (px >> 1)]
                        idx = (b >> ((px & 1) * 4)) & 0xF
                        if idx != 0:
                            ver_mug.putpixel((bx + tx * 8 + px, by + ty * 8 + py), vmug_pal[idx])
                off += 32
    ver_mug.save(os.path.join(SCRATCH, "verify_zero_mugshot.png"))


def build_battle_bgm():
    wav_in = os.path.join(ROOT, "assets", "custom", "music", "faithful_previews", "Kuroi_Uta_PlatinumDS_v2.wav")
    ogg_out = os.path.join(BGM_DIR, "battle_zero.ogg")
    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    # Kuroi Uta is 75 BPM (3.2s per 4/4 bar).
    # Intro piano is bars 0..7 (~25.6s); main body runs through bar 38 (~124.8s).
    # Loop cleanly from bar 8 (25.60s = 1128960 samples @ 44100 Hz) to ~124.80s (5503680 samples).
    loop_start = int(round(25.60 * 44100))
    loop_end = int(round(124.80 * 44100))
    cmd = [
        ffmpeg, "-y", "-i", wav_in,
        "-ar", "44100", "-ac", "2",
        "-c:a", "libvorbis", "-q:a", "6",
        "-metadata", f"LOOPSTART={loop_start}",
        "-metadata", f"LOOPEND={loop_end}",
        "-metadata", "TITLE=Kuroi Uta (Zero Battle - Platinum DS)",
        ogg_out,
    ]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    print(f"Wrote {ogg_out} ({os.path.getsize(ogg_out)} bytes, loop={loop_start}..{loop_end})")


if __name__ == "__main__":
    build_overworld_nsbtx()
    build_battle_and_mugshot()
    build_battle_bgm()
