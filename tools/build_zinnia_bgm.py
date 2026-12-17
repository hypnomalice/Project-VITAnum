#!/usr/bin/env python3
"""
Convert uploaded Battle! Lorekeeper Zinnia MP3 into a sample-accurate seamless
looping Ogg Vorbis track (`assets/custom/bgm/battle_zinnia.ogg`) calibrated to
-19.5 dBFS RMS for Project VITAnum, plus re-normalize battle_reborn_gym.ogg to
-19.5 dBFS RMS for consistent punchy volume across all battle themes.
"""
import math, shutil, struct, subprocess
from pathlib import Path
import numpy as np
import imageio_ffmpeg

FFMPEG = shutil.which("ffmpeg") or imageio_ffmpeg.get_ffmpeg_exe()
SRC_MP3 = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\uploaded_media_1797471251549.mp3")
OUT_OGG = Path(r"K:\Platinum Vita\assets\custom\bgm\battle_zinnia.ogg")
QA_OGG  = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\bgm\battle_zinnia.ogg")
SCRATCH = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\scratch")
ART_DIR = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a")
SR = 44100

def build_track(src_mp3: Path, out_ogg: Path, qa_ogg: Path, seam_mp3: Path,
                probe_t: float, lag_min_s: float, lag_max_s: float,
                ls_min_s: float, ls_max_s: float, target_dbfs: float = -19.5):
    raw = subprocess.check_output([
        FFMPEG, "-hide_banner", "-loglevel", "error",
        "-i", str(src_mp3), "-f", "s16le", "-ac", "2", "-ar", str(SR), "pipe:1"
    ])
    pcm = np.frombuffer(raw, dtype=np.int16).reshape(-1, 2).astype(np.float64) / 32768.0
    mono = 0.5 * (pcm[:, 0] + pcm[:, 1])
    dur = len(mono) / SR
    print(f"Loaded {src_mp3.name}: {len(mono)} samples ({dur:.3f}s) @ {SR} Hz")

    # Coarse search (decimated 16x)
    dec = 16
    m_dec = mono[::dec]
    sr_d = SR / dec
    w_start_d = int(probe_t * sr_d)
    w_len_d   = int(6.0 * sr_d)
    tmpl = m_dec[w_start_d : w_start_d + w_len_d]
    tmpl_norm = np.linalg.norm(tmpl) + 1e-12

    best_lag_d = 0
    best_corr = -1.0
    lo_d = int(lag_min_s * sr_d)
    hi_d = min(len(m_dec) - w_start_d - w_len_d - 1, int(lag_max_s * sr_d))
    for lag in range(lo_d, hi_d):
        seg = m_dec[w_start_d + lag : w_start_d + lag + w_len_d]
        c = float(np.dot(tmpl, seg) / (tmpl_norm * (np.linalg.norm(seg) + 1e-12)))
        if c > best_corr:
            best_corr = c
            best_lag_d = lag

    coarse_lag = best_lag_d * dec
    print(f"  Coarse loop period: {coarse_lag} samples ({coarse_lag/SR:.4f}s), corr={best_corr:.5f}")

    # Fine sample-accurate refinement around coarse_lag (+/- 256 samples)
    w_start = int(probe_t * SR)
    w_len   = int(4.0 * SR)
    t_fine = mono[w_start : w_start + w_len]
    t_norm = np.linalg.norm(t_fine) + 1e-12
    best_lag = coarse_lag
    best_fc = -1.0
    for lag in range(coarse_lag - 256, coarse_lag + 257):
        if w_start + lag + w_len > len(mono): continue
        seg = mono[w_start + lag : w_start + lag + w_len]
        c = float(np.dot(t_fine, seg) / (t_norm * (np.linalg.norm(seg) + 1e-12)))
        if c > best_fc:
            best_fc = c
            best_lag = lag
    print(f"  Fine loop period  : {best_lag} samples ({best_lag/SR:.6f}s), corr={best_fc:.6f}")

    # Find minimal-diff cut point in [ls_min_s..ls_max_s]
    best_ls = int(probe_t * SR)
    best_err = 1e9
    for cand in range(int(ls_min_s * SR), int(ls_max_s * SR), 64):
        if cand + best_lag + 256 >= len(pcm): break
        err = float(np.mean(np.abs(pcm[cand-256:cand+256] - pcm[cand+best_lag-256:cand+best_lag+256])))
        if err < best_err:
            best_err = err
            best_ls = cand
    best_seam = 1e9
    ls_final = best_ls
    for cand in range(best_ls - 64, best_ls + 65):
        seam = float(np.max(np.abs(pcm[cand] - pcm[cand + best_lag])))
        if seam < best_seam:
            best_seam = seam
            ls_final = cand

    le_final = ls_final + best_lag
    print(f"  LOOPSTART={ls_final} ({ls_final/SR:.4f}s), LOOPEND={le_final} ({le_final/SR:.4f}s), LOOPLENGTH={best_lag} ({best_lag/SR:.4f}s), err={best_err:.5f}, seam={best_seam:.5f}")

    out = pcm[:le_final].copy()
    xf = 256
    if le_final + xf <= len(pcm) and ls_final >= xf:
        t = 0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, xf))[:, None]
        out[le_final - xf : le_final] = out[le_final - xf : le_final] * (1.0 - t) + pcm[ls_final - xf : ls_final] * t

    rms = math.sqrt(float(np.mean(out * out))) + 1e-12
    gain = (10.0 ** (target_dbfs / 20.0)) / rms
    out *= gain
    pk = float(np.max(np.abs(out)))
    if pk > 0.88:
        out = np.tanh(out / 0.88) * 0.88
    rms_f = 20.0 * math.log10(math.sqrt(float(np.mean(out * out))) + 1e-12)
    pk_f  = 20.0 * math.log10(float(np.max(np.abs(out))) + 1e-12)
    seam_f = float(np.max(np.abs(out[ls_final] - out[-1])))

    wav_tmp = SCRATCH / f"{out_ogg.stem}.wav"
    s16 = np.clip(out * 32767.0, -32768, 32767).astype(np.int16)
    pb = s16.tobytes()
    with open(wav_tmp, "wb") as wf:
        wf.write(b"RIFF" + struct.pack("<I", 36 + len(pb)) + b"WAVE")
        wf.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 2, SR, SR * 4, 4, 16))
        wf.write(b"data" + struct.pack("<I", len(pb)) + pb)

    out_ogg.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([
        FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
        "-i", str(wav_tmp),
        "-c:a", "libvorbis", "-q:a", "6",
        "-metadata", f"LOOPSTART={ls_final}",
        "-metadata", f"LOOPLENGTH={best_lag}",
        str(out_ogg)
    ], check=True)
    if qa_ogg.parent.exists():
        shutil.copy2(out_ogg, qa_ogg)

    # Export 12s seam preview (6s before LOOPEND -> 6s after LOOPSTART)
    win = 6 * SR
    seam_pcm = np.concatenate([out[le_final - win : le_final], out[ls_final : ls_final + win]], axis=0)
    sw = SCRATCH / f"{out_ogg.stem}_seam.wav"
    spb = np.clip(seam_pcm * 32767.0, -32768, 32767).astype(np.int16).tobytes()
    with open(sw, "wb") as wf:
        wf.write(b"RIFF" + struct.pack("<I", 36 + len(spb)) + b"WAVE")
        wf.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 2, SR, SR * 4, 4, 16))
        wf.write(b"data" + struct.pack("<I", len(spb)) + spb)
    subprocess.run([
        FFMPEG, "-y", "-hide_banner", "-loglevel", "error",
        "-i", str(sw), "-c:a", "libmp3lame", "-b:a", "192k", str(seam_mp3)
    ], check=True)
    print(f"  Wrote {out_ogg.name}: RMS={rms_f:.2f} dBFS, Peak={pk_f:.2f} dBFS, seam={seam_f:.5f}, preview={seam_mp3.name}")

