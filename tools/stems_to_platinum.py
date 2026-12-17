#!/usr/bin/env python3
"""
Project VITAnum - Demucs Stems + Spotify Basic-Pitch (ONNX) -> Native DS SSEQ Pipeline
Zero TensorFlow required: runs Basic-Pitch's nmp.onnx directly on onnxruntime + scipy/librosa!
"""
import os, sys
import numpy as np
import soundfile as sf
import librosa
from scipy.signal import butter, sosfiltfilt, find_peaks
from scipy.ndimage import maximum_filter1d
import onnxruntime as ort
import basic_pitch

sys.path.insert(0, r'K:\Platinum Vita\tools')
import platinum_sdat_audio as psa

BP_SR = 22050
BP_HOP = 256
BP_WINDOW_SAMPLES = 43844
BP_OVERLAP_FRAMES = 30
BP_OVERLAP_SAMPLES = BP_OVERLAP_FRAMES * BP_HOP  # 7680
BP_STEP_SAMPLES = BP_WINDOW_SAMPLES - BP_OVERLAP_SAMPLES  # 36164
BP_FPS = BP_SR / BP_HOP  # 86.1328125
BP_MIDI_OFFSET = 21  # index 0 = A0 (MIDI 21) .. index 87 = C8 (MIDI 108)

_BP_SESS = None


def get_bp_session():
    global _BP_SESS
    if _BP_SESS is None:
        mpath = os.path.join(os.path.dirname(basic_pitch.__file__), 'saved_models', 'icassp_2022', 'nmp.onnx')
        _BP_SESS = ort.InferenceSession(mpath, providers=['CPUExecutionProvider'])
    return _BP_SESS


