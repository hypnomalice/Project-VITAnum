#!/usr/bin/env python3
"""
Build all Dev Room Gallery & Music Player PC assets:
  1. assets/custom/gallery/jukebox_pc_mmodel.nsbtx (Gen 4 Platinum Music Player PC 32x32 sprite)
  2. 10 missing custom NPC *_mmodel.nsbtx overworld billboards (lossless from their 96x128 mode=P sheets)
  3. 16 pre-packed VSH1 binary sprite-sheet bundles (<id>_sheet.bin) for instant Vita Gallery Viewer rendering
     (includes Overworld 96x128, Trainer 80x80, 5-Frame Battle Anim 400x80, VS Mugshot 96x64, VS Banner 192x64).
"""
import shutil
import struct
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(r"K:\Platinum Vita")
ASSETS_ROM = ROOT / "local-data/platinum/assets"
CUSTOM = ROOT / "assets/custom"
OUT_DIR = CUSTOM / "gallery"
QA_GALLERY = ROOT / "local-data/vitanum-fast-workers/custom_preview/pref/ux0/data/VITAnumQA/assets/custom/gallery"

OUT_DIR.mkdir(parents=True, exist_ok=True)


def read_narc(path: Path):
    data = path.read_bytes()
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


def rgb_to_rgb555(r: int, g: int, b: int) -> int:
    return ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10)


def pack_pal16(cols) -> bytes:
    out = bytearray()
    for i in range(16):
        r, g, b = cols[i] if i < len(cols) else (0, 0, 0)
        out.extend(struct.pack("<H", rgb_to_rgb555(r, g, b)))
    return bytes(out)


def compile_mmodel_from_indexed(donor_blob: bytes, sheet_idx: np.ndarray, pal16: list, out_path: Path):
    """Pack a 96x128 4bpp indexed Platinum sheet (row0=S, row1=N, row2=W, row3=E) into donor Cynthia NSBTX."""
    base = bytearray(donor_blob)
    assert len(base) == 6760, f"Unexpected donor NSBTX size {len(base)}"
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
        sub = sheet_idx[row * 32 : (row + 1) * 32, col * 32 : (col + 1) * 32]
        fb = bytearray(512)
        for y in range(32):
            for x in range(0, 32, 2):
                fb[y * 16 + (x >> 1)] = (int(sub[y, x]) & 0xF) | ((int(sub[y, x + 1]) & 0xF) << 4)
        base[tex_base + fi * 512 : tex_base + (fi + 1) * 512] = fb
    base[pal_base : pal_base + 32] = pack_pal16(pal16)
    out_path.write_bytes(base)


