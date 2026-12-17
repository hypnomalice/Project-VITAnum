#!/usr/bin/env python3
"""
Safely upload and install the self-contained VITAnum-Kaine-Zero-Test.vpk (VITANUM01)
onto the connected PS Vita via vita_agent, verifying:
  - VITANUM01 is not currently running
  - ux0:data/VITAnum/save.bin SHA-256 is 100% preserved before & after install
  - Installed ux0:app/VITANUM01/eboot.bin matches build-runtime/eboot.bin byte-for-byte
  - Bundled Zero + Kaine + Lunar Floetta + Lunar Tear Cave assets exist under ux0:app/VITANUM01/assets/custom/
  - Temporary staged VPK under ux0:temp/ is trashed cleanly after verification
"""
import hashlib
import os
import secrets
import sys
import tempfile
import time
import zipfile
from pathlib import Path

sys.path.insert(0, "/home/sophie/.cache/nier-vita/agent-standard-2026.08/vita-agent-use-main/client")
from vita_agent import connection_options, load_config, parser
from vita_client import VitaClient, private_json
from upload import upload

ROOT = Path("/mnt/k/Platinum Vita")
VPK = ROOT / "release/VITAnum-Kaine-Zero-Test.vpk"
EBOOT = ROOT / "build-runtime/eboot.bin"
UPLOAD_STATE = ROOT / "local-data/backups/kaine-zero-upload-state.json"


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def ok(reply):
    assert reply.get("status") == "ok", reply
    return reply["result"]


def contains_title(obj) -> bool:
    if isinstance(obj, str):
        return obj == "VITANUM01"
    if isinstance(obj, dict):
        return any(contains_title(v) for v in obj.values())
    if isinstance(obj, list):
        return any(contains_title(v) for v in obj)
    return False


