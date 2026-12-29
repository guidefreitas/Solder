#!/usr/bin/env python3
"""Makes core/HeadData.inc: how a head changes sound on its way to the left ear, from the SADIE database.

    python3 -I tools/make_head.py <folder with azi_*_ele_*_DFC.wav> core/HeadData.inc

Source: subject 002 (a Neumann KU 100 dummy head) of the SADIE database, (c) University of York, Audio Lab, Apache License 2.0.
The 48 kHz, 24-bit, diffuse-field compensated set, as distributed with github.com/resonance-audio/resonance-audio in
third_party/SADIE_hrtf_database. Reference: C. Armstrong, L. Thresh, D. Murphy, G. Kearney, "A Perceptual Evaluation of Individual
and Non-Individual HRTFs: A Case Study of the SADIE II Database", Applied Sciences 8(11), 2018, doi 10.3390/app8112029.

What this changes: keeps directions about 10 degrees apart; averages each ear with the mirrored other one; keeps levels, averaged over
one ERB (the ear's own resolution) at half-ERB steps, and the difference in arrival time, but not the rest of the phase; divides by the
average over all directions; and lets levels go to 0 dB below 200 Hz, where a head is too small to matter.
"""
import glob, os, re, sys, wave
import numpy as np

RATE, N = 48000, 2048

def read(path):
    w = wave.open(path); assert w.getsampwidth() == 3 and w.getframerate() == RATE and w.getnchannels() == 2
    b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    v = b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)
    return (np.where(v >= 1 << 23, v - (1 << 24), v) / (1 << 23)).reshape(-1, 2)

def erb_number(f): return 21.4 * np.log10(1 + 0.00437 * f)
def erb_hz(e): return (10 ** (e / 21.4) - 1) / 0.00437

def arrival(h):
    """Seconds by which h lags its own minimum-phase version."""
    H = np.fft.rfft(h, N); mag = np.maximum(np.abs(H), 1e-6 * np.abs(H).max())
    c = np.fft.irfft(np.log(mag), N); c[1:N // 2] *= 2; c[N // 2 + 1:] = 0
    X = H * np.conj(np.exp(np.fft.rfft(c, N))); X[int(8000 * N / RATE):] = 0          # judged below 8 kHz
    up = 16; x = np.fft.irfft(np.concatenate([X, np.zeros(N * up // 2 + 1 - len(X))]), N * up)
    k = int(np.argmax(x)); return (k if k < N * up // 2 else k - N * up) / (RATE * up)

def main(folder, out):
    step = {0: 10, 10: 10, 20: 10, 30: 10, 40: 15, 50: 15, 60: 20, 70: 30, 80: 60, 90: 360}
    files = {}
    for p in glob.glob(os.path.join(folder, "*.wav")):
        m = re.search(r"azi_(\d+)_ele_(-?\d+)_DFC\.wav$", p)
        if m: files[int(m[1]), int(m[2])] = p
    f = np.fft.rfftfreq(N, 1 / RATE); e = erb_number(f)
    points = np.arange(erb_number(200), erb_number(20000) + 0.25, 0.5); hz = erb_hz(points)
    bands = np.maximum(0, 1 - np.abs(points[:, None] - e[None, :])); bands /= bands.sum(1, keepdims=True)
    power, delay = {}, {}
    for (az, el), p in files.items():
        if el % 10 or az % 5: continue
        x = read(p); power[az, el] = [bands @ np.abs(np.fft.rfft(x[:, c], N)) ** 2 for c in (0, 1)]; delay[az, el] = arrival(x[:, 0]) - arrival(x[:, 1])
    # The average over all directions, from the full 5 or 10 degree grid
    total = 0; weight = 0
    for (az, el), (l, r) in power.items():
        if az % 5 or abs(el) == 80: continue
        w = max(0.004, np.cos(np.radians(el))); total = total + w * (l + r) / 2; weight += w
    average = total / weight
    rows = []
    for el in range(-90, 91, 10):
        if el == -80: continue                      # not measured
        for az in range(0, 360, step[abs(el)]):
            at = az, el; mirror = (360 - az) % 360, el
            if at not in power or mirror not in power: raise SystemExit("missing %d, %d" % at)
            db = (10 * np.log10(power[at][0] / average) + 10 * np.log10(power[mirror][1] / average)) / 2
            t = np.clip(np.log2(hz / 200) / np.log2(500 / 200), 0, 1); db *= t * t * (3 - 2 * t)
            late = (delay[at] - delay[mirror]) / 2
            rows.append((az, el, round(late / 2 * 1e6), np.clip(np.round(db * 4), -127, 127).astype(int)))
    with open(out, "w") as o:
        o.write("// Made by tools/make_head.py, which says what was changed. Do not edit.\n"
                "// SADIE database, subject 002 (Neumann KU 100 dummy head), Copyright University of York, Audio Lab. Apache License 2.0.\n"
                "// https://www.york.ac.uk/sadie-project/database.html, doi 10.3390/app8112029\n"
                "// Each row: degrees to the left, degrees up, microseconds the left ear hears it after the middle of the head, then levels in quarter dB.\n")
        o.write("static constexpr int headLevels = %d, headDirections = %d;\n" % (len(hz), len(rows)))
        o.write("static const double headHz[headLevels] = { %s };\n" % ", ".join("%.0f" % h for h in hz))
        o.write("static const short headData[headDirections][3 + headLevels] = {\n" + ",\n".join("{%d,%d,%d,%s}" % (a, b, d, ",".join(map(str, v))) for a, b, d, v in rows) + " };\n")
    get = {(a, b): (d, v / 4) for a, b, d, v in rows}
    for k in [(0, 0), (30, 0), (90, 0), (180, 0), (270, 0), (0, 90)]:
        d, v = get[k]; print(k, "delay", d, "us; dB", [(int(hz[i]), float(v[i])) for i in range(0, len(hz), 7)])
    print(len(rows), "directions,", len(hz), "levels,", os.path.getsize(out), "bytes")

if __name__ == "__main__": main(sys.argv[1], sys.argv[2])