def build_jukebox_pc_nsbtx(donor_blob: bytes, out_path: Path):
    """Draw a crisp Gen 4 Platinum Music Player PC terminal (32x32) with glowing cyan music note screen."""
    pal16 = [
        (255, 0, 255),    # 0: transparent
        (24, 28, 36),     # 1: dark outline
        (232, 238, 246),  # 2: bright white-silver casing highlight
        (184, 194, 208),  # 3: silver casing midtone
        (124, 134, 152),  # 4: metallic casing shadow
        (72, 82, 100),    # 5: dark steel pedestal / bezel
        (24, 52, 76),     # 6: deep LCD screen bg
        (36, 104, 148),   # 7: mid cyan screen glow
        (80, 196, 238),   # 8: bright cyan equalizer / border
        (184, 244, 255),  # 9: bright white-cyan music note highlight
        (240, 72, 80),    # 10: red power LED
        (88, 224, 120),   # 11: green active LED / eq bar
        (248, 208, 72),   # 12: gold accent / eq peak
        (52, 58, 70),     # 13: shadow / keyboard keys
        (152, 162, 178),  # 14: desk / console rim
        (208, 216, 228),  # 15: top bevel
    ]
    frame = np.zeros((32, 32), dtype=np.uint8)

    def rect(x0, y0, x1, y1, c):
        frame[y0 : y1 + 1, x0 : x1 + 1] = c

    # Outer monitor housing (x=7..24, y=6..21)
    rect(7, 6, 24, 21, 1)
    rect(8, 7, 23, 20, 3)
    rect(8, 7, 23, 8, 2)       # top highlight
    rect(8, 19, 23, 20, 4)     # bottom shadow
    rect(22, 8, 23, 19, 4)     # right bevel shadow

    # Screen bezel + deep blue LCD (x=9..22, y=9..18)
    rect(9, 9, 22, 18, 5)
    rect(10, 10, 21, 17, 6)
    # Screen glow scanline + cyan rim
    frame[10, 10:22] = 7
    # Pixel-art eighth music note (♪) in center of LCD!
    for y in range(11, 16):
        frame[y, 16] = 9
    frame[11, 17:19] = 9
    frame[12, 18] = 8
    frame[15:17, 14:17] = 9
    # Mini equalizer bars left & right
    frame[14:17, 11] = 11
    frame[13, 11] = 12
    frame[15:17, 12] = 8
    frame[14:17, 20] = 11
    frame[13, 20] = 12
    frame[15:17, 19] = 8

    # Power LEDs on monitor chin (y=19)
    frame[19, 10] = 11
    frame[19, 12] = 10
    frame[19, 19:22] = 5

    # Pedestal + keyboard deck (x=6..25, y=22..29)
    rect(12, 21, 19, 23, 1)
    rect(13, 21, 18, 23, 5)
    rect(6, 23, 25, 29, 1)
    rect(7, 24, 24, 28, 3)
    rect(7, 24, 24, 24, 15)
    rect(7, 27, 24, 28, 4)
    # Keyboard keys row
    rect(9, 25, 22, 26, 13)
    for kx in range(10, 22, 2):
        frame[25, kx] = 14
    # Speaker grilles on sides
    frame[25:27, 7] = 5
    frame[25:27, 24] = 5

    # Tile the crisp PC across all 12 frames (4x3 sheet)
    sheet = np.zeros((128, 96), dtype=np.uint8)
    for r in range(4):
        for c in range(3):
            sheet[r * 32 : (r + 1) * 32, c * 32 : (c + 1) * 32] = frame
    compile_mmodel_from_indexed(donor_blob, sheet, pal16, out_path)
    print(f"  Built Jukebox PC NSBTX: {out_path.name}")


def load_rgba_clean(path: Path, expected_w: int, expected_h: int, force_index0_trans: bool = True) -> bytes:
    """Load PNG cleanly into exact (expected_w, expected_h) RGBA8888 bytes with transparent background."""
    im = Image.open(path)
    if im.mode == "P":
        pal = im.getpalette() or []
        idx = np.asarray(im, dtype=np.uint8)
        h, w = idx.shape
        rgba = np.zeros((h, w, 4), dtype=np.uint8)
        for c_i in range(256):
            if c_i * 3 + 2 < len(pal):
                mask = idx == c_i
                if mask.any():
                    rgba[mask, 0] = pal[c_i * 3]
                    rgba[mask, 1] = pal[c_i * 3 + 1]
                    rgba[mask, 2] = pal[c_i * 3 + 2]
                    rgba[mask, 3] = 0 if (force_index0_trans and c_i == 0) else 255
        out_im = Image.fromarray(rgba, "RGBA")
    else:
        out_im = im.convert("RGBA")
        arr = np.asarray(out_im, dtype=np.uint8).copy()
        # Strip pure magenta background if any exists
        is_mag = (arr[:, :, 0] > 240) & (arr[:, :, 1] < 16) & (arr[:, :, 2] > 240)
        arr[is_mag, 3] = 0
        out_im = Image.fromarray(arr, "RGBA")

    if out_im.size != (expected_w, expected_h):
        out_im = out_im.resize((expected_w, expected_h), Image.Resampling.NEAREST)
    return out_im.tobytes("raw", "RGBA")


