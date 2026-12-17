#!/usr/bin/env python3
"""Decode an MP3 segment using imageio-ffmpeg and separate stems via Demucs."""
import os, sys, subprocess
import imageio_ffmpeg
import torch
import soundfile as sf
import numpy as np
from demucs.pretrained import get_model
from demucs.apply import apply_model

def decode_mp3_to_wav(mp3_path, wav_path, start_sec=0.0, dur_sec=None, sr=44100):
    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    cmd = [ffmpeg, '-y', '-hide_banner', '-loglevel', 'error']
    if start_sec > 0:
        cmd += ['-ss', f'{start_sec:.3f}']
    cmd += ['-i', mp3_path]
    if dur_sec is not None:
        cmd += ['-t', f'{dur_sec:.3f}']
    cmd += ['-ar', str(sr), '-ac', '2', wav_path]
    subprocess.run(cmd, check=True)

def separate_stems(mp3_path, out_dir, start_sec=0.0, dur_sec=166.0, model_name='htdemucs_6s'):
    os.makedirs(out_dir, exist_ok=True)
    src_wav = os.path.join(out_dir, 'source_cut.wav')
    print(f'Decoding {mp3_path} [{start_sec:.1f}s + {dur_sec:.1f}s] -> {src_wav}')
    decode_mp3_to_wav(mp3_path, src_wav, start_sec=start_sec, dur_sec=dur_sec, sr=44100)
    audio, sr = sf.read(src_wav, dtype='float32')
    if audio.ndim == 1:
        audio = np.stack([audio, audio], axis=-1)
    # shape [batch=1, channels=2, samples]
    wav_t = torch.from_numpy(audio.T).unsqueeze(0)
    print(f'Loading Demucs model {model_name}...')
    model = get_model(model_name)
    model.eval()
    print(f'Separating {len(audio)/sr:.1f}s into {model.sources} on CPU...')
    with torch.no_grad():
        sources = apply_model(model, wav_t, shifts=0, split=True, overlap=0.25, progress=False)[0]
    for idx, name in enumerate(model.sources):
        stem_path = os.path.join(out_dir, f'{name}.wav')
        sf.write(stem_path, sources[idx].cpu().numpy().T, sr)
        rms = float(np.sqrt(np.mean(sources[idx].cpu().numpy() ** 2)))
        print(f'  Wrote {name}.wav (rms={rms:.4f})')

if __name__ == '__main__':
    separate_stems(sys.argv[1], sys.argv[2], float(sys.argv[3]), float(sys.argv[4]),
                   sys.argv[5] if len(sys.argv) > 5 else 'htdemucs_6s')
