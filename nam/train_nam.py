#!/usr/bin/env python3
"""Trains a NAM A2 model of a Solder amp and writes a .nam file.

    train_nam.py --solder Solder.app/Contents/MacOS/Solder --amp "JCM800" --set Preamp=6 Master=4 --name "My amp" --out ~/Documents

Steps: make a training signal, play it through the amp offline, fit both A2 networks (full and lite), export.
The network definition, loudness metadata and .nam export come from Steve Atkinson's neural-amp-modeler. Training runs on
MLX (Apple's array framework, on the Mac's GPU) when it's available, otherwise on PyTorch (CUDA, Apple MPS or CPU).
Both follow the official A2 recipe: MSE + 0.0005 x multi-resolution STFT loss, Adam, 16 crops of 8192 samples a step.

Progress goes to stdout, one JSON object per line."""
import argparse, json, math, os, platform, subprocess, sys, time, warnings
from pathlib import Path
warnings.filterwarnings('ignore')
os.environ.setdefault('TOKENIZERS_PARALLELISM', 'false')
import numpy as np
try: import tkinter        # nam.train imports it for its own window, which isn't used here
except ImportError:
    import types
    for n in ('tkinter', 'tkinter.filedialog', 'tkinter.messagebox'): sys.modules[n] = types.ModuleType(n); setattr(sys.modules['tkinter'], n.split('.')[-1], sys.modules[n])

SR = 48000
def say(**k): print(json.dumps(k), flush=True)

