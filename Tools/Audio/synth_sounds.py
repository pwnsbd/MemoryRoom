#!/usr/bin/env python
"""MemoryRoom TONIGHT sound set, synthesised (no third-party audio).

Run:  python Tools\\Audio\\synth_sounds.py
Writes 48 kHz 16-bit WAVs to SourceAudio\\Overnight\\, verifies them by reading
them back, prints a table and writes SourceAudio\\Overnight\\README.md.
Design source: docs/design/overnight/sound.md. Fixed seed => reproducible.
"""
import math
import sys
import zlib
from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
SEED = 20261216
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "SourceAudio" / "Overnight"


# ----------------------------------------------------------------- basics
def rng_for(name):
    return np.random.default_rng([SEED, zlib.crc32(name.encode())])


def dbg(x):
    return 10.0 ** (x / 20.0)


def ms(x):
    return int(round(x * SR / 1000.0))


def tt(n):
    return np.arange(n) / SR


def unit(x):
    p = np.max(np.abs(x))
    return x / p if p > 0 else x


def hann(n):
    return np.hanning(n) if n > 2 else np.ones(n)


def tailwin(n, tail_ms):
    w = np.ones(n)
    k = min(ms(tail_ms), n)
    w[n - k:] = 0.5 + 0.5 * np.cos(np.pi * np.arange(k) / max(k, 1))
    return w


def _shape(rng, n, power, hp_hz=10.0):
    X = np.fft.rfft(rng.standard_normal(n))
    f = np.arange(len(X), dtype=float)
    f[0] = 1.0
    X = X / f ** power
    X[: int(hp_hz * n / SR) + 1] = 0
    x = np.fft.irfft(X, n)
    return x / np.std(x)


def pink(rng, n):
    return _shape(rng, n, 0.5)


def brown(rng, n):
    return _shape(rng, n, 1.0, 20.0)


def _sos(kind, fc, order):
    if kind == "bp":
        return signal.butter(order, [fc[0], min(fc[1], SR * 0.45)], "band", fs=SR, output="sos")
    return signal.butter(order, min(fc, SR * 0.45), kind, fs=SR, output="sos")


def _apply(x, sos, circ):
    if not circ:
        return signal.sosfilt(sos, x)
    n = len(x)
    f = np.fft.rfftfreq(n, 1.0 / SR)
    _, h = signal.sosfreqz(sos, worN=f, fs=SR)
    return np.fft.irfft(np.fft.rfft(x) * np.abs(h), n)


def bp(x, lo, hi, order=2, circ=False):
    return _apply(x, _sos("bp", (lo, hi), order), circ)


def lp(x, fc, order=2, circ=False):
    return _apply(x, _sos("low", fc, order), circ)


def hp(x, fc, order=2, circ=False):
    return _apply(x, _sos("high", fc, order), circ)


def path_pts(n, pts):
    """Log-frequency path through (time_ms, Hz) points, length n."""
    t = np.arange(n) / SR * 1000.0
    return np.exp(np.interp(t, [p[0] for p in pts], np.log([p[1] for p in pts])))


def swept_bp(x, path_hz, q=1.2, nb=14):
    """Band-pass whose centre follows path_hz (bank of fixed bands, interpolated)."""
    path = np.asarray(path_hz, float)
    fmin, fmax = path.min(), path.max()
    if fmax / fmin < 1.05:
        h = 1.0 / (2 * q)
        c = fmin
        return bp(x, c * (math.sqrt(1 + h * h) - h), c * (math.sqrt(1 + h * h) + h))
    cs = np.geomspace(fmin, fmax, nb)
    step = math.log(cs[1] / cs[0])
    lpth = np.log(np.clip(path, fmin, fmax))
    out = np.zeros(len(x))
    h = 1.0 / (2 * q)
    for c in cs:
        w = np.clip(1 - np.abs(lpth - math.log(c)) / step, 0, None)
        if w.max() <= 0:
            continue
        lo = c * (math.sqrt(1 + h * h) - h)
        hi = c * (math.sqrt(1 + h * h) + h)
        out += w * bp(x, lo, hi)
    return out


def env_ad(n, A_ms, tau_ms):
    t = tt(n)
    a = A_ms / 1000.0
    rise = 0.5 - 0.5 * np.cos(np.pi * np.minimum(t / max(a, 1e-6), 1.0))
    return np.where(t < a, rise, np.exp(-(t - a) / (tau_ms / 1000.0)))


def modal_ir(freqs, amps, decays_ms, dur_ms):
    n = ms(dur_ms)
    t = tt(n)
    y = np.zeros(n)
    for f, a, d in zip(freqs, amps, decays_ms):
        y += a * np.sin(2 * np.pi * f * t) * np.exp(-t / (d / 1000.0))
    return y


def burst(rng, len_ms, kind=None, f=None):
    n = max(ms(len_ms), 8)
    b = rng.standard_normal(n) * hann(n)
    if kind == "lp":
        b = lp(b, f)
    elif kind == "hp":
        b = hp(b, f)
    elif kind == "bp":
        b = bp(b, f[0], f[1])
    return b


def excite(ir, ex):
    return signal.fftconvolve(ir, ex)[: len(ir)]


def mix(n, layers):
    out = np.zeros(n)
    for x, d_ms, g in layers:
        x = unit(np.asarray(x, float)) * dbg(g)
        d = ms(d_ms)
        if d >= n:
            continue
        m = min(len(x), n - d)
        out[d:d + m] += x[:m]
    return out


def reverb(x, rng, rt60_ms, wet_db, lp_hz=4000, n_out=None, predelay_ms=3):
    n_out = n_out or len(x)
    L = ms(rt60_ms)
    t = np.arange(L) / SR
    ir = rng.standard_normal(L) * np.exp(-6.9078 * t / (rt60_ms / 1000.0))
    ir = lp(ir, lp_hz)
    pd = ms(predelay_ms)
    ir = np.concatenate([np.zeros(pd), ir])
    ir /= math.sqrt(np.sum(ir ** 2))
    xp = np.zeros(n_out)
    m = min(len(x), n_out)
    xp[:m] = x[:m]
    wet = signal.fftconvolve(xp, ir)[:n_out]
    return xp + wet * dbg(wet_db)


