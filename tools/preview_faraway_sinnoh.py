#!/usr/bin/env python3
"""
Sinnoh-Style Pokémon Platinum Arrangement of Faraway Island (Emerald Song 381)
Built exclusively from 100% REAL Pokémon Platinum pl_sound_data.sdat SWAV samples
(BANK 701 BANK_BGM_FIELD — Twinleaf / Lake Verity / Eterna Forest / Flower Paradise
+ BANK 703 orchestral percussion), preserving 100% of Song 381's melody, harmonies,
and hypnotic pulse while replacing harsh GBA chiptune buzz/clicks with lush, warm,
dreamy Platinum acoustic instruments:
  - Main Theme:        Sinnoh Concert Flute (p73) + Warm Strings (p48) + Grand Piano (p2)
  - Stereo Arpeggios:  Sinnoh Concert Harp (p46, L) <-> Celesta / Music Box (p4, R)
  - Hypnotic Pulse:    Sinnoh Rhodes EP (p5) + Hushed Pizzicato (p45)
  - Counter-Melody:    Sinnoh French Horn (p60) + Warm Clarinet (p71) + Tubular Bells (p14)
  - Deep Foundation:   Sinnoh Warm Low Strings (p49) + Fingered Bass (p33) + Timpani (p47)
  - Soft Percussion:   Hushed Tambourine, Swelling Suspended Cymbal & Soft Congas (no PSG clicks!)
"""
import math
import subprocess
import sys
from pathlib import Path
import numpy as np
import soundfile as sf
import imageio_ffmpeg
from scipy.signal import butter, sosfilt

TOOLS_DIR = r"K:\Platinum Vita\tools"
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

import render_emerald_gba_bgm as reg
from platinum_sdat_audio import SDAT, resolve_instrument
from sinnoh_bgm_arranger import SR, synth_swav_note, apply_sinnoh_hall_reverb

SDAT_PATH = r"K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat"
BRAIN     = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a")
SCRATCH   = BRAIN / "scratch"


def mix_add(mix, bank, t_sec, prog, key, dur_s, vel, pan=0.0, gain=1.0, **kw):
    s0 = int(round(t_sec * SR))
    total = len(mix)
    if s0 < 0 or s0 >= total:
        return
    res = synth_swav_note(bank, prog, key, dur_s, vel, pan=pan, gain=gain, **kw)
    if res is None:
        return
    L, R = res
    end = min(total, s0 + len(L))
    cnt = end - s0
    if cnt > 0:
        mix[s0:end, 0] += L[:cnt]
        mix[s0:end, 1] += R[:cnt]