# ---------------------------------------------------------------------------------------------------- training signal
def training_signal(seconds=180, seed=1):
    """Sweeps, level steps of noise and a lot of plucked strings, from a whisper to full scale. Returns float32 mono."""
    from scipy.signal import lfilter
    r = np.random.default_rng(seed); out = [np.zeros(SR // 2)]
    fade = lambda x, n=240: x * np.minimum(1, np.minimum(np.arange(len(x)), np.arange(len(x))[::-1]) / n)
    def sweep(T, a, f0=20, f1=20000):
        t = np.arange(int(T * SR)) / SR; k = math.log(f1 / f0); return fade(a * np.sin(2 * math.pi * f0 * T / k * (np.exp(t * k / T) - 1)))
    def noise(T, tilt):
        n = int(T * SR); X = np.fft.rfft(r.standard_normal(n)); f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 30); x = np.fft.irfft(X * f ** -tilt * (f < 18000), n); return x / np.abs(x).max()
    def pluck(f, T, decay, bright, pos):
        """Karplus-Strong string: fractional-delay loop with a one-pole damper, plucked at pos (0-0.5 of the length)."""
        n = round(T * SR); P = SR / f - 0.5 * (1 - bright) - 0.5; N = int(P); frac = P - N
        c = max(1, int(pos * N)); e = np.where(np.arange(N + 2) < c, 1.0, -c / (N - c)) + r.uniform(0, .5) * bright * r.uniform(-1, 1, N + 2)      # velocity of a plucked string: harmonics fall as 1/n
        w = np.hanning(5 if bright > 0.5 else 15); e = np.convolve(np.concatenate([e[-8:], e, e[:8]]), w / w.sum(), 'same')[8:-8]; y = np.zeros(n + N + 2); y[:N + 2] = e; g = 10 ** (-3 / (decay * f)); s = 0.5 * (1 - bright)
        # vectorised one period at a time
        i = N + 2
        while i < len(y):
            m = min(N - 1, len(y) - i); a = y[i - N - 2:i - N - 2 + m + 2]
            d = (1 - frac) * a[2:m + 2] + frac * a[1:m + 1]; d2 = (1 - frac) * a[1:m + 1] + frac * a[0:m]
            y[i:i + m] = g * ((1 - s) * d + s * d2); i += m
        y = y[N + 2:][:n]
        # Magnetic pickup and cable: a resonant low-pass somewhere between a dark humbucker and a bright single coil
        w0 = 2 * math.pi * r.uniform(1800, 5500) / SR; al = math.sin(w0) / (2 * r.uniform(.6, 2.2)); co = math.cos(w0)
        y = lfilter(np.array([1 - co, 2 * (1 - co), 1 - co]) / 2 / (1 + al), [1, -2 * co / (1 + al), (1 - al) / (1 + al)], y); y = y - lfilter([.004], [1, -.996], y)
        return fade(y / (np.abs(y).max() + 1e-9), 48)
    for db in (-3, -20, -40): out += [sweep(3, 10 ** (db / 20)), np.zeros(2400)]
    for db in (-50, -38, -28, -20, -12, -6, 0): out += [fade(noise(0.9, r.choice([0, 0.5, 1.0])) * 10 ** (db / 20)), np.zeros(1200)]
    # Guitar-like playing
    E = [82.41, 110.0, 146.83, 196.0, 246.94, 329.63]
    total = sum(map(len, out))
    while total < seconds * SR:
        level = 10 ** (r.uniform(-34, 0) / 20); kind = r.choice(['note', 'fast', 'power', 'chord', 'mute', 'low'], p=[.3, .15, .2, .2, .1, .05]); bright = r.uniform(.1, .85); pos = r.uniform(.05, .45)
        T = {'note': r.uniform(.5, 2.2), 'fast': r.uniform(.09, .2), 'power': r.uniform(.4, 1.8), 'chord': r.uniform(.8, 2.6), 'mute': r.uniform(.1, .22), 'low': r.uniform(.6, 1.6)}[kind]
        n = round(T * SR); T = n / SR; fret = int(r.integers(0, 17)); x = np.zeros(n)
        if kind in ('note', 'fast'):
            x = pluck(E[r.integers(0, 6)] * 2 ** (fret / 12), T, r.uniform(1.5, 5), bright, pos)
            if r.random() < .3: t = np.arange(n) / SR; x = np.interp(np.arange(n) + 14 * np.sin(2 * math.pi * r.uniform(4, 7) * t) * np.minimum(1, t * 3), np.arange(n), x)      # vibrato
        elif kind == 'low': x = pluck(E[0] * 2 ** (-int(r.integers(1, 6)) / 12), T, 3, bright, pos)
        else:
            root = E[r.integers(0, 3)] * 2 ** (min(fret, 10) / 12); steps = [0, 7, 12] if kind != 'chord' else [[0, 7, 12, 16, 19], [0, 7, 12, 15, 19], [0, 7, 10, 16, 19], [0, 5, 12, 17, 21]][r.integers(0, 4)]
            for k, st in enumerate(steps):
                d = int(k * r.uniform(.001, .018) * SR)
                if d < n - 200: x[d:] += pluck(root * 2 ** (st / 12) * 2 ** (r.normal(0, 2) / 1200), (n - d) / SR, .12 if kind == 'mute' else r.uniform(1.5, 5), bright * (.4 if kind == 'mute' else 1), pos)[:n - d] * r.uniform(.6, 1)
        x = x / (np.abs(x).max() + 1e-9)
        if r.random() < .15: x = x * np.linspace(1, 0, n) ** r.uniform(.3, 2)                 # volume knob rolling off
        out += [x * level, np.zeros(int(r.choice([0, 0, 480, 9600])))]; total += len(out[-1]) + n
    return np.concatenate(out)[:int(seconds * SR)].astype(np.float32)

# ---------------------------------------------------------------------------------------------------- MLX engine
class MlxEngine:
    """The A2 forward pass, loss and Adam step written for MLX and compiled into one GPU graph per step."""
    name = 'MLX'
    def __init__(self, packed, cfg, x, y, xv, yv, nx, seed):
        import mlx.core as mx
        from mlx.utils import tree_map
        self.mx = mx; self.nx = nx; self.cfg = cfg; mx.random.seed(seed); self.packed = packed
        self.x, self.y, self.xv, self.yv = (mx.array(a) for a in (x, y, xv, yv))
        self.spec = [s['config'] for s in cfg['net']['config']['submodels']]
        self.params = [self.pull(packed.extract_submodel(i)._net) for i in range(len(self.spec))]
        self.device = str(mx.default_device())
        o = cfg['optimizer']; wd = o['weight_decay']; zeros = lambda t: tree_map(mx.zeros_like, t)
        self.opt = {'m': zeros(self.params), 'v': zeros(self.params), 't': mx.array(0.0), 'lr': mx.array(o['lr'])}
        self.windows = [(n, h, mx.array(self.window(n, w))) for n, h, w in ((1024, 120, 600), (2048, 240, 1200), (512, 50, 240))]
        self.mrw = cfg['loss']['mrstft_weight']
        def step(params, opt, xb, yb):             # Adam exactly as torch.optim.Adam does it
            loss, g = mx.value_and_grad(self.loss)(params, xb, yb); t = opt['t'] + 1; c1, c2 = 1 - 0.9 ** t, 1 - 0.999 ** t
            g = tree_map(lambda gi, p: gi + wd * p, g, params); m = tree_map(lambda a, gi: 0.9 * a + 0.1 * gi, opt['m'], g); v = tree_map(lambda a, gi: 0.999 * a + 0.001 * gi * gi, opt['v'], g)
            return tree_map(lambda p, a, b: p - opt['lr'] * (a / c1) / (mx.sqrt(b / c2) + 1e-8), params, m, v), {'m': m, 'v': v, 't': t, 'lr': opt['lr']}, loss
        self._raw = step; self.native = False; self._step = mx.compile(step)
        self._eval = mx.compile(lambda p, xb: mx.stack([self.net(q, s, xb) for q, s in zip(p, self.spec)]))
    def tune(self, ny, bs):
        """Times a few steps each way on throwaway copies and keeps the faster one."""
        mx = self.mx; took = {}; xb = self.x[mx.arange(bs)[:, None] * 100 + mx.arange(self.nx - 1 + ny)[None]]; yb = self.y[mx.arange(bs)[:, None] * 100 + self.nx - 1 + mx.arange(ny)[None]]; mx.eval(xb, yb)
        for self.native in (False, True):
            f = mx.compile(self._raw); p, o = self.params, self.opt
            for k in range(6):
                if k == 2: t = time.perf_counter()
                p, o, l = f(p, o, xb, yb); mx.eval(p, o, l)
            took[self.native] = (time.perf_counter() - t) / 4, f
        self.native = min(took, key=lambda n: took[n][0]); self._step = took[self.native][1]; return {('conv' if n else 'matmul'): round(1000 * v[0], 1) for n, v in took.items()}
    @staticmethod
    def window(n, w):
        a = np.zeros(n, np.float32); l = (n - w) // 2; a[l:l + w] = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(w) / w); return a
    def pull(self, net):          # torch (out, in, kernel) -> MLX (out, kernel, in)
        from nam.models.wavenet._packed_wavenet import _iter_wavenet_convs
        mx = self.mx; return [tuple([mx.array(c.weight.detach().numpy().transpose(0, 2, 1))] + ([] if c.bias is None else [mx.array(c.bias.detach().numpy())])) for c in _iter_wavenet_convs(net)]
    def conv(self, x, p, d=1):
        """Dilated convolution, either MLX's own or as one matrix product over shifted copies. Which is faster depends on the GPU: see tune()."""
        mx = self.mx; w = p[0]; o, k, i = w.shape
        if k == 1: y = x @ w[:, 0, :].T
        elif self.native: y = mx.conv1d(x, w, dilation=d)
        else:
            n = x.shape[1] - (k - 1) * d
            y = mx.concatenate([x[:, j * d:j * d + n, :] for j in range(k)], axis=-1) @ w.reshape(o, k * i).T
        return y + p[1] if len(p) > 1 else y
    def net(self, p, s, x):
        mx = self.mx; la = s['layers_configs'][0]; ks, ds = la['kernel_sizes'], la['dilations']; c = x[..., None]
        out = x.shape[1] - sum((k - 1) * d for k, d in zip(ks, ds)); h = self.conv(c, p[0]); head = 0; q = 1
        for k, d in zip(ks, ds):
            z = self.conv(h, p[q], d); n = z.shape[1]; a = z + self.conv(c[:, -n:, :], p[q + 1]); a = mx.where(a > 0, a, 0.01 * a)
            head = head + a[:, -out:, :]; h = h[:, -n:, :] + self.conv(a, p[q + 2]); q += 3
        return s['head_scale'] * self.conv(head, p[q])[..., 0]
    def mags(self, x, n, hop, win):
        mx = self.mx; m = n // 2; x = mx.concatenate([x[:, 1:m + 1][:, ::-1], x, x[:, -m - 1:-1][:, ::-1]], axis=1)      # reflect
        frames = 1 + (x.shape[1] - n) // hop; f = mx.as_strided(x, (x.shape[0], frames, n), (x.shape[1], hop, 1)); S = mx.fft.rfft(f * win, axis=-1)
        return mx.sqrt(mx.maximum(S.real ** 2 + S.imag ** 2, 1e-8))
    def loss(self, params, xb, yb):
        mx = self.mx; total = 0; T = [self.mags(yb, *w) for w in self.windows]
        for p, s in zip(params, self.spec):
            y = self.net(p, s, xb); total = total + mx.mean((y - yb) ** 2)
            if self.mrw:
                r = 0
                for t, w in zip(T, self.windows): m = self.mags(y, *w); r = r + mx.sqrt(mx.sum((t - m) ** 2)) / mx.sqrt(mx.sum(t ** 2)) + mx.mean(mx.abs(mx.log(m) - mx.log(t)))
                total = total + self.mrw * r / len(T)
        return total
    def step(self, starts, ny):
        mx = self.mx; i = mx.array(starts)[:, None]; self.params, self.opt, l = self._step(self.params, self.opt, self.x[i + mx.arange(self.nx - 1 + ny)[None]], self.y[i + self.nx - 1 + mx.arange(ny)[None]]); mx.async_eval(l, self.params, self.opt); return l
    def sync(self): self.mx.eval(self.params, self.opt)
    def set_lr(self, lr): self.opt['lr'] = self.mx.array(lr)
    def validate(self):
        mx = self.mx; err = np.zeros(len(self.spec)); ref = 0; L = 32768
        for a in range(0, self.xv.size - self.nx + 1, L):
            b = min(a + L, self.xv.size - self.nx + 1); t = self.yv[a + self.nx - 1:b + self.nx - 1]; y = self._eval(self.params, self.xv[None, a:b + self.nx - 1])[:, 0]
            err += np.array(mx.sum((y - t) ** 2, axis=1)); ref += float(mx.sum(t ** 2))
        return err / ref
    def snapshot(self, i): return [tuple(np.array(v) for v in p) for p in self.params[i]]
    def store(self, snaps):
        import torch
        from nam.models.wavenet._packed_wavenet import _iter_wavenet_convs
        for i, s in enumerate(snaps):
            m = self.packed.extract_submodel(i)
            with torch.no_grad():
                for c, p in zip(_iter_wavenet_convs(m._net), s):
                    c.weight.copy_(torch.from_numpy(p[0].transpose(0, 2, 1).copy()))
                    if c.bias is not None: c.bias.copy_(torch.from_numpy(p[1].copy()))
            self.packed.import_submodel(i, m)
        return self.packed

# ---------------------------------------------------------------------------------------------------- PyTorch engine
class TorchEngine:
    """The same steps with neural-amp-modeler's own network and loss code."""
    name = 'PyTorch'
    def __init__(self, module, cfg, x, y, xv, yv, nx, seed, device=None):
        import torch
        self.t = torch; self.nx = nx; self.m = module; d = device or ('cuda' if torch.cuda.is_available() else 'mps' if torch.backends.mps.is_available() else 'cpu'); self.device = d; module.to(d)
        self.x, self.y, self.xv, self.yv = (torch.from_numpy(a).to(d) for a in (x, y, xv, yv)); self.opt = torch.optim.Adam(module.parameters(), **cfg['optimizer'])
    def step(self, starts, ny):
        t = self.t; i = t.as_tensor(np.asarray(starts), device=self.device)[:, None]; xb = self.x[i + t.arange(self.nx - 1 + ny, device=self.device)]; yb = self.y[i + self.nx - 1 + t.arange(ny, device=self.device)]
        self.opt.zero_grad(set_to_none=True); l = self.m.training_step((xb, yb), 0); l.backward(); self.opt.step(); self.m.net.apply_mask(); return l.detach()
    def sync(self): float(self.x[0])
    def set_lr(self, lr):
        for g in self.opt.param_groups: g['lr'] = lr
    def validate(self):
        t = self.t; err = 0; ref = 0; L = 32768
        with t.no_grad():
            for a in range(0, len(self.xv) - self.nx + 1, L):
                b = min(a + L, len(self.xv) - self.nx + 1); T = self.yv[a + self.nx - 1:b + self.nx - 1]; y = self.m.net(self.xv[None, a:b + self.nx - 1], pad_start=False)[0]; err = err + ((y - T) ** 2).sum(1).cpu().numpy(); ref += float((T ** 2).sum())
        return err / ref
    def snapshot(self, i): return {k: v.detach().cpu().clone() for k, v in self.m.net.state_dict().items()}
    def store(self, snaps):
        net = self.m.net.cpu(); subs = []
        for i, s in enumerate(snaps): net.load_state_dict(s); subs.append(net.extract_submodel(i))
        for i, s in enumerate(subs): net.import_submodel(i, s)
        return net

# ---------------------------------------------------------------------------------------------------- report
BANDS = [(80, 250), (250, 800), (800, 2500), (2500, 6000), (6000, 12000)]
def db(p): return 10 * np.log10(np.maximum(p, 1e-12))

def compare(y, p, window=0.1):
    """How far a prediction p is from the real output y. Numbers for the whole clip, plus how the error moves over time."""
    y, p = y.astype(np.float64), p.astype(np.float64); e = p - y; P = np.mean(y ** 2); W = int(window * SR); n = len(y) // W
    ry, rp, re = (np.mean(v[:n * W].reshape(n, W) ** 2, 1) for v in (y, p, e)); on = ry > P * 1e-4          # leave out silence: nothing to compare with
    drift = db(rp[on]) - db(ry[on]); local = re / np.maximum(ry, 1e-20)
    # Timing: peak of the cross-correlation, to a fraction of a sample
    m = min(len(y), 1 << 19); F = np.fft.rfft(y[:m], 2 * m); G = np.fft.rfft(p[:m], 2 * m); c = np.fft.irfft(G * np.conj(F)); k = int(np.argmax(np.concatenate([c[-64:], c[:65]]))) - 64
    a, b, d = c[k - 1], c[k], c[k + 1]; lag = k + 0.5 * (a - d) / (a - 2 * b + d)
    f = np.fft.rfftfreq(len(y), 1 / SR); Y, Q, E = (np.abs(np.fft.rfft(v)) ** 2 for v in (y, p, e)); inb = [(f >= lo) & (f < hi) for lo, hi in BANDS]
    return dict(esr=float(np.mean(e ** 2) / P), error_db=float(db(np.mean(e ** 2) / P)), correlation=float(np.corrcoef(y, p)[0, 1]), peak_error=float(np.abs(e).max() / np.abs(y).max()),
                level_db=float(db(np.mean(p ** 2)) - db(P)), drift_db=float(np.percentile(np.abs(drift), 95)), drift_max_db=float(np.abs(drift).max()), lag=float(lag),
                worst_esr=float(local[on].max()), worst_at=float((np.flatnonzero(on)[np.argmax(local[on])] + .5) * window), typical_at=float((np.flatnonzero(on)[np.argsort(local[on])[on.sum() // 2]] + .5) * window),
                time=[round(float(v), 2) if o else None for v, o in zip(db(local), on)], bands=[round(float(db(Q[i].sum()) - db(Y[i].sum())), 3) for i in inb], band_error=[round(float(db(E[i].sum() / Y[i].sum())), 2) for i in inb])

def report(file, clips, a, info):
    """Plays the finished .nam file itself, through NAM's own loader, against the amp."""
    import torch
    from nam.models._from_nam import init_from_nam
    subs = json.loads(Path(file).read_text())['config']['submodels']; names = ['Lite', 'Full']; out = dict(name=a.name, file=str(file), window=0.1, bands=[f'{lo}-{hi} Hz' if hi < 1000 else f'{lo / 1000:g}-{hi / 1000:g} kHz' if lo >= 1000 else f'{lo} Hz-{hi / 1000:g} kHz' for lo, hi in BANDS], clips=[c[0] for c in clips], models=[], **info)
    pred = {}
    for nm, sub in list(zip(names, subs))[::-1]:
        net = init_from_nam(sub['model']); net.eval(); res = []
        for label, x, y in clips:
            with torch.no_grad(): p = net(torch.from_numpy(x), pad_start=True).numpy()
            pred[nm, label] = p; res.append(compare(y, p))
        out['models'].append(dict(name=nm, weights=len(sub['model']['weights']), clips=res))
    label, x, y = clips[0]; ref = out['models'][0]['clips'][0]; out['waves'] = []; W = int(.012 * SR)          # 12 ms
    for title, t in (('A typical moment', ref['typical_at']), ('The worst moment', ref['worst_at'])):
        c = int(t * SR); lo = max(0, c - SR // 20); e = (pred['Full', label] - y)[lo:lo + SR // 10] ** 2; s = np.convolve(e, np.ones(W), 'valid'); i = lo + (int(np.argmax(s)) if 'worst' in title else int(np.argsort(s)[len(s) // 2])) if len(s) > 0 else lo
        out['waves'].append(dict(title=title, at=round(i / SR, 2), amp=[round(float(v), 5) for v in y[i:i + W]], full=[round(float(v), 5) for v in pred['Full', label][i:i + W]], lite=[round(float(v), 5) for v in pred['Lite', label][i:i + W]]))
    return out

# ---------------------------------------------------------------------------------------------------- main
def model_and_config(seed):
    import torch
    from nam.train.core import _get_packed_model_config
    from nam.train.lightning_module import PackedLightningModule
    torch.manual_seed(seed); cfg = _get_packed_model_config(); m = PackedLightningModule.init_from_config(cfg); m.net.sample_rate = SR; return m, cfg

def fit(a, x, y, xv, yv):
    module, cfg = model_and_config(a.seed); nx = module.net.receptive_field
    scale = 10 ** (-18 / 20) / float(np.sqrt(np.mean(y.astype(np.float64) ** 2))); y, yv = (y * scale).astype(np.float32), (yv * scale).astype(np.float32)      # NAM trains at -18 dBFS RMS and undoes it on export
    use_mlx = a.backend == 'mlx' or (a.backend == 'auto' and sys.platform == 'darwin' and platform.machine() == 'arm64')
    if use_mlx:
        try: eng = MlxEngine(module.net, cfg, x, y, xv, yv, nx, a.seed)
        except ImportError:
            if a.backend == 'mlx': raise
            use_mlx = False
    if not use_mlx: eng = TorchEngine(module, cfg, x, y, xv, yv, nx, a.seed, a.device)
    ny, bs = a.ny, a.batch; items = (len(x) - nx + 1) // ny; steps = items // bs; rng = np.random.default_rng(a.seed); lr0 = cfg['optimizer']['lr']; total = a.epochs * steps
    speed = eng.tune(ny, bs) if use_mlx else None
    say(stage='train', engine=eng.name, device=str(eng.device), epochs=a.epochs, steps=steps, ms_per_step=speed)
    n = len(cfg['net']['config']['submodels']); best = [(math.inf, None)] * n; t0 = time.time(); done = 0
    for ep in range(a.epochs):
        order = rng.permutation(items)
        for s in range(steps):
            # Same decay as NAM's recipe, then a cosine landing that the shorter runs need
            u = done / total; eng.set_lr(lr0 * (0.02 + 0.98 * 0.5 * (1 + math.cos(math.pi * u))) if a.schedule == 'cosine' else lr0 * 0.994 ** ep)
            st = np.clip(order[s * bs:(s + 1) * bs] * ny + rng.integers(0, ny, bs), 0, len(x) - nx - ny); eng.step(st.astype(np.int32), ny); done += 1
            if a.max_seconds and time.time() - t0 > a.max_seconds: break
        eng.sync(); e = eng.validate()
        for i in range(n):
            if e[i] < best[i][0]: best[i] = (float(e[i]), eng.snapshot(i))
        el = time.time() - t0; say(stage='epoch', epoch=ep + 1, epochs=a.epochs, esr=[round(float(v), 6) for v in e], best=[round(b[0], 6) for b in best], seconds=round(el, 1), left=round(el / (ep + 1) * (a.epochs - ep - 1)), ms_per_step=round(1000 * el / done, 1))
        if not all(math.isfinite(v) for v in e): raise RuntimeError('Training diverged. Try again, or lower the input level.')
        if a.max_seconds and el > a.max_seconds: break
    if best[0][1] is None: raise RuntimeError('Training produced nothing usable.')
    info = dict(engine=eng.name, device=str(eng.device), rounds=ep + 1, seconds=round(time.time() - t0), ms_per_step=round(1000 * (time.time() - t0) / done, 1), convolution=None if not use_mlx else 'conv' if eng.native else 'matmul')
    return eng.store([b[1] for b in best]), scale, [b[0] for b in best], info

def export(net, scale, a, esr):
    from nam.data import Dataset
    from nam.models.metadata import GearType, UserMetadata
    net.eval(); net.sample_rate = SR; net.export_model_dict_post_hooks = [Dataset._ScaleOutputHook(1 / scale)]
    meta = UserMetadata(name=a.name, modeled_by=a.by or None, gear_type=GearType(dict(amp='amp', amp_cab='amp_cab', pedals='pedal', pedals_amp='pedal_amp', all='amp_pedal_cab')[a.capture]), gear_model=a.gear or a.name, input_level_dbu=round(a.input_dbu, 2),
                        output_level_dbu=round(a.output_dbu, 2) if a.capture == 'pedals' and a.output_dbu is not None else None)
    out = Path(a.out).expanduser(); out.mkdir(parents=True, exist_ok=True); base = ''.join(c if c.isalnum() or c in ' -_.()' else '-' for c in a.name).strip() or 'model'
    final = base; k = 2
    while (out / f'{final}.nam').exists(): final = f'{base} {k}'; k += 1
    net.export(out, basename=final, user_metadata=meta, other_metadata={'training': {'validation_esr': esr[-1], 'source': 'Solder circuit simulation'}}); return out / f'{final}.nam'

def main():
    p = argparse.ArgumentParser(); add = p.add_argument
    add('--solder', help='Solder executable, used to play the training signal through the amp'); add('--state', help='amp settings saved by the app'); add('--amp', help='instead of --state: a factory amp name or a .solder file'); add('--set', nargs='*', default=[], metavar='Knob=0-10', help='knob positions, with --amp; pedal="Tube Screamer" adds a pedal, and knobs after it are the pedal\'s'); add('--input', help='training signal to use instead of the built-in one (48 kHz mono WAV)'); add('--output', help='recording of --input through an amp, instead of --solder')
    add('--name', default='Solder amp'); add('--gear', default=''); add('--by', default=''); add('--out', default='.'); add('--capture', default='amp', choices=['amp', 'amp_cab', 'pedals', 'pedals_amp', 'all'], help='which part of the signal chain to model'); add('--output-dbu', type=float); add('--input-dbu', type=float, default=5.23)
    add('--epochs', type=int, default=100); add('--seconds', type=float, default=180); add('--ny', type=int, default=8192); add('--batch', type=int, default=16); add('--schedule', default='cosine'); add('--backend', default='auto', choices=['auto', 'mlx', 'torch']); add('--device'); add('--seed', type=int, default=0); add('--work', default=''); add('--test', default='', help='recording to compare the finished model with the amp on; never trained on'); add('--max-seconds', type=float, default=0)
    a = p.parse_args(); work = Path(a.work or os.path.join(a.out, '.solder-nam')).expanduser(); work.mkdir(parents=True, exist_ok=True)
    from scipy.io import wavfile
    def read(f):
        sr, d = wavfile.read(f); d = d.astype(np.float32) / (1 if d.dtype.kind == 'f' else float(np.iinfo(d.dtype).max)); d = d if d.ndim == 1 else d.mean(1)
        if sr != SR: raise RuntimeError(f'{f} is {sr} Hz. NAM needs 48000 Hz.')
        return d
    val = 9; riff = None
    if a.output: x, y = read(a.input), read(a.output)
    else:
        say(stage='signal'); src = work / 'input.wav'; dst = work / 'output.wav'
        if a.input: x = read(a.input); val = max(4, min(9, len(x) / SR * .06))
        else: x = np.concatenate([training_signal(a.seconds, 1), np.zeros(SR // 4, np.float32), training_signal(30, 77)[-val * SR:]])
        if a.test:
            import soundfile
            t, sr = soundfile.read(a.test, dtype='float32'); t = t if t.ndim == 1 else t.mean(1)
            if sr == SR: riff = (len(x) + SR // 2, len(t)); x = np.concatenate([x, np.zeros(SR // 2, np.float32), t])
        wavfile.write(src, SR, x); say(stage='render')
        r = subprocess.run([a.solder, '--render', str(src), str(dst), *([f'state={a.state}'] if a.state else [a.amp or '', *a.set]), f'capture={a.capture}', 'tail=0', 'exact=1'], capture_output=True, text=True)
        if r.returncode or not dst.exists(): raise RuntimeError('Could not play the training signal through the circuit. ' + (r.stdout + r.stderr)[-300:])
        y = read(dst)
    n = min(len(x), len(y)); x, y = x[:n], y[:n]; clips = []
    if riff: s, k = riff; clips.append(('Guitar riff', x[s:s + k], y[s:s + k])); n = s - SR // 2; x, y = x[:n], y[:n]
    if not np.isfinite(y).all() or np.sqrt(np.mean(y ** 2)) < 1e-6: raise RuntimeError('The circuit is silent with these settings, so there is nothing to learn. Turn the volume up.')
    cut = n - int(val * SR); say(stage='load'); net, scale, esr, info = fit(a, x[:cut], y[:cut], x[cut:], y[cut:])
    say(stage='export'); f = export(net, scale, a, esr); say(stage='compare'); clips.append(('Synthesised playing', x[cut:], y[cut:]))
    rep = report(f, clips, a, info); (work / 'report.json').write_text(json.dumps(rep, allow_nan=False)); m = rep['models']
    say(stage='done', file=str(f), report=str(work / 'report.json'), esr_full=m[0]['clips'][0]['esr'], esr_lite=m[1]['clips'][0]['esr'])

if __name__ == '__main__':
    try: main()
    except KeyboardInterrupt: sys.exit(130)
    except Exception as e:
        import traceback; traceback.print_exc(); say(stage='error', message=str(e) or type(e).__name__); sys.exit(1)
