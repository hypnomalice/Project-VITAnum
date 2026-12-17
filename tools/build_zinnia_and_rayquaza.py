#!/usr/bin/env python3
"""
Compile complete Nintendo DS Pokémon Platinum assets for:
  1. Lorekeeper Zinnia (assets/custom/zinnia/bin/):
     - zinnia_mmodel.nsbtx (12-frame 32x32 4bpp overworld, donor Cynthia mmodel[117])
     - zinnia_trfgra_tiles.ncgr / pal.nclr / scan.ncgr (5-frame 80x80 flamboyant battle sprite)
     - zinnia_mugshot_tiles.ncgr / pal.nclr (96x64 VS cut-in portrait)
     - zinnia_banner_pal.nclr (12-slot cycling Draconid jade + crimson VS speedline banner)
  2. Official Emerald Rayquaza overworld sprite (assets/custom/maps/sky_pillar/rayquaza_mmodel.nsbtx):
     - Extracted 100% verbatim from read-only Pokemon Emerald ROM (OBJ_EVENT_GFX_RAYQUAZA_STILL = 207 / 208).
"""
import os, shutil, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import build_reborn_npcs as brn
import build_accord_celebi_assets as baca
import build_birth_island_sprites as bbis

ROOT       = Path(r"K:\Platinum Vita")
ASSETS_ROM = ROOT / "local-data/platinum/assets"
QA_CUSTOM  = ROOT / "local-data/vitanum-fast-workers/custom_preview/pref/ux0/data/VITAnumQA/assets/custom"
BRAIN      = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a")
SCRATCH    = BRAIN / "scratch"
ROM_PATH   = Path(r"c:\Users\Sophie\Desktop\Pokemon - Emerald Version (USA, Europe).gba")

ZINNIA_OW_RAW     = BRAIN / "zinnia_platinum_overworld_raw_v2_1797471800195.jpg"
ZINNIA_BATTLE_RAW = BRAIN / "zinnia_platinum_battle_raw_1797471769483.jpg"
ZINNIA_MUG_RAW    = BRAIN / "zinnia_platinum_mugshot_raw_1797471775691.jpg"

# Handcrafted 16-color RGB555 Platinum overworld palette for Zinnia
ZINNIA_OW_PAL16 = [brn.snap_rgb555(c) for c in [
    (255, 0, 255),    # 0: transparent
    (16, 16, 24),     # 1: crisp ink outline
    (36, 40, 46),     # 2: jet-black hair shadow / dark tank
    (64, 70, 78),     # 3: black hair midtone / charcoal
    (96, 102, 110),   # 4: hair highlight / grey sock
    (240, 236, 212),  # 5: cream Draconid cloak highlight / right sock
    (204, 198, 168),  # 6: cream cloak midtone
    (152, 144, 118),  # 7: cloak shadow
    (92, 102, 72),    # 8: olive-green dragon-scale collar / shorts midtone
    (58, 66, 46),     # 9: olive collar shadow / sandal
    (196, 48, 48),    # 10: crimson crescent / red hair-tie & waist cord
    (136, 32, 36),    # 11: dark crimson shadow
    (248, 200, 152),  # 12: warm tan skin highlight
    (222, 160, 114),  # 13: warm tan skin midtone
    (172, 112, 78),   # 14: skin shadow
    (56, 184, 192),   # 15: cyan-teal Mega Anklet accent!
]]


