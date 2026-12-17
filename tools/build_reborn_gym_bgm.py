#!/usr/bin/env python3
"""
Convert uploaded Pokémon Reborn Gym Leader battle music into a sample-accurate
seamless looping Ogg Vorbis track (`assets/custom/bgm/battle_reborn_gym.ogg`)
calibrated to -20.5 dBFS RMS for Project VITAnum (mixes at ~-25.5 dBFS with
kMasterGain=0.48f, matching vanilla Platinum BGM).

Uses stereo waveform cross-correlation between Loop 1 (~0:21..2:15) and
Loop 2 (~2:15..4:09) to locate the exact sample-accurate loop period with
near-zero discontinuity and exports a 12s loop-seam verification MP3.
"""
import math, shutil, struct, subprocess
from pathlib import Path
import numpy as np
import imageio_ffmpeg

FFMPEG = shutil.which("ffmpeg") or imageio_ffmpeg.get_ffmpeg_exe()
SRC_MP3 = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\uploaded_media_1797469955603.mp3")
OUT_OGG = Path(r"K:\Platinum Vita\assets\custom\bgm\battle_reborn_gym.ogg")
QA_OGG  = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\bgm\battle_reborn_gym.ogg")
SCRATCH = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch")
ART_DIR = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a")
SR = 44100

