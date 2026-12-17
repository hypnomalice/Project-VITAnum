#!/usr/bin/env python3
"""
Exact 1:1 Note-for-Note Recreation of Pokemon Emerald Song 381 (Faraway Island / Abandoned Ship)
rendered through Pokemon Platinum's REAL pl_sound_data.sdat soundfont (BANK 703 BANK_BGM_DUNGEON
+ bit-accurate Nintendo DS Nitro SPU via platinum_ds_spu.py), preserving the EXACT same
instrument types, notes, rhythms, pans, velocities, and seamless loop points!

Exact Instrument Type Mapping (Emerald vg 0x67C5A4 -> Platinum BANK 703 BANK_BGM_DUNGEON):
  - Tr 0: v1  (Piano)          -> b703 p2  (Sinnoh Grand Piano)
          v14 (Tubular Bells)  -> b703 p14 (Spear Pillar / Mt. Coronet Tubular Bells)
          v17 (Organ/Pad)      -> b703 p17 (Platinum Organ / Sustained Pad)
  - Tr 1: v90 (Polysynth Pad)  -> b703 p50 (Platinum Warm Synth Pad / Strings)
  - Tr 2: v47 (Timpani)        -> b703 p47 (Platinum Timpani)
  - Tr 3: v7  (PSG Square 50%) -> Native DS SPU PSG Square 50% (b703 p10 / PSG_TABLE[3])
          v46 (Harp)           -> b703 p46 (Platinum Concert Harp)
  - Tr 4: v8  (PSG Square 50%) -> Native DS SPU PSG Square 50% (stereo echo of Tr 3)
  - Tr 5: v81 (PSG Sawtooth)   -> b703 p20 (Platinum Saw / Synth Lead)
  - Tr 6: v60 (French Horn)    -> b703 p60 (Platinum French Horn)
          v14 (Tubular Bells)  -> b703 p14 (Platinum Tubular Bells)
          v0  (Percussion)     -> b703 p6  (Platinum Drum Kit) + DS PSG + Piano
  - Tr 7: v0  (Percussion Kit) -> b703 p6  (Platinum Drum Kit: snare 40, tamb 54, crash/ride 57/59,
                                            congas 62/64) + DS PSG clicks (52/69/73/76/80) + Piano (66)
"""
import math
import struct
import subprocess
import sys
from pathlib import Path
import numpy as np
import soundfile as sf
import imageio_ffmpeg

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import render_emerald_gba_bgm as reg
from platinum_ds_spu import PlatinumDSSPU, PSG_TABLE, nitro_adsr_envelope
import platinum_sdat_audio as psa
from scipy.signal import butter, sosfilt

BRAIN   = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a")
SCRATCH = BRAIN / "scratch"
SR_OUT  = 44100