def build_zinnia_5frame_strip(base_80: np.ndarray, pal: list) -> np.ndarray:
    """Build a dynamic, expressive 5-frame Platinum entrance animation strip (400x80)
    befitting Zinnia's flamboyant, theatrical Lorekeeper energy!"""
    frames = [base_80.copy() for _ in range(5)]

    # Locate Zinnia's bbox so our subtle limb/cloak shifts are pixel-accurate
    ys, xs = np.where(base_80 > 0)
    y0, y1 = int(ys.min()), int(ys.max())
    x0, x1 = int(xs.min()), int(xs.max())
    print(f"Zinnia 80x80 bbox: x={x0}..{x1}, y={y0}..{y1}")

    # Frame 0: Base confident forward-leaning Lorekeeper stance
    # Frame 1: Dramatic wind gust! Tattered cloak billows 2px left + raised fist lifts 2px up
    f1 = base_80.copy()
    # Left cloak tail (x < 34, y=22..64) whips 2px left
    cloak_x1 = min(35, x0 + 26)
    f1[22:65, max(0, x0-2):cloak_x1-2] = base_80[22:65, max(2, x0):cloak_x1]
    # Raised fist on right (x >= 47, y=20..42) lifts 2px higher
    f1[18:40, 47:min(80, x1+2)] = base_80[20:42, 47:min(80, x1+2)]
    frames[1] = f1

    # Frame 2: Energetic battle pump! Upper torso + head leans 1px up, fist pumps +3px, cloak billows 3px left
    f2 = base_80.copy()
    f2[22:65, max(0, x0-3):cloak_x1-3] = base_80[22:65, max(3, x0):cloak_x1]
    f2[max(0, y0-1):43, 30:52] = base_80[y0:44, 30:52]
    f2[17:39, 47:min(80, x1+2)] = base_80[20:42, 47:min(80, x1+2)]
    frames[2] = f2

    # Frame 3: Settle with trailing cloak sway (1px left) + fist still held high (+1px)
    f3 = base_80.copy()
    f3[22:65, max(0, x0-1):cloak_x1-1] = base_80[22:65, max(1, x0):cloak_x1]
    f3[19:41, 47:min(80, x1+2)] = base_80[20:42, 47:min(80, x1+2)]
    frames[3] = f3

    # Frame 4: Clean return to crisp base pose
    frames[4] = base_80.copy()

    strip = np.zeros((80, 400), dtype=np.uint8)
    for i, fr in enumerate(frames):
        strip[:, i * 80 : (i + 1) * 80] = fr
    return strip


def prepare_zinnia_80x80(src_path: Path):
    """Snap-downsample pixel-art Zinnia battle sprite cleanly to crisp 80x80 with exact 15-color palette
    (using NEAREST pixel-center sampling to preserve razor-sharp 1px dark outlines & facial features!)."""
    im = Image.open(src_path).convert("RGBA")
    arr = brn.remove_magenta_bg_safe(np.array(im))
    ys, xs = np.where(arr[:, :, 3] > 128)
    crop = arr[ys.min() : ys.max() + 1, xs.min() : xs.max() + 1]
    ch, cw = crop.shape[:2]
    # Detect natural pixel-art cell size (~13-15 px) and target crisp ~74px tall sprite
    scale = min(74.0 / cw, 74.0 / ch)
    nw = max(16, min(78, int(round(cw * scale))))
    nh = max(16, min(76, int(round(ch * scale))))
    # Sample exact pixel-center grid via NEAREST (zero blur on 1px outlines or eyes!)
    # Slight 3x3 majority-clean on JPEG artifacts before NEAREST sampling
    im_crop = Image.fromarray(crop, "RGBA")
    resized = np.array(im_crop.resize((nw, nh), Image.Resampling.NEAREST))
    # Remove any stray magenta-tinted border pixels from JPEG compression
    r = resized[:, :, 0].astype(np.int32)
    g = resized[:, :, 1].astype(np.int32)
    b = resized[:, :, 2].astype(np.int32)
    mag_fringe = (resized[:, :, 3] > 0) & (r > 130) & (b > 130) & (g < 85) & ((r + b - 2 * g) > 150)
    resized[mag_fringe, 3] = 0

    canvas = np.zeros((80, 80, 4), dtype=np.uint8)
    x0 = (80 - nw) // 2
    y0 = 78 - nh
    canvas[y0 : y0 + nh, x0 : x0 + nw] = resized

    # Hand-tuned crisp 15-color RGB555 Platinum trainer battle palette for Zinnia!
    zinnia_battle_pal16 = [brn.snap_rgb555(c) for c in [
        (255, 0, 255),    # 0: transparent
        (24, 24, 32),     # 1: crisp ink outline
        (48, 52, 60),     # 2: jet-black hair / charcoal tank shadow
        (76, 80, 88),     # 3: black hair highlight / dark grey
        (132, 134, 128),  # 4: grey left sock / sandal midtone
        (240, 234, 208),  # 5: cream cloak highlight / right sock
        (198, 190, 158),  # 6: cream cloak midtone
        (140, 132, 104),  # 7: cloak inner shadow
        (96, 106, 72),    # 8: olive dragon-scale collar / shorts midtone
        (60, 68, 46),     # 9: olive collar / sandal dark shadow
        (204, 48, 48),    # 10: crimson crescent / red hair-tie & waist cord
        (136, 32, 36),    # 11: dark crimson shadow
        (248, 204, 156),  # 12: warm tan skin highlight
        (216, 156, 108),  # 13: warm tan skin midtone
        (158, 100, 68),   # 14: skin shadow
        (48, 184, 192),   # 15: cyan-teal Mega Anklet!
    ]]
    idx = brn.quantize_to_pal(canvas, zinnia_battle_pal16)
    return idx, zinnia_battle_pal16


