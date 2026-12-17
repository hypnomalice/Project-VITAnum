#!/usr/bin/env python3
"""
Project VITAnum - Platinum Studio Soundbank Synthesizer
Renders clean, expressive musical arrangements using Pokémon Platinum's REAL
pl_sound_data.sdat soundbanks (FIELD 701 + BATTLE 702 + DUNGEON 703) with:
  - Cubic Catmull-Rom interpolation (zero metallic linear-interp aliasing)
  - Natural exponential ADSR envelopes + delayed singing vibrato on melodic leads
  - Gentle per-track EQ/warmth shaping
  - Authentic Sinnoh lush stereo Hall Reverb + Soft Echo (Moonlit Lake II style!)
  - Seamless loop-tail wrap (reverb tail from end of loop wraps seamlessly into loop start!)
"""
import os, sys, math
import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt, lfilter

sys.path.insert(0, r'K:\Platinum Vita\tools')
import platinum_sdat_audio as psa


def _linear_sample(pcm: np.ndarray, pos: np.ndarray, loop: bool, ls: int, ll: int) -> np.ndarray:
    """2-point linear interpolation — authentic crisp Nintendo DS SPU sheen without heavy aliasing."""
    n = len(pcm)
    if loop and ll > 2:
        mask = pos >= ls
        pos = pos.copy()
        pos[mask] = ls + np.mod(pos[mask] - ls, ll)
    i0 = np.floor(pos).astype(np.int32)
    t = (pos - i0).astype(np.float32)
    i1 = i0 + 1
    if loop and ll > 2:
        m = i1 >= ls + ll
        i1 = np.where(m, ls + ((i1 - ls) % ll), i1)
    i0 = np.clip(i0, 0, n - 1)
    i1 = np.clip(i1, 0, n - 1)
    return pcm[i0] * (1.0 - t) + pcm[i1] * t


def _ds_calc_decay_rate(val: int) -> float:
    """Exact Nintendo DS ARM7 Nitro Sound SND_CalcDecay rate (units per 1/192s tick, silence at -92544 = -72.3 dB)."""
    val = int(max(0, min(127, val)))
    if val >= 127:
        return 65535.0
    if val == 126:
        return 15360.0  # 0x3C00
    if val < 50:
        return float(val * 2 + 1)
    return 7680.0 / float(126 - val)  # 0x1E00 / (126 - val)


def _ds_sustain_db(sus_val: int) -> float:
    """Nintendo DS Nitro Sound sustain level (0..127) in dB (0 dB at 127, -72.3 dB at 0)."""
    if sus_val >= 127:
        return 0.0
    if sus_val <= 0:
        return -72.3
    return max(-72.3, 20.0 * math.log10(sus_val / 127.0))


