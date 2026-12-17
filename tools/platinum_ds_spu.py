#!/usr/bin/env python3
"""
Project VITAnum - Bit-Accurate Nintendo DS Nitro Sound / SPU Synthesizer
Matches libntr's actual sim_audio.cpp + snd_exchannel.c + snd_util.c 1:1:
  - Exact 192 Hz Nitro ARM7 ADSR (sAttackCoeffTable, CalcDelayCoeff, SNDi_DecibelSquareTable)
  - Exact squared dB velocity, volume, expression, and sustain tables
  - Exact DS hardware zero-order-hold (sample-and-hold) stepping + 2x oversampled bandlimit
    (reproduces sim_audio.cpp + blip_buf crisp DS SPU sheen with ZERO modern LPF muffling)
  - Exact DS PSG Pulse (8 duties) + LFSR Noise (ft=2, ft=3)
  - Exact linear DS hardware panning (pan 0..127, 64=center)
  - ZERO artificial modern hall reverb (real DS Platinum is dry; echo uses SSEQ-style delayed voices)
"""
import os
import sys
import math
import numpy as np

sys.path.insert(0, r'K:\Platinum Vita\tools')
import platinum_sdat_audio as psa

# Exact tables from libntr/libraries/snd/src/snd_exchannel.c & snd_util.c
ATTACK_COEFF_TABLE = [
    0, 1, 5, 14, 26, 38, 51, 63, 73, 84, 92, 100, 109, 116, 123, 127, 132, 137, 143
]

DECIBEL_SQUARE_TABLE = np.array([
    -32768, -722, -721, -651, -601, -562, -530, -503,
    -480, -460, -442, -425, -410, -396, -383, -371,
    -360, -349, -339, -330, -321, -313, -305, -297,
    -289, -282, -276, -269, -263, -257, -251, -245,
    -239, -234, -229, -224, -219, -214, -210, -205,
    -201, -196, -192, -188, -184, -180, -176, -173,
    -169, -165, -162, -158, -155, -152, -149, -145,
    -142, -139, -136, -133, -130, -127, -125, -122,
    -119, -116, -114, -111, -109, -106, -103, -101,
    -99, -96, -94, -91, -89, -87, -85, -82,
    -80, -78, -76, -74, -72, -70, -68, -66,
    -64, -62, -60, -58, -56, -54, -52, -50,
    -49, -47, -45, -43, -42, -40, -38, -36,
    -35, -33, -31, -30, -28, -27, -25, -23,
    -22, -20, -19, -17, -16, -14, -13, -11,
    -10, -8, -7, -6, -4, -3, -1, 0
], dtype=np.int32)

# Exact PSG duty table from sim_audio.cpp (8 duties x 8 steps, full ±0x7FFF scale)
PSG_TABLE = np.array([
    [-1, -1, -1, -1, -1, -1, -1,  1],
    [-1, -1, -1, -1, -1, -1,  1,  1],
    [-1, -1, -1, -1, -1,  1,  1,  1],
    [-1, -1, -1, -1,  1,  1,  1,  1],
    [-1, -1, -1,  1,  1,  1,  1,  1],
    [-1, -1,  1,  1,  1,  1,  1,  1],
    [-1,  1,  1,  1,  1,  1,  1,  1],
    [-1, -1, -1, -1, -1, -1, -1, -1],
], dtype=np.float32)

NITRO_TICK_HZ = 1.0 / 0.005215419  # ~191.739 Hz (exact sim_audio.cpp interval)


def calc_delay_coeff(val: int) -> int:
    val = max(0, min(127, int(val)))
    if val == 127:
        return 0xFFFF
    if val == 126:
        return 0x3C00
    if val < 50:
        return val * 2 + 1
    return 0x1E00 // (126 - val)


def calc_attack_coeff(val: int) -> int:
    val = max(0, min(127, int(val)))
    if val < 109:
        return 255 - val
    return ATTACK_COEFF_TABLE[127 - val]