def main():
    synth = reg.EmeraldM4ASynth(reg.ROM_PATH)
    tracks, tempo_ev, vg_ptr, _ = synth.parse_song(381)

    bpm0 = tempo_ev[0][1] if tempo_ev else 100.0
    # Slight gentle breathing tempo (96% of GBA = 96 BPM) for lush Lake Verity / Flower Paradise feel
    sec_per_tick = 60.0 / ((bpm0 * 0.96) * 24.0)

    ls_tick = tracks[0]["loop_start"]
    le_tick = tracks[0]["loop_end"]
    loop_len_ticks = le_tick - ls_tick
    render_end_tick = le_tick + loop_len_ticks

    sdat = SDAT(SDAT_PATH)
    b701 = sdat.load_bank(701)
    b703 = sdat.load_bank(703)

    total_sec = render_end_tick * sec_per_tick + 3.5
    n_tot = int(math.ceil(total_sec * SR))
    mix = np.zeros((n_tot, 2), dtype=np.float32)

    for ti, tr in enumerate(tracks):
        notes_src = tr["notes"]
        all_notes = list(notes_src)
        for ev in notes_src:
            if ls_tick <= ev[0] < le_tick:
                all_notes.append((ev[0] + loop_len_ticks,) + ev[1:])

        for (st, dur, key, vel, vc, vol, pan_raw, bend) in all_notes:
            if st >= render_end_tick or vel <= 0 or key < 16 or key > 115:
                continue
            t0 = st * sec_per_tick
            dt = max(0.05, dur * sec_per_tick)
            v_norm = (vel / 127.0) * (vol / 100.0)
            pan = max(-0.85, min(0.85, (pan_raw - 64.0) / 64.0))

            if vc == 1:
                # Track 0 Piano section -> Warm Sinnoh Grand Piano + delicate Celesta top shimmer
                mix_add(mix, b701, t0, 2, key, max(dt, 0.35), v_norm, pan=pan * 0.65,
                        gain=0.92, atk_s=0.008, rel_s=0.55)
                if key >= 72:
                    mix_add(mix, b701, t0 + 0.004, 4, key, max(dt, 0.30), v_norm, pan=-pan * 0.45,
                            gain=0.22, atk_s=0.006, rel_s=0.45)

            elif vc == 17:
                # Track 0 Sustained Organ/Pad theme (EM 0.5x) -> Expressive Concert Flute + Silky Warm Strings!
                k_eff = key - 12
                if 50 <= k_eff <= 92:
                    mix_add(mix, b701, t0, 73, k_eff, dt, v_norm, pan=pan * 0.35 + 0.08,
                            gain=0.52, atk_s=0.065, rel_s=0.38, sus_level=0.88,
                            vibrato_hz=4.8, vibrato_cents=9.0, vib_delay=0.22)
                mix_add(mix, b701, t0, 48, k_eff, dt, v_norm, pan=-0.18,
                        gain=0.30, atk_s=0.14, rel_s=0.50, sus_level=0.85, detune_cents=-3.0)
                mix_add(mix, b701, t0, 48, k_eff, dt, v_norm, pan=+0.18,
                        gain=0.28, atk_s=0.15, rel_s=0.50, sus_level=0.85, detune_cents=+3.0)

            elif vc == 14:
                # Iconic Tubular Bells accents (EM 2.0x -> b701 p14 4.0x => key - 12)
                mix_add(mix, b701, t0, 14, key - 12, max(dt, 0.80), v_norm, pan=pan * 0.55,
                        gain=0.58, atk_s=0.005, rel_s=0.90)

            elif vc == 90:
                # Track 1 Hypnotic Pulsing Bed (EM 0.5x) -> Warm Sinnoh Rhodes EP + Soft Low Strings breath
                k_eff = key - 12
                mix_add(mix, b701, t0, 5, k_eff, max(dt, 0.16), v_norm, pan=pan * 0.50,
                        gain=0.36, atk_s=0.012, rel_s=0.30, sus_level=0.42)
                # Subtle warm pizzicato pluck on longer/stronger pulses
                if key >= 42:
                    mix_add(mix, b701, t0, 45, k_eff - 12, 0.14, v_norm, pan=-pan * 0.40,
                            gain=0.16, atk_s=0.005, rel_s=0.20)

            elif vc == 47:
                # Track 2 Deep Heartbeat Timpani -> Warm Platinum Timpani
                mix_add(mix, b701, t0, 47, key, max(dt, 0.42), v_norm, pan=pan * 0.35,
                        gain=0.85, atk_s=0.006, rel_s=0.55)

            elif vc == 46:
                # Track 3 Concert Harp runs -> Glistening Sinnoh Concert Harp
                mix_add(mix, b701, t0, 46, key, max(dt, 0.45), v_norm, pan=pan * 0.70,
                        gain=0.82, atk_s=0.005, rel_s=0.65)

            elif vc == 7:
                # Track 3 Left Stereo Chime Pulse (was harsh GBA square) -> Sinnoh Concert Harp (Left)
                mix_add(mix, b701, t0, 46, key, max(dt, 0.28), v_norm, pan=-0.42,
                        gain=0.62, atk_s=0.005, rel_s=0.45)

            elif vc == 8:
                # Track 4 Right Stereo Echo Pulse (was harsh GBA square) -> Sinnoh Celesta / Music Box (Right)
                mix_add(mix, b701, t0, 4, key, max(dt, 0.28), v_norm, pan=+0.44,
                        gain=0.56, atk_s=0.005, rel_s=0.50)

            elif vc == 81:
                # Track 5 Low Bass/Counter-line (was harsh GBA sawtooth 2x) -> Warm Low Strings + Fingered Bass
                # Note: b701 p49 is 0.5x natural, b701 p33 is 2.0x natural
                mix_add(mix, b701, t0, 33, key - 12, max(dt, 0.22), v_norm, pan=0.0,
                        gain=0.42, atk_s=0.015, rel_s=0.30, sus_level=0.65)
                mix_add(mix, b701, t0, 49, key + 12, max(dt, 0.30), v_norm, pan=0.0,
                        gain=0.22, atk_s=0.060, rel_s=0.40, sus_level=0.75)

            elif vc == 60:
                # Track 6 Melancholic French Horn (EM 2.0x -> b701 p60 2.0x exact!) + Warm Clarinet blend
                mix_add(mix, b701, t0, 60, key, dt, v_norm, pan=-0.12,
                        gain=0.54, atk_s=0.060, rel_s=0.42, sus_level=0.88,
                        vibrato_hz=4.4, vibrato_cents=7.0, vib_delay=0.26)
                if key >= 48:
                    mix_add(mix, b701, t0 + 0.006, 71, key, dt, v_norm, pan=+0.16,
                            gain=0.24, atk_s=0.055, rel_s=0.38, sus_level=0.82)

            elif vc == 0:
                # Track 6/7 Percussion -> ONLY clean acoustic Platinum percussion (NO harsh PSG clicks!)
                if key == 54:
                    # Gentle tambourine shimmer
                    mix_add(mix, b703, t0, 6, 54, 0.18, v_norm, pan=+0.30, gain=0.26, atk_s=0.003, rel_s=0.20)
                elif key == 57:
                    # Soft swelling suspended cymbal
                    mix_add(mix, b703, t0, 6, 57, 0.85, v_norm, pan=-0.25, gain=0.24, atk_s=0.12, rel_s=0.80)
                elif key == 59:
                    # Delicate ride shimmer
                    mix_add(mix, b703, t0, 6, 59, 0.45, v_norm, pan=+0.28, gain=0.18, atk_s=0.008, rel_s=0.45)
                elif key in (62, 64):
                    # Soft organic hand percussion / conga
                    mix_add(mix, b703, t0, 6, key, 0.16, v_norm, pan=(-0.22 if key == 62 else +0.22),
                            gain=0.28, atk_s=0.004, rel_s=0.18)
                elif key == 40:
                    # Very soft brushed snare accent
                    mix_add(mix, b703, t0, 6, 40, 0.14, v_norm, pan=0.0, gain=0.20, atk_s=0.005, rel_s=0.16)

    # Lush Sinnoh Hall Reverb + warm gentle filtering (matches Lake Verity / Flower Paradise warmth!)
    mix = apply_sinnoh_hall_reverb(mix, wet=0.34)
    sos_hp = butter(2, 30.0 / (SR * 0.5), btype="high", output="sos")
    sos_lp = butter(2, 9600.0 / (SR * 0.5), btype="low", output="sos")
    for ch in range(2):
        mix[:, ch] = sosfilt(sos_lp, sosfilt(sos_hp, mix[:, ch])).astype(np.float32)

    # Exact seamless loop slice (pass-1 intro + pass-2 steady-state loop with 20ms crossfade!)
    ls_smp = int(round(ls_tick * sec_per_tick * SR))
    le_smp = int(round(le_tick * sec_per_tick * SR))
    loop_len = le_smp - ls_smp
    le2_smp = le_smp + loop_len

    stereo = np.concatenate([mix[:ls_smp], mix[le_smp:le2_smp]], axis=0).copy()
    xf = int(0.020 * SR)
    if xf > 0 and le2_smp + xf < len(mix):
        w_in = np.linspace(0.0, 1.0, xf, dtype=np.float32)[:, None]
        stereo[ls_smp : ls_smp + xf] = mix[le2_smp : le2_smp + xf] * (1.0 - w_in) + stereo[ls_smp : ls_smp + xf] * w_in

    # Calibrate to -20.5 dBFS RMS
    rms = float(np.sqrt(np.mean(stereo ** 2)))
    target_rms = 10.0 ** (-20.5 / 20.0)
    if rms > 1e-6:
        stereo *= (target_rms / rms)
    pk = float(np.max(np.abs(stereo)))
    if pk > 0.88:
        stereo *= (0.88 / pk)

    seam_err = float(np.max(np.abs(stereo[le_smp - 1] - stereo[ls_smp])))

    # Export preview MP3 (full loop + 12s into repeat with gentle 2s fade-out)
    preview = np.concatenate([stereo, stereo[ls_smp : ls_smp + int(12.0 * SR)]], axis=0)
    fo = int(2.0 * SR)
    preview[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]

    wav_tmp = SCRATCH / "faraway_island_sinnoh_preview.wav"
    mp3_out = BRAIN / "faraway_island_sinnoh_preview.mp3"
    sf.write(str(wav_tmp), preview, SR, subtype="PCM_16")
    ff = imageio_ffmpeg.get_ffmpeg_exe()
    subprocess.run([ff, "-y", "-v", "error", "-i", str(wav_tmp), "-ar", str(SR), "-b:a", "192k", str(mp3_out)], check=True)
    print(f"Wrote {mp3_out} (dur={len(preview)/SR:.1f}s, rms_dbfs={20*math.log10(float(np.sqrt(np.mean(stereo**2)))+1e-9):.2f}, peak={float(np.max(np.abs(stereo))):.3f}, seam={seam_err:.5f})")


if __name__ == "__main__":
    main()
