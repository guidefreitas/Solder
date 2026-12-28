#!/usr/bin/env python3
"""Builds assets/demo_riff.flac from a real electric guitar, recorded straight into an interface.

Source: Sample5.wav, then Sample4.wav, from https://github.com/mikeoliphant/DryGuitarSamples by Mike Oliphant, CC BY 4.0.
Changes: joined in the quiet between the two, resampled to 48 kHz, turned down, short fades at the ends. No EQ, compression or noise reduction.

usage: make_demo_riff.py <folder with a clone of DryGuitarSamples>"""
import os, sys
import numpy as np, soundfile as sf
from scipy.signal import resample_poly
SR = 48000; PEAK = 0.4           # 0.8 V at the amp's jack: Solder takes 0 dBFS as 2 V. A humbucker, picked hard.

def take(n, a, b, gap):
    x, sr = sf.read(os.path.join(sys.argv[1], 'Samples', f'Sample{n}.wav')); assert sr == 44100 and x.ndim == 1
    x = resample_poly(x, 160, 147)[int(a * SR):int(b * SR)]; i, o = int(.01 * SR), int(.12 * SR)
    x[:i] *= np.linspace(0, 1, i); x[-o:] *= .5 + .5 * np.cos(np.linspace(0, np.pi, o)); return np.concatenate([x, np.zeros(int(gap * SR))])

y = np.concatenate([take(5, .06, 8.33, .12), take(4, .22, 6.95, .15)]); y *= PEAK / np.abs(y).max()
y += (np.random.default_rng(1).random(len(y)) - np.random.default_rng(2).random(len(y))) / 32768        # dither
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'demo_riff.flac'); sf.write(out, y, SR, subtype='PCM_16')
print(f'{len(y) / SR:.2f} s, {1000 * 2 * PEAK:.0f} mV peak and {2000 * np.sqrt(np.mean(y ** 2)):.0f} mV rms at the jack')