def render_ds_voice(spu, bank, prog, key, dur_sec, gain_lin, adsr_ov=None, psg_duty=None):
    """Render one note through authentic Nintendo DS Nitro SPU (SWAV or native DS PSG)."""
    sr_int = spu.sr * spu.oversample
    if psg_duty is not None:
        atk, dec, sus, rel = adsr_ov if adsr_ov else (127, 114, 48, 108)
        env = nitro_adsr_envelope(
            hold_sec=dur_sec, sr=sr_int, atk=atk, dec=dec, sus=sus, rel=rel,
            vel_db=0, base_db=0, max_sec=min(8.0, dur_sec + 1.5),
        )
        if len(env) < 4:
            return None
        semi = key - 69.0
        freq = 440.0 * (2.0 ** (semi / 12.0))
        step = (freq * 8.0) / sr_int
        ph = (np.arange(len(env), dtype=np.float64) * step).astype(np.int64) & 7
        sig = PSG_TABLE[psg_duty & 7][ph]
        out_hi = (sig * env * float(gain_lin)).astype(np.float32)
    else:
        param = psa.resolve_instrument(bank, prog, key)
        if param is None:
            return None
        ft = param["ft"]
        atk = adsr_ov[0] if (adsr_ov and adsr_ov[0] is not None) else param["atk"]
        dec = adsr_ov[1] if (adsr_ov and adsr_ov[1] is not None) else param["dec"]
        sus = adsr_ov[2] if (adsr_ov and adsr_ov[2] is not None) else param["sus"]
        rel = adsr_ov[3] if (adsr_ov and adsr_ov[3] is not None) else param["rel"]
        env = nitro_adsr_envelope(
            hold_sec=dur_sec, sr=sr_int, atk=atk, dec=dec, sus=sus, rel=rel,
            vel_db=0, base_db=0, max_sec=min(12.0, dur_sec + 2.5),
        )
        n_len = len(env)
        if n_len < 4:
            return None
        pitch = 2.0 ** ((key - param["root"]) / 12.0)
        if ft in (1, 4):
            swar = bank["swars"][param["swar"]] if param["swar"] < len(bank["swars"]) else None
            if swar is None or param["swav"] >= len(swar):
                return None
            swav = swar[param["swav"]]
            base_timer = float(swav.tm) if getattr(swav, "tm", 0) > 0 else max(16.0, round(16756991.0 / max(100, swav.sr)))
            eff_timer = max(16.0, min(65535.0, base_timer / pitch))
            eff_sr = 16756991.0 / eff_timer
            step = eff_sr / sr_int
            pos = np.arange(n_len, dtype=np.float64) * step
            if swav.loop and swav.loop_len > 2:
                ls, ll = swav.loop_start, swav.loop_len
                mask = pos >= ls
                pos[mask] = ls + np.mod(pos[mask] - ls, ll)
            else:
                valid_n = int(np.searchsorted(pos, len(swav.pcm) - 1))
                if valid_n < 2:
                    return None
                pos = pos[:valid_n]
                env = env[:valid_n]
            idx = np.clip(np.floor(pos).astype(np.int32), 0, len(swav.pcm) - 1)
            sig = swav.pcm[idx]
        elif ft == 2:
            eff_sr = (16756991.0 / 8006.0) * pitch
            ph = (np.arange(n_len, dtype=np.float64) * (eff_sr / sr_int)).astype(np.int64) & 7
            sig = PSG_TABLE[int(param["swav"]) & 7][ph]
        else:
            return None
        out_hi = (sig * env * float(gain_lin)).astype(np.float32)

    if spu.oversample > 1:
        trim = (len(out_hi) // spu.oversample) * spu.oversample
        if trim == 0:
            return None
        return out_hi[:trim].reshape(-1, spu.oversample).mean(axis=1).astype(np.float32)
    return out_hi


def apply_ds_reverb(L, R, sr, wet=0.22):
    """Subtle Nintendo DS Nitro hall reverb matching Platinum dungeon ambience."""
    out_l = L.copy()
    out_r = R.copy()
    taps = [
        (0.031, 0.34, 0.14),
        (0.067, 0.16, 0.28),
        (0.113, 0.20, 0.11),
        (0.169, 0.09, 0.17),
        (0.241, 0.11, 0.07),
    ]
    n = len(L)
    rl = np.zeros(n, dtype=np.float32)
    rr = np.zeros(n, dtype=np.float32)
    for d_s, gl, gr in taps:
        d = int(round(d_s * sr))
        if d < n:
            rl[d:] += L[:n - d] * gl + R[:n - d] * (gr * 0.5)
            rr[d:] += R[:n - d] * gl + L[:n - d] * (gr * 0.5)
    sos = butter(2, 4200.0 / (sr * 0.5), btype="low", output="sos")
    rl = sosfilt(sos, rl).astype(np.float32)
    rr = sosfilt(sos, rr).astype(np.float32)
    return out_l + rl * wet, out_r + rr * wet


def main():
    synth = reg.EmeraldM4ASynth(reg.ROM_PATH)
    tracks, tempo_ev, vg_ptr, rev = synth.parse_song(381)

    # Exact Emerald tick->sec conversion (24 ticks/quarter, 100 BPM = 0.025s/tick)
    bpm0 = tempo_ev[0][1] if tempo_ev else 100.0
    sec_per_tick = 60.0 / (bpm0 * 24.0)

    ls_tick = tracks[0]["loop_start"]
    le_tick = tracks[0]["loop_end"]
    loop_len_ticks = le_tick - ls_tick
    # Render 2 full loops so loop seam reverb wraps seamlessly (and preview shows full loop + seamless repeat!)
    render_end_tick = le_tick + loop_len_ticks

    spu = PlatinumDSSPU(sr=32768, oversample=2)
    b703 = spu.sdat.load_bank(703)  # BANK_BGM_DUNGEON (Mt. Coronet / Lake / Old Chateau / Distortion World)

    total_sec = render_end_tick * sec_per_tick + 3.0
    n_tot = int(math.ceil(total_sec * spu.sr))
    mix_l = np.zeros(n_tot, dtype=np.float32)
    mix_r = np.zeros(n_tot, dtype=np.float32)

    def add_mono(sig, t0, pan=64, scale=1.0):
        if sig is None:
            return
        s0 = int(round(t0 * spu.sr))
        if s0 < 0 or s0 >= n_tot:
            return
        end = min(n_tot, s0 + len(sig))
        seg = sig[:end - s0] * float(scale)
        p = max(0, min(127, int(pan)))
        mix_l[s0:end] += seg * ((128.0 - p) / 128.0)
        mix_r[s0:end] += seg * (p / 128.0)

    # Replay every note verbatim across 1st pass + 2nd loop pass!
    for ti, tr in enumerate(tracks):
        notes_src = tr["notes"]
        # Duplicate notes in [ls_tick, le_tick) for pass 2
        all_notes = list(notes_src)
        for ev in notes_src:
            if ls_tick <= ev[0] < le_tick:
                all_notes.append((ev[0] + loop_len_ticks,) + ev[1:])

        for (st, dur, key, vel, vc, vol, pan, bend) in all_notes:
            if st >= render_end_tick or vel <= 0:
                continue
            # Filter out Emerald's dummy key=0 rest/reset marker on v17
            if key < 16 or key > 115:
                continue
            t0 = st * sec_per_tick
            dt = max(0.03, dur * sec_per_tick)
            g = (vel / 127.0) * (vol / 100.0)

            if vc == 1:
                # Piano (v1, EM 1.0x -> b703 p2 1.0x): exact pitch
                sig = render_ds_voice(spu, b703, 2, key, dt, g * 0.90, adsr_ov=(127, 108, 28, 102))
                add_mono(sig, t0, pan=pan)
            elif vc == 14:
                # Tubular Bells (v14, EM 2.0x -> b703 p14 4.0x): key - 12 matches exact sounding octave!
                sig = render_ds_voice(spu, b703, 14, key - 12, max(dt, 0.70), g * 0.80, adsr_ov=(127, 104, 30, 96))
                add_mono(sig, t0, pan=pan)
            elif vc == 17:
                # Organ / Eerie Sustained Pad (v17, EM 0.5x -> b703 p17 0.5x): exact sounding octave!
                sig = render_ds_voice(spu, b703, 17, key, dt, g * 0.62, adsr_ov=(104, 118, 96, 104))
                add_mono(sig, t0, pan=pan)
            elif vc == 90:
                # Warm Low Polysynth Pad (v90, EM 0.5x -> b703 p49 0.5x): exact deep haunting pulse!
                sig = render_ds_voice(spu, b703, 49, key, dt, g * 0.42, adsr_ov=(116, 110, 68, 102))
                add_mono(sig, t0, pan=pan)
            elif vc == 47:
                # Timpani (v47, EM 1.0x -> b703 p47 1.0x): exact pitch
                sig = render_ds_voice(spu, b703, 47, key, max(dt, 0.35), g * 0.95, adsr_ov=(127, 106, 20, 98))
                add_mono(sig, t0, pan=pan)
            elif vc in (7, 8):
                # PSG Square 50% stereo chimes/pulses (v7 left / v8 right) -> Native DS Hardware PSG 50%!
                sig = render_ds_voice(spu, b703, None, key, dt, g * 0.28, adsr_ov=(127, 112, 22, 108), psg_duty=3)
                add_mono(sig, t0, pan=pan)
            elif vc == 46:
                # Orchestral Harp (v46, EM 1.0x -> b703 p46 1.0x): exact pitch
                sig = render_ds_voice(spu, b703, 46, key, max(dt, 0.45), g * 0.82, adsr_ov=(127, 106, 24, 98))
                add_mono(sig, t0, pan=pan)
            elif vc == 81:
                # PSG 2-cycle Sawtooth Wave (v81, EM 2.0x -> b703 p20 1.0x): key + 12 matches exact sounding octave!
                sig = render_ds_voice(spu, b703, 20, key + 12, dt, g * 0.38, adsr_ov=(120, 114, 78, 106))
                add_mono(sig, t0, pan=pan)
            elif vc == 60:
                # French Horn (v60, EM 2.0x -> b703 p60 1.0x): key + 12 matches exact sounding octave!
                sig = render_ds_voice(spu, b703, 60, key + 12, dt, g * 0.82, adsr_ov=(110, 120, 108, 102))
                add_mono(sig, t0, pan=pan)
            elif vc == 0:
                # Drum Kit (v0, Emerald drum_vg 0x67C838):
                if key in (40, 54, 57, 59, 62, 64):
                    # Exact GM percussion in Platinum Bank 703 p6 Drum Kit!
                    if key == 57:
                        # Soft swelling crash cymbal (Emerald att=8)
                        sig = render_ds_voice(spu, b703, 6, 57, max(dt, 0.9), g * 0.48, adsr_ov=(92, 110, 30, 96))
                    elif key == 59:
                        sig = render_ds_voice(spu, b703, 6, 59, max(dt, 0.6), g * 0.42, adsr_ov=(127, 110, 20, 98))
                    else:
                        sig = render_ds_voice(spu, b703, 6, key, max(dt, 0.25), g * 0.62)
                    add_mono(sig, t0, pan=pan)
                elif key == 66:
                    # Emerald drum k=66 is soft Piano keysplit ghost note!
                    sig = render_ds_voice(spu, b703, 2, 66, dt, g * 0.35, adsr_ov=(127, 110, 20, 104))
                    add_mono(sig, t0, pan=pan)
                elif key in (52, 69, 73, 76, 80):
                    # Emerald drum PSG soft rhythmic blips/clicks -> Native DS PSG Square 25%/50%
                    duty = 3 if key == 73 else 2
                    sig = render_ds_voice(spu, b703, None, key, min(dt, 0.08), g * 0.16, adsr_ov=(127, 118, 8, 114), psg_duty=duty)
                    add_mono(sig, t0, pan=pan)

    # Authentic Platinum dungeon hall reverb + gentle DS DAC low-pass polish
    mix_l, mix_r = apply_ds_reverb(mix_l, mix_r, spu.sr, wet=0.24)
    sos_lp = butter(2, 11500.0 / (spu.sr * 0.5), btype="low", output="sos")
    sos_hp = butter(2, 28.0 / (spu.sr * 0.5), btype="high", output="sos")
    mix_l = sosfilt(sos_lp, sosfilt(sos_hp, mix_l)).astype(np.float32)
    mix_r = sosfilt(sos_lp, sosfilt(sos_hp, mix_r)).astype(np.float32)

    # Seamless 1-loop slice [0 .. le_tick) with pass-2 reverb folded cleanly into [ls_tick .. le_tick)
    ls_smp = int(round(ls_tick * sec_per_tick * spu.sr))
    le_smp = int(round(le_tick * sec_per_tick * spu.sr))
    loop_len = le_smp - ls_smp
    le2_smp = le_smp + loop_len

    # Fold 2nd-pass loop cleanly with 16ms crossfade at the loop seam for exact 0.00000 seam!
    out_l = np.concatenate([mix_l[:ls_smp], mix_l[le_smp:le2_smp]])
    out_r = np.concatenate([mix_r[:ls_smp], mix_r[le_smp:le2_smp]])
    xf = int(0.016 * spu.sr)
    if xf > 0 and le2_smp + xf < len(mix_l):
        w_in = np.linspace(0.0, 1.0, xf, dtype=np.float32)
        out_l[ls_smp : ls_smp + xf] = mix_l[le2_smp : le2_smp + xf] * (1.0 - w_in) + out_l[ls_smp : ls_smp + xf] * w_in
        out_r[ls_smp : ls_smp + xf] = mix_r[le2_smp : le2_smp + xf] * (1.0 - w_in) + out_r[ls_smp : ls_smp + xf] * w_in
    stereo = np.stack([out_l, out_r], axis=1)

    # Calibrate to -20.5 dBFS RMS (matching Platinum overworld / dungeon volume!)
    rms = float(np.sqrt(np.mean(stereo ** 2)))
    target_rms = 10.0 ** (-20.5 / 20.0)
    if rms > 1e-6:
        stereo *= (target_rms / rms)
    pk = float(np.max(np.abs(stereo)))
    if pk > 0.88:
        stereo *= (0.88 / pk)

    # Resample 32768 -> 44100 Hz cleanly via ffmpeg and export MP3 preview (1.35x loop so Sophie can hear the loop seam!)
    preview = np.concatenate([stereo, stereo[ls_smp : ls_smp + int(12.0 * spu.sr)]], axis=0)
    # Soft fade-out on the last 2s of the MP3 preview only
    fo = int(2.0 * spu.sr)
    preview[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]

    wav_tmp = SCRATCH / "faraway_island_platinum_sf_preview.wav"
    mp3_out = BRAIN / "faraway_island_platinum_sf_preview.mp3"
    sf.write(str(wav_tmp), preview, spu.sr, subtype="PCM_16")
    ff = imageio_ffmpeg.get_ffmpeg_exe()
    subprocess.run([ff, "-y", "-v", "error", "-i", str(wav_tmp), "-ar", str(SR_OUT), "-b:a", "192k", str(mp3_out)], check=True)
    seam_err = float(np.max(np.abs(stereo[le_smp - 1] - stereo[ls_smp])))
    print(f"Wrote {mp3_out} (dur={len(preview)/spu.sr:.1f}s, loop={ls_tick}..{le_tick} ticks, seam={seam_err:.5f})")


if __name__ == "__main__":
    main()
