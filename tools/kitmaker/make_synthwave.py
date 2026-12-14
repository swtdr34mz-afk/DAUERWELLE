#!/usr/bin/env python3
"""DAUERWELLE's SYNTHWAVE sounds: produced from CC0 recordings of a real drum kit, the way the 80s records were made.

Source (CC0 1.0, public domain): Karoryfer Samples, "Big Rusty Drums" - an oversized drum kit from 1980s Poland
(https://github.com/sfzinstruments/karoryfer.big-rusty-drums). The produced sounds are DAUERWELLE's own.

What happens to them, per sound: close mics and the room mics mixed, EQ, the room mics squashed hard (the famous
listen-mic compressor), a dense room behind it and a gate that slams it shut, tape saturation, a sub under the kick,
a clap layer on the snare. Out: stereo WAVs, 44.1 kHz 16 bit, into res/kit/.

    python3 tools/kitmaker/make_synthwave.py /path/to/karoryfer.big-rusty-drums res/kit
"""
import sys, os
import numpy as np
import soundfile as sf
from scipy import signal

SR = 44100
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
rng = np.random.default_rng(1981)


def load(rel):
    x, sr = sf.read(os.path.join(src, 'Samples', rel), dtype='float64')
    assert sr == SR
    if x.ndim == 1:
        x = np.stack([x, x], 1)
    return x


def fit(a, n):
    if len(a) >= n:
        return a[:n]
    return np.concatenate([a, np.zeros((n - len(a), a.shape[1]))])


def biquad(x, kind, f, q=0.707, db=0.0):
    A = 10 ** (db / 40)
    w = 2 * np.pi * f / SR
    cw, sw = np.cos(w), np.sin(w)
    al = sw / (2 * q)
    if kind == 'peak':
        b = [1 + al * A, -2 * cw, 1 - al * A]; a = [1 + al / A, -2 * cw, 1 - al / A]
    elif kind in ('low', 'high'):
        s = -1 if kind == 'low' else 1
        sA = 2 * np.sqrt(A) * al
        b = [A * ((A + 1) + s * (A - 1) * cw + sA), -2 * s * A * ((A - 1) + s * (A + 1) * cw), A * ((A + 1) + s * (A - 1) * cw - sA)]
        a = [(A + 1) - s * (A - 1) * cw + sA, 2 * s * ((A - 1) - s * (A + 1) * cw), (A + 1) - s * (A - 1) * cw - sA]
    elif kind == 'hp':
        b = [(1 + cw) / 2, -(1 + cw), (1 + cw) / 2]; a = [1 + al, -2 * cw, 1 - al]
    elif kind == 'lp':
        b = [(1 - cw) / 2, 1 - cw, (1 - cw) / 2]; a = [1 + al, -2 * cw, 1 - al]
    return signal.lfilter(b, a, x, axis=0)


def eq(x, *bands):
    for b in bands:
        x = biquad(x, *b)
    return x


def comp(x, thr_db, ratio, att_ms, rel_ms, makeup_db=0.0):
    """a feed-forward compressor, linked stereo"""
    lev = np.abs(x).max(1)
    a, r = np.exp(-1 / (att_ms * 1e-3 * SR)), np.exp(-1 / (rel_ms * 1e-3 * SR))
    env = np.zeros_like(lev)
    e = 0.0
    for i, v in enumerate(lev):
        e = a * e + (1 - a) * v if v > e else r * e + (1 - r) * v
        env[i] = e
    edb = 20 * np.log10(env + 1e-9)
    gdb = np.minimum(0.0, (thr_db - edb) * (1 - 1 / ratio)) + makeup_db
    return x * (10 ** (gdb / 20))[:, None]


def tape(x, drive):
    return np.tanh(x * drive) / np.tanh(drive)


def norm(x, db=-1.0):
    return x / (np.abs(x).max() + 1e-12) * 10 ** (db / 20)


def room_ir(t60, n_sec, bright=7000.0, width=1.0):
    """a dense stereo room: decaying noise, darker as it goes, early reflections"""
    n = int(n_sec * SR)
    t = np.arange(n) / SR
    env = 10 ** (-3 * t / t60)
    ir = rng.standard_normal((n, 2)) * env[:, None]
    ir[:, 1] = ir[:, 1] * width + ir[:, 0] * (1 - width)
    ir = biquad(ir, 'lp', bright, 0.6)
    ir = biquad(ir, 'hp', 180, 0.7)
    ir[: int(0.004 * SR)] *= np.linspace(0, 1, int(0.004 * SR))[:, None]
    return ir / np.sqrt((ir ** 2).sum() / 2)