def _ds_nitro_adsr_envelope(valid_n: int, n_hold: int, sr: int,
                            atk_val: int, dec_val: int, sus_val: int, rel_val: int,
                            atk_sec_ov=None, dec_scale: float = 1.0, rel_sec_ov=None) -> np.ndarray:
    """
    Authentic Nintendo DS Nitro Sound ARM7 ADSR envelope (192 Hz dB-linear decay/release):
      - Piano (dec=75, sus=1) rings smoothly for ~2.0-3.0s instead of dying in 0.22s!
      - Strings/Oboe (sus=90..100) hold cleanly and release smoothly.
      - dec_scale < 1.0 slows decay slightly (e.g. 0.72 = subtle sustain pedal linger on piano).
    """
    t = np.arange(valid_n, dtype=np.float32) / float(sr)

    # Attack duration
    if atk_sec_ov is not None:
        atk_s = float(atk_sec_ov)
    elif atk_val >= 127:
        atk_s = 0.0015
    else:
        # DS attack ramps exponentially toward 0 dB at 192 Hz: (env * atk) >> 8
        # Effective 99% rise time in seconds
        ratio = max(0.01, min(0.996, (255.0 - max(1, atk_val)) / 255.0))
        # Empirically matches Nitro Sound attack feel (122 -> ~0.045s, 110 -> ~0.11s, 90 -> ~0.35s)
        atk_s = max(0.002, (127.0 - atk_val) * 0.0085)

    # Decay rate in dB per second (192 ticks/sec, 1280 units = 1 dB)
    dec_db_per_sec = (_ds_calc_decay_rate(dec_val) * 192.0 / 1280.0) * float(dec_scale)
    sus_db = _ds_sustain_db(sus_val)

    # Build dB envelope during hold phase
    env = np.ones(valid_n, dtype=np.float32)
    if atk_s > 0.002:
        m_a = t < atk_s
        env[m_a] = (t[m_a] / atk_s) ** 0.80

    # Decay phase (starts at atk_s)
    m_d = t >= atk_s
    if np.any(m_d) and sus_db < -0.05:
        dt_d = t[m_d] - atk_s
        db_d = np.maximum(sus_db, -dec_db_per_sec * dt_d)
        env[m_d] = np.power(10.0, db_d / 20.0).astype(np.float32)

    # Release phase (starts at n_hold)
    if valid_n > n_hold:
        dt_r = (np.arange(valid_n - n_hold, dtype=np.float32) / float(sr))
        if rel_sec_ov is not None and rel_sec_ov > 0.005:
            # Smooth dB-linear fade reaching -48 dB at rel_sec_ov, with soft zero-tap at end
            rel_db_per_sec = 48.0 / float(rel_sec_ov)
        else:
            rel_db_per_sec = _ds_calc_decay_rate(rel_val) * 192.0 / 1280.0
        rel_mult = np.power(10.0, (-rel_db_per_sec * dt_r) / 20.0).astype(np.float32)
        # Gentle micro-taper on the last 10ms so there is never a click
        tail_n = min(len(rel_mult), max(1, int(0.012 * sr)))
        rel_mult[-tail_n:] *= np.linspace(1.0, 0.0, tail_n, dtype=np.float32)
        env[n_hold:] *= rel_mult

    return env


def _cubic_sample(pcm: np.ndarray, pos: np.ndarray, loop: bool, ls: int, ll: int) -> np.ndarray:
    """4-point Catmull-Rom interpolation on a DS SWAV sample (warm, clean, alias-reduced)."""
    n = len(pcm)
    if loop and ll > 2:
        mask = pos >= ls
        pos = pos.copy()
        pos[mask] = ls + np.mod(pos[mask] - ls, ll)
    i1 = np.floor(pos).astype(np.int32)
    t = (pos - i1).astype(np.float32)

    def wrap_idx(idx):
        if loop and ll > 2:
            m = idx >= ls + ll
            idx = np.where(m, ls + ((idx - ls) % ll), idx)
            m2 = (idx < ls) & (i1 >= ls)
            idx = np.where(m2, ls + ((idx - ls) % ll), idx)
        return np.clip(idx, 0, n - 1)

    p0 = pcm[wrap_idx(i1 - 1)]
    p1 = pcm[wrap_idx(i1)]
    p2 = pcm[wrap_idx(i1 + 1)]
    p3 = pcm[wrap_idx(i1 + 2)]

    t2 = t * t
    t3 = t2 * t
    return 0.5 * (
        (2.0 * p1)
        + (-p0 + p2) * t
        + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2
        + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3
    )