def main():
    # 1. Zinnia Battle Theme (inspect duration first; ORAS Zinnia loop is ~115..160s)
    build_track(
        SRC_MP3, OUT_OGG, QA_OGG, ART_DIR / "battle_zinnia_seam_check.mp3",
        probe_t=25.0, lag_min_s=70.0, lag_max_s=170.0,
        ls_min_s=15.0, ls_max_s=40.0, target_dbfs=-19.5
    )
    # 2. Also bump battle_reborn_gym.ogg to -19.5 dBFS RMS for parity!
    reborn_src = Path(r"C:\Users\Sophie\.gemini\antigravity\brain\e0076fe5-d0ee-437b-9b22-05a99382bd6a\.user_uploaded\uploaded_media_1797469955603.mp3")
    reborn_out = Path(r"K:\Platinum Vita\assets\custom\bgm\battle_reborn_gym.ogg")
    reborn_qa  = Path(r"K:\Platinum Vita\local-data\vitanum-fast-workers\custom_preview\pref\ux0\data\VITAnumQA\assets\custom\bgm\battle_reborn_gym.ogg")
    build_track(
        reborn_src, reborn_out, reborn_qa, ART_DIR / "battle_reborn_gym_seam_check.mp3",
        probe_t=25.0, lag_min_s=95.0, lag_max_s=145.0,
        ls_min_s=21.5, ls_max_s=35.0, target_dbfs=-19.5
    )

if __name__ == "__main__":
    main()