def gate_env(n, open_ms, close_ms=18.0, pre_ms=0.0):
    t = np.arange(n) / SR * 1000
    g = np.where(t < pre_ms + open_ms, 1.0, np.exp(-(t - pre_ms - open_ms) / close_ms))
    return g[:, None]


def gated_room(x, t60, open_ms, amount, bright=6500.0, squash=True):
    ir = room_ir(t60, min(3.0, t60 * 1.2), bright)
    wet = signal.fftconvolve(x, ir, axes=0)[: len(x)]
    if squash:   # the listen mic: crushed so the room swells as loud as the hit
        wet = comp(wet, -30, 20, 0.5, 60, 12)
    wet = norm(wet, 0) * gate_env(len(x), open_ms)
    return x + wet * amount


def fade(x, ms=12):
    n = int(ms * 1e-3 * SR)
    x[-n:] *= np.linspace(1, 0, n)[:, None]
    return x


def trim(x, sec):
    return fade(fit(x, int(sec * SR)).copy())


def sub(n, f0=50, f1=110, sweep=0.03, dec=0.35):
    t = np.arange(n) / SR
    f = f0 + (f1 - f0) * np.exp(-t / sweep)
    ph = 2 * np.pi * np.cumsum(f) / SR
    y = np.sin(ph) * np.exp(-t / dec) * np.minimum(1, t / 0.0015)
    return np.stack([y, y], 1)


def clap(n, bursts=4, spacing=0.0105, tail=0.18):
    t = np.arange(n) / SR
    e = np.zeros(n)
    for k in range(bursts):
        t0 = k * spacing * (1 + 0.12 * (k % 2))
        e = np.maximum(e, np.where(t >= t0, np.exp(-(t - t0) / 0.004), 0) * (1 if k == bursts - 1 else 0.8))
    t1 = bursts * spacing
    e = np.maximum(e, np.where(t >= t1, 0.55 * np.exp(-(t - t1) / tail), 0))
    nz = rng.standard_normal((n, 2))
    y = biquad(nz, 'peak', 1150, 1.6, 9) * e[:, None]
    return biquad(biquad(y, 'hp', 650, 0.7), 'lp', 9000, 0.7)


def write(name, x):
    x = norm(x, -1.0)
    sf.write(os.path.join(out, name + '.wav'), x.astype(np.float32), SR, subtype='PCM_16')
    print(f'{name:18s} {len(x) / SR:.2f}s')


B = 'kick_24/kick/'
kick = load(B + 'kick/k_vl14_rr1.flac')
kick_oh = load(B + 'oh/k_vl14_rr1.flac')
S = 'snare_14/center/'
sn_top, sn_btm, sn_oh = load(S + 'top/sn_center_vl10_rr1.flac'), load(S + 'btm/sn_center_vl10_rr1.flac'), load(S + 'oh/sn_center_vl10_rr1.flac')
R = 'snare_14/rimshot/'
rim_top, rim_btm, rim_oh = load(R + 'top/sn_rims_vl6_rr1.flac'), load(R + 'btm/sn_rims_vl6_rr1.flac'), load(R + 'oh/sn_rims_vl6_rr1.flac')

# ---- kicks: the close mic, the room a little, a sub, the beater
def make_kick(sub_f=48, sub_dec=0.38, room=0.0, gate=180, length=0.9, click=4.0):
    n = int(length * SR)
    k = fit(kick, n) * 1.0 + fit(kick_oh, n) * 0.35
    k = eq(k, ('hp', 30), ('peak', 380, 1.2, -6), ('peak', 3800, 1.4, click), ('low', 70, 0.7, 3))
    k = comp(k, -18, 4, 3, 80, 6)
    k = norm(k, -3) + norm(sub(n, sub_f, sub_f * 2.4, 0.025, sub_dec), -4.5)
    if room:
        k = gated_room(k, 1.2, gate, room, 5000)
    k = tape(norm(k, 0), 1.8)
    return trim(k, length)

write('sw_kick_punch', make_kick())
write('sw_kick_gated', make_kick(room=0.45, gate=160))
write('sw_kick_deep', make_kick(sub_f=42, sub_dec=0.75, length=1.3, click=2.0))