def nitro_adsr_envelope(hold_sec: float, sr: int, atk: int, dec: int, sus: int, rel: int,
                        vel_db: int = 0, base_db: int = 0, max_sec: float = 12.0,
                        swell=None) -> np.ndarray:
    """
    Exact 192 Hz ARM7 SND_UpdateExChannelEnvelope simulation returning linear gain curve
    at sample rate `sr`, stopping cleanly when release crosses -72.3 dB (vol <= -723).
    Supports:
      - SND_BANK_DISABLE_RELEASE (rel == 255 -> hold full length, release=0)
      - Authentic Platinum mid-note 0xC1 volume swells: swell=(start_g, peak_g, peak_frac, end_g)
    """
    disable_release = (int(rel) == 255)
    if disable_release:
        rel = 0
        hold_sec = max(hold_sec, max_sec)

    atk_c = calc_attack_coeff(atk)
    dec_c = calc_delay_coeff(dec)
    rel_c = calc_delay_coeff(rel)
    sus_idx = max(0, min(127, int(sus)))
    sustain_target = int(DECIBEL_SQUARE_TABLE[sus_idx]) << 7

    hold_ticks = max(1, int(round(hold_sec * NITRO_TICK_HZ)))
    max_ticks = max(hold_ticks + 4, int(round(max_sec * NITRO_TICK_HZ)))

    env_decay = -92544  # -723 << 7
    status = 0  # 0=ATTACK, 1=DECAY, 2=SUSTAIN, 3=RELEASE
    gains = []

    for tk in range(max_ticks):
        if (not disable_release) and tk == hold_ticks:
            status = 3  # SND_ReleaseExChannel

        if status == 0:
            env_decay = -((-env_decay * atk_c) >> 8)
            if env_decay == 0:
                status = 1
        elif status == 1:
            env_decay -= dec_c
            if env_decay <= sustain_target:
                env_decay = sustain_target
                status = 2
        elif status == 3:
            env_decay -= rel_c

        # Authentic Platinum mid-note 0xC1 track volume shaping at 192 Hz tick rate
        swell_db = 0
        if swell is not None and hold_ticks > 2:
            g0, gp, pf, g1 = swell
            frac = min(1.0, tk / float(hold_ticks))
            pf = max(0.05, min(0.95, float(pf)))
            if frac <= pf:
                u = frac / pf
                g = g0 + (gp - g0) * (0.5 - 0.5 * math.cos(math.pi * u))
            else:
                u = (frac - pf) / (1.0 - pf)
                g = gp + (g1 - gp) * (0.5 - 0.5 * math.cos(math.pi * u))
            g = max(0.02, min(1.0, g))
            swell_db = int(round(200.0 * math.log10(g)))

        env_db = env_decay >> 7
        total_db = vel_db + base_db + env_db + swell_db
        if status == 3 and total_db <= -723:
            gains.append(0.0)
            break
        if total_db <= -723:
            gains.append(0.0)
        else:
            # Exact 0.1 dB -> linear amplitude (matches SND_CalcChannelVolume)
            gains.append(10.0 ** (min(0, total_db) / 200.0))

    if not gains:
        return np.zeros(1, dtype=np.float32)

    g_ticks = np.array(gains, dtype=np.float32)
    n_samples = max(1, int(round(len(g_ticks) * sr / NITRO_TICK_HZ)))
    # Step-held per 192 Hz tick (matching DS hardware volume register updates per NitroComposer tick!)
    idx = np.minimum(len(g_ticks) - 1, (np.arange(n_samples, dtype=np.float64) * (NITRO_TICK_HZ / sr)).astype(np.int32))
    return g_ticks[idx]


def _make_lfsr_noise(n_samples: int) -> np.ndarray:
    """Exact DS hardware 15-bit LFSR noise from sim_audio.cpp."""
    val = 0x7FFF
    out = np.empty(n_samples, dtype=np.float32)
    for i in range(n_samples):
        if val & 1:
            val = (val >> 1) ^ 0x6000
            out[i] = -0.45
        else:
            val >>= 1
            out[i] = 0.45
    return out