def sinnoh_stereo_reverb(mix_l: np.ndarray, mix_r: np.ndarray, sr: int = 32768,
                         wet: float = 0.24, decay: float = 0.72,
                         echo_delay_sec: float = 0.0, echo_wet: float = 0.0):
    """
    Lush, velvety Sinnoh stereo hall reverb (4 parallel damped comb filters + 2 allpass diffusers
    per channel with stereo decorrelation) + optional soft stereo echo.
    """
    n = len(mix_l)
    # Warm input pre-filtering (reverb only gets 160 Hz .. 5200 Hz so bass stays tight & highs stay silky!)
    sos_bp = butter(2, [160.0 / (sr * 0.5), 5200.0 / (sr * 0.5)], btype='band', output='sos')
    in_l = sosfilt(sos_bp, mix_l).astype(np.float32)
    in_r = sosfilt(sos_bp, mix_r).astype(np.float32)

    # Comb delays in samples (mutually prime lengths around 28..47 ms, stereo offset)
    scale = sr / 32768.0
    combs_l = [int(d * scale) for d in (947, 1103, 1289, 1483)]
    combs_r = [int(d * scale) for d in (983, 1151, 1327, 1523)]

    def comb_filter(x, delay, fb, damp=0.35):
        # Fast feedback comb via numpy block-by-block recursion (delay >= 900 samples -> ~150 iterations!)
        y = np.zeros_like(x)
        prev_lp = 0.0
        for start in range(0, len(x), delay):
            end = min(len(x), start + delay)
            if start == 0:
                y[start:end] = x[start:end]
            else:
                src = y[start - delay:end - delay]
                # Simple 1-pole low-pass damping on feedback
                lp = lfilter([1.0 - damp], [1.0, -damp], src)
                y[start:end] = x[start:end] + fb * lp.astype(np.float32)
        return y

    def allpass_filter(x, delay, g=0.5):
        y = np.zeros_like(x)
        for start in range(0, len(x), delay):
            end = min(len(x), start + delay)
            if start == 0:
                y[start:end] = -g * x[start:end]
            else:
                x_del = x[start - delay:end - delay]
                y_del = y[start - delay:end - delay]
                y[start:end] = -g * x[start:end] + x_del + g * y_del
        return y

    rev_l = np.zeros(n, dtype=np.float32)
    rev_r = np.zeros(n, dtype=np.float32)
    for dl, dr in zip(combs_l, combs_r):
        rev_l += comb_filter(in_l * 0.75 + in_r * 0.25, dl, decay, damp=0.38)
        rev_r += comb_filter(in_r * 0.75 + in_l * 0.25, dr, decay, damp=0.38)
    rev_l *= 0.25
    rev_r *= 0.25

    for ap_d in (int(193 * scale), int(337 * scale)):
        rev_l = allpass_filter(rev_l, ap_d, 0.45)
        rev_r = allpass_filter(rev_r, ap_d + 17, 0.45)

    out_l = mix_l + rev_l * wet
    out_r = mix_r + rev_r * wet

    if echo_delay_sec > 0.02 and echo_wet > 0.001:
        ed = int(round(echo_delay_sec * sr))
        if 0 < ed < n:
            sos_ec = butter(2, 3400.0 / (sr * 0.5), btype='low', output='sos')
            ec_l = sosfilt(sos_ec, mix_r)  # ping-pong subtle stereo echo!
            ec_r = sosfilt(sos_ec, mix_l)
            out_l[ed:] += ec_l[:-ed] * echo_wet
            out_r[ed:] += ec_r[:-ed] * echo_wet

    return out_l, out_r