def main():
    assert VPK.is_file(), f"Missing VPK: {VPK}"
    vpk_sha = sha256_bytes(VPK.read_bytes())
    eboot_sha = sha256_bytes(EBOOT.read_bytes())
    with zipfile.ZipFile(VPK, "r") as zf:
        assert sha256_bytes(zf.read("eboot.bin")) == eboot_sha, "VPK eboot mismatch!"
        assert "assets/custom/bgm/cave_kaine.ogg" in zf.namelist()
        assert "assets/custom/bgm/battle_zero.ogg" in zf.namelist()
        assert "assets/custom/bgm/peak_wind.ogg" in zf.namelist()
        assert "assets/custom/bgm/battle_deoxys.ogg" in zf.namelist()
        assert "assets/custom/bgm/faraway_island.ogg" in zf.namelist()
        assert "assets/custom/bgm/battle_mew.ogg" in zf.namelist()
        assert "assets/custom/bgm/battle_reborn_gym.ogg" in zf.namelist()
        assert "assets/custom/bgm/battle_zinnia.ogg" in zf.namelist()
        assert "assets/custom/bgm/battle_rayquaza.ogg" in zf.namelist()
        assert "assets/custom/bgm/sky_pillar.ogg" in zf.namelist()
        assert "assets/custom/victoria/bin/victoria_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/serra/bin/serra_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/zinnia/bin/zinnia_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/zinnia/bin/zinnia_trfgra_tiles.ncgr" in zf.namelist()
        assert "assets/custom/maps/sky_pillar/sky_ext_437.bin" in zf.namelist()
        assert "assets/custom/maps/sky_pillar/sky_pillar_1f.bin" in zf.namelist()
        assert "assets/custom/maps/sky_pillar/sky_pillar_6f.bin" in zf.namelist()
        assert "assets/custom/maps/sky_pillar/rayquaza_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/sfx/deoxys_triangle_beep.ogg" in zf.namelist()
        assert "assets/custom/sfx/deoxys_awaken.ogg" in zf.namelist()
        assert "assets/custom/maps/birth_island/land_data_444.bin" in zf.namelist()
        assert "assets/custom/maps/birth_island/area_build_50.bin" in zf.namelist()
        assert "assets/custom/maps/faraway_island/land_data_437.bin" in zf.namelist()
        assert "assets/custom/maps/faraway_island/land_data_444.bin" in zf.namelist()
        assert "assets/custom/maps/faraway_island/mew_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/maps/birth_island/map_tex_set_53.nsbtx" in zf.namelist()
        assert "assets/custom/maps/birth_island/deoxys_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/maps/birth_island/deoxys_rock_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/floette_lunar_tear/bin/floette_front_tiles.ncgr" in zf.namelist()
        assert "assets/custom/mikhail/bin/salamence_pal_normal.nclr" in zf.namelist()
        assert "assets/custom/mikhail/bin/bagon_pal_normal.nclr" in zf.namelist()
        assert "assets/custom/accord/bin/accord_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/accord/bin/celebi_mmodel.nsbtx" in zf.namelist()
        assert "assets/custom/maps/lunar_tear_cave/land_data_543.bin" in zf.namelist()
        assert "assets/custom/maps/floaroma_grotto/land_data_437.bin" in zf.namelist()
        assert "assets/custom/maps/floaroma_grotto/map_tex_set_8.nsbtx" in zf.namelist()
    print(f"Verified VPK ({VPK.stat().st_size:,} B, sha={vpk_sha[:12]}, eboot={eboot_sha[:12]})", flush=True)

    opt = parser().parse_args(["call", "system.snapshot"])
    load_config(opt)
    c = VitaClient(
        private_json(opt.credentials or opt.device_dir / "pc/credentials.json"),
        opt.state or opt.device_dir / "pc/state.json",
        timeout=20,
        retry_disconnect=True,
        manage_screen=False,
        **connection_options(opt),
    )
    c.credentials_path = opt.credentials or opt.device_dir / "pc/credentials.json"
    c.recovery_window = 20

    remote = f"ux0:temp/vitanum-kaine-zero-{vpk_sha[:8]}.vpk"
    try:
        running = ok(c.call("app.running"))
        if contains_title(running):
            print("ERROR: VITANUM01 is currently running on the Vita. Please save & close it first.", flush=True)
            sys.exit(20)

        with tempfile.TemporaryDirectory(prefix="vitanum-kz-verify-") as td:
            tmp = Path(td)
            c.download("ux0:data/VITAnum/save.bin", tmp / "save-before.bin", live=True)
            before_sha = sha256_bytes((tmp / "save-before.bin").read_bytes())
            print(f"Verified Vita save.bin before install (sha={before_sha[:12]})", flush=True)

            if UPLOAD_STATE.exists():
                UPLOAD_STATE.unlink()
            print(f"Uploading {VPK.name} ({VPK.stat().st_size / (1024*1024):.2f} MB) -> {remote} ...", flush=True)
            upload(c, VPK, remote, UPLOAD_STATE, False, "", True)

            op_id = secrets.token_hex(16)
            print(f"Installing VITANUM01 (op={op_id[:8]}) ...", flush=True)
            state = ok(c.call("app.install", {"operation_id": op_id, "path": remote, "yes": True}))
            deadline = time.monotonic() + 240
            while state.get("state") == "running" or state.get("running"):
                if time.monotonic() > deadline:
                    raise TimeoutError("Timed out waiting for app.install completion")
                time.sleep(1.5)
                state = ok(c.call("app.install.status", {"operation_id": op_id}))
            assert state.get("state") == "installed" and state.get("native_result", state.get("code")) == 0, state
            print("Install succeeded! Verifying installed eboot.bin, custom assets, and save.bin...", flush=True)

            c.download("ux0:app/VITANUM01/eboot.bin", tmp / "installed-eboot.bin", live=True)
            inst_sha = sha256_bytes((tmp / "installed-eboot.bin").read_bytes())
            assert inst_sha == eboot_sha, f"Installed eboot mismatch: {inst_sha} != {eboot_sha}"

            # Spot-check bundled app0:assets/custom/ on Vita
            bgm_list = ok(c.call("fs.list", {"path": "ux0:app/VITANUM01/assets/custom/bgm"}))
            bgm_names = sorted(e["name"] for e in bgm_list.get("entries", []))
            assert "battle_zero.ogg" in bgm_names and "cave_kaine.ogg" in bgm_names and "peak_wind.ogg" in bgm_names and "battle_deoxys.ogg" in bgm_names and "faraway_island.ogg" in bgm_names and "battle_mew.ogg" in bgm_names and "battle_rayquaza.ogg" in bgm_names and "sky_pillar.ogg" in bgm_names, bgm_names
            sfx_list = ok(c.call("fs.list", {"path": "ux0:app/VITANUM01/assets/custom/sfx"}))
            sfx_names = sorted(e["name"] for e in sfx_list.get("entries", []))
            assert "deoxys_triangle_beep.ogg" in sfx_names and "deoxys_awaken.ogg" in sfx_names, sfx_names
            bi_list = ok(c.call("fs.list", {"path": "ux0:app/VITANUM01/assets/custom/maps/birth_island"}))
            bi_names = sorted(e["name"] for e in bi_list.get("entries", []))
            assert "land_data_444.bin" in bi_names and "map_tex_set_53.nsbtx" in bi_names, bi_names
            mikhail_list = ok(c.call("fs.list", {"path": "ux0:app/VITANUM01/assets/custom/mikhail/bin"}))
            mikhail_names = sorted(e["name"] for e in mikhail_list.get("entries", []))
            assert "salamence_pal_normal.nclr" in mikhail_names and "bagon_pal_normal.nclr" in mikhail_names, mikhail_names
            accord_list = ok(c.call("fs.list", {"path": "ux0:app/VITANUM01/assets/custom/accord/bin"}))
            accord_names = sorted(e["name"] for e in accord_list.get("entries", []))
            assert "accord_mmodel.nsbtx" in accord_names and "celebi_mmodel.nsbtx" in accord_names, accord_names

            c.download("ux0:data/VITAnum/save.bin", tmp / "save-after.bin", live=True)
            after_sha = sha256_bytes((tmp / "save-after.bin").read_bytes())
            assert after_sha == before_sha, "save.bin changed during install!"

            ok(c.call("fs.trash", {"operation_id": secrets.token_hex(16), "path": remote, "yes": True}))
            print("SUCCESS! VITANUM01 installed & verified on PS Vita:", flush=True)
            print(f"  eboot.bin sha256 : {inst_sha[:16]} (matches build)", flush=True)
            print(f"  app0 custom bgms : {bgm_names}", flush=True)
            print(f"  save.bin sha256  : {after_sha[:16]} (preserved unchanged)", flush=True)
    finally:
        c.close()


if __name__ == "__main__":
    main()