def finalize(x, peak_db, fin_ms=3, fout_ms=10, loop=False):
    x = np.asarray(x, float)
    x = x - x.mean(axis=0)
    if not loop:
        n = x.shape[0]
        w = np.ones(n)
        a = min(ms(fin_ms), n // 2)
        b = min(ms(fout_ms), n // 2)
        w[:a] = 0.5 - 0.5 * np.cos(np.pi * np.arange(a) / a)
        w[n - b:] = np.minimum(w[n - b:], 0.5 + 0.5 * np.cos(np.pi * (np.arange(b) + 1) / b))
        x = x * (w[:, None] if x.ndim == 2 else w)
    return x * (dbg(peak_db) / np.max(np.abs(x)))


# ------------------------------------------------------------- photo sounds
def snd_hover(v):
    rng = rng_for(f"hover{v}")
    n = ms(90)
    k = [1.0, 1.08, 0.93][v]
    a = bp(pink(rng, n), 2400 * k, 5500 * k) * env_ad(n, 6, 22) * tailwin(n, 40)
    b = np.sin(2 * np.pi * 880 * k * tt(n)) * env_ad(n, 4, 30)
    return mix(n, [(a, 0, 0), (b, 0, -34)])


def snd_pickup(v):
    rng = rng_for(f"pickup{v}")
    n = ms(320)
    sc = [1.0, 1.07, 0.94][v]
    fl = [24, 22, 27][v]
    A = swept_bp(pink(rng, n), path_pts(n, [(0, 1800 * sc), (200, 4200 * sc), (320, 4200 * sc)]), 1.5) * env_ad(n, 40, 120)
    B = bp(pink(rng, n), 700, 2000) * (1 + 0.5 * np.sin(2 * np.pi * fl * tt(n))) * env_ad(n, 6, 90)
    C = lp(brown(rng, n), 300) * env_ad(n, 3, 35)
    return mix(n, [(A, 0, 0), (B, 30, -6), (C, 0, -18)])


def settle_raw(rng, pitch=1.0, n_ms=260):
    n = ms(n_ms)
    ir = modal_ir([168 * pitch, 331 * pitch, 612 * pitch], [1, 0.5, 0.25], [55, 40, 28], n_ms)
    A = excite(ir, burst(rng, 2, "lp", 1500))
    B = bp(pink(rng, n), 2000, 5000) * env_ad(n, 2, 30)
    C = bp(pink(rng, n), 1000, 3000) * env_ad(n, 30, 90)
    return mix(n, [(A, 0, 0), (B, 0, -12), (C, 40, -20)])


def snd_settle(v):
    rng = rng_for(f"settle{v}")
    return settle_raw(rng, [1.0, 1.05, 0.96][v], 260)


def flip_raw(rng, total_ms, hann_ms, lo, hi, c0, c1, depth, edge_frac, thump_db, q=0.9, edge_db=-14):
    n = ms(total_ms)
    nh = ms(hann_ms)
    x = swept_bp(pink(rng, nh), path_pts(nh, [(0, c0), (hann_ms * 0.6, c1), (hann_ms, c0 * 1.15)]), q)
    x = bp(x, lo, hi)
    r = lp(rng.standard_normal(nh), 18)
    r /= np.std(r)
    x = x * hann(nh) * np.clip(1 + depth * r, 0.05, None)
    main = np.zeros(n)
    main[:nh] = x
    layers = [(main, 0, 0)]
    if edge_db is not None:
        layers.append((burst(rng, 3, "hp", 3000), hann_ms * edge_frac, edge_db))
    if thump_db is not None:
        th = lp(brown(rng, ms(80)), 250) * env_ad(ms(80), 3, 40)
        layers.append((th, hann_ms + 10, thump_db))
    return mix(n, layers)


def flip_slow(rng):
    return flip_raw(rng, 520, 420, 900, 4500, 1400, 3200, 0.6, 0.70, -20)


def flip_quick(rng):
    return flip_raw(rng, 320, 270, 1600, 6000, 2200, 4000, 0.4, 0.55, None)


def snd_flip_slow(v):
    rng = rng_for(f"flipslow{v}")
    return flip_slow(rng)


def snd_flip_quick(v):
    return flip_quick(rng_for(f"flipquick{v}"))


def snd_flip_double(v):
    rng = rng_for(f"flipdouble{v}")
    n = ms(640)
    a = flip_raw(rng, 640, 560, 500, 3500, 800, 2000, 0.6, 0.70, None, q=0.8)
    b = flip_raw(rng, 640, 560, 500, 3500, 900, 2200, 0.6, 0.70, None, q=0.8)
    air = lp(brown(rng, ms(500)), 600) * hann(ms(500))
    th = lp(brown(rng, ms(100)), 250) * env_ad(ms(100), 3, 45)
    return mix(n, [(a, 0, 0), (b, 40, 0), (air, 0, -16), (th, 540, -16)])


def snd_return(v, kind):
    rng = rng_for(f"return{kind}{v}")
    n = ms(380)
    S = settle_raw(rng, 0.9 * [1.0, 1.04][v], 260)
    swish = swept_bp(pink(rng, n), path_pts(n, [(0, 4000), (220, 1500), (380, 1500)]), 1.0) * env_ad(n, 60, 100)
    layers = [(S, 110, 0), (swish, 0, -8)]
    if kind == "vine":
        for _ in range(3):
            layers.append((burst(rng, 25, "bp", (3000, 7000)), rng.uniform(60, 220), -22))
    else:
        layers.append((flip_quick(rng), 0, -18))
    return mix(n, layers)


def snd_throw(v):
    rng = rng_for(f"throw{v}")
    n = ms(620)
    k = [1.0, 1.1][v]
    kk = [1.0, 1.05][v]
    A = swept_bp(pink(rng, n), path_pts(n, [(0, 600), (300, 3200 * k), (620, 3200 * k)]), 1.2) * env_ad(n, 260, 160)
    f = path_pts(n, [(0, 440 * kk), (300, 660 * kk), (620, 660 * kk)])
    ph = 2 * np.pi * np.cumsum(f) / SR
    nb = ms(420)
    B = (np.sin(ph) + 0.1 * np.sin(3 * ph))[:nb] * hann(nb)
    C = bp(pink(rng, n), 4000, 9000) * env_ad(n, 80, 150)
    return mix(n, [(A, 0, 0), (B, 0, -26), (C, 300, -16)])


def snd_pullback(v):
    rng = rng_for(f"pullback{v}")
    n = ms(420)
    k = [1.0, 1.08][v]
    A = swept_bp(pink(rng, n), path_pts(n, [(0, 2800 * k), (300, 500), (420, 500)]), 1.2) * env_ad(n, 30, 100)
    f = path_pts(n, [(0, 660), (300, 440), (420, 440)])
    B = np.sin(2 * np.pi * np.cumsum(f) / SR) * hann(n)
    S = settle_raw(rng, 1.0, 120)
    return mix(n, [(A, 0, 0), (B, 0, -28), (S, 300, -10)])


# ----------------------------------------------------------------- album
def snd_open(v):
    rng = rng_for("albumopen")
    n = ms(700)
    A = lp(brown(rng, ms(380)), 400) * hann(ms(380))
    B = flip_slow(rng)
    ir = modal_ir([150, 290], [1, 0.8], [80, 60], 300)
    W = excite(ir, burst(rng, 2, "lp", 1500))
    L = bp(pink(rng, n), 200, 900) * (0.5 + 0.5 * np.sin(2 * np.pi * 11 * tt(n))) * hann(n)
    return mix(n, [(A, 0, -14), (B, 120, -8), (W, 0, -20), (W, 420, -20), (L, 0, -26)])


def snd_close(v):
    rng = rng_for("albumclose")
    n = ms(540)
    page = flip_raw(rng, 250, 250, 1600, 6000, 2200, 4000, 0.4, 0.55, None)
    ir = modal_ir([142, 275], [1, 0.8], [70, 50], 250)
    pat = excite(ir, burst(rng, 3, "lp", 900))
    body = lp(brown(rng, ms(250)), 300) * env_ad(ms(250), 3, 60)
    hush = lp(pink(rng, ms(290)), 1000) * hann(ms(290))
    return mix(n, [(page, 0, -10), (pat, 250, 0), (body, 250, -3), (hush, 250, -30)])


# -------------------------------------------------------------------- UI
def snd_pinch(v, up):
    rng = rng_for(f"pinch{'up' if up else 'down'}{v}")
    n = ms(70)
    sc = [1.0, 1.04][v] * (0.92 if up else 1.0)
    ir = modal_ir([2150 * sc, 3420 * sc, 5100 * sc], [1, 0.5, 0.25], [18, 12, 8], 70)
    A = excite(ir, burst(rng, 1, "hp", 1000))
    B = np.sin(2 * np.pi * 1200 * sc * tt(n)) * env_ad(n, 1, 14)
    return mix(n, [(A, 0, 0), (B, 0, -22)])


def snd_menu(i):
    rng = rng_for(f"menu{i}")
    n = ms(140)
    r = 2.0 ** ((2 * i - 3) / 12.0)
    ir = modal_ir([1480 * r, 2210 * r, 3310 * r], [1, 0.4, 0.2], [70, 40, 25], 140)
    A = lp(excite(ir, burst(rng, 2, "bp", (1000, 5000))), 6000)
    B = np.sin(2 * np.pi * 740 * r * tt(n)) * env_ad(n, 2, 80)
    return mix(n, [(A, 0, 0), (B, 0, -30)])


def snd_chime(v):
    rng = rng_for("chime")
    n = ms(1600)
    ratios = [1.0, 2.76, 5.40, 8.93]
    ir = modal_ir([880 * r for r in ratios], [1, 0.35, 0.15, 0.06], [900, 500, 280, 150], 1600)
    ir = ir * env_ad(n, 6, 1e9)
    L = reverb(ir, rng, 1800, -14, 4000, n)
    R = reverb(ir, rng, 1800, -14, 4000, n)
    return np.stack([L, R], axis=1)


def snd_error(v):
    rng = rng_for(f"error{v}")
    n = ms(300)
    f0 = 196 * [1.0, 0.95][v]
    ir = modal_ir([f0, 2 * f0], [1, 0.3], [90, 40], 200)
    K = excite(ir, burst(rng, 3, "lp", 900))
    return lp(mix(n, [(K, 0, 0), (K, [120, 130][v], -4)]), 1200)


# ------------------------------------------------------------ transitions
def snd_whoosh(v):
    rng = rng_for(f"whoosh{v}")
    n = ms(1800)
    dry = ms(1500)
    top = [2200, 2000][v]
    base = pink(rng, dry)
    delayed = np.concatenate([np.zeros(ms(7)), base])[:dry]
    sub = lp(brown(rng, dry), 120) * hann(dry)
    chans = []
    for src, sc in ((base, 1.0), (delayed, 1.04)):
        sw = swept_bp(src, path_pts(dry, [(0, 250 * sc), (700, top * sc), (1500, 400 * sc)]), 0.8) * hann(dry)
        chans.append(unit(sw) + unit(sub) * dbg(-20))
    L = reverb(chans[0], rng, 1600, -10, 4000, n)
    R = reverb(chans[1], rng, 1600, -10, 4000, n)
    return np.stack([L, R], axis=1)


def snd_shimmer(v):
    rng = rng_for(f"shimmer{v}")
    n = ms(1400)
    pent = [880, 990, 1175, 1320, 1760]
    subset = [[0, 1, 2, 3, 4], [1, 3, 4, 2, 0]][v]
    times = []
    while len(times) < 9:
        t = rng.uniform(0, 900)
        if all(abs(t - u) >= 60 for u in times):
            times.append(t)
    times.sort()
    layers = []
    tg = tt(ms(900))
    for i, t0 in enumerate(times):
        f = pent[subset[int(rng.integers(0, len(subset)))]] * (1 + rng.uniform(-0.004, 0.004))
        g = (np.sin(2 * np.pi * f * tg) + dbg(-10) * np.sin(2 * np.pi * 2.01 * f * tg)) * np.exp(-tg / 0.16)
        g *= env_ad(len(tg), 4, 1e9)
        layers.append((g, t0, -10.0 * i / 8.0))
    air = bp(pink(rng, ms(1200)), 5000, 10000) * hann(ms(1200))
    layers.append((air, 0, -12))
    dry = mix(n, layers)
    return reverb(dry, rng, 1000, -9, 4000, n)


# -------------------------------------------------------------- props/fire
def snd_clink(v):
    rng = rng_for(f"clink{v}")
    n = ms(900)
    r = [1.0, 1.03][v]
    ir = modal_ir([2380 * r, 3790 * r, 5610 * r], [1, 0.45, 0.2], [380, 220, 120], 900)
    A = excite(ir, burst(rng, 1, "hp", 1000))
    layers = [(A, 0, 0)]
    if v == 1:
        layers += [(burst(rng, 2, "hp", 3000), 180, -14), (burst(rng, 2, "hp", 3000), 240, -14)]
        layers.append((bp(pink(rng, ms(160)), 300, 1200) * hann(ms(160)), 120, -26))
    return mix(n, layers)


def crackle_wave(rng, amp):
    k = ms(100)
    tk = np.arange(k) / SR
    f = math.exp(rng.uniform(math.log(1400), math.log(4500)))
    tau = rng.uniform(6, 25) / 1000.0
    ping = np.sin(2 * np.pi * f * tk) * np.exp(-tk / tau)
    tick = unit(hp(rng.standard_normal(k), 2000)) * np.exp(-tk / 0.0008)
    return amp * (0.6 * tick + 0.8 * ping)


def snd_pop(v):
    rng = rng_for(f"pop{v}")
    L = [120, 150, 180, 210, 250][v]
    n = ms(L)
    out = unit(bp(rng.standard_normal(n), 800, 2800) * env_ad(n, 1, 18))
    for _ in range(int(rng.integers(2, 5))):
        t0 = ms(rng.uniform(25, L - 45))
        w = crackle_wave(rng, rng.uniform(0.15, 0.45))
        m = min(len(w), n - t0)
        out[t0:t0 + m] += w[:m]
    return out


def _gust(n, T, cycles, amps, rng):
    t = tt(n)
    g = sum(a * np.sin(2 * np.pi * c * t / T + rng.uniform(0, 2 * np.pi)) for c, a in zip(cycles, amps))
    return 0.5 + 0.5 * g / np.max(np.abs(g))


def amb_fire():
    rng = rng_for("firelooop")
    T = 30
    n = T * SR
    t = tt(n)
    hiss = bp(pink(rng, n), 600, 6000, circ=True)
    hiss /= np.std(hiss)
    fl = lp(rng.standard_normal(n), 4, circ=True)
    fl /= np.std(fl)
    hiss = hiss * np.clip(1 + 0.35 * fl, 0.05, None) * dbg(-48)
    rum = lp(brown(rng, n), 90, circ=True)
    rum = rum / np.std(rum) * (1 + 0.3 * np.sin(2 * np.pi * 0.6 * t + 0.7)) * dbg(-52)
    out = hiss + rum
    gap = ms(80)
    times = []
    while len(times) < 90:
        c = int(rng.integers(0, n))
        if all(min(abs(c - u), n - abs(c - u)) >= gap for u in times):
            times.append(c)
    for c in times:
        w = crackle_wave(rng, dbg(rng.uniform(-42, -30)))
        if rng.random() < 0.2:
            sn = ms(40)
            snap = unit(bp(rng.standard_normal(sn), 1000, 3000) * env_ad(sn, 1, 12)) * dbg(-26)
            w = w.copy()
            w[:sn] += snap
        idx = (c + np.arange(len(w))) % n
        out[idx] += w
    return out


def amb_room():
    T = 24
    n = T * SR
    ch = []
    for c in range(2):
        rng = rng_for(f"roomtone{c}")
        a = lp(brown(rng, n), 180, circ=True)
        b = lp(pink(rng, n), 1000, circ=True)
        ch.append(a / np.std(a) * dbg(-50) + b / np.std(b) * dbg(-56))
    return np.stack(ch, axis=1)


def amb_wind():
    rng = rng_for("windglass")
    T = 36
    n = T * SR
    t = tt(n)
    g = _gust(n, T, [3, 5, 7], [1.0, 0.8, 0.6], rng)
    p = pink(rng, n)
    lo = bp(p, 700, 1400, circ=True)
    hi = bp(p, 1400, 2400, circ=True)
    w = (lo * (1 - g) + hi * g) * (0.6 + 0.4 * g)
    w = w / np.std(w) * dbg(-40)
    k = 4
    f0 = 1180.0
    ph = 2 * np.pi * (f0 * t - 30.0 * T / (2 * np.pi * k) * np.cos(2 * np.pi * k * t / T))
    wh = np.sin(ph) * g ** 2 * dbg(-54)
    return w + wh


def amb_meadow_night():
    T = 48
    n = T * SR
    rng = rng_for("meadownight")
    g = _gust(n, T, [4, 7, 9], [1.0, 0.8, 0.6], rng)
    out = np.zeros((n, 2))
    for c in range(2):
        r = rng_for(f"meadownightwind{c}")
        p = pink(r, n)
        lo = bp(p, 150, 900, circ=True)
        hi = bp(p, 900, 4000, circ=True)
        w = (lo * (1 - g) + hi * g) * (0.6 + 0.4 * g)
        out[:, c] += w / np.std(w) * dbg(-45)
    pl = ms(28)
    tp = np.arange(pl) / SR
    for f, pan in ((3800, 0.3), (3650, 0.7), (3500, 0.5)):
        gl, gr = math.cos(pan * math.pi / 2), math.sin(pan * math.pi / 2)
        t = rng.uniform(0, 0.7)
        while t < T:
            amp = dbg(-40 + rng.uniform(-3, 3))
            ff = f * (1 + rng.uniform(-0.01, 0.01))
            for pidx in range(3):
                w = np.sin(2 * np.pi * ff * tp) * hann(pl) * (0.6 + 0.4 * np.sin(2 * np.pi * 28 * tp + np.pi / 2)) * amp
                s0 = int((t + pidx * 0.055) * SR)
                idx = (s0 + np.arange(pl)) % n
                out[idx, 0] += w * gl
                out[idx, 1] += w * gr
            t += rng.uniform(0.35, 0.7)
    return out


# ------------------------------------------------ round 2 (new, own seeds)
def snd_settle_b(v):
    """Table-talk retime: settle 220 ms."""
    return settle_raw(rng_for(f"settleB{v}"), [1.0, 1.05][v], 220)


def snd_pullback_b(v):
    """Table-talk retime: pull-back 600 ms, sweeps stretched, tuck at 480 ms."""
    rng = rng_for(f"pullbackB{v}")
    n = ms(600)
    k = [1.0, 1.08][v]
    A = swept_bp(pink(rng, n), path_pts(n, [(0, 2800 * k), (480, 500), (600, 500)]), 1.2) * env_ad(n, 30, 150)
    f = path_pts(n, [(0, 660), (480, 440), (600, 440)])
    B = np.sin(2 * np.pi * np.cumsum(f) / SR) * hann(n)
    S = settle_raw(rng, 1.0, 120)
    return mix(n, [(A, 0, 0), (B, 0, -28), (S, 480, -10)])


def snd_flip_slow_b(v):
    """Table-talk: slow flip trimmed to 450 ms."""
    return flip_raw(rng_for(f"flipslowB{v}"), 450, 370, 900, 4500, 1400, 3200, 0.6, 0.70, -20)


def snd_flip_quick_b(v):
    """Table-talk: quick flick 280 ms."""
    return flip_raw(rng_for(f"flipquickB{v}"), 280, 240, 1600, 6000, 2200, 4000, 0.4, 0.55, None)


def snd_peg_unclip(v):
    rng = rng_for(f"pegunclip{v}")
    n = ms(70)
    r = [1.0, 0.95][v]
    ir = modal_ir([1900 * r, 3100 * r], [1, 0.4], [6, 4], 70)
    A = excite(ir, burst(rng, 1))
    B = np.sin(2 * np.pi * 4200 * r * tt(n)) * np.exp(-tt(n) / 0.025)
    return mix(n, [(A, 0, 0), (B, 0, -30)])


def snd_peg_close(v):
    rng = rng_for(f"pegclose{v}")
    n = ms(90)
    r = [1.0, 0.97][v]
    c1 = excite(modal_ir([1500 * r, 2400 * r], [1, 0.6], [8, 5], 40), burst(rng, 1, "lp", 6000))
    c2 = excite(modal_ir([1500 * r * 1.04, 2400 * r * 1.04], [1, 0.6], [8, 5], 40), burst(rng, 1, "lp", 6000))
    return mix(n, [(c1, 16, 0), (c2, 61, -3)])


def snd_print_flip(v):
    rng = rng_for(f"printflip{v}")
    k = [1.0, 1.05, 0.95][v]
    return flip_raw(rng, 450, 400, 1600 * k, 5000 * k, 2200 * k, 3800 * k, 0.4, 0.50, None)


def snd_riffle(v):
    rng = rng_for(f"riffle{v}")
    k = [1.0, 1.04, 0.96][v]
    return flip_raw(rng, 170, 150, 2000 * k, 6500 * k, 2800 * k, 4500 * k, 0.4, 0.55, None, edge_db=None)


def snd_knob():
    rng = rng_for("knobtick")
    ir = modal_ir([1100, 2300], [1, 0.6], [10, 6], 30)
    return excite(ir, burst(rng, 1, "lp", 6000))


def snd_rope():
    rng = rng_for("ropecreak")
    n = ms(180)
    env = np.zeros(n)
    pk = ms(1000.0 / 38.0)
    pw = ms(9)
    t = 0.0
    while t < n - pw:
        w = hann(pw) * (0.7 + 0.3 * rng.random())
        s = int(t)
        env[s:s + pw] += w
        t += pk * (1 + rng.uniform(-0.2, 0.2))
    return bp(pink(rng, n), 300, 900) * env * hann(n)


def snd_gust(v):
    rng = rng_for(f"printgust{v}")
    n = ms(3200)
    am = lp(rng.standard_normal(n), 5)
    am /= np.std(am)
    return bp(pink(rng, n), 1000, 5000) * np.clip(1 + 0.5 * am, 0.05, None) * hann(n)


def snd_tod():
    rng = rng_for("timeofday")
    n = ms(500)
    out = []
    for f, d in ((440, 0), (660, 120)):
        ir = modal_ir([f, 2.76 * f], [1, 0.25], [300, 150], 400)
        out.append((excite(ir, burst(rng, 3, "lp", 5000)), d, 0))
    return mix(n, out)


# --------------------------------------------------------------- registry
SPECS = []


def add(name, fn, peak, exp_ms, lufs_t, space, ch, event, haptic, fout=10, loop=False):
    SPECS.append(dict(name=name, fn=fn, peak=peak, exp_ms=exp_ms, lufs_t=lufs_t, space=space,
                      ch=ch, event=event, haptic=haptic, fout=fout, loop=loop))


H_TONIGHT = " (tonight)"
for v in range(3):
    add(f"SFX_Photo_Hover_{v+1:02d}", lambda v=v: snd_hover(v), -20, 90, -30, "3D", "mono",
        "#1 Photo hover", "0.10, 320 Hz, 18 ms (fallback 0.15 if not felt)" + H_TONIGHT, fout=6)
    add(f"SFX_Photo_Pickup_{v+1:02d}", lambda v=v: snd_pickup(v), -14, 320, -30, "3D", "mono",
        "#2 Photo pick up", "0.30 ramp 0.10 to 0.35 over 120 ms, 180 to 280 Hz sweep, 140 ms" + H_TONIGHT)
    add(f"SFX_Photo_Settle_{v+1:02d}", lambda v=v: snd_settle(v), -14, 260, -30, "3D", "mono",
        "#3 Photo settle / place", "0.45, 180 Hz, 35 ms (single soft thud)" + H_TONIGHT)
for v in range(2):
    add(f"SFX_Photo_ReturnVine_{v+1:02d}", lambda v=v: snd_return(v, "vine"), -14, 380, -30, "3D", "mono",
        "#4 Photo return to vine", "0.30, 200 Hz, 60 ms, ramp-down 0.30 to 0.10 (table-ready)")
    add(f"SFX_Photo_ReturnAlbum_{v+1:02d}", lambda v=v: snd_return(v, "album"), -14, 380, -30, "3D", "mono",
        "#4 Photo return to album", "0.30, 200 Hz, 60 ms, ramp-down 0.30 to 0.10 (table-ready)")
    add(f"SFX_Photo_ThrowEnlarge_{v+1:02d}", lambda v=v: snd_throw(v), -14, 620, -30, "3D", "mono",
        "#5 Throw to enlarge", "0.35 ramp up 0.1 to 0.5 over 250 ms, 220 to 380 Hz, 300 ms" + H_TONIGHT, fout=15)
    add(f"SFX_Photo_PullBack_{v+1:02d}", lambda v=v: snd_pullback(v), -14, 420, -30, "3D", "mono",
        "#6 Pull back (throw back into book)",
        "0.40 ramp 0.5 to 0.1, 300 to 200 Hz, 260 ms, then 25 ms tick 0.35 at 340 ms" + H_TONIGHT)
for v in range(2):
    add(f"SFX_Album_PageFlip_Slow_{v+1:02d}", lambda v=v: snd_flip_slow(v), -12, 520, -30, "3D", "mono",
        "#7 Page flip, slow lift",
        "0.20, 150 Hz, 220 ms following the rustle envelope; end tick 0.30, 220 Hz, 20 ms" + H_TONIGHT, fout=15)
for v in range(3):
    add(f"SFX_Album_PageFlip_Quick_{v+1:02d}", lambda v=v: snd_flip_quick(v), -15, 320, -30, "3D", "mono",
        "#8 Page flip, quick flick (peak 3 dB under the slow flip, per design)",
        "0.22, 180 Hz, 130 ms; end tick 0.25, 260 Hz, 15 ms" + H_TONIGHT, fout=15)
for v in range(2):
    add(f"SFX_Album_PageFlip_Double_{v+1:02d}", lambda v=v: snd_flip_double(v), -12, 640, -30, "3D", "mono",
        "#9 Page flip, double page (chapter jump)",
        "0.28, 140 Hz, 300 ms; end thud 0.40, 170 Hz, 35 ms" + H_TONIGHT, fout=15)
add("SFX_Album_Open_01", lambda: snd_open(0), -14, 700, -30, "3D", "mono", "#10 Album open",
    "0.35, 160 Hz, 90 ms, then 0.20, 200 Hz, 160 ms (table-ready)", fout=15)
add("SFX_Album_Close_01", lambda: snd_close(0), -14, 540, -30, "3D", "mono", "#11 Album close",
    "0.50, 150 Hz, 40 ms (pat) (table-ready)", fout=15)
for v in range(2):
    add(f"SFX_UI_PinchDown_{v+1:02d}", lambda v=v: snd_pinch(v, False), -14, 70, -32, "2D", "mono",
        "#12 Pinch click, down", "0.35, 400 Hz, 12 ms" + H_TONIGHT, fout=6)
    add(f"SFX_UI_PinchUp_{v+1:02d}", lambda v=v: snd_pinch(v, True), -17, 70, -32, "2D", "mono",
        "#12 Pinch click, up (0.7 gain, freqs x0.92)", "0.20, 300 Hz, 8 ms" + H_TONIGHT, fout=6)
for i in range(4):
    add(f"SFX_UI_MenuTouch_{i+1:02d}", lambda i=i: snd_menu(i), -14, 140, -32, "2D", "mono",
        f"#13 Menu object touch, row {i+1} (pitch {2*i-3:+d} semitones; rows climb 2 semitones)",
        "0.18, 360 Hz, 25 ms (table-ready)", fout=8)
add("SFX_UI_FirstRunChime_01", lambda: snd_chime(0), -14, 1600, -32, "2D", "stereo", "#16 First-run instruction chime",
    "0.15, 440 Hz, 50 ms (table-ready); duck music 3 dB for 2 s in code", fout=250)
for v in range(2):
    add(f"SFX_UI_Error_{v+1:02d}", lambda v=v: snd_error(v), -14, 300, -32, "2D", "mono",
        "#17 Error / none-found knock", "two pulses 0.30, 160 Hz, 40 ms each, 100 ms gap (table-ready)", fout=12)
for v in range(2):
    add(f"SFX_Transition_Whoosh_{v+1:02d}", lambda v=v: snd_whoosh(v), -10, 1800, -28, "2D", "stereo",
        "#14 Space transition whoosh", "0.15 ramp 0 to 0.30 to 0, 120 to 200 Hz, 700 ms, both hands (table-ready); duck music 2 dB",
        fout=400)
    add(f"SFX_Transition_LoadShimmer_{v+1:02d}", lambda v=v: snd_shimmer(v), -10, 1400, -28, "3D (2D fallback)", "mono",
        "#15 Loading-in shimmer", "0.12 pulses x4, 360 Hz, 15 ms each, 90 ms gaps, grain-synced (table-ready)", fout=300)
    add(f"SFX_Prop_GlassClink_{v+1:02d}", lambda v=v: snd_clink(v), -14, 900, -32, "3D", "mono",
        "Glass clink (" + ("clink + ice + slosh" if v else "clink only") + ")",
        "0.30, 450 Hz, 30 ms (if the glass can be held)", fout=120)
for v in range(5):
    L = [120, 150, 180, 210, 250][v]
    add(f"SFX_Fire_Pop_{v+1:02d}", lambda v=v: snd_pop(v), -18, L, -34, "3D", "mono",
        "Fire random pop (engine-triggered every 6-20 s)", "none", fout=15)
add("AMB_Album_FireLoop", amb_fire, -20, 30000, -40, "3D at fireplace", "mono", "Album Room fire crackle loop 30 s",
    "none", loop=True)
add("AMB_Album_RoomTone", amb_room, -20, 24000, -40, "2D", "stereo", "Album Room room tone loop 24 s", "none", loop=True)
add("AMB_Album_WindGlass", amb_wind, -20, 36000, -40, "3D at window actor", "mono", "Faint wind on glass loop 36 s",
    "none", loop=True)
add("AMB_Meadow_Night_Loop", amb_meadow_night, -20, 48000, -40, "2D", "stereo",
    "Meadow night bed 48 s (wind + crickets; campfire = separate 3D actor reusing AMB_Album_FireLoop at -4 dB; owl omitted)",
    "none", loop=True)

# ---- table talk retimed variants (_B); originals above are untouched
for v in range(2):
    add(f"SFX_Photo_Settle_{v+1:02d}_B", lambda v=v: snd_settle_b(v), -14, 220, -30, "3D", "mono",
        "#3 Photo settle, retimed 220 ms (table talk; use with the 220 ms animation)", "0.45, 180 Hz, 35 ms (grabbing hand)")
    add(f"SFX_Photo_PullBack_{v+1:02d}_B", lambda v=v: snd_pullback_b(v), -14, 600, -30, "3D", "mono",
        "#6 Pull back, retimed 600 ms, tuck at 480 ms (table talk)",
        "0.40 ramp 0.5 to 0.1, 300 to 200 Hz, 260 ms (stretch to 400 ms), then 25 ms tick 0.35 at 480 ms")
    add(f"SFX_Album_PageFlip_Slow_{v+1:02d}_B", lambda v=v: snd_flip_slow_b(v), -12, 450, -30, "3D", "mono",
        "#7 Page flip slow, trimmed to the 450 ms page animation (table talk)",
        "0.20, 150 Hz, 220 ms following the rustle envelope; end tick 0.30, 220 Hz, 20 ms", fout=15)
    add(f"SFX_Album_PageFlip_Quick_{v+1:02d}_B", lambda v=v: snd_flip_quick_b(v), -15, 280, -30, "3D", "mono",
        "#8 Page flip quick, 280 ms for stick flicks (table talk)", "0.22, 180 Hz, 130 ms; end tick 0.25, 260 Hz, 15 ms", fout=15)

# ---- Round 2 additions R2-1..R2-8
for v in range(2):
    add(f"SFX_Peg_Unclip_{v+1:02d}", lambda v=v: snd_peg_unclip(v), -16, 70, -32, "3D", "mono",
        "R2-1 Peg unclip", "grabbing hand 0.2, 450 Hz, 12 ms", fout=6)
    add(f"SFX_Peg_Close_{v+1:02d}", lambda v=v: snd_peg_close(v), -16, 90, -32, "3D", "mono",
        "R2-2 Peg close (two clacks; play +60 ms after settle on return landing)", "none", fout=8)
    add(f"SFX_Meadow_PrintGust_{v+1:02d}", lambda v=v: snd_gust(v), -42, 3200, -60, "3D moving along span at 1.5 m/s", "mono",
        "R2-7 Gust travelling rustle (design peak -42 dB, very quiet by design; raise in engine if needed)", "none", fout=300)
for v in range(3):
    add(f"SFX_Print_FlipReveal_{v+1:02d}", lambda v=v: snd_print_flip(v), -21, 450, -34, "3D", "mono",
        "R2-3 Print flip reveal (-6 dB re quick flick; up to 4 overlapping voices)", "none", fout=15)
    add(f"SFX_Album_PageRiffle_{v+1:02d}", lambda v=v: snd_riffle(v), -18, 170, -32, "3D", "mono",
        "R2-4 Riffle page (-1.5 dB per queued page in engine; no edge click)", "0.08 per page", fout=12)
add("SFX_UI_KnobTick_01", snd_knob, -16, 30, -32, "3D at radio", "mono",
    "R2-5 Radio knob detent (one per 10% volume, pitch +2% per step)", "0.2, 320 Hz, 15 ms", fout=4)
add("SFX_Rope_Creak_01", snd_rope, -38, 180, -50, "3D", "mono",
    "R2-6 Rope creak (off by default; return swing only)", "none", fout=15)
add("SFX_UI_TimeOfDay_01", snd_tod, -34, 500, -50, "2D", "mono",
    "R2-8 Time-of-day commit (A4 then E5, 120 ms apart)", "lantern double-tap haptic (see design)", fout=40)


# ---------------------------------------------------------- verification
KB = ([1.53512485958697, -2.69169618940638, 1.19839281085285], [1.0, -1.69065929318241, 0.73248077421585])
RLB = ([1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621])


def lufs_approx(x):
    ch = x if x.ndim == 2 else x[:, None]
    ms_blocks = []
    for c in range(ch.shape[1]):
        y = signal.lfilter(*RLB, signal.lfilter(*KB, ch[:, c]))
        bl = ms(100)
        k = max(len(y) // bl, 1)
        ms_blocks.append([np.mean(y[i * bl:(i + 1) * bl] ** 2) for i in range(k)] if len(y) >= bl else [np.mean(y ** 2)])
    tot = np.sum(np.array(ms_blocks), axis=0)
    keep = tot > tot.max() * 1e-4
    return -0.691 + 10 * math.log10(np.mean(tot[keep]) + 1e-20)


def centroid(m):
    f, p = signal.welch(m, SR, nperseg=min(8192, len(m)))
    return float(np.sum(f * p) / np.sum(p))


def seam_check(m):
    d = np.diff(m)
    d2 = np.diff(m, 2)
    jump = abs(m[0] - m[-1])
    slope = abs((m[1] - m[0]) - (m[-1] - m[-2]))
    ok_j = jump <= np.max(np.abs(d))
    ok_s = slope <= np.max(np.abs(d2))
    bl = ms(200)
    a, b = np.sqrt(np.mean(m[-bl:] ** 2)), np.sqrt(np.mean(m[:bl] ** 2))
    lvl = abs(20 * math.log10((a + 1e-12) / (b + 1e-12)))
    return ok_j and ok_s and lvl < 6.0, jump / (np.sqrt(np.mean(d ** 2)) + 1e-12), lvl


def env_periodicity(m):
    fr = ms(100)
    k = len(m) // fr
    e = np.sqrt(np.mean(m[:k * fr].reshape(k, fr) ** 2, axis=1))
    e = e - e.mean()
    ac = np.fft.irfft(np.abs(np.fft.rfft(e)) ** 2, k)
    ac = ac / ac[0]
    # skip the smooth main lobe: start after the autocorrelation first drops below zero
    neg = np.where(ac[: k // 2] < 0)[0]
    start = int(neg[0]) if len(neg) else k // 2
    return float(np.max(ac[start:k - start])) if k - start > start else 0.0


def analyse(spec):
    sr, raw = wavfile.read(OUT / (spec["name"] + ".wav"))
    assert sr == SR and raw.dtype == np.int16
    x = raw.astype(float) / 32768.0
    m = x if x.ndim == 1 else x.mean(axis=1)
    peak = 20 * math.log10(np.max(np.abs(x)) + 1e-12)
    rms = 20 * math.log10(math.sqrt(np.mean(x ** 2)) + 1e-12)
    r = dict(name=spec["name"], len=len(m) * 1000.0 / SR, peak=peak, rms=rms,
             lufs=lufs_approx(x), cen=centroid(m), flags=[], notes=[])
    if np.max(np.abs(raw.astype(int))) >= 32767:
        r["flags"].append("CLIP")
    if peak > spec["peak"] + 0.5:
        r["flags"].append("PEAK>TARGET")
    if abs(r["len"] - spec["exp_ms"]) > 0.10 * spec["exp_ms"]:
        r["flags"].append("LENGTH")
    if r["cen"] > 6000:
        r["flags"].append("CENTROID>6k")
    if r["lufs"] > spec["lufs_t"] + 6:
        r["flags"].append("LOUD(+6dB)")
    if abs(np.mean(x)) > 5e-4:
        r["flags"].append("DC")
    if not spec["loop"]:
        e = max(np.max(np.abs(x[0])), np.max(np.abs(x[-1])))
        if e > 0.002:
            r["flags"].append("EDGE")
        r["edge"] = float(e)
    else:
        ok, ratio, lvl = seam_check(m)
        pe = env_periodicity(m)
        r["seam"] = (ok, ratio, lvl, pe)
        if not ok:
            r["flags"].append("SEAM")
        if pe > 0.75:
            r["flags"].append("PERIODIC")
    return r


def fmt_table(results):
    lines = ["%-30s %8s %8s %8s %9s %9s  %s" % ("file", "len ms", "peak dB", "RMS dB", "~LUFS", "centroid", "flags")]
    for r in results:
        lines.append("%-30s %8.0f %8.1f %8.1f %9.1f %9.0f  %s" %
                     (r["name"], r["len"], r["peak"], r["rms"], r["lufs"], r["cen"], ",".join(r["flags"]) or "-"))
    return "\n".join(lines)


def write_readme(results, table_txt, total_bytes):
    L = []
    L.append("# SourceAudio / Overnight")
    L.append("")
    L.append("Synthesised by `Tools/Audio/synth_sounds.py` (seed %d, fixed; rerun regenerates byte-identical files). " % SEED +
             "48 kHz, 16-bit PCM, TPDF dither. Design: `docs/design/overnight/sound.md`. "
             "NOT yet listened to by a human; every level below is a number, not a judgement.")
    L.append("")
    L.append("%d files, %.1f MB total. Import to `Content/Audio/...` per design section 4 "
             "(folder = prefix: SFX_Photo, SFX_Album, SFX_UI, SFX_Transition, SFX_Prop/SFX_Fire, AMB_*)." %
             (len(results), total_bytes / 1e6))
    L.append("")
    L.append("## Import notes")
    L.append("- Mono files are the 3D ones (spatialiser needs mono). Stereo files are 2D: whoosh, first-run chime, room tone, Meadow night.")
    L.append("- Loops (`AMB_*`) are seamless by construction (circular FFT noise, wrap-around events, integer-cycle LFOs); "
             "set Looping on, Streaming, no crossfade needed.")
    L.append("- Peak targets are baked in (per design table). The design's LUFS targets are applied in engine with the Sound Class "
             "volume; the `~LUFS` column shows where each file sits at unity.")
    L.append("- Engine adds pitch +-3% and volume +-1.5 dB random; variants are separate files (_01, _02, ...).")
    L.append("- Quick page flip peak is -15 dBFS (design says 3 dB under the slow flip).")
    L.append("- Menu touch 01-04: base pitch -3, -1, +1, +3 semitones (rows climb 2 semitones).")
    L.append("- Loading shimmer is mono (3D at the vine/folder); for the 2D fallback play it 2D, no stereo version made.")
    L.append("- Meadow night: wind + crickets only. Campfire = play AMB_Album_FireLoop as a 3D actor at -4 dB (inner 150 cm, falloff 2000 cm). Owl hoot omitted (design: headset decides).")
    L.append("- Fire pops: engine-triggered every 6-20 s random, max 2, cooldown 5 s.")
    L.append("- Haptics: mapped Hz are normalised 160 Hz = 0.2, 320 Hz = 0.5, 500 Hz = 1.0. Haptic starts within 10 ms of the sound and is shorter than it. "
             "'(tonight)' = design says implement haptic tonight; others are table-ready.")
    L.append("")
    L.append("## Event -> file -> space -> paired haptic (amplitude, frequency, duration)")
    L.append("")
    L.append("Suggested Sound Class volume = gain to apply so the file's approximate LUFS lands on its category target when it is above it "
             "(0 dB = already at or below target; never boost). Files marked `_B` are table-talk retimes; the un-suffixed originals are unchanged.")
    L.append("")
    L.append("| Event | File | 2D/3D | Ch | Haptic | Suggested Sound Class volume |")
    L.append("|---|---|---|---|---|---|")
    byname = {r["name"]: r for r in results}
    for s in SPECS:
        r = byname[s["name"]]
        vol = min(0, round(s["lufs_t"] - r["lufs"]))
        L.append("| %s | `%s.wav` | %s | %s | %s | %+d dB |" % (s["event"], s["name"], s["space"], s["ch"], s["haptic"], vol))
    L.append("")
    L.append("## Verification (read back from the WAVs on disk)")
    L.append("")
    L.append("Columns: length, sample peak dBFS, RMS dBFS, approximate integrated loudness (BS.1770 K-weighting, ungated over "
             "the active blocks), spectral centroid Hz. Flags: CLIP, PEAK>TARGET, LENGTH (off by >10%), CENTROID>6k, "
             "LOUD(+6dB over the category LUFS target), DC, EDGE (first/last sample >0.002), SEAM, PERIODIC.")
    L.append("")
    L.append("```")
    L.append(table_txt)
    L.append("```")
    L.append("")
    L.append("Loop seam (jump and slope across the wrap no larger than the biggest ordinary sample step; level across seam within 6 dB; "
             "envelope autocorrelation peak, <0.75 = no short repeat):")
    L.append("")
    for r in results:
        if "seam" in r:
            ok, ratio, lvl, pe = r["seam"]
            L.append("- `%s`: seam %s, jump = %.2f x rms step, level diff %.1f dB, envelope autocorr peak %.2f" %
                     (r["name"], "ok" if ok else "FAIL", ratio, lvl, pe))
    L.append("")
    L.append("## Cannot be judged without ears")
    L.append("- Whether the paper sounds like paper (vs cloth or foam), pickup vs settle balance, flip variant choice.")
    L.append("- Hover loudness (-20 dBFS) and whether hover ticks irritate while the ray sweeps.")
    L.append("- Fire level, pop rate and whether the crackle reads cozy or alarming; Meadow cricket density; wind-glass whistle (tinnitus risk).")
    L.append("- Shimmer: sparkle vs game level-up; chime pitch and reverb level (wet set -14 dB, design said -18); whoosh length vs the real transition.")
    L.append("- Sub-bass content (page-turn thump, album cover, whoosh body) may not reproduce on Quest speakers.")
    L.append("- Haptic strengths; all attenuation distances at room scale.")
    L.append("")
    (OUT / "README.md").write_text("\n".join(L), encoding="utf-8")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    total = 0
    for s in SPECS:
        raw = s["fn"]()
        x = finalize(raw, s["peak"], fout_ms=s["fout"], loop=s["loop"])
        if not np.all(np.isfinite(x)):
            raise RuntimeError("non-finite samples in " + s["name"])
        rng = rng_for("dither" + s["name"])
        d = (rng.random(x.shape) - rng.random(x.shape))
        q = np.clip(np.round(x * 32768.0 + d), -32768, 32767).astype(np.int16)
        p = OUT / (s["name"] + ".wav")
        wavfile.write(p, SR, q)
        total += p.stat().st_size
    results = [analyse(s) for s in SPECS]
    table = fmt_table(results)
    print(table)
    hard = [r for r in results if any(f in ("CLIP", "SEAM", "PERIODIC", "EDGE", "DC", "LENGTH", "PEAK>TARGET") for f in r["flags"])]
    soft = [r for r in results if r["flags"] and r not in hard]
    print()
    for r in results:
        if "seam" in r:
            ok, ratio, lvl, pe = r["seam"]
            print("loop %-24s seam %s jump=%.2f x rms-step level-diff=%.1f dB env-autocorr-peak=%.2f" %
                  (r["name"], "ok" if ok else "FAIL", ratio, lvl, pe))
    print("\n%d files, %.1f MB; hard failures: %d; soft flags: %d" % (len(results), total / 1e6, len(hard), len(soft)))
    write_readme(results, table, total)
    return 1 if hard else 0


if __name__ == "__main__":
    sys.exit(main())