# ---- snares: top, bottom wires, the room squashed; a gated room behind
def make_snare(gate=330, room=0.85, t60=2.2, length=0.9, clapmix=0.0, body=4.0, crack=5.0):
    n = int(length * SR)
    s = fit(sn_top, n) + fit(sn_btm, n) * 0.35 + fit(sn_oh, n) * 0.8
    s = eq(s, ('hp', 90), ('peak', 200, 1.0, body), ('peak', 520, 1.3, -3), ('high', 6500, 0.7, crack))
    s = comp(s, -22, 5, 1.5, 90, 8)
    if clapmix:
        s = norm(s, -2) + norm(clap(n), -2) * clapmix
    s = gated_room(s, t60, gate, room, 7000)
    s = tape(norm(s, 0), 1.6)
    return trim(s, length)

write('sw_snare_gated', make_snare())
write('sw_snare_huge', make_snare(gate=520, room=1.1, t60=3.0, length=1.2, body=5.0))
write('sw_snare_tight', make_snare(gate=120, room=0.35, t60=1.0, length=0.45, crack=6.0))
write('sw_snare_clap', make_snare(gate=300, room=0.8, clapmix=0.9))
n = int(0.8 * SR)
r = fit(rim_top, n) + fit(rim_btm, n) * 0.3 + fit(rim_oh, n) * 0.7
r = comp(eq(r, ('hp', 120), ('high', 7000, 0.7, 4)), -20, 5, 1, 80, 6)
write('sw_rimshot_gated', trim(tape(norm(gated_room(r, 2.0, 260, 0.8), 0), 1.5), 0.8))
c = clap(int(0.9 * SR))
write('sw_clap_gated', trim(tape(norm(gated_room(c, 2.2, 300, 1.0), 0), 1.4), 0.9))

# ---- toms: close and room mics, low end, a long squashed room cut at the gate - the night air
def make_tom(name, file, gate, length, low_f):
    T = f'{name}/center/'
    n = int(length * SR)
    t = fit(load(T + 'cl/' + file), n) + fit(load(T + 'oh/' + file), n) * 0.9
    t = eq(t, ('hp', 40), ('low', low_f, 0.7, 4), ('peak', 420, 1.2, -4), ('peak', 4500, 1.3, 4))
    t = comp(t, -20, 5, 3, 120, 7)
    t = gated_room(t, 2.6, gate, 1.0, 6000)
    return trim(tape(norm(t, 0), 1.7), length)

write('sw_tom_1', make_tom('tom_14', 't14_vl6_rr1.flac', 380, 0.95, 160))
write('sw_tom_2', make_tom('tom_15', 't15_vl6_rr1.flac', 400, 1.0, 140))
write('sw_tom_3', make_tom('tom_18', 't18_vl6_rr1.flac', 430, 1.1, 110))
write('sw_tom_4', make_tom('tom_22', 't22_vl7_rr1.flac', 470, 1.25, 85))

# ---- hats and cymbals: clean, silky, no harshness
H = 'hihat_14/'
def make_metal(cl, oh, length, hp, air, mix=0.6):
    n = int(length * SR)
    x = fit(load(cl), n) * (1 - mix) + fit(load(oh), n) * mix
    x = eq(x, ('hp', hp), ('peak', 4200, 1.8, -3), ('high', 11000, 0.7, air))
    x = comp(x, -18, 3, 2, 100, 3)
    return trim(norm(x, 0), length)

write('sw_hat_closed', make_metal(H + 'cl/cl/ht_cl_vl6_rr1.flac', H + 'cl/oh/ht_cl_vl6_rr1.flac', 0.35, 350, 3))
write('sw_hat_open', make_metal(H + 'open/cl/ht_open_vl6_rr1.flac', H + 'open/oh/ht_open_vl6_rr1.flac', 1.4, 350, 3))
write('sw_crash', make_metal('crash_17/cr/cl/cr_vl5_rr1.flac', 'crash_17/cr/oh/cr_vl5_rr1.flac', 3.5, 250, 2, 0.75))
write('sw_ride', make_metal('ride_22/rd/cl/rd_vl9_rr1.flac', 'ride_22/rd/oh/rd_vl9_rr1.flac', 2.8, 250, 2, 0.6))