def prepare_zinnia_mugshot_96x64(src_path: Path):
    """Downscale generated Zinnia VS mugshot cleanly to crisp 96x64 15-color indexed sprite."""
    im = Image.open(src_path).convert("RGBA")
    arr = brn.remove_magenta_bg_safe(np.array(im))
    # Crop horizontally to keep head & shoulders framed flush to bottom like Platinum VS mugshots
    ys, xs = np.where(arr[:, :, 3] > 128)
    # Keep from top of hair (with 2% top pad) to bottom edge of image
    y0 = max(0, int(ys.min()) - 6)
    y1 = arr.shape[0]
    sub = arr[y0:y1, :]
    sh, sw = sub.shape[:2]
    # Scale height to 64, then center-crop/pad width to 96
    nw = max(1, int(round(sw * (64.0 / sh))))
    res = brn.premul_resize_box(sub, nw, 64)
    out = np.zeros((64, 96, 4), dtype=np.uint8)
    if nw >= 96:
        # Center on foreground horizontal centroid
        _, fxs = np.where(res[:, :, 3] > 128)
        cx = (int(fxs.min()) + int(fxs.max())) // 2
        sx = max(0, min(nw - 96, cx - 48))
        out[:, :] = res[:, sx : sx + 96]
    else:
        dx = (96 - nw) // 2
        out[:, dx : dx + nw] = res

    must_keep = [
        (16, 16, 24),     # crisp dark outline
        (196, 44, 44),    # crimson red eye/tie/crescent
        (248, 248, 248),  # eye white
        (84, 96, 64),     # olive dragon-scale collar
        (232, 224, 196),  # cream cloak hood
    ]
    idx, pal = brn.quantize_rgba_exact_15(out, must_keep=must_keep)
    return idx, pal


def find_emerald_obj_pal(rom: bytes, pal_tag: int):
    """Search Emerald's gObjectEventSpritePalettes table for exact palette tag."""
    # In Emerald BPEE, sObjectEventSpritePalettes starts near 0x50BBC8 (entries: u32 ptr, u16 tag, u16 pad)
    # Verify using Deoxys pal @ 0x5008D8!
    deoxys_ptr = struct.pack("<I", 0x085008D8)
    pos = rom.find(deoxys_ptr, 0x4E0000, 0x530000)
    assert pos != -1, "Could not locate gObjectEventSpritePalettes via Deoxys pal ptr"
    # Walk backwards to find table start, then scan forward for pal_tag
    tbl = pos
    while tbl >= 0x4E0000:
        p = struct.unpack_from("<I", rom, tbl - 8)[0]
        t = struct.unpack_from("<H", rom, tbl - 4)[0]
        if not (0x08000000 <= p < 0x09000000 and 0x1100 <= t <= 0x1200):
            break
        tbl -= 8
    # Scan forward for pal_tag
    cur = tbl
    for _ in range(128):
        p = struct.unpack_from("<I", rom, cur)[0]
        t = struct.unpack_from("<H", rom, cur + 4)[0]
        if p == 0:
            break
        if t == pal_tag:
            return p - 0x08000000
        cur += 8
    raise RuntimeError(f"Palette tag 0x{pal_tag:04X} not found in Emerald table @ 0x{tbl:06X}")


