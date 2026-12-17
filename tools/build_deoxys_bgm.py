#!/usr/bin/env python3
"""
Pokemon Platinum Epic Space-Virus Techno-Orchestral Boss Remaster of Emerald Song 551 (MUS_RG_VS_DEOXYS) [v7]

Combines Game Freak's Platinum Techno-Boss sound (SEQ_PL_BA_REGI / SEQ_PL_BA_BRAIN / SEQ_PL_BA_GIRA)
with full Sinnoh Legendary orchestral scale (SEQ_BA_DPOKE1 / SEQ_BA_CHANP):
  - SPACE-VIRUS TECHNO CORE:
      * Razor-sharp 16th-note DNA Double-Helix Techno Arpeggiator (702 p20 + p31 Regi tech-pluck, stereo ping-pong!)
      * Futuristic Laser Techno Lead (702 p20 + p21 + p31 Regi tech edge, stereo detuned + octave shimmer!)
      * Sleek Alien Satellite Telemetry Intro (filtered radar pings + rising techno sub-pulse + accelerating riser!)
      * Punchy Electronic/Rock Techno Groove (702 p6 Heavy Platinum Kit + crisp 16th techno hats + snare builds!)
      * Continuous sample-accurate 0xC0 BEND + 0xBE VOL UFO Theremin sweeps (703 p78 Distortion World Glass!)
  - EPIC MYTHICAL BOSS SCALE:
      * Soaring Full Brass Section (702 p61), Noble French Horn (702 p60), & Battle Strings (702 p48/p49 w/ 0xC1 swells)
      * Dramatic Cosmic Choir (702 p52/p53) & Tolling Spear Pillar Cathedral Bells (702 p14) on 8-bar pillars
      * Signature Platinum Battle Piano (702 p2) & Stereo Power-Chord Guitars (702 p30)
      * Monumental Boss Timpani (702 p47), War Drums (702 p51), & Orchestra Hits (702 p55) on every major drop!
"""
import math
import os
import sys
import struct
import shutil
import subprocess
from pathlib import Path
import numpy as np
import soundfile as sf
import imageio_ffmpeg

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

from platinum_ds_spu import PlatinumDSSPU, PSG_TABLE, nitro_adsr_envelope
import platinum_sdat_audio as psa

ROM_PATH = Path(r"c:\Users\Sophie\Desktop\Pokemon - Emerald Version (USA, Europe).gba")
REF_WAV  = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\ref_emerald_deoxys\ref_audio.wav")
BEEP_WAV = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch\ref_emerald_deoxys\beep_00.wav")

OUT_BGM_DIR = Path(r"K:\Platinum Vita\assets\custom\bgm")
QA_BGM_DIR  = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\bgm")
OUT_SFX_DIR = Path(r"K:\Platinum Vita\assets\custom\sfx")
QA_SFX_DIR  = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\sfx")
BRAIN       = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a")
SCRATCH     = BRAIN / "scratch"

WAIT_TBL = [
    0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,
    28,30,32,36,40,42,44,48,52,54,56,60,64,66,68,72,76,78,80,84,88,90,92,96
]
LEN_TBL = [0] + WAIT_TBL[1:]