# All 16 Custom NPCs in Gallery Order:
# (id, display_name, need_nsbtx, ow_rel, trainer_rel, anim_rel, vs_rel, banner_rel)
CAST = [
    ("zero",     "Zero",         False, "zero/zero_overworld_sheet_32x32.png",         "zero/zero_trainer_80x80.png",          "zero/zero_anim_strip_400x80.png",     "zero/zero_vs_mugshot_96x64.png",         "zero/zero_vs_banner_192x64.png"),
    ("kaine",    "Kaine",        False, "kaine/kaine_overworld_sheet_32x32.png",       "kaine/kaine_trainer_80x80.png",        "kaine/kaine_anim_strip_400x80.png",   "kaine/kaine_vs_mugshot_96x64.png",       "kaine/kaine_vs_banner_192x64.png"),
    ("accord",   "Accord",       False, "accord/accord_overworld_sheet_32x32.png",     None,                                   None,                                  None,                                     None),
    ("zinnia",   "Zinnia",       False, "zinnia/zinnia_overworld_sheet_32x32.png",     "zinnia/zinnia_trainer_80x80.png",      "zinnia/zinnia_anim_strip_400x80.png", "zinnia/zinnia_vs_mugshot_96x64.png",     "zinnia/zinnia_vs_banner_192x64.png"),
    ("victoria", "Victoria",     False, "victoria/victoria_overworld_sheet_32x32.png", "victoria/victoria_trainer_80x80.png",  "victoria/victoria_anim_strip_400x80.png", "victoria/victoria_vs_mugshot_96x64.png", "victoria/victoria_vs_banner_192x64.png"),
    ("serra",    "Serra",        False, "serra/serra_overworld_sheet_32x32.png",       "serra/serra_trainer_80x80.png",        "serra/serra_anim_strip_400x80.png",   "serra/serra_vs_mugshot_96x64.png",       "serra/serra_vs_banner_192x64.png"),
    ("aizen",    "Aizen",        True,  "aizen/aizen_overworld_sheet_32x32.png",       "aizen/aizen_trainer_80x80.png",        "aizen/aizen_anim_strip_400x80.png",   "aizen/aizen_vs_mugshot_96x64.png",       "aizen/aizen_vs_banner_192x64.png"),
    ("rukia",    "Rukia",        True,  "rukia/rukia_overworld_sheet_32x32.png",       "rukia/rukia_trainer_80x80.png",        "rukia/rukia_anim_strip_400x80.png",   "rukia/rukia_vs_mugshot_96x64.png",       "rukia/rukia_vs_banner_192x64.png"),
    ("rina",     "Rina Tennoji", True,  "rina/rina_idol_overworld_sheet_32x32.png",    "rina/rina_idol_trainer_80x80.png",     "rina/rina_anim_strip_400x80.png",     "rina/rina_idol_vs_mugshot_96x64.png",    "rina/rina_vs_banner_192x64.png"),
    ("yohane",   "Yohane",       True,  "yohane/yohane_overworld_sheet_32x32.png",     "yohane/yohane_trainer_80x80.png",      "yohane/yohane_anim_strip_400x80.png", "yohane/yohane_vs_mugshot_96x64.png",     "yohane/yohane_vs_banner_192x64.png"),
    ("kisikil",  "Ki-sikil",     True,  "twins/livetwin_kisikil_overworld_32x32.png",  "twins/eviltwin_duo_trainer_80x80.png", "twins/twins_anim_strip_400x80.png",   "twins/eviltwin_duo_vs_mugshot_96x64.png","twins/eviltwin_vs_banner_192x64.png"),
    ("lilla",    "Lil-la",       True,  "twins/livetwin_lilla_overworld_32x32.png",    "twins/eviltwin_duo_trainer_80x80.png", "twins/twins_anim_strip_400x80.png",   "twins/eviltwin_duo_vs_mugshot_96x64.png","twins/eviltwin_vs_banner_192x64.png"),
    ("devola",   "Devola",       True,  "devola_popola/devola_overworld_sheet_32x32.png", None,                                None,                                  None,                                     None),
    ("popola",   "Popola",       True,  "devola_popola/popola_overworld_sheet_32x32.png", None,                                None,                                  None,                                     None),
    ("maya",     "Maya",         True,  "maya/maya_overworld_sheet_32x32.png",         None,                                   None,                                  "maya/maya_portrait_96x64.png",           None),
    ("suisei",   "Suisei",       True,  "suisei/suisei_overworld_sheet_32x32.png",     None,                                   None,                                  "suisei/suisei_portrait_96x64.png",       None),
]