def main():
    raw = subprocess.check_output([
        FFMPEG, "-hide_banner", "-loglevel", "error",
        "-i", str(SRC_MP3), "-f", "s16le", "-ac", "2", "-ar", str(SR), "pipe:1"
    ])
    pcm = np.frombuffer(raw, dtype=np.int16).reshape(-1, 2).astype(np.float64) / 32768.0
    mono = 0.5 * (pcm[:, 0] + pcm[:, 1])
    dur = len(mono) / SR
    print(f"Loaded {SRC_MP3.name}: {len(mono)} samples ({dur:.3f}s) @ {SR} Hz")

    # Coarse search: correlate a 6-second window starting at t=25.0s against t=115..160s (decimated 16x)
    dec = 16
    m_dec = mono[::dec]
    sr_d = SR / dec
    w_start_d = int(25.0 * sr_d)
    w_len_d   = int(6.0 * sr_d)
    tmpl = m_dec[w_start_d : w_start_d + w_len_d]
    tmpl_norm = np.linalg.norm(tmpl) + 1e-12

    best_lag_d = 0
    best_corr = -1.0
    lo_d = int(95.0 * sr_d)
    hi_d = min(len(m_dec) - w_start_d - w_len_d - 1, int(145.0 * sr_d))
    for lag in range(lo_d, hi_d):
        seg = m_dec[w_start_d + lag : w_start_d + lag + w_len_d]
        c = float(np.dot(tmpl, seg) / (tmpl_norm * (np.linalg.norm(seg) + 1e-12)))
        if c > best_corr:
            best_corr = c
            best_lag_d = lag

    coarse_lag = best_lag_d * dec
    print(f"Coarse loop period: {coarse_lag} samples ({coarse_lag/SR:.4f}s), corr={best_corr:.5f}")

    # Fine sample-accurate refinement around coarse_lag (+/- 256 samples)
    w_start = int(25.0 * SR)
    w_len   = int(4.0 * SR)
    t_fine = mono[w_start : w_start + w_len]
    t_norm = np.linalg.norm(t_fine) + 1e-12
    best_lag = coarse_lag
    best_fc = -1.0
    for lag in range(coarse_lag - 256, coarse_lag + 257):
        seg = mono[w_start + lag : w_start + lag + w_len]
        c = float(np.dot(t_fine, seg) / (t_norm * (np.linalg.norm(seg) + 1e-12)))
        if c > best_fc:
            best_fc = c
            best_lag = lag
    print(f"Fine loop period  : {best_lag} samples ({best_lag/SR:.6f}s), corr={best_fc:.6f}")

    # Find exact point where Loop 1 and Loop 2 match cleanly (around t=21..35s)
    # Search in [22.0s .. 32.0s] for the minimal waveform difference |pcm[s] - pcm[s + best_lag]|
    # over a 1024-sample neighborhood, picking a clean zero-crossing/low-diff cut!
    best_ls = int(25.0 * SR)
    best_err = 1e9
    for cand in range(int(21.5 * SR), int(35.0 * SR), 64):
        err = float(np.mean(np.abs(pcm[cand-256:cand+256] - pcm[cand+best_lag-256:cand+best_lag+256])))
        if err < best_err:
            best_err = err
            best_ls = cand
    # Micro-refine +/- 64 samples for minimal sample seam
    best_seam = 1e9
    ls_final = best_ls
    for cand in range(best_ls - 64, best_ls + 65):
        seam = float(np.max(np.abs(pcm[cand] - pcm[cand + best_lag])))
        if seam < best_seam:
            best_seam = seam
            ls_final = cand

    le_final = ls_final + best_lag
    print(f"Chosen LOOPSTART={ls_final} ({ls_final/SR:.4f}s), LOOPEND={le_final} ({le_final/SR:.4f}s), LOOPLENGTH={best_lag} ({best_lag/SR:.4f}s), local_err={best_err:.5f}, seam={best_seam:.5f}")

    # Build output: intro + 1 full loop, with 128-sample equal-power crossfade into loop boundary
    # using the real audio immediately after LOOPEND so there is ZERO discontinuity!
    out = pcm[:le_final].copy()
    xf = 256
    if le_final + xf <= len(pcm) and ls_final >= xf:
        t = 0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, xf))[:, None]
        # Blend tail [le_final-xf : le_final] smoothly toward [ls_final-xf : ls_final]
        out[le_final - xf : le_final] = out[le_final - xf : le_final] * (1.0 - t) + pcm[ls_final - xf : ls_final] * t

    # Calibrate RMS to -20.5 dBFS (consistent with all custom battle tracks -> mixes at ~-25.5 dBFS!)
    rms = math.sqrt(float(np.mean(out * out))) + 1e-12
    gain = (10.0 ** (-20.5 / 20.0)) / rms
    out *= gain
    pk = float(np.max(np.abs(out)))
    if pk > 0.85:
        out = np.tanh(out / 0.85) * 0.85
    rms_f = 20.0 * math.log10(math.sqrt(float(np.mean(out * out))) + 1e-12)
    pk_f  = 20.0 * math.log10(float(np.max(np.abs(out))) + 1e-12)
    seam_f = float(np.max(np.abs(out[ls_final] - out[-1])))

    wav_tmp = SCRATCH / "battle_reborn_gym.wav"
    s16 = np.clip(out * 32767.0, -32768, 32767).astype(np.int16)
    pb = s16.tobytes()
    with open(wav_tmp, "wb") as wf:
        wf.write(b"RIFF" + struct.pack("<I", 36 + len(pb)) + b"WAVE")
        wf.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 2, SR, SR * 4, 4, 16))
        wf.write(b"data" + struct.pack("<I", len(pb)) + pb)

    OUT_OGG.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([
        FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
        "-i", str(wav_tmp),
        "-c:a", "libvorbis", "-q:a", "6",
        "-metadata", f"LOOPSTART={ls_final}",
        "-metadata", f"LOOPLENGTH={best_lag}",
        str(OUT_OGG)
    ], check=True)
    if QA_OGG.parent.exists():
        shutil.copy2(OUT_OGG, QA_OGG)

    # Write 12-second loop-seam verification preview (6s before LOOPEND + 6s from LOOPSTART)
    seam_wav = SCRATCH / "battle_reborn_gym_seam.wav"
    seam_mp3 = ART_DIR / "battle_reborn_gym_seam_check.mp3"
    seg = np.concatenate([s16[-6*SR:], s16[ls_final : ls_final + 6*SR]], axis=0)
    sb = seg.tobytes()
    with open(seam_wav, "wb") as wf:
        wf.write(b"RIFF" + struct.pack("<I", 36 + len(sb)) + b"WAVE")
        wf.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 2, SR, SR * 4, 4, 16))
        wf.write(b"data" + struct.pack("<I", len(sb)) + sb)
    subprocess.run([
        FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
        "-i", str(seam_wav), "-c:a", "libmp3lame", "-b:a", "192k", str(seam_mp3)
    ], check=True)

    print(f"Encoded {OUT_OGG.name} ({OUT_OGG.stat().st_size:,} B): len={len(out)/SR:.2f}s, RMS={rms_f:.2f} dBFS, Peak={pk_f:.2f} dBFS, seam={seam_f:.5f}")

if __name__ == "__main__":
    main()