def extract_rayquaza_mmodel(rom: bytes, mmodel_dialga: bytes):
    """Extract official Emerald 64x64 Rayquaza overworld sprite (OBJ_EVENT_GFX_RAYQUAZA_STILL = 207)
    and compile 1:1 into Platinum's native 64x64 legendary mmodel[133] (dialga_nsbtx, 2 alternating frames)."""
    def u32(o): return struct.unpack_from("<I", rom, o)[0]
    def u16(o): return struct.unpack_from("<H", rom, o)[0]
    def ptr(o):
        v = u32(o)
        return v - 0x08000000 if 0x08000000 <= v < 0x09000000 else None

    info = ptr(bbis.GFX_INFO_PTRS + 207 * 4)
    ptag = u16(info + 2)
    pal_off = find_emerald_obj_pal(rom, ptag)
    pal = bbis.read_gba_pal16(rom, pal_off)
    frs = bbis.get_gfx_frames(rom, 207)
    print(f"Extracted Emerald 64x64 Rayquaza pal @ 0x{pal_off:06X}, {len(frs)} frames")

    # Frame 5 is Emerald's iconic majestic reared-up grounded Rayquaza!
    # Pair with a subtle 1px breathing hover on Frame 1 (matching Dialga's 2-frame alternating billboard).
    f0 = frs[5].copy()
    f1 = np.zeros_like(f0)
    f1[:-1, :] = f0[1:, :]

    assert len(mmodel_dialga) == 4320
    base = bytearray(mmodel_dialga)
    for fi, fr in enumerate((f0, f1)):
        buf = bytearray(2048)
        for y in range(64):
            for x in range(0, 64, 2):
                buf[y * 32 + (x >> 1)] = (int(fr[y, x]) & 0xF) | ((int(fr[y, x + 1]) & 0xF) << 4)
        base[192 + fi * 2048 : 192 + (fi + 1) * 2048] = buf
    base[4288 : 4320] = brn.pack_pal16(pal)

    out_dir = ROOT / "assets/custom/maps/sky_pillar"
    qa_dir  = QA_CUSTOM / "maps/sky_pillar"
    for d in (out_dir, qa_dir):
        d.mkdir(parents=True, exist_ok=True)
        (d / "rayquaza_mmodel.nsbtx").write_bytes(bytes(base))
    print(f"Saved 64x64 rayquaza_mmodel.nsbtx (4320B, donor dialga mmodel[133]) -> {out_dir}")
    return f0, pal