def transcribe_wav_onnx(wav_path: str, onset_thresh=0.50, frame_thresh=0.35,
                        min_note_len_ms=70.0, min_freq=35.0, max_freq=2200.0,
                        melodia_trick=True):
    """
    Transcribe a single separated audio stem (.wav) into clean note events using
    Spotify Basic-Pitch ONNX.
    Returns list of (start_sec, end_sec, midi_pitch, amplitude_0_to_1).
    """
    y, sr = librosa.load(wav_path, sr=BP_SR, mono=True)
    orig_len = len(y)
    # Pad front by half overlap just like basic_pitch.inference.get_audio_input
    half_ov = BP_OVERLAP_SAMPLES // 2
    y_pad = np.concatenate([np.zeros(half_ov, dtype=np.float32), y.astype(np.float32)])

    # Slice into overlapping windows of BP_WINDOW_SAMPLES
    chunks = []
    pos = 0
    while pos < len(y_pad):
        chunk = y_pad[pos:pos + BP_WINDOW_SAMPLES]
        if len(chunk) < BP_WINDOW_SAMPLES:
            chunk = np.pad(chunk, (0, BP_WINDOW_SAMPLES - len(chunk)))
        chunks.append(chunk)
        pos += BP_STEP_SAMPLES

    sess = get_bp_session()
    in_name = sess.get_inputs()[0].name
    out_names = [o.name for o in sess.get_outputs()]

    # Run in small batches of 16 for fast CPU throughput
    all_o0, all_o1, all_o2 = [], [], []
    bs = 16
    for i in range(0, len(chunks), bs):
        batch = np.stack(chunks[i:i + bs], axis=0)[..., np.newaxis]  # [B, 43844, 1]
        res = sess.run(out_names, {in_name: batch})
        all_o0.append(res[0])
        all_o1.append(res[1])
        all_o2.append(res[2])

    o0 = np.concatenate(all_o0, axis=0)  # [N, 172, 264] or [N, 172, 88]
    o1 = np.concatenate(all_o1, axis=0)
    o2 = np.concatenate(all_o2, axis=0)

    # Identify contour (264), note (88, denser), onset (88, sparser) reliably by shape + mean!
    mats = [o0, o1, o2]
    contour_m = [m for m in mats if m.shape[2] == 264][0]
    m88 = [m for m in mats if m.shape[2] == 88]
    # Onset probability matrix is always much sparser (lower mean) than frame/note activation matrix
    if float(np.mean(m88[0])) < float(np.mean(m88[1])):
        onset_m, note_m = m88[0], m88[1]
    else:
        note_m, onset_m = m88[0], m88[1]

    # Unwrap overlapping windows cleanly (trim half overlap = 15 frames from each side)
    trim = BP_OVERLAP_FRAMES // 2
    n_expected_frames = int(np.floor(orig_len / BP_HOP))

    def unwrap(arr):
        parts = []
        for idx in range(arr.shape[0]):
            parts.append(arr[idx, trim:arr.shape[1] - trim, :])
        cat = np.concatenate(parts, axis=0)
        return cat[:n_expected_frames]

    note_probs = unwrap(note_m)
    onset_probs = unwrap(onset_m)
    contour_probs = unwrap(contour_m)

    # Pure-NumPy Basic-Pitch note decoder (matches Spotify's onset-seeded hysteresis tracker!)
    min_note_frames = max(2, int(round((min_note_len_ms / 1000.0) * BP_FPS)))
    n_frames, n_pitches = note_probs.shape
    min_midi = int(round(69 + 12 * np.log2(max(20.0, min_freq) / 440.0)))
    max_midi = int(round(69 + 12 * np.log2(max(40.0, max_freq) / 440.0)))

    # Infer secondary onsets from sharp rises in note_probs (like infer_onsets=True)
    diff = np.maximum(0.0, note_probs[1:] - note_probs[:-1])
    diff = np.vstack([np.zeros((1, n_pitches), dtype=np.float32), diff])
    comb_onsets = np.maximum(onset_probs, diff * 0.85)

    # Local maxima in time for onset peaks
    local_max = maximum_filter1d(comb_onsets, size=3, axis=0)
    is_peak = (comb_onsets == local_max) & (comb_onsets >= onset_thresh)

    remaining_energy = note_probs.copy()
    events = []
    energy_tol = 6  # allow tiny 6-frame dips inside a held note

    # Pass 1: onset-seeded notes (strongest onsets first)
    peak_coords = np.argwhere(is_peak)
    # Sort descending by onset strength
    if len(peak_coords) > 0:
        strengths = comb_onsets[peak_coords[:, 0], peak_coords[:, 1]]
        order = np.argsort(-strengths)
        for idx in order:
            t0, p_idx = int(peak_coords[idx, 0]), int(peak_coords[idx, 1])
            midi_p = p_idx + BP_MIDI_OFFSET
            if midi_p < min_midi or midi_p > max_midi:
                continue
            if remaining_energy[t0, p_idx] < frame_thresh * 0.7:
                continue
            t = t0 + 1
            dip = 0
            while t < n_frames:
                if remaining_energy[t, p_idx] >= frame_thresh:
                    dip = 0
                else:
                    dip += 1
                    if dip > energy_tol:
                        break
                # Stop if another strong onset on same pitch appears
                if t > t0 + min_note_frames and onset_probs[t, p_idx] >= onset_thresh:
                    break
                t += 1
            t1 = max(t0 + 1, t - dip)
            if t1 - t0 < min_note_frames:
                continue
            amp = float(np.mean(note_probs[t0:t1, p_idx]))
            events.append((t0 / BP_FPS, t1 / BP_FPS, midi_p, amp))
            remaining_energy[t0:t1, p_idx] = 0.0
            if p_idx > 0: remaining_energy[t0:t1, p_idx - 1] *= 0.25
            if p_idx + 1 < n_pitches: remaining_energy[t0:t1, p_idx + 1] *= 0.25

    # Pass 2: Melodia trick for sustained notes missed by onset peaks
    if melodia_trick:
        while True:
            max_val = float(np.max(remaining_energy))
            if max_val < max(frame_thresh + 0.12, 0.45):
                break
            flat = int(np.argmax(remaining_energy))
            tc, p_idx = divmod(flat, n_pitches)
            midi_p = p_idx + BP_MIDI_OFFSET
            # Expand backwards and forwards
            t0 = tc
            while t0 > 0 and remaining_energy[t0 - 1, p_idx] >= frame_thresh:
                t0 -= 1
            t1 = tc + 1
            while t1 < n_frames and remaining_energy[t1, p_idx] >= frame_thresh:
                t1 += 1
            amp = float(np.mean(note_probs[t0:t1, p_idx]))
            remaining_energy[t0:t1, p_idx] = 0.0
            if min_midi <= midi_p <= max_midi and (t1 - t0) >= min_note_frames:
                events.append((t0 / BP_FPS, t1 / BP_FPS, midi_p, amp))

    events.sort(key=lambda x: (x[0], x[2]))
    return events