class PlatinumStudioSynth:
    def __init__(self, sdat_path=r'K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat',
                 sr=32768):
        self.sdat = psa.SDAT(sdat_path)
        self.sr = sr
        self.banks = {
            700: self.sdat.load_bank(700),  # BANK_BASIC
            701: self.sdat.load_bank(701),  # BANK_BGM_FIELD
            702: self.sdat.load_bank(702),  # BANK_BGM_BATTLE
            703: self.sdat.load_bank(703),  # BANK_BGM_DUNGEON
        }
        self._swav_tune_cache = {}

    def _measure_swav_cents_offset(self, swav, root_key: int) -> float:
        """Measure steady-state pitch error (in cents) of a DS SWAV at its root key."""
        cache_key = (id(swav), root_key)
        if cache_key in self._swav_tune_cache:
            return self._swav_tune_cache[cache_key]
        if not swav.loop or swav.loop_len <= 4 or len(swav.pcm) < 64:
            self._swav_tune_cache[cache_key] = 0.0
            return 0.0
        # Evaluate at a clean midrange reference pitch (near root, clamped to 48..72)
        test_key = max(48, min(72, int(root_key)))
        sr = self.sr
        step = (swav.sr / sr) * (2.0 ** ((test_key - root_key) / 12.0))
        pos = np.arange(16384, dtype=np.float64) * step
        m = pos >= swav.loop_start
        pos[m] = swav.loop_start + np.mod(pos[m] - swav.loop_start, swav.loop_len)
        sig = _cubic_sample(swav.pcm, pos, True, swav.loop_start, swav.loop_len)
        seg = sig[len(sig) // 4:]
        N = 131072
        spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), N))
        freqs = np.fft.rfftfreq(N, 1.0 / sr)
        target = 440.0 * (2.0 ** ((test_key - 69) / 12.0))
        # Search within +-50 cents (+-3%) around exact fundamental
        mask = (freqs >= target * 0.965) & (freqs <= target * 1.035)
        if not np.any(mask):
            self._swav_tune_cache[cache_key] = 0.0
            return 0.0
        sub_spec = spec[mask]
        peak_idx = int(np.argmax(sub_spec))
        # Only trust clear harmonic peaks well above noise floor
        if sub_spec[peak_idx] < float(np.median(sub_spec)) * 6.0:
            self._swav_tune_cache[cache_key] = 0.0
            return 0.0
        f_peak = float(freqs[mask][peak_idx])
        cents_err = 1200.0 * math.log2(f_peak / target)
        # Only auto-correct genuine DS loop/rate detuning within +-42 cents
        corr = -cents_err if abs(cents_err) <= 42.0 else 0.0
        self._swav_tune_cache[cache_key] = corr
        return corr

    def render_tracks(self, track_specs, total_sec: float,
                      reverb_wet: float = 0.22, reverb_decay: float = 0.70,
                      echo_delay_sec: float = 0.0, echo_wet: float = 0.0,
                      target_rms: float = 0.17, ds_authentic: bool = False):
        """
        Render high-musicality tracks through Platinum's real soundbanks!
        When ds_authentic=True:
          - Uses crisp Nintendo DS linear interpolation (preserves signature bright glassy DS timbre)
          - Uses authentic Nintendo DS ARM7 Nitro Sound 192 Hz dB-linear ADSR envelopes
            (so Piano dec=75 rings naturally for ~2-3s instead of dying in 0.22s!)
        Each track spec:
          {
            'bank': 701 | 702 | 703,
            'prog': int,
            'gain': float (0.0..2.0),
            'pan': float (-1.0 left .. 0.0 center .. +1.0 right),
            'vib_cents': float (subtle singing vibrato depth in cents, e.g. 12.0),
            'vib_hz': float (default 5.4),
            'vib_delay': float (default 0.16s),
            'atk_sec': optional float override,
            'dec_scale': optional float (ds_authentic only; <1.0 = longer sustain linger, e.g. 0.65),
            'rel_sec': optional float override,
            'lpf_hz': optional float per-track warmth filter (omit for full native DS brightness!),
            'hpf_hz': optional float per-track mud-cut filter (e.g. 120 Hz),
            'reverb_send': float (0.0..1.5, default 1.0; e.g. 0.25 for bass/kick, 1.3 for strings/lead!),
            'notes': list of (start_sec, dur_sec, midi_key, vel_0_127)
          }
        """
        sr = self.sr
        tail_pad = 4.0
        n_tot = int(math.ceil((total_sec + tail_pad) * sr))
        dry_l = np.zeros(n_tot, dtype=np.float32)
        dry_r = np.zeros(n_tot, dtype=np.float32)
        rev_in_l = np.zeros(n_tot, dtype=np.float32)
        rev_in_r = np.zeros(n_tot, dtype=np.float32)

        for sp in track_specs:
            bank = self.banks[sp.get('bank', 702)]
            prog = sp['prog']
            gain_t = float(sp.get('gain', 0.8))
            pan = float(sp.get('pan', 0.0))  # -1..+1
            vib_cents = float(sp.get('vib_cents', 0.0))
            vib_hz = float(sp.get('vib_hz', 5.4))
            vib_delay = float(sp.get('vib_delay', 0.16))
            atk_ov = sp.get('atk_sec')
            rel_ov = sp.get('rel_sec')
            dec_scale = float(sp.get('dec_scale', 1.0))
            swell_sec = float(sp.get('swell_sec', 0.0))
            swell_min = float(sp.get('swell_min', 0.22))
            rev_send = float(sp.get('reverb_send', 1.0))
            auto_tune = bool(sp.get('auto_tune', prog != 1))
            detune_cents = float(sp.get('detune_cents', 0.0))

            tr_l = np.zeros(n_tot, dtype=np.float32)
            tr_r = np.zeros(n_tot, dtype=np.float32)

            for (t0, dur, key, vel) in sp['notes']:
                if t0 < 0 or t0 >= total_sec + 0.5:
                    continue
                param = psa.resolve_instrument(bank, prog, int(key))
                if param is None or param['ft'] not in (1, 4):
                    continue
                swar_slot, swav_idx = param['swar'], param['swav']
                if swar_slot >= len(bank['swars']) or swav_idx >= len(bank['swars'][swar_slot]):
                    continue
                swav = bank['swars'][swar_slot][swav_idx]
                if len(swav.pcm) < 4:
                    continue

                if ds_authentic:
                    if rel_ov is not None:
                        rel = float(rel_ov)
                    else:
                        rel_db_s = _ds_calc_decay_rate(param['rel']) * 192.0 / 1280.0
                        rel = min(3.2, max(0.08, 48.0 / max(1.0, rel_db_s)))
                else:
                    atk = atk_ov if atk_ov is not None else psa.ds_adsr_to_sec(param['atk'], 'atk')
                    dec = psa.ds_adsr_to_sec(param['dec'], 'dec')
                    sus = max(0.0, min(1.0, param['sus'] / 127.0))
                    rel = rel_ov if rel_ov is not None else min(1.2, max(0.06, psa.ds_adsr_to_sec(param['rel'], 'rel')))

                s0 = int(round(t0 * sr))
                n_hold = max(1, int(round(max(0.025, dur) * sr)))
                n_rel = max(1, int(round(rel * sr)))
                n_len = min(n_hold + n_rel, n_tot - s0)
                if n_len <= 4:
                    continue

                tune_c = detune_cents + (self._measure_swav_cents_offset(swav, param['root']) if auto_tune else 0.0)
                pitch_ratio = 2.0 ** (((key - param['root']) + (tune_c / 100.0)) / 12.0)
                base_step = (swav.sr / sr) * pitch_ratio

                if vib_cents > 0.1 and dur > vib_delay + 0.05:
                    tt = np.arange(n_len, dtype=np.float64) / sr
                    ramp_v = np.clip((tt - vib_delay) / 0.18, 0.0, 1.0)
                    vib_mult = 2.0 ** ((vib_cents * ramp_v * np.sin(2.0 * np.pi * vib_hz * tt)) / 1200.0)
                    pos = np.cumsum(base_step * vib_mult) - base_step
                else:
                    pos = np.arange(n_len, dtype=np.float64) * base_step

                if not swav.loop or swav.loop_len <= 2:
                    valid_n = int(np.searchsorted(pos, len(swav.pcm) - 2))
                    if valid_n <= 4:
                        continue
                    pos = pos[:valid_n]
                else:
                    valid_n = n_len

                if ds_authentic:
                    sig = _linear_sample(swav.pcm, pos, swav.loop, swav.loop_start, swav.loop_len)
                    env = _ds_nitro_adsr_envelope(
                        valid_n, n_hold, sr,
                        param['atk'], param['dec'], param['sus'], param['rel'],
                        atk_sec_ov=atk_ov, dec_scale=dec_scale, rel_sec_ov=rel_ov,
                    )
                    # Authentic Platinum SSEQ mid-note 0xC1 swell (e.g. Strings blooming from quiet into warm chord!)
                    if swell_sec > 0.02:
                        t_sw = np.arange(valid_n, dtype=np.float32) / float(sr)
                        sw_ramp = np.clip(t_sw / swell_sec, 0.0, 1.0)
                        # Smooth squared DS volume curve from swell_min -> 1.0
                        sw_curve = (swell_min + (1.0 - swell_min) * (sw_ramp ** 0.85)) ** 2.0
                        # Normalize peak to 1.0 so track gain stays predictable
                        env = env * sw_curve
                else:
                    sig = _cubic_sample(swav.pcm, pos, swav.loop, swav.loop_start, swav.loop_len)
                    # Smooth natural exponential ADSR envelope
                    t_arr = np.arange(valid_n, dtype=np.float32) / sr
                    env = np.full(valid_n, sus, dtype=np.float32)
                    if atk > 0.001:
                        m_a = t_arr < atk
                        env[m_a] = (t_arr[m_a] / atk) ** 0.75
                    m_d = t_arr >= atk
                    if np.any(m_d) and dec > 0.005:
                        # Smooth exponential decay toward sustain level
                        env[m_d] = sus + (1.0 - sus) * np.exp(-3.2 * (t_arr[m_d] - atk) / dec)
                    if valid_n > n_hold:
                        r_t = (np.arange(valid_n - n_hold, dtype=np.float32) / max(1, n_rel))
                        env[n_hold:] *= np.exp(-4.5 * r_t) * np.maximum(0.0, 1.0 - r_t)

                if ds_authentic:
                    # Exact Nintendo DS Nitro Sound squared dB velocity curve + linear hardware panning!
                    g = gain_t * ((vel / 127.0) ** 2.0) * 0.34
                    pan01 = max(0.0, min(1.0, pan * 0.5 + 0.5))
                    gl = g * (1.0 - pan01) * 2.0
                    gr = g * pan01 * 2.0
                else:
                    g = gain_t * ((vel / 127.0) ** 1.35) * 0.24
                    # Equal-power pan
                    ang = (pan * 0.5 + 0.5) * (math.pi * 0.5)
                    gl = g * math.cos(ang) * 1.414
                    gr = g * math.sin(ang) * 1.414

                out_n = sig * env
                tr_l[s0:s0 + valid_n] += out_n * gl
                tr_r[s0:s0 + valid_n] += out_n * gr

            # Per-track tonal shaping (keeps everything clean, warm, and well-separated!)
            if sp.get('hpf_hz'):
                sos_h = butter(2, sp['hpf_hz'] / (sr * 0.5), btype='high', output='sos')
                tr_l = sosfilt(sos_h, tr_l).astype(np.float32)
                tr_r = sosfilt(sos_h, tr_r).astype(np.float32)
            if sp.get('lpf_hz'):
                sos_l = butter(2, min(0.95, sp['lpf_hz'] / (sr * 0.5)), btype='low', output='sos')
                tr_l = sosfilt(sos_l, tr_l).astype(np.float32)
                tr_r = sosfilt(sos_l, tr_r).astype(np.float32)

            dry_l += tr_l
            dry_r += tr_r
            if rev_send > 0.001:
                rev_in_l += tr_l * rev_send
                rev_in_r += tr_r * rev_send

        if reverb_wet > 0.001 or echo_wet > 0.001:
            rev_out_l, rev_out_r = sinnoh_stereo_reverb(
                rev_in_l, rev_in_r, sr=sr, wet=reverb_wet, decay=reverb_decay,
                echo_delay_sec=echo_delay_sec, echo_wet=echo_wet
            )
            mix_l = dry_l + (rev_out_l - rev_in_l)
            mix_r = dry_r + (rev_out_r - rev_in_r)
        else:
            mix_l = dry_l
            mix_r = dry_r

        # Normalize cleanly to target_rms with warm soft ceiling
        body_n = int(round(total_sec * sr))
        rms = float(np.sqrt(0.5 * (np.mean(mix_l[:body_n] ** 2) + np.mean(mix_r[:body_n] ** 2)))) + 1e-9
        sc = target_rms / rms
        mix_l *= sc
        mix_r *= sc
        pk = max(float(np.max(np.abs(mix_l))), float(np.max(np.abs(mix_r))), 1e-6)
        if pk > 0.90:
            mix_l = np.tanh(mix_l / pk * 1.12) * 0.90
            mix_r = np.tanh(mix_r / pk * 1.12) * 0.90

        return mix_l, mix_r


if __name__ == '__main__':
    print("PlatinumStudioSynth ready.")