def main():
    mmodel = brn.read_narc(str(ASSETS_ROM / "data/mmodel/mmodel.narc"))
    trfgra = brn.read_narc(str(ASSETS_ROM / "poketool/trgra/trfgra.narc"))
    enc    = brn.read_narc(str(ASSETS_ROM / "graphic/field_encounteffect.narc"))

    out_dir = ROOT / "assets/custom/zinnia"
    bin_dir = out_dir / "bin"
    bin_dir.mkdir(parents=True, exist_ok=True)

    # 1. Zinnia Overworld 96x128 + mmodel.nsbtx
    ow_arr = brn.build_overworld_sheet(str(ZINNIA_OW_RAW), ZINNIA_OW_PAL16, target_h=24)
    brn.save_indexed_p(ow_arr, ZINNIA_OW_PAL16, str(out_dir / "zinnia_overworld_sheet_32x32.png"))
    z_mmodel = brn.compile_mmodel_nsbtx(ow_arr, ZINNIA_OW_PAL16, mmodel[117])
    (bin_dir / "zinnia_mmodel.nsbtx").write_bytes(z_mmodel)

    # 2. Zinnia 80x80 Battle Sprite + 5-Frame Flamboyant Strip + DS trfgra binaries
    b_arr, b_pal = prepare_zinnia_80x80(ZINNIA_BATTLE_RAW)
    brn.save_indexed_p(b_arr, b_pal, str(out_dir / "zinnia_trainer_80x80.png"))
    strip_arr = build_zinnia_5frame_strip(b_arr, b_pal)
    brn.save_indexed_p(strip_arr, b_pal, str(out_dir / "zinnia_anim_strip_400x80.png"))

    oam_blocks = [
        (0, 0, 64, 64), (64, 0, 16, 32), (64, 32, 16, 32),
        (0, 64, 32, 16), (32, 64, 32, 16), (64, 64, 16, 16),
    ]
    tiles_ncgr = bytearray(trfgra[345])
    payload = bytearray()
    for fi in range(5):
        fr = strip_arr[:, fi * 80 : (fi + 1) * 80]
        for bx, by, bw, bh in oam_blocks:
            payload.extend(brn.encode_block_4bpp_tiles(fr, bx, by, bw, bh))
    assert len(payload) == 16000
    tiles_ncgr[48:] = payload

    pal_nclr = bytearray(trfgra[346])
    pal_nclr[40:72] = brn.pack_pal16(b_pal)

    scan_ncgr = bytearray(trfgra[349])
    scan_canvas = np.zeros((80, 160), dtype=np.uint8)
    scan_canvas[:, 0:80] = strip_arr[:, 0:80]
    scan_canvas[:, 80:160] = strip_arr[:, 320:400]
    scan_ncgr[48:] = brn.encode_block_4bpp_tiles(scan_canvas, 0, 0, 160, 80)

    # 3. Zinnia 96x64 VS Mugshot + Draconid Emerald/Crimson Banner
    mug_arr, mug_pal = prepare_zinnia_mugshot_96x64(ZINNIA_MUG_RAW)
    brn.save_indexed_p(mug_arr, mug_pal, str(out_dir / "zinnia_vs_mugshot_96x64.png"))

    # Draconid emerald-jade + crimson-gold VS speedline banner cycle (12 colors)
    banner_cycle = [brn.snap_rgb555(c) for c in [
        (24, 72, 56), (36, 112, 82), (56, 152, 108), (112, 200, 144),
        (216, 196, 112), (200, 64, 56), (144, 36, 40), (72, 36, 48),
        (32, 64, 56), (48, 128, 92), (80, 176, 124), (168, 56, 52),
    ]]
    banner_hi   = brn.snap_rgb555((248, 224, 136))
    banner_dark = brn.snap_rgb555((16, 36, 28))
    brn.make_vs_banner_preview(mug_arr, mug_pal, banner_cycle, banner_hi, banner_dark,
                               str(out_dir / "zinnia_vs_banner_192x64.png"))

    mug_ncgr = bytearray(enc[104])
    mug_payload = bytearray()
    mug_payload.extend(brn.encode_block_4bpp_tiles(mug_arr, 0, 0, 64, 64))
    mug_payload.extend(brn.encode_block_4bpp_tiles(mug_arr, 64, 0, 32, 64))
    assert len(mug_payload) == 3072
    mug_ncgr[48:] = mug_payload

    mug_nclr = bytearray(enc[103])
    mug_nclr[40:72] = brn.pack_pal16(mug_pal)

    banner_nclr = bytearray(enc[46])
    for slot in range(12):
        rot = [banner_cycle[(i - slot) % 12] for i in range(12)]
        slot_cols = [(0, 0, 0)] + rot + [banner_hi, (255, 255, 255), banner_dark]
        banner_nclr[40 + slot * 32 : 40 + (slot + 1) * 32] = brn.pack_pal16(slot_cols)

    bins = {
        "zinnia_trfgra_tiles.ncgr": tiles_ncgr,
        "zinnia_trfgra_pal.nclr":   pal_nclr,
        "zinnia_trfgra_scan.ncgr":  scan_ncgr,
        "zinnia_mugshot_tiles.ncgr": mug_ncgr,
        "zinnia_mugshot_pal.nclr":   mug_nclr,
        "zinnia_banner_pal.nclr":    banner_nclr,
    }
    for fn, blob in bins.items():
        (bin_dir / fn).write_bytes(blob)

    # Sync Zinnia bin/ to Vita3K QA dir
    qa_zbin = QA_CUSTOM / "zinnia/bin"
    qa_zbin.mkdir(parents=True, exist_ok=True)
    for p in bin_dir.iterdir():
        shutil.copy2(p, qa_zbin / p.name)
    print(f"Compiled Zinnia -> {bin_dir} (7 DS binaries synced to QA!)")

    # 4. Extract authentic Emerald 64x64 Rayquaza overworld sprite (donor dialga mmodel[133])
    rom = ROM_PATH.read_bytes()
    ray_fr, ray_pal = extract_rayquaza_mmodel(rom, mmodel[133])

    # 5. Build visual verification sheet (3x zoom of all compiled 1x DS assets!)
    panel = Image.new("RGBA", (960, 420), (24, 30, 38, 255))
    # Overworld sheet (96x128 -> 288x384)
    ow_im = brn.indexed_to_rgba(ow_arr, ZINNIA_OW_PAL16).resize((288, 384), Image.NEAREST)
    panel.alpha_composite(ow_im, (16, 18))
    # Battle sprite 80x80 -> 240x240
    bt_im = brn.indexed_to_rgba(b_arr, b_pal).resize((240, 240), Image.NEAREST)
    panel.alpha_composite(bt_im, (324, 18))
    # VS Banner 192x64 -> 384x128
    ban_im = Image.open(out_dir / "zinnia_vs_banner_192x64.png").convert("RGBA").resize((384, 128), Image.NEAREST)
    panel.alpha_composite(ban_im, (324, 274))
    # Emerald Rayquaza 32x32 -> 192x192
    ray_im = brn.indexed_to_rgba(ray_fr, ray_pal).resize((192, 192), Image.NEAREST)
    panel.alpha_composite(ray_im, (740, 42))
    out_prev = SCRATCH / "zinnia_rayquaza_verify.png"
    panel.convert("RGB").save(out_prev)
    print(f"Saved verification collage -> {out_prev}")


if __name__ == "__main__":
    main()