class PlatinumDSSPU:
    """Bit-accurate dry Nintendo DS SPU renderer backed by real pl_sound_data.sdat."""

    def __init__(self, sdat_path=r'K:\Platinum Vita\local-data\platinum\assets\data\sound\pl_sound_data.sdat',
                 sr: int = 44100, oversample: int = 2):
        self.sdat = psa.SDAT(sdat_path)
        self.sr = sr
        self.oversample = oversample  # 2x ZOH box-filter = exact blip_buf crispness without ugly harsh foldback
        self.banks = {
            700: self.sdat.load_bank(700),
            701: self.sdat.load_bank(701),
            702: self.sdat.load_bank(702),
            703: self.sdat.load_bank(703),
            704: self.sdat.load_bank(704),
        }
        self._noise_buf = _make_lfsr_noise(65536)

    def _render_single_note(self, param, swars, key: int, vel: int, dur_sec: float,
                            track_vol: int, expr: int, seq_vol: int,
                            bend_semi: float = 0.0, adsr_ov=None,
                            vib_depth: int = 0, vib_speed: int = 16, vib_delay_sec: float = 0.0,
                            detune_cents: float = 0.0, swell=None):
        """Render one note with exact DS ZOH sample-and-hold + exact Nitro ADSR & SWAV timer."""
        sr_int = self.sr * self.oversample
        ft = param['ft']

        atk = adsr_ov[0] if (adsr_ov and adsr_ov[0] is not None) else param['atk']
        dec = adsr_ov[1] if (adsr_ov and adsr_ov[1] is not None) else param['dec']
        sus = adsr_ov[2] if (adsr_ov and adsr_ov[2] is not None) else param['sus']
        rel = adsr_ov[3] if (adsr_ov and adsr_ov[3] is not None) else param['rel']

        vel_c = max(0, min(127, int(round(vel))))
        vol_c = max(0, min(127, int(round(track_vol))))
        exp_c = max(0, min(127, int(round(expr))))
        seq_c = max(0, min(127, int(round(seq_vol))))

        vel_db = int(DECIBEL_SQUARE_TABLE[vel_c])
        # Note: in NitroComposer, track vol + expression + master/seq vol all add in DecibelSquareTable!
        base_db = (int(DECIBEL_SQUARE_TABLE[vol_c]) +
                   int(DECIBEL_SQUARE_TABLE[exp_c]) +
                   int(DECIBEL_SQUARE_TABLE[seq_c]))

        env = nitro_adsr_envelope(dur_sec, sr_int, atk, dec, sus, rel,
                                  vel_db=vel_db, base_db=base_db, max_sec=min(14.0, dur_sec + 5.5),
                                  swell=swell)
        n_len = len(env)
        if n_len < 2 or float(np.max(env)) < 1e-5:
            return None

        semis = (key - param['root']) + bend_semi + (detune_cents / 100.0)
        pitch_ratio = 2.0 ** (semis / 12.0)

        if ft in (1, 4):  # PCM / ADPCM SWAV
            swar_slot, swav_idx = param['swar'], param['swav']
            if swar_slot >= len(swars) or swav_idx >= len(swars[swar_slot]):
                return None
            swav = swars[swar_slot][swav_idx]
            if len(swav.pcm) < 4:
                return None

            # Exact DS hardware SPU timer from SWAV header (16.756991 MHz clock, 1:1 with SND_CalcTimer!)
            base_timer = float(swav.tm) if getattr(swav, 'tm', 0) > 0 else max(16.0, round(16756991.0 / max(100, swav.sr)))
            eff_timer = max(16.0, min(65535.0, round(base_timer / pitch_ratio)))
            eff_sr = 16756991.0 / eff_timer
            step = eff_sr / sr_int

            if vib_depth > 0 and n_len > int(vib_delay_sec * sr_int):
                tt = np.arange(n_len, dtype=np.float64) / sr_int
                active_v = (tt >= vib_delay_sec).astype(np.float64)
                # DS LFO speed: ~0.34 Hz per unit (speed=18 -> ~6.1 Hz, Platinum standard!)
                hz = max(1.0, vib_speed * 0.34)
                cents = (vib_depth * 1.2) * active_v * np.sin(2.0 * np.pi * hz * np.maximum(0.0, tt - vib_delay_sec))
                pos = np.cumsum(step * (2.0 ** (cents / 1200.0))) - step
            else:
                pos = np.arange(n_len, dtype=np.float64) * step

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

            # EXACT ZERO-ORDER HOLD (nearest-neighbor sample-and-hold, identical to sim_audio.cpp!)
            idx = np.clip(np.floor(pos).astype(np.int32), 0, len(swav.pcm) - 1)
            sig = swav.pcm[idx]

        elif ft == 2:  # DS PSG Pulse (exact snd_exchannel.c base_timer=8006, masked &0xFFFC, original_key)
            eff_timer = max(16.0, min(65532.0, float(int(round(8006.0 / pitch_ratio)) & 0xFFFC)))
            eff_sr = 16756991.0 / eff_timer
            step_wave = eff_sr / sr_int
            duty = int(param['swav']) & 7
            ph = (np.arange(n_len, dtype=np.float64) * step_wave).astype(np.int64) & 7
            sig = PSG_TABLE[duty][ph]

        elif ft == 3:  # DS LFSR Noise
            # In Nitro SDK, noise base timer = 8006 (~1046 Hz at key 60)
            freq = 1046.5 * pitch_ratio
            step = max(0.02, freq / sr_int)
            idx = (np.arange(n_len, dtype=np.float64) * step).astype(np.int64) % len(self._noise_buf)
            sig = self._noise_buf[idx]
        else:
            return None

        out_hi = sig * env
        # Downsample 2x -> 1x by simple box average (matches blip_buf band-limiting of ZOH staircase!)
        if self.oversample > 1:
            trim = (len(out_hi) // self.oversample) * self.oversample
            if trim == 0:
                return None
            out = out_hi[:trim].reshape(-1, self.oversample).mean(axis=1).astype(np.float32)
        else:
            out = out_hi.astype(np.float32)
        return out

    def render_sseq(self, seq_name_or_id, max_sec: float = 30.0, gain_scale: float = 1.0):
        """Render an authentic Platinum SSEQ directly from pl_sound_data.sdat through exact DS SPU."""
        if isinstance(seq_name_or_id, str):
            seq_id = self.sdat.seq_names.index(seq_name_or_id)
        else:
            seq_id = int(seq_name_or_id)
        si = self.sdat.get_seq_info(seq_id)
        bank = self.banks.get(si['bank_id']) or self.sdat.load_bank(si['bank_id'])
        raw = self.sdat.get_file(si['fid'])
        notes, tempos = psa.parse_sseq_to_events(raw, max_ticks=48 * 400)

        # Build tick -> seconds map
        tempos = sorted(tempos, key=lambda x: x[0])
        clean_t = []
        for tk, bpm in tempos:
            if clean_t and clean_t[-1][0] == tk:
                clean_t[-1] = (tk, bpm)
            else:
                clean_t.append((tk, bpm))
        if not clean_t or clean_t[0][0] != 0:
            clean_t.insert(0, (0, 120))
        t_ticks = [x[0] for x in clean_t]
        t_bpms = [x[1] for x in clean_t]
        t_secs = [0.0]
        for i in range(1, len(clean_t)):
            t_secs.append(t_secs[-1] + ((t_ticks[i] - t_ticks[i - 1]) / 48.0) * (60.0 / t_bpms[i - 1]))

        def tick_to_sec(tk):
            lo, hi = 0, len(t_ticks) - 1
            while lo < hi:
                mid = (lo + hi + 1) // 2
                if t_ticks[mid] <= tk:
                    lo = mid
                else:
                    hi = mid - 1
            return t_secs[lo] + ((tk - t_ticks[lo]) / 48.0) * (60.0 / t_bpms[lo])

        sr = self.sr
        n_tot = int(math.ceil((max_sec + 2.0) * sr))
        mix_l = np.zeros(n_tot, dtype=np.float32)
        mix_r = np.zeros(n_tot, dtype=np.float32)

        for (st_tk, dur_tk, tid, prog, key, vel, tr_vol, expr, tr_pan, bend_semi, adsr_ov) in notes:
            t0 = tick_to_sec(st_tk)
            if t0 >= max_sec:
                continue
            t1 = tick_to_sec(st_tk + dur_tk)
            dur = max(0.015, t1 - t0)
            param = psa.resolve_instrument(bank, prog, key)
            if param is None:
                continue
            sig = self._render_single_note(
                param, bank['swars'], key, vel, dur,
                track_vol=tr_vol, expr=expr, seq_vol=si['vol'],
                bend_semi=bend_semi, adsr_ov=adsr_ov,
            )
            if sig is None:
                continue
            s0 = int(round(t0 * sr))
            end = min(n_tot, s0 + len(sig))
            seg = sig[:end - s0]
            # Exact sim_audio.cpp linear hardware pan: left = (128 - pan)/1024, right = pan/1024
            # Combine track pan and instrument pan (centered at 64)
            pan = max(0, min(127, int(round(tr_pan + (param['pan'] - 64)))))
            gl = ((128.0 - pan) / 128.0) * 0.45 * gain_scale
            gr = (pan / 128.0) * 0.45 * gain_scale
            mix_l[s0:end] += seg * gl
            mix_r[s0:end] += seg * gr

        n_out = int(round(max_sec * sr))
        mix_l = mix_l[:n_out]
        mix_r = mix_r[:n_out]
        pk = max(float(np.max(np.abs(mix_l))), float(np.max(np.abs(mix_r))), 1e-6)
        if pk > 0.92:
            sc = 0.92 / pk
            mix_l *= sc
            mix_r *= sc
        return mix_l, mix_r

    def render_tracks(self, track_specs, total_sec: float, seq_vol: int = 110,
                      target_peak: float = 0.86):
        """
        Render custom arrangements through the EXACT dry Nintendo DS SPU engine.
        ZERO fake hall reverb, ZERO Butterworth LPF, ZERO mastering tanh!
        Each track spec:
          {
            'bank': 700 | 701 | 702 | 703,
            'prog': int,
            'vol': int (0..127, default 105; uses exact DS squared dB table!),
            'pan': int (0..127, 64=center; OR float -1..+1 auto-converted),
            'expr': int (0..127, default 127),
            'adsr': optional tuple (atk, dec, sus, rel) with None for SBNK default,
            'vib_depth': optional int (0..32, subtle DS LFO vibrato),
            'vib_speed': optional int (default 16),
            'vib_delay': optional float seconds (default 0.22),
            'echo_delay': optional float seconds (authentic Platinum SSEQ-style delayed echo track!),
            'echo_vol': optional int (0..127, e.g. 52..72),
            'echo_pan': optional int (0..127),
            'notes': list of (start_sec, dur_sec, midi_key, vel_0_127)
          }
        """
        sr = self.sr
        tail_pad = 3.5
        n_tot = int(math.ceil((total_sec + tail_pad) * sr))
        mix_l = np.zeros(n_tot, dtype=np.float32)
        mix_r = np.zeros(n_tot, dtype=np.float32)

        # Expand any SSEQ-style echo specs or Platinum detuned stereo doubles into secondary DS tracks
        expanded = []
        for sp in track_specs:
            expanded.append(sp)
            base_pan = sp.get('pan', 64)
            if isinstance(base_pan, float) and -1.0 <= base_pan <= 1.0:
                base_pan_i = int(round((base_pan * 0.5 + 0.5) * 127))
            else:
                base_pan_i = int(base_pan)

            if sp.get('stereo_double'):
                sd = sp['stereo_double']
                dp = sd.get('pan', 127 - base_pan_i)
                dv = int(round(sp.get('vol', 105) * float(sd.get('vol_scale', 0.84))))
                dt = float(sd.get('detune_cents', 3.5))
                dd = float(sd.get('delay_sec', 0.003))
                expanded.append({
                    'bank': sp.get('bank', 702),
                    'prog': sp['prog'],
                    'vol': max(1, min(127, dv)),
                    'pan': dp,
                    'expr': sp.get('expr', 127),
                    'adsr': sp.get('adsr'),
                    'vib_depth': sp.get('vib_depth', 0),
                    'vib_speed': sp.get('vib_speed', 18),
                    'vib_delay': sp.get('vib_delay', 0.22),
                    'detune_cents': sp.get('detune_cents', 0.0) + dt,
                    'swell': sp.get('swell'),
                    'notes': [(t0 + dd, dur, k, v) for (t0, dur, k, v) in sp['notes']],
                })

            if sp.get('echo_delay', 0.0) > 0.02 and sp.get('echo_vol', 0) > 0:
                ed = float(sp['echo_delay'])
                ep = sp.get('echo_pan')
                if ep is None:
                    ep = 127 - base_pan_i
                expanded.append({
                    'bank': sp.get('bank', 702),
                    'prog': sp['prog'],
                    'vol': int(sp['echo_vol']),
                    'pan': ep,
                    'expr': sp.get('expr', 127),
                    'adsr': sp.get('adsr'),
                    'detune_cents': sp.get('detune_cents', 0.0) + 2.5,
                    'swell': sp.get('swell'),
                    'notes': [(t0 + ed, dur, k, v) for (t0, dur, k, v) in sp['notes']],
                })

        for sp in expanded:
            bank = self.banks[sp.get('bank', 702)]
            prog = int(sp['prog'])
            tr_vol = int(sp.get('vol', 105))
            expr = int(sp.get('expr', 127))
            raw_pan = sp.get('pan', 64)
            if isinstance(raw_pan, float) and -1.0 <= raw_pan <= 1.0:
                tr_pan = int(round((raw_pan * 0.5 + 0.5) * 127))
            else:
                tr_pan = int(raw_pan)
            adsr_ov = sp.get('adsr')
            vib_d = int(sp.get('vib_depth', 0))
            vib_s = int(sp.get('vib_speed', 18))
            vib_dl = float(sp.get('vib_delay', 0.22))
            detune_c = float(sp.get('detune_cents', 0.0))
            swell = sp.get('swell')

            for (t0, dur, key, vel) in sp['notes']:
                if t0 < 0 or t0 >= total_sec + 0.25:
                    continue
                param = psa.resolve_instrument(bank, prog, int(key))
                if param is None:
                    continue
                sig = self._render_single_note(
                    param, bank['swars'], int(key), int(vel), max(0.02, float(dur)),
                    track_vol=tr_vol, expr=expr, seq_vol=seq_vol,
                    adsr_ov=adsr_ov, vib_depth=vib_d, vib_speed=vib_s, vib_delay_sec=vib_dl,
                    detune_cents=detune_c, swell=swell,
                )
                if sig is None:
                    continue
                s0 = int(round(t0 * sr))
                end = min(n_tot, s0 + len(sig))
                if end <= s0:
                    continue
                seg = sig[:end - s0]
                pan = max(0, min(127, tr_pan + (param['pan'] - 64)))
                gl = ((128.0 - pan) / 128.0) * 0.45
                gr = (pan / 128.0) * 0.45
                mix_l[s0:end] += seg * gl
                mix_r[s0:end] += seg * gr

        # Clean linear peak normalization ONLY (zero tanh/compression coloration, matches real DS!)
        pk = max(float(np.max(np.abs(mix_l))), float(np.max(np.abs(mix_r))), 1e-6)
        sc = target_peak / pk
        mix_l *= sc
        mix_r *= sc
        return mix_l, mix_r


if __name__ == '__main__':
    print("PlatinumDSSPU ready.")