def extract_drums_from_stem(drums_wav_path: str, bpm: float, t0_offset: float,
                            max_ticks: int, quant_div: int = 12,
                            kit_prog: int = 1):
    """
    Extract crisp, beat-quantized DS battle drums (Kick/Snare/HiHat/Crash) from a separated Demucs drums.wav!
    Uses 3 clean frequency bands:
      - Sub/Low (35..145 Hz): Kick (MIDI 36)
      - Mid/Body (180..1800 Hz + transient): Snare (MIDI 38)
      - High (5500..15000 Hz): Closed Hi-Hat (42) / Open Hi-Hat (46) / Crash (49)
    quant_div: 12 = 16th-note grid (at 48 TPQN), 24 = 8th-note grid.
    """
    y, sr = sf.read(drums_wav_path, dtype='float32')
    if y.ndim > 1:
        y = np.mean(y, axis=1)

    def band_env(lo, hi):
        sos = butter(4, [lo / (sr * 0.5), min(0.98, hi / (sr * 0.5))], btype='band', output='sos')
        yb = sosfiltfilt(sos, y)
        # RMS envelope in 5ms frames
        hop = int(sr * 0.005)
        env = librosa.onset.onset_strength(y=yb, sr=sr, hop_length=hop)
        return env, sr / hop

    env_k, fps = band_env(35, 145)
    env_s, _ = band_env(200, 2200)
    env_h, _ = band_env(5500, 14000)

    def detect_hits(env, min_sep_sec, rel_thresh, abs_pct):
        if np.max(env) < 1e-6:
            return []
        thr = max(float(np.percentile(env, abs_pct)), float(np.max(env)) * rel_thresh)
        dist = max(1, int(min_sep_sec * fps))
        pks, props = find_peaks(env, height=thr, distance=dist, prominence=thr * 0.35)
        mx = float(np.max(env)) + 1e-9
        return [(p / fps, float(env[p]) / mx) for p in pks]

    sec_per_tick = (60.0 / bpm) / 48.0
    hits_k = detect_hits(env_k, 0.10, 0.16, 75)
    hits_s = detect_hits(env_s, 0.11, 0.22, 82)
    hits_h = detect_hits(env_h, 0.07, 0.14, 72)

    notes = []
    # Map to quantized ticks (48 TPQN)
    def add_hits(hits, midi_key, vel_min, vel_max, dur=14):
        by_tk = {}
        for t_s, amp in hits:
            tk = int(round((t_s - t0_offset) / sec_per_tick))
            if tk < 0 or tk >= max_ticks:
                continue
            qtk = int(round(tk / quant_div)) * quant_div
            if qtk < 0 or qtk >= max_ticks:
                continue
            vel = int(round(vel_min + (vel_max - vel_min) * min(1.0, amp ** 0.65)))
            if qtk not in by_tk or vel > by_tk[qtk]:
                by_tk[qtk] = vel
        for qtk, vel in sorted(by_tk.items()):
            notes.append((qtk, dur, midi_key, vel))

    add_hits(hits_k, 36, 92, 124, dur=14)
    add_hits(hits_s, 38, 88, 122, dur=14)
    # Distinguish Crash/Open-HH vs Closed-HH by strength + bar downbeat
    hh_by_tk = {}
    for t_s, amp in hits_h:
        tk = int(round((t_s - t0_offset) / sec_per_tick))
        qtk = int(round(tk / quant_div)) * quant_div
        if qtk < 0 or qtk >= max_ticks:
            continue
        if qtk not in hh_by_tk or amp > hh_by_tk[qtk]:
            hh_by_tk[qtk] = amp
    for qtk, amp in sorted(hh_by_tk.items()):
        if amp > 0.72 and (qtk % 192 == 0):
            notes.append((qtk, 24, 49, min(124, int(98 + 26 * amp))))  # Crash on strong downbeat!
        elif amp > 0.55 and (qtk % 48 == 24):
            notes.append((qtk, 16, 46, min(100, int(68 + 28 * amp))))  # Open HH on upbeat
        else:
            notes.append((qtk, 10, 42, min(92, int(55 + 34 * amp))))   # Closed HH

    notes.sort(key=lambda x: (x[0], x[2]))
    return notes


def quantize_events_to_ticks(events, bpm: float, t0_offset: float, max_ticks: int,
                             quant_div: int = 12, min_amp: float = 0.20,
                             vel_scale: tuple = (75, 122),
                             pitch_min: int = 24, pitch_max: int = 104,
                             octave_shift: int = 0):
    """Quantize (start_sec, end_sec, pitch, amp) -> (start_tick, dur_tick, key, vel) at 48 TPQN."""
    sec_per_tick = (60.0 / bpm) / 48.0
    out = []
    for st_s, en_s, pitch, amp in events:
        if amp < min_amp:
            continue
        key = pitch + octave_shift
        if key < pitch_min or key > pitch_max:
            continue
        st_tk = int(round((st_s - t0_offset) / sec_per_tick))
        en_tk = int(round((en_s - t0_offset) / sec_per_tick))
        q_st = int(round(st_tk / quant_div)) * quant_div
        if q_st < 0 or q_st >= max_ticks:
            continue
        raw_dur = max(quant_div, en_tk - st_tk)
        q_dur = max(quant_div // 2, int(round(raw_dur / (quant_div // 2))) * (quant_div // 2))
        q_dur = min(q_dur, max_ticks - q_st)
        vel = int(round(vel_scale[0] + (vel_scale[1] - vel_scale[0]) * min(1.0, amp ** 0.7)))
        out.append((q_st, max(6, q_dur), key, max(35, min(127, vel))))
    out.sort(key=lambda x: (x[0], x[2]))
    return out


if __name__ == '__main__':
    print("stems_to_platinum module ready.")