def main():
    mmodel = read_narc(ASSETS_ROM / "data/mmodel/mmodel.narc")
    donor = mmodel[117]  # Cynthia 32x32 12-frame NSBTX

    build_jukebox_pc_nsbtx(donor, OUT_DIR / "jukebox_pc_mmodel.nsbtx")

    total_bytes = 0
    for cid, name, need_nsbtx, ow_rel, tr_rel, an_rel, vs_rel, bn_rel in CAST:
        ow_path = CUSTOM / ow_rel
        assert ow_path.is_file(), f"Missing {ow_path}"

        # 1. Build mmodel.nsbtx if needed
        if need_nsbtx:
            im = Image.open(ow_path)
            assert im.mode == "P" and im.size == (96, 128), f"Expected 96x128 mode=P for {ow_path}"
            pal_raw = im.getpalette()
            pal16 = [(pal_raw[i * 3], pal_raw[i * 3 + 1], pal_raw[i * 3 + 2]) for i in range(16)]
            arr = np.asarray(im, dtype=np.uint8)
            compile_mmodel_from_indexed(donor, arr, pal16, OUT_DIR / f"{cid}_mmodel.nsbtx")

        # 2. Pack VSH1 sprite sheet bundle
        flags = 0
        payload = bytearray()

        flags |= 1
        payload.extend(load_rgba_clean(ow_path, 96, 128, force_index0_trans=True))

        if tr_rel:
            p = CUSTOM / tr_rel
            assert p.is_file(), f"Missing {p}"
            flags |= 2
            payload.extend(load_rgba_clean(p, 80, 80, force_index0_trans=True))

        if an_rel:
            p = CUSTOM / an_rel
            assert p.is_file(), f"Missing {p}"
            flags |= 4
            payload.extend(load_rgba_clean(p, 400, 80, force_index0_trans=True))

        if vs_rel:
            p = CUSTOM / vs_rel
            assert p.is_file(), f"Missing {p}"
            flags |= 8
            # VS mugshots over banners have index 0 transparent; standalone portraits (Maya/Suisei) are opaque
            payload.extend(load_rgba_clean(p, 96, 64, force_index0_trans=(bn_rel is not None)))

        if bn_rel:
            p = CUSTOM / bn_rel
            assert p.is_file(), f"Missing {p}"
            flags |= 16
            payload.extend(load_rgba_clean(p, 192, 64, force_index0_trans=False))

        name_bytes = name.encode("ascii", "ignore")[:31].ljust(32, b"\x00")
        hdr = struct.pack("<4sI32s6I", b"VSH1", flags, name_bytes, 0, 0, 0, 0, 0, 0)
        sheet_out = OUT_DIR / f"{cid}_sheet.bin"
        sheet_out.write_bytes(hdr + payload)
        total_bytes += sheet_out.stat().st_size
        print(f"  Packed {sheet_out.name:20s} name={name:14s} flags=0x{flags:02X} ({sheet_out.stat().st_size:,} B)")

    print(f"Done! {len(CAST)} gallery sheets ({total_bytes:,} B raw) + 11 NSBTX files in {OUT_DIR}")

    # Mirror to Vita3K QA custom assets directory (including zero/kaine/accord/zinnia/victoria/serra bin)
    if QA_GALLERY.parent.is_dir():
        QA_GALLERY.mkdir(parents=True, exist_ok=True)
        for f in OUT_DIR.iterdir():
            if f.is_file():
                shutil.copy2(f, QA_GALLERY / f.name)
        for sub in ("zero/bin", "kaine/bin", "accord/bin", "zinnia/bin", "victoria/bin", "serra/bin"):
            src_d = CUSTOM / sub
            dst_d = QA_GALLERY.parent / sub
            if src_d.is_dir():
                dst_d.mkdir(parents=True, exist_ok=True)
                for f in src_d.iterdir():
                    if f.is_file():
                        shutil.copy2(f, dst_d / f.name)
        print(f"Mirrored gallery + cast bins -> {QA_GALLERY.parent}")


if __name__ == "__main__":
    main()