def decode_song_551_full(rom: bytes, max_loops: int = 2):
    def u32(o): return struct.unpack_from("<I", rom, o)[0]
    def ptr(o):
        v = u32(o)
        return v - 0x08000000 if 0x08000000 <= v < 0x09000000 else None

    tbl = 0x6B49F0
    hp = ptr(tbl + 551 * 8)
    tc = rom[hp]
    tempo_events = []
    tracks = []
    loop_start_tick = 960
    loop_end_tick = 5184

    for ti in range(tc):
        pos = ptr(hp + 8 + ti * 4)
        tick = 0
        keysh = 0
        voice = 0
        vol = 100
        pan = 64
        bend = 0
        bendr = 2
        last_cmd = 0
        last_key = 60
        last_vel = 100
        ret_stack = []
        active_ties = {}
        notes = []
        bend_tl = [(0, 0.0)]
        vol_tl  = [(0, 100)]
        rept_counts = {}
        tick_at_pos = {}
        loops = 0

        for _ in range(400000):
            if pos is None or pos >= len(rom):
                break
            tick_at_pos.setdefault(pos, tick)
            b = rom[pos]
            pos += 1
            if b == 0xB1:
                break
            elif b == 0xB2:
                target = ptr(pos)
                if target is None:
                    break
                if loops == 0:
                    loop_start_tick = tick_at_pos.get(target, 960)
                    loop_end_tick = tick
                loops += 1
                if loops >= max_loops:
                    break
                pos = target
            elif b == 0xB3:
                target = ptr(pos)
                ret_stack.append(pos + 4)
                pos = target
            elif b == 0xB4:
                if ret_stack:
                    pos = ret_stack.pop()
            elif b == 0xB5:
                cnt = rom[pos]; target = ptr(pos + 1); pos += 5
                if cnt > 0:
                    rc = rept_counts.get(pos, 0) + 1
                    if rc < cnt:
                        rept_counts[pos] = rc
                        pos = target
                    else:
                        rept_counts[pos] = 0
            elif b == 0xB9:
                pos += 3
            elif b == 0xBA:
                pos += 1
            elif b == 0xBB:
                bpm = float(rom[pos] * 2)
                pos += 1
                tempo_events.append((tick, bpm))
            elif b == 0xBC:
                v = rom[pos]; pos += 1
                keysh = v - 256 if v >= 128 else v
            elif b == 0xBD:
                voice = rom[pos]; pos += 1
            elif b == 0xBE:
                last_cmd = b; vol = rom[pos]; pos += 1
                vol_tl.append((tick, vol))
            elif b == 0xBF:
                last_cmd = b; pan = rom[pos]; pos += 1
            elif b == 0xC0:
                last_cmd = b; bend = rom[pos] - 64; pos += 1
                bend_tl.append((tick, (bend / 64.0) * bendr))
            elif b == 0xC1:
                last_cmd = b; bendr = rom[pos]; pos += 1
                bend_tl.append((tick, (bend / 64.0) * bendr))
            elif b in (0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC):
                last_cmd = b; pos += 1
            elif b == 0xCD:
                pos += 2
            elif b == 0xCE:
                last_cmd = 0xCE
                if pos < len(rom) and rom[pos] < 0x80:
                    last_key = rom[pos]; pos += 1
                ek = last_key + keysh
                if ek in active_ties:
                    st, v0, vc0, vl0, pn0 = active_ties.pop(ek)
                    if tick > st:
                        notes.append((st, tick - st, ek, v0, vc0, vl0, pn0))
            elif 0x80 <= b <= 0xB0:
                tick += WAIT_TBL[b - 0x80]
            elif b >= 0xCF:
                last_cmd = b; gtp = 0
                if pos < len(rom) and rom[pos] < 0x80:
                    last_key = rom[pos]; pos += 1
                    if pos < len(rom) and rom[pos] < 0x80:
                        last_vel = rom[pos]; pos += 1
                        if pos < len(rom) and rom[pos] < 0x80:
                            gtp = rom[pos]; pos += 1
                ek = last_key + keysh
                if b == 0xCF:
                    active_ties[ek] = (tick, last_vel, voice, vol, pan)
                else:
                    notes.append((tick, max(1, LEN_TBL[b - 0xCF] + gtp), ek, last_vel, voice, vol, pan))
            else:
                if last_cmd == 0xCE:
                    last_key = b; ek = last_key + keysh
                    if ek in active_ties:
                        st, v0, vc0, vl0, pn0 = active_ties.pop(ek)
                        if tick > st:
                            notes.append((st, tick - st, ek, v0, vc0, vl0, pn0))
                elif last_cmd == 0xBE:
                    vol = b; vol_tl.append((tick, vol))
                elif last_cmd == 0xBF:
                    pan = b
                elif last_cmd == 0xC0:
                    bend = b - 64; bend_tl.append((tick, (bend / 64.0) * bendr))
                elif last_cmd == 0xC1:
                    bendr = b; bend_tl.append((tick, (bend / 64.0) * bendr))
                elif 0xC2 <= last_cmd <= 0xCC:
                    pass
                elif last_cmd >= 0xCF:
                    last_key = b; gtp = 0
                    if pos < len(rom) and rom[pos] < 0x80:
                        last_vel = rom[pos]; pos += 1
                        if pos < len(rom) and rom[pos] < 0x80:
                            gtp = rom[pos]; pos += 1
                    ek = last_key + keysh
                    if last_cmd == 0xCF:
                        active_ties[ek] = (tick, last_vel, voice, vol, pan)
                    else:
                        notes.append((tick, max(1, LEN_TBL[last_cmd - 0xCF] + gtp), ek, last_vel, voice, vol, pan))

        for ek, (st, v0, vc0, vl0, pn0) in active_ties.items():
            if tick > st:
                notes.append((st, tick - st, ek, v0, vc0, vl0, pn0))
        tracks.append((ti, notes, tick, bend_tl, vol_tl))

    tempo_events.sort(key=lambda x: x[0])
    clean_tempos = []
    for tk, bp in tempo_events:
        if clean_tempos and clean_tempos[-1][0] == tk:
            clean_tempos[-1] = (tk, bp)
        else:
            clean_tempos.append((tk, bp))
    if not clean_tempos or clean_tempos[0][0] > 0:
        clean_tempos.insert(0, (0, 128.0))

    def tick_to_sec(target_tick):
        sec = 0.0
        cur_t = 0
        cur_bpm = clean_tempos[0][1]
        for et, ebpm in clean_tempos:
            if et >= target_tick:
                break
            sec += (et - cur_t) * (60.0 / (cur_bpm * 24.0))
            cur_t = et
            cur_bpm = ebpm
        sec += (target_tick - cur_t) * (60.0 / (cur_bpm * 24.0))
        return sec

    return tick_to_sec, loop_start_tick, loop_end_tick, tracks


def eval_step_timeline(tl, t0_sec, n_samples, sr):
    t_arr = t0_sec + np.arange(n_samples, dtype=np.float64) / sr
    ts, vs = tl
    idx = np.clip(np.searchsorted(ts, t_arr, side="right") - 1, 0, len(vs) - 1)
    return vs[idx]


def render_note_trueds(spu: PlatinumDSSPU, bank: dict, prog: int, key: int,
                       dur_sec: float, gain_lin: float, t0_sec: float,
                       bend_sec_tl, vol_sec_tl=None, adsr_ov=None,
                       detune_cents: float = 0.0, swell=None):
    key = max(21, min(108, int(key)))
    param = psa.resolve_instrument(bank, prog, key)
    if param is None:
        return None
    ft = param["ft"]
    atk = adsr_ov[0] if (adsr_ov and adsr_ov[0] is not None) else param["atk"]
    dec = adsr_ov[1] if (adsr_ov and adsr_ov[1] is not None) else param["dec"]
    sus = adsr_ov[2] if (adsr_ov and adsr_ov[2] is not None) else param["sus"]
    rel = adsr_ov[3] if (adsr_ov and adsr_ov[3] is not None) else param["rel"]

    sr_int = spu.sr * spu.oversample
    env = nitro_adsr_envelope(
        hold_sec=dur_sec, sr=sr_int, atk=atk, dec=dec, sus=sus, rel=rel,
        vel_db=0, base_db=0, max_sec=min(14.0, dur_sec + 3.0), swell=swell,
    )
    n_len = len(env)
    if n_len < 4:
        return None

    bend_semi = eval_step_timeline(bend_sec_tl, t0_sec, n_len, sr_int)
    if np.ptp(bend_semi) > 0.01:
        k_sm = max(1, int(0.008 * sr_int))
        if k_sm > 1 and n_len > k_sm:
            kernel = np.ones(k_sm, dtype=np.float64) / k_sm
            bend_semi = np.convolve(np.pad(bend_semi, (k_sm//2, k_sm - 1 - k_sm//2), mode="edge"), kernel, mode="valid")

    semi_arr = (key - param["root"]) + bend_semi + (detune_cents / 100.0)
    pitch_arr = np.power(2.0, semi_arr / 12.0)

    if ft in (1, 4):
        swar_idx = param["swar"]
        swar = bank["swars"][swar_idx] if swar_idx < len(bank["swars"]) else None
        if swar is None or param["swav"] >= len(swar):
            return None
        swav = swar[param["swav"]]
        base_timer = float(swav.tm) if getattr(swav, "tm", 0) > 0 else max(16.0, round(16756991.0 / max(100, swav.sr)))
        eff_timer = np.clip(base_timer / pitch_arr, 16.0, 65535.0)
        eff_sr = 16756991.0 / eff_timer
        step_arr = eff_sr / sr_int
        pos = np.cumsum(step_arr) - step_arr[0]
        if swav.loop and swav.loop_len > 2:
            ls, ll = swav.loop_start, swav.loop_len
            mask = pos >= ls
            pos[mask] = ls + np.mod(pos[mask] - ls, ll)
            valid_n = n_len
        else:
            valid_n = int(np.searchsorted(pos, len(swav.pcm) - 1))
            if valid_n < 2:
                return None
            pos = pos[:valid_n]
            env = env[:valid_n]
        idx = np.clip(np.floor(pos).astype(np.int32), 0, len(swav.pcm) - 1)
        sig = swav.pcm[idx]
    elif ft == 2:
        eff_sr = (16756991.0 / 8006.0) * pitch_arr
        ph = np.cumsum(eff_sr / sr_int).astype(np.int64) & 7
        duty = int(param["swav"]) & 7
        sig = PSG_TABLE[duty][ph]
    else:
        return None

    vol_mod = 1.0
    if vol_sec_tl is not None:
        v_arr = eval_step_timeline(vol_sec_tl, t0_sec, len(env), sr_int)
        v0 = max(1.0, float(v_arr[0]))
        vol_mod = np.clip(v_arr / v0, 0.0, 3.0).astype(np.float32)

    out_hi = (sig * env * vol_mod * float(gain_lin)).astype(np.float32)
    if spu.oversample > 1:
        trim = (len(out_hi) // spu.oversample) * spu.oversample
        if trim == 0:
            return None
        return out_hi[:trim].reshape(-1, spu.oversample).mean(axis=1).astype(np.float32)
    return out_hi


def render_clean_tech_ping(sr: int, key: int, dur_sec: float, gain_lin: float):
    """Sleek extraterrestrial radar / satellite telemetry pulse (pure sine + subtle crystal harmonic,
    tight 1.5ms attack & rapid decay — clean futuristic sci-fi sonar, ZERO cheap buzzer or wooden clank!)."""
    freq = 440.0 * (2.0 ** ((key - 69.0) / 12.0))
    n = max(64, int(round((dur_sec + 0.028) * sr)))
    t = np.arange(n, dtype=np.float64) / sr
    # Pure sine core + glassy 2nd harmonic shimmer
    wave = 0.88 * np.sin(2.0 * np.pi * freq * t) + 0.12 * np.sin(2.0 * np.pi * (2.0 * freq) * t) * np.exp(-t / 0.012)
    atk_n = max(8, int(0.0015 * sr))
    env = np.exp(-t / max(0.015, dur_sec * 0.90))
    env[:atk_n] *= np.linspace(0.0, 1.0, atk_n)
    return (wave * env * gain_lin).astype(np.float32)


def export_birth_sfx(ff: str):
    OUT_SFX_DIR.mkdir(parents=True, exist_ok=True)
    QA_SFX_DIR.mkdir(parents=True, exist_ok=True)

    beep_aud, sr = sf.read(str(BEEP_WAV))
    pk = float(np.max(np.abs(beep_aud)))
    if pk > 1e-4:
        beep_aud = beep_aud * (0.48 / pk)
    beep_tmp = SCRATCH / "deoxys_triangle_beep_clean.wav"
    sf.write(str(beep_tmp), beep_aud, sr, subtype="PCM_16")
    beep_ogg = OUT_SFX_DIR / "deoxys_triangle_beep.ogg"
    subprocess.run([ff, "-y", "-v", "error", "-i", str(beep_tmp), "-ar", "44100", "-ac", "2",
                    "-c:a", "libvorbis", "-q:a", "5", str(beep_ogg)], check=True)
    shutil.copy2(beep_ogg, QA_SFX_DIR / beep_ogg.name)

    ref_aud, sr = sf.read(str(REF_WAV))
    aw_seg = ref_aud[int(51.2 * sr) : int(60.5 * sr)].copy()
    fn = int(0.04 * sr)
    aw_seg[:fn] *= np.linspace(0, 1, fn)[:, None]
    aw_seg[-fn:] *= np.linspace(1, 0, fn)[:, None]
    pk2 = float(np.max(np.abs(aw_seg)))
    if pk2 > 1e-4:
        aw_seg = aw_seg * (0.58 / pk2)
    aw_tmp = SCRATCH / "deoxys_awaken_clean.wav"
    sf.write(str(aw_tmp), aw_seg, sr, subtype="PCM_16")
    aw_ogg = OUT_SFX_DIR / "deoxys_awaken.ogg"
    subprocess.run([ff, "-y", "-v", "error", "-i", str(aw_tmp), "-ar", "44100", "-ac", "2",
                    "-c:a", "libvorbis", "-q:a", "5", str(aw_ogg)], check=True)
    shutil.copy2(aw_ogg, QA_SFX_DIR / aw_ogg.name)


def main():
    ff = imageio_ffmpeg.get_ffmpeg_exe()
    export_birth_sfx(ff)

    rom = ROM_PATH.read_bytes()
    tick_to_sec, loop_start_tick, loop_end_tick, tracks = decode_song_551_full(rom, max_loops=2)
    total_ticks = max(t[2] for t in tracks)
    total_sec = tick_to_sec(total_ticks)
    loop_start_sec = tick_to_sec(loop_start_tick)
    loop_end_sec = tick_to_sec(loop_end_tick)

    spu = PlatinumDSSPU(sr=32768, oversample=2)
    b702 = spu.sdat.load_bank(702)
    b703 = spu.sdat.load_bank(703)

    n_tot = int(math.ceil((total_sec + 3.0) * spu.sr))
    mix_l = np.zeros(n_tot, dtype=np.float32)
    mix_r = np.zeros(n_tot, dtype=np.float32)
    flat_bend = (np.array([0.0]), np.array([0.0]))

    def add_mono(sig, t0, pan=64, scale=1.0):
        if sig is None:
            return
        s0 = int(round(t0 * spu.sr))
        if s0 >= n_tot:
            return
        end = min(n_tot, s0 + len(sig))
        seg = sig[:end - s0] * float(scale)
        p = max(0, min(127, int(pan)))
        mix_l[s0:end] += seg * ((128.0 - p) / 128.0)
        mix_r[s0:end] += seg * (p / 128.0)

    def add_stereo_double(bank, prog, key, dt, gain, t0, b_tl, v_tl=None,
                          pan_l=42, pan_r=86, detune=4.0, delay_r=0.004, adsr_ov=None, swell=None):
        s1 = render_note_trueds(spu, bank, prog, key, dt, gain, t0, b_tl, v_tl, adsr_ov=adsr_ov, swell=swell)
        add_mono(s1, t0, pan=pan_l)
        s2 = render_note_trueds(spu, bank, prog, key, dt, gain * 0.82, t0 + delay_r, b_tl, v_tl,
                                adsr_ov=adsr_ov, detune_cents=detune, swell=swell)
        add_mono(s2, t0 + delay_r, pan=pan_r)

    def remap_tick(tk: int) -> int:
        """Skip redundant 4-bar vamp (ticks 960..1344) so the epic Horn/Brass score (orig 22.18s)
        launches one full part sooner right at 16.26s!"""
        return tk if tk < 960 else tk - 384

    def tick_to_sec_v12(tk: int) -> float:
        return tick_to_sec(remap_tick(tk))

    # Effective loop length after removing the 384-tick redundant vamp (960..1344)
    eff_loop_start_sec = tick_to_sec(960)                 # 16.26s (epic score entry!)
    eff_loop_end_sec   = tick_to_sec(loop_end_tick - 384) # ~75.52s (exact seamless loop!)

    # Rebuild tracks skipping notes inside the redundant 4-bar vamp [960..1344) and shifting >=1344 back by 384 ticks!
    remapped_tracks = []
    for ti, notes, end_tk, bend_tl, vol_tl in tracks:
        r_notes = []
        for (st, dur, key, vel, vc, vol, pan) in notes:
            if 960 <= st < 1344:
                continue
            nst = remap_tick(st)
            ndur = dur
            if st < 960 and (st + dur) > 960:
                ndur = max(1, 960 - st)
            r_notes.append((nst, ndur, key, vel, vc, vol, pan))
        r_bend = [(remap_tick(tk), v) for (tk, v) in bend_tl if not (960 <= tk < 1344)]
        r_vol  = [(remap_tick(tk), v) for (tk, v) in vol_tl  if not (960 <= tk < 1344)]
        remapped_tracks.append((ti, r_notes, remap_tick(end_tk), r_bend or [(0, 0.0)], r_vol or [(0, 100)]))
    tracks = remapped_tracks
    loop_start_tick = 960
    loop_end_tick   = loop_end_tick - 384
    loop_start_sec  = eff_loop_start_sec
    loop_end_sec    = eff_loop_end_sec

    bass_notes_raw = tracks[3][1]
    bass_by_bar = {}
    for (st, dur, key, vel, vc, vol, pan) in bass_notes_raw:
        bi = st // 96
        bass_by_bar.setdefault(bi, []).append((st, key, vel))

    # =========================================================================
    # A. RENDER ALL 10 ORIGINAL SONG 551 TRACKS — TECHNO-FORWARD PLATINUM BOSS MIX
    # =========================================================================
    for ti, notes, _, bend_tl, vol_tl in tracks:
        b_ts = np.array([tick_to_sec(tk) for tk, _ in bend_tl], dtype=np.float64)
        b_vs = np.array([v for _, v in bend_tl], dtype=np.float64)
        v_ts = np.array([tick_to_sec(tk) for tk, _ in vol_tl], dtype=np.float64)
        v_vs = np.array([v for _, v in vol_tl], dtype=np.float64)
        bend_sec_tl = (b_ts, b_vs)
        vol_sec_tl  = (v_ts, v_vs)

        for (st, dur, key, vel, vc, vol, pan) in notes:
            if key < 20 or key > 112 or vel <= 0:
                continue
            t0 = tick_to_sec(st)
            t1 = tick_to_sec(st + dur)
            dt = max(0.025, t1 - t0)
            g_lin = (vel / 127.0) * (vol / 100.0)

            if ti == 0:
                if vc == 87:
                    # Dramatic intro riff (3.75..10.3s): Heavy Stereo Dist Guitar (p30) + Techno Synth Edge (p20) + Brass Punch!
                    add_stereo_double(b702, 30, key + 24, dt, g_lin * 0.84, t0, bend_sec_tl, vol_sec_tl, pan_l=34, pan_r=94, detune=4.5)
                    sig_t = render_note_trueds(spu, b702, 20, key + 12, dt, g_lin * 0.44, t0, bend_sec_tl, vol_sec_tl)
                    add_mono(sig_t, t0, pan=64)
                elif vc == 78:
                    # Haunting Distortion World Glass (703 p78) + shimmering synth sweep
                    add_stereo_double(b703, 78, key + 12, dt, g_lin * 0.90, t0, bend_sec_tl, vol_sec_tl, pan_l=44, pan_r=84, detune=5.0, adsr_ov=(96, 127, 127, 108))
                elif vc == 30:
                    add_stereo_double(b702, 30, key + 12, dt, g_lin * 0.88, t0, bend_sec_tl, vol_sec_tl, pan_l=34, pan_r=94, detune=4.5)
                elif vc == 53:
                    add_stereo_double(b702, 48, key + 12, dt, g_lin * 0.86, t0, bend_sec_tl, vol_sec_tl, pan_l=40, pan_r=88, detune=4.0, swell=(0.70, 1.0, 0.45, 0.85))
                elif vc == 62:
                    add_stereo_double(b702, 61, key - 12, dt, g_lin * 0.96, t0, bend_sec_tl, vol_sec_tl, pan_l=42, pan_r=86, detune=3.5)
                else:
                    sig = render_note_trueds(spu, b702, 20, key, dt, g_lin * 0.72, t0, bend_sec_tl, vol_sec_tl)
                    add_mono(sig, t0, pan=pan)

            elif ti == 1:
                if vc == 14:
                    sig = render_note_trueds(spu, b702, 14, key, max(dt, 0.45), g_lin * 0.84, t0, bend_sec_tl)
                    add_mono(sig, t0, pan=88)
                elif t0 < 10.30:
                    # Centered/steady alien radar telemetry echo (NO L/R ping-pong!)
                    sig = render_clean_tech_ping(spu.sr, key, 0.022, g_lin * 0.34)
                    add_mono(sig, t0, pan=72)
                else:
                    # Wide stereo techno echo / counter-pulse (702 p20 + crisp p31 Regi tech shimmer!)
                    sig = render_note_trueds(spu, b702, 20, key, max(dt, 0.035), g_lin * 0.64, t0, bend_sec_tl, adsr_ov=(127, 108, 76, 114))
                    add_mono(sig, t0, pan=96)
                    if vel >= 30:
                        sig_r = render_note_trueds(spu, b702, 31, key, max(dt, 0.030), g_lin * 0.22, t0, bend_sec_tl, adsr_ov=(126, 92, 24, 118))
                        add_mono(sig_r, t0, pan=102)

            elif ti == 2:
                if vc == 31:
                    # Iconic Alien UFO Theremin Siren (3.28..9.56s) — eerie Distortion World Glass (703 p78) stereo!
                    add_stereo_double(b703, 78, key, dt, g_lin * 1.35, t0, bend_sec_tl, vol_sec_tl, pan_l=40, pan_r=88, detune=5.0, adsr_ov=(92, 127, 127, 108))
                elif vc in (84, 87):
                    # Driving Techno Acid/Synth Counter-Ostinato (+12st Wave RAM):
                    # Frontier Brain p20 + Dialga p21 + crisp Regi tech pluck (p31) — super futuristic!
                    sig_s = render_note_trueds(spu, b702, 20, key + 12, dt, g_lin * 0.66, t0, bend_sec_tl, vol_sec_tl, adsr_ov=(127, 106, 72, 116))
                    add_mono(sig_s, t0, pan=30)
                    sig_r = render_note_trueds(spu, b702, 31, key + 12, min(dt, 0.09), g_lin * 0.30, t0, bend_sec_tl, adsr_ov=(126, 94, 30, 118))
                    add_mono(sig_r, t0, pan=24)
                else:
                    sig = render_note_trueds(spu, b702, 21, key, dt, g_lin * 0.60, t0, bend_sec_tl, vol_sec_tl)
                    add_mono(sig, t0, pan=40)

            elif ti == 3:
                # MASSIVE TECHNO-BOSS BASS (Regi Slap/Synth Bass 702 p36 + Cynthia Synth Bass p39 + Sub-drive p37!)
                sig_c = render_note_trueds(spu, b702, 39, key, max(dt * 0.94, 0.05), g_lin * 0.96, t0, bend_sec_tl, vol_sec_tl)
                add_mono(sig_c, t0, pan=64)
                sig_r = render_note_trueds(spu, b702, 36, key, max(dt * 0.88, 0.05), g_lin * 0.66, t0, bend_sec_tl, vol_sec_tl)
                add_mono(sig_r, t0, pan=64)

                # Tight Stereo Power-Chord Rhythm Guitar (702 p30) punching accented bass strikes
                if t0 >= 10.30 and vel >= 100:
                    g_key = key + 24 if key < 42 else key + 12
                    add_stereo_double(b702, 30, g_key, min(dt * 0.85, 0.13), g_lin * 0.34, t0, flat_bend,
                                      pan_l=20, pan_r=108, detune=4.5, adsr_ov=(127, 86, 48, 116))

            elif ti == 4:
                if vc == 62:
                    add_stereo_double(b702, 61, key - 12, dt, g_lin * 0.98, t0, bend_sec_tl, vol_sec_tl, pan_l=44, pan_r=84, detune=3.5)
                elif t0 < 10.30:
                    # Centered sleek extraterrestrial radar telemetry (NO L/R ping-pong!)
                    ping_g = g_lin * (0.48 if vel >= 40 else 0.20)
                    sig_t = render_clean_tech_ping(spu.sr, key, 0.022, ping_g)
                    add_mono(sig_t, t0, pan=58)
                else:
                    # FUTURISTIC SPACE-VIRUS TECHNO LEAD (10.3s+ — FRONT & CENTER!):
                    # Stereo-detuned Frontier Brain/Giratina Lead (702 p20) + Dialga Synth (702 p21)
                    # + Crisp Regi Electronic Tech Attack (702 p31) + Octave Laser Shimmer on epic phrases!
                    sig_l = render_note_trueds(spu, b702, 20, key, dt, g_lin * 0.92, t0, bend_sec_tl, vol_sec_tl, adsr_ov=(127, 116, 102, 116))
                    add_mono(sig_l, t0, pan=48)
                    sig_r = render_note_trueds(spu, b702, 21, key, dt, g_lin * 0.78, t0 + 0.003, bend_sec_tl, vol_sec_tl,
                                               adsr_ov=(127, 116, 100, 116), detune_cents=4.5)
                    add_mono(sig_r, t0 + 0.003, pan=80)
                    # Regi techno-pluck transient bite so every staccato Deoxys synth hit snaps like a laser!
                    sig_tk = render_note_trueds(spu, b702, 31, key, min(dt, 0.085), g_lin * 0.36, t0, bend_sec_tl, adsr_ov=(127, 94, 28, 118))
                    add_mono(sig_tk, t0, pan=64)
                    # High octave crystal laser shimmer launches with the Epic Score at 16.26s (exact v10!)
                    if t0 >= 16.20 and vel >= 58 and key + 12 <= 104:
                        sig_hi = render_note_trueds(spu, b702, 20, key + 12, min(dt, 0.14), g_lin * 0.28, t0 + 0.002, bend_sec_tl,
                                                    adsr_ov=(127, 104, 58, 116), detune_cents=-4.0)
                        add_mono(sig_hi, t0 + 0.002, pan=74)

            elif ti == 5:
                if vc == 14:
                    sig = render_note_trueds(spu, b702, 14, key, max(dt, 0.65), g_lin * 0.84, t0, bend_sec_tl)
                    add_mono(sig, t0, pan=92)
                elif vc == 29:
                    add_stereo_double(b702, 30, key + 12, dt, g_lin * 0.86, t0, bend_sec_tl, vol_sec_tl, pan_l=34, pan_r=94, detune=4.5)
                else:
                    add_stereo_double(b702, 48, key, dt, g_lin * 0.94, t0, bend_sec_tl, vol_sec_tl,
                                      pan_l=38, pan_r=90, detune=4.0, swell=(0.70, 1.0, 0.44, 0.88))

            elif ti == 6:
                # EPIC SOARING FRENCH HORN (702 p60) + FULL BRASS SECTION (702 p61) + STRINGS OCTAVE (702 p48)!
                add_stereo_double(b702, 60, key, dt, g_lin * 1.04, t0, bend_sec_tl, vol_sec_tl,
                                  pan_l=42, pan_r=86, detune=3.5, swell=(0.76, 1.0, 0.40, 0.88))
                if dt >= 0.22:
                    add_stereo_double(b702, 61, key, dt, g_lin * 0.56, t0 + 0.004, bend_sec_tl, vol_sec_tl,
                                      pan_l=36, pan_r=92, detune=4.0)
                    sig_st = render_note_trueds(spu, b702, 48, key, dt, g_lin * 0.44, t0 + 0.006, bend_sec_tl, vol_sec_tl)
                    add_mono(sig_st, t0 + 0.006, pan=64)

            elif ti == 7:
                # ICONIC SPACE CHIMES: Spear Pillar Cathedral Bells (702 p14, F5->G5->C5!) + Distortion World Glass Halo
                sig = render_note_trueds(spu, b702, 14, key, max(dt, 0.90), g_lin * 1.02, t0, bend_sec_tl)
                add_mono(sig, t0, pan=40)
                sig_g = render_note_trueds(spu, b703, 78, key + 12, max(dt, 0.80), g_lin * 0.42, t0 + 0.006, bend_sec_tl, adsr_ov=(104, 108, 70, 104))
                add_mono(sig_g, t0 + 0.006, pan=88)

            elif ti == 8:
                # CRISP AUTHENTIC PLATINUM BATTLE KIT (702 p1 — exact kit approved in Rina & Jirachi!)
                if key == 36:
                    add_mono(render_note_trueds(spu, b702, 1, 35, 0.14, g_lin * 1.04, t0, flat_bend), t0, pan=64)
                elif key in (37, 38):
                    add_mono(render_note_trueds(spu, b702, 1, 40, 0.14, g_lin * 1.06, t0, flat_bend), t0, pan=64)
                elif key in (40, 42):
                    add_mono(render_note_trueds(spu, b702, 1, 42, 0.055, g_lin * 0.50, t0, flat_bend), t0, pan=74)
                elif key in (44, 46, 55):
                    add_mono(render_note_trueds(spu, b702, 1, 46, 0.13, g_lin * 0.56, t0, flat_bend), t0, pan=78)
                elif key in (49, 52, 57, 60):
                    add_mono(render_note_trueds(spu, b702, 1, 49, 0.42, g_lin * 0.78, t0, flat_bend), t0, pan=64)
                    add_mono(render_note_trueds(spu, b702, 47, 48, 0.34, g_lin * 0.68, t0, flat_bend), t0, pan=44)

            elif ti == 9:
                add_mono(render_note_trueds(spu, b702, 1, 42, 0.045, g_lin * 0.34, t0, flat_bend), t0, pan=82)

    # =========================================================================
    # B. EPIC SPACE-VIRUS TECHNO-ORCHESTRAL PLATINUM LAYERS!
    # =========================================================================

    # 1. Atmospheric Cosmic Void Drone under the Intro (0.0s .. 3.75s) + v10 Bar 5 Snare/Synth Riser into Bar 6 (10.33s)!
    add_stereo_double(b702, 49, 48, 3.65, 0.30, 0.05, flat_bend, pan_l=28, pan_r=100, detune=4.5,
                      adsr_ov=(90, 127, 127, 102), swell=(0.25, 1.0, 0.75, 0.60))
    add_mono(render_note_trueds(spu, b703, 78, 60, 3.60, 0.26, 0.10, flat_bend,
                                adsr_ov=(86, 127, 127, 100), swell=(0.20, 0.95, 0.72, 0.55)), 0.10, pan=64)

    riser_t0 = tick_to_sec(480)   # 8.83s
    riser_t1 = tick_to_sec(576)   # 10.33s
    for idx_r in range(12):
        frac = idx_r / 12.0
        rt = riser_t0 + frac * (riser_t1 - riser_t0)
        rg = 0.28 + 0.62 * (frac ** 1.4)
        add_mono(render_note_trueds(spu, b702, 1, 40, 0.08, rg * 0.68, rt, flat_bend), rt, pan=64)
        add_mono(render_note_trueds(spu, b702, 47, 48, 0.14, rg * 0.74, rt, flat_bend), rt, pan=44)
        add_mono(render_note_trueds(spu, b702, 20, 72 + idx_r, 0.07, rg * 0.44, rt, flat_bend,
                                    adsr_ov=(127, 94, 40, 116)), rt, pan=64)

    # 2. Monumental Platinum Orchestra Hits (p55) + Boss Timpani (p47) + War Drums (p51) + Tolling Bells (p14) on major drops!
    #    (Shifted -384 ticks after Bar 9 so the EPIC Horn/Brass/Choir climax slams in right at 16.26s!)
    drop_ticks = [
        (192,  53, 0.92, False),  # t=3.75s: Heavy bass intro slams in (F)
        (480,  48, 0.92, False),  # t=8.83s: Pre-drop slam (C)
        (576,  48, 1.10, True),   # t=10.33s: MAIN DROP (v10 tension vamp)!
        (960,  48, 1.12, True),   # t=16.26s: EPIC PART! Soaring French Horn + Full Brass + Cosmic Choir + Tr2!
        (1344, 48, 1.00, False),  # t=22.18s: Epic Horn phrase 2!
        (1728, 56, 1.12, True),   # t=28.11s: Big Strings/Guitar/Choir bridge (G#)!
        (2496, 48, 1.06, True),   # t=39.96s: Climax return!
        (3264, 48, 1.06, True),   # t=51.81s: Final section!
    ]
    for dtk, dkey, dg, ring_bell in drop_ticks:
        if dtk >= loop_end_tick:
            continue
        ts = tick_to_sec(dtk)
        add_mono(render_note_trueds(spu, b702, 55, dkey, 0.38, dg * 0.86, ts, flat_bend), ts, pan=64)
        add_mono(render_note_trueds(spu, b702, 47, dkey - 12 if dkey >= 52 else dkey, 0.46, dg * 0.92, ts, flat_bend), ts, pan=42)
        add_mono(render_note_trueds(spu, b702, 51, 46, 0.38, dg * 0.78, ts, flat_bend), ts, pan=86)
        if ring_bell:
            # Tolling Dialga/Spear-Pillar Cathedral Bell on monumental 8-bar drops!
            add_mono(render_note_trueds(spu, b702, 14, dkey + 12, 1.6, dg * 0.56, ts, flat_bend), ts, pan=92)

    # 3. BAR-BY-BAR SPACE-VIRUS DNA TECHNO SEQUENCER + EPIC SINNOH ORCHESTRA + TECHNO HI-HAT PULSE!
    max_bar = loop_end_tick // 96
    # Alien DNA Double-Helix 16th-note semitone offsets (Phrygian space-virus motif: Root, Oct, b2, 5th, Oct, 5th, b2, Root!)
    dna_helix_a = [0, 12, 1, 7, 12, 7, 1, 12,  0, 12, 7, 13, 12, 7, 1, 7]
    dna_helix_b = [0, 7, 12, 1,  7, 12, 13, 12, 0, 7, 12, 7, 1, 7, 12, 7]

    for bi in range(6, max_bar):  # Starts right at bar 6 (t=10.33s main drop!)
        b_tk = bi * 96
        b_t0 = tick_to_sec(b_tk)
        b_t1 = tick_to_sec(b_tk + 96)
        b_dur = max(0.5, b_t1 - b_t0)
        beat_s = b_dur / 4.0
        step16 = b_dur / 16.0

        bn = bass_by_bar.get(bi, [])
        root_pc = (bn[0][1] % 12) if bn else 0
        r_mid = 48 + root_pc
        if r_mid > 56:
            r_mid -= 12
        fifth_mid = r_mid + 7

        # A) SLEEK SPACE-VIRUS DNA 16th-NOTE TECHNO SHIMMER (v10 dynamic contour — blooms at Bar 10 = 16.26s!)
        arp_base = r_mid + 24 if r_mid <= 52 else r_mid + 12
        helix = dna_helix_a if (bi % 2 == 0) else dna_helix_b
        arp_scale = 0.22 if bi < 10 else 0.26
        for s16 in range(16):
            st_t = b_t0 + s16 * step16
            ak = arp_base + helix[s16]
            acc = 0.72 if (s16 % 4 == 0) else (1.00 if (s16 % 4 == 2) else 0.65)
            sig_a = render_note_trueds(spu, b702, 20, ak, step16 * 0.72, arp_scale * acc, st_t, flat_bend,
                                       adsr_ov=(127, 88, 22, 118))
            add_mono(sig_a, st_t, pan=58)
            if s16 % 4 == 2:
                sig_p = render_note_trueds(spu, b702, 31, ak, step16 * 0.58, arp_scale * 0.42, st_t, flat_bend,
                                           adsr_ov=(126, 84, 16, 120))
                add_mono(sig_p, st_t, pan=70)

        # (Removed ALL synthetic per-beat cymbal/hat loops — Song 551's real Tr8/Tr9 drums carry the groove cleanly!)

        # C) EPIC SWELLING PLATINUM BATTLE STRINGS (702 p48/p49) + COSMIC CHOIR (702 p52/p53) — full epic bloom right at 16.26s (Bar 10)!
        str_g = 0.48 if bi < 10 else 0.66
        add_stereo_double(b702, 49, r_mid, b_dur * 0.98, str_g * 0.76, b_t0, flat_bend,
                          pan_l=28, pan_r=100, detune=4.0, adsr_ov=(104, None, None, 108), swell=(0.50, 1.0, 0.52, 0.80))
        add_stereo_double(b702, 48, fifth_mid + 12, b_dur * 0.96, str_g * 0.56, b_t0, flat_bend,
                          pan_l=36, pan_r=92, detune=4.5, adsr_ov=(102, None, None, 108), swell=(0.45, 1.0, 0.55, 0.78))

        # Dramatic Cosmic Choir blooms right with the Epic French Horn & Full Brass at Bar 10 (16.26s)!
        if bi >= 10 and (bi % 2 == 0):
            ch_dur = b_dur * 1.94
            ch_g = 0.48
            add_stereo_double(b702, 52, r_mid + 12, ch_dur, ch_g, b_t0, flat_bend,
                              pan_l=24, pan_r=104, detune=4.5, adsr_ov=(100, 48, 95, 104), swell=(0.38, 1.0, 0.56, 0.70))
            add_mono(render_note_trueds(spu, b702, 53, fifth_mid + 12, ch_dur, ch_g * 0.82, b_t0, flat_bend,
                                        adsr_ov=(100, 48, 95, 104), swell=(0.36, 1.0, 0.58, 0.68)), b_t0, pan=64)

        # D) SIGNATURE PLATINUM BATTLE PIANO (702 p2) — crisp melodic phrasing accents on bar starts (NO constant thumping!)
        if bi % 2 == 0:
            p_oct = r_mid + 24 if r_mid <= 52 else r_mid + 12
            add_mono(render_note_trueds(spu, b702, 2, p_oct, beat_s * 0.65, 0.42, b_t0, flat_bend), b_t0, pan=56)
            add_mono(render_note_trueds(spu, b702, 2, fifth_mid + 12, beat_s * 0.50, 0.34, b_t0 + 1.5 * beat_s, flat_bend), b_t0 + 1.5 * beat_s, pan=72)

        # E) EPIC TIMPANI & WAR DRUM PUNCTUATION + 4-BAR TECHNO-SNARE BUILDUP FILLS!
        tk_key = 36 + root_pc
        while tk_key < 40: tk_key += 12
        while tk_key > 52: tk_key -= 12
        if bi % 2 == 0:
            add_mono(render_note_trueds(spu, b702, 47, tk_key, 0.28, 0.60, b_t0, flat_bend), b_t0, pan=44)
            add_mono(render_note_trueds(spu, b702, 51, 45, 0.26, 0.50, b_t0 + 2.0 * beat_s, flat_bend), b_t0 + 2.0 * beat_s, pan=84)
        if (bi % 4) == 3:
            # Clean Platinum 4-bar snare + timpani turnaround fill on the last beat!
            for step in range(4):
                ft = b_t0 + (3.0 + step * 0.25) * beat_s
                fg = 0.36 + step * 0.11
                add_mono(render_note_trueds(spu, b702, 1, 40, 0.10, fg * 0.65, ft, flat_bend), ft, pan=64)
                add_mono(render_note_trueds(spu, b702, 47, tk_key, 0.16, fg * 0.80, ft, flat_bend), ft, pan=46)

    n_1loop = int(round(loop_end_sec * spu.sr))
    st_arr = np.stack([mix_l[:n_1loop], mix_r[:n_1loop]], axis=1)
    pk = float(np.max(np.abs(st_arr)))
    if pk > 1e-6:
        st_arr = st_arr * (0.91 / pk)

    mono = st_arr.mean(1)
    for t in (0, 4, 8, 12, 16, 20, 28, 36):
        seg = mono[t * spu.sr : min(len(mono), (t + 4) * spu.sr)]
        print(f"  v7 {t:2d}s..{t+4:2d}s rms={np.sqrt(np.mean(seg**2)):.3f} peak={np.max(np.abs(seg)):.3f}")

    wav_tmp = SCRATCH / "battle_deoxys_song551_v12.wav"
    sf.write(str(wav_tmp), st_arr, spu.sr, subtype="PCM_16")

    loop_start_44k = int(round(loop_start_sec * 44100.0))
    loop_len_44k   = int(round((loop_end_sec - loop_start_sec) * 44100.0))

    OUT_BGM_DIR.mkdir(parents=True, exist_ok=True)
    QA_BGM_DIR.mkdir(parents=True, exist_ok=True)
    out_ogg = OUT_BGM_DIR / "battle_deoxys.ogg"
    subprocess.run([
        ff, "-y", "-v", "error", "-i", str(wav_tmp), "-ar", "44100", "-ac", "2",
        "-c:a", "libvorbis", "-q:a", "5",
        "-metadata", f"LOOPSTART={loop_start_44k}",
        "-metadata", f"LOOPLENGTH={loop_len_44k}",
        str(out_ogg),
    ], check=True)
    shutil.copy2(out_ogg, QA_BGM_DIR / out_ogg.name)

    prev_mp3 = BRAIN / "battle_deoxys_platinum_preview_v12.mp3"
    subprocess.run([
        ff, "-y", "-v", "error", "-i", str(out_ogg), "-t", "45",
        "-c:a", "libmp3lame", "-b:a", "192k", str(prev_mp3),
    ], check=True)
    print(f"SUCCESS: Wrote v12 {out_ogg} ({out_ogg.stat().st_size:,} B) + {prev_mp3.name}")


if __name__ == "__main__":
    main()
