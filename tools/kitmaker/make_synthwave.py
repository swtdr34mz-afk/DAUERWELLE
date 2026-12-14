#!/usr/bin/env python3
"""DAUERWELLE's SYNTHWAVE sounds: produced from CC0 recordings of a real drum kit, the way the 80s records were made.

Source (CC0 1.0, public domain): Karoryfer Samples, "Big Rusty Drums" - an oversized drum kit from 1980s Poland
(https://github.com/sfzinstruments/karoryfer.big-rusty-drums). The produced sounds are DAUERWELLE's own.

What happens to them: the close mics only, cut short and tuned, then the drum machines' own trick - 8 bit companded
samples at 28 kHz, the bright hard sound of the LinnDrum and DMX era - then a modern chain (parallel compression,
saturation, air, a sub under the kick) and a big bright plate (Dattorro), some of them gated. The Simmons-style toms,
the claps, the cabasa and the cowbell are synthesized here. Out: stereo WAVs, 44.1 kHz 16 bit, into res/kit/.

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



from scipy.signal import resample_poly

# ---------------------------------------------------------------------------------------------------- tools ---
def mono(x):
    m = x.mean(1)
    return np.stack([m, m], 1)


def tight(x, hold_ms, dec_ms):
    t = np.arange(len(x)) / SR * 1000
    e = np.where(t < hold_ms, 1.0, np.exp(-(t - hold_ms) / dec_ms))
    return x * e[:, None]


def linn(x, rate=28000, bits=8):
    """the 80s drum machine's sample: down to 28 kHz, 8 bit mu-law companded, back up, its output filter"""
    up, dn = 280, 441   # 44100 -> 28000
    y = resample_poly(x, up, dn, axis=0)
    mu = 255.0
    pk = np.abs(y).max() + 1e-12
    v = y / pk
    c = np.sign(v) * np.log1p(mu * np.abs(v)) / np.log1p(mu)
    q = 2 ** (bits - 1)
    c = np.round(c * q) / q
    v = np.sign(c) * (np.expm1(np.abs(c) * np.log1p(mu)) / mu)
    y = resample_poly(v * pk, dn, up, axis=0)[: len(x)]
    return biquad(y, 'lp', 12500, 0.6)


def pitch(x, semis):
    """retuned like a drum machine's TUNE knob: played faster or slower"""
    r = 2 ** (semis / 12)
    up, dn = 1000, int(round(1000 * r))
    return resample_poly(x, up, dn, axis=0)


def plate_ir(seconds, decay=0.86, damp=0.25, bandwidth=0.9995, pre_ms=18, size=1.0):
    """Dattorro's plate (1997), run once on an impulse: a bright, dense stereo tail"""
    n = int(seconds * SR)
    fs = 29761.0
    sc = SR / fs * size
    def L(v): return max(1, int(round(v * sc)))
    class D:
        def __init__(s, n): s.b = np.zeros(n); s.i = 0; s.n = n
        def out(s): return s.b[s.i]
        def at(s, k): return s.b[(s.i + s.n - k) % s.n] if 0 < k <= s.n else s.b[s.i]
        def push(s, v): s.b[s.i] = v; s.i = (s.i + 1) % s.n
    def ap(d, x, g):
        y = d.out(); v = x + g * y; d.push(v); return y - g * v
    pre = D(max(1, int(pre_ms * 1e-3 * SR)))
    ia = [D(L(142)), D(L(107)), D(L(379)), D(L(277))]
    a1, a2 = D(L(672)), D(L(908))
    d1, d2 = D(L(4453)), D(L(4217))
    b1, b2 = D(L(1800)), D(L(2656))
    e1, e2 = D(L(3720)), D(L(3163))
    bw = 0.0; lp1 = lp2 = 0.0
    out = np.zeros((n, 2))
    tl = [L(266), L(2974), L(1913), L(1996), L(1990), L(187), L(1066)]
    tr = [L(353), L(3627), L(1228), L(2673), L(2111), L(335), L(121)]
    t1 = t2 = 0.0
    for i in range(n):
        x = 1.0 if i == 0 else 0.0
        pre.push(x); x = pre.out()
        bw = bw + bandwidth * (x - bw)
        x = bw
        x = ap(ia[0], x, 0.75); x = ap(ia[1], x, 0.75); x = ap(ia[2], x, 0.625); x = ap(ia[3], x, 0.625)
        s1 = x + t2 * decay
        s2 = x + t1 * decay
        v = ap(a1, s1, -0.7); d1.push(v); v = d1.out()
        lp1 = v * (1 - damp) + lp1 * damp
        v = ap(b1, lp1 * decay, 0.5); e1.push(v); t1 = e1.out()
        w = ap(a2, s2, -0.7); d2.push(w); w = d2.out()
        lp2 = w * (1 - damp) + lp2 * damp
        w = ap(b2, lp2 * decay, 0.5); e2.push(w); t2 = e2.out()
        yl = d2.at(tl[0]) + d2.at(tl[1]) - b2.at(tl[2]) + e2.at(tl[3]) - d1.at(tl[4]) - b1.at(tl[5]) - e1.at(tl[6])
        yr = d1.at(tr[0]) + d1.at(tr[1]) - b1.at(tr[2]) + e1.at(tr[3]) - d2.at(tr[4]) - b2.at(tr[5]) - e2.at(tr[6])
        out[i] = (yl, yr)
    out = biquad(out, 'hp', 200, 0.7)
    return out / np.sqrt((out ** 2).sum() / 2)


print('making the plates ...')
PLATE_BIG = plate_ir(3.2, decay=0.88, damp=0.18)
PLATE_MID = plate_ir(2.0, decay=0.8, damp=0.3)


def verb(x, ir, amount, gate_ms=None, length=None, squash=False):
    wet = signal.fftconvolve(mono(x), ir, axes=0)[: len(x)]
    if squash:
        wet = comp(wet, -28, 8, 1, 120, 10)
    wet = norm(wet, 0)
    if gate_ms:
        wet = wet * gate_env(len(wet), gate_ms, 22)
    return norm(x, 0) + wet * amount


def pad_to(x, sec):
    return fit(x, int(sec * SR)).copy()


def gloss(x, air=3.0, drive=1.6, par=0.5):
    """the modern chain: parallel squash under it, saturation, air"""
    sq = comp(x, -30, 10, 0.5, 80, 0)
    x = norm(x, 0) + norm(sq, 0) * par
    x = eq(x, ('high', 9000, 0.7, air))
    return tape(norm(x, 0), drive)


def osc(n, f0, f1, tau, wave='sin'):
    t = np.arange(n) / SR
    f = f1 + (f0 - f1) * np.exp(-t / tau)
    ph = np.cumsum(f) / SR
    if wave == 'tri':
        y = 4 * np.abs(ph % 1 - 0.5) - 1
    else:
        y = np.sin(2 * np.pi * ph)
    return y


def stereo(y):
    return np.stack([y, y], 1)


def noise(n):
    return rng.standard_normal(n)


# ---------------------------------------------------------------------------------------------- the sources ---
kick = mono(load('kick_24/kick/kick/k_vl14_rr1.flac'))
snare = load('snare_14/center/top/sn_center_vl10_rr1.flac') * 1.0 + load('snare_14/center/btm/sn_center_vl10_rr1.flac') * 0.3
snare = mono(snare)
rim = mono(load('snare_14/rimshot/top/sn_rims_vl6_rr1.flac'))
hat_c = mono(load('hihat_14/cl/cl/ht_cl_vl6_rr1.flac'))
hat_o = mono(load('hihat_14/open/cl/ht_open_vl6_rr1.flac'))

# ------------------------------------------------------------------------------------------------- kicks ---
def kick_linn(semis=-1.0, dec=180, subdb=-6, length=0.7):
    k = tight(pitch(kick, semis), 40, dec)
    k = eq(k, ('hp', 35), ('peak', 380, 1.2, -6), ('peak', 4000, 1.3, 5), ('low', 65, 0.7, 4))
    k = linn(pad_to(k, length))
    if subdb is not None:
        n = len(k)
        k = norm(k, -2) + norm(stereo(osc(n, 110, 48, 0.02) * np.exp(-np.arange(n) / SR / 0.3)), subdb)
    return trim(gloss(k, 2, 1.8, 0.6), length)

write('sw_kick_linn', kick_linn(subdb=None))
write('sw_kick_linn_sub', kick_linn(subdb=-3))
def kick_dark(length=0.9, drive=6.0):
    n = int(length * SR)
    t = np.arange(n) / SR
    body = osc(n, 240, 46, 0.018) * np.exp(-t / 0.42)
    click = biquad(stereo(noise(n)), 'bp' if False else 'hp', 2500, 0.7)[:, 0] * np.exp(-t / 0.004) * 0.6
    k = stereo(body + click)
    k = np.tanh(k * drive) / np.tanh(drive)
    k = eq(k, ('peak', 300, 1.0, -5), ('peak', 3000, 1.2, 4), ('hp', 30))
    return trim(gloss(k, 2, 2.2, 0.4), length)
write('sw_kick_dark', kick_dark())
write('sw_kick_drive', kick_dark(0.6, 3.0))

# ------------------------------------------------------------------------------------------------ snares ---
def snare_linn(semis=-1.0, dec=110, big=None, gate=None, length=0.5, noise_db=-12, crush=True):
    s = tight(pitch(snare, semis), 25, dec)
    n = len(s)
    nz = biquad(stereo(noise(n)), 'hp', 3000, 0.7) * np.exp(-np.arange(n) / SR / (dec * 1.5e-3))[:, None]
    s = norm(s, 0) + norm(nz, noise_db)
    s = eq(s, ('hp', 120), ('peak', 220, 1.0, 4), ('peak', 600, 1.3, -3), ('high', 6000, 0.7, 5))
    s = pad_to(s, length)
    if crush:
        s = linn(s)
    s = gloss(s, 3, 1.6, 0.6)
    if big is not None:
        s = verb(s, big, 0.95, gate)
    return trim(norm(s, 0), length)

write('sw_snare_linn', snare_linn())
write('sw_snare_plate', snare_linn(big=PLATE_BIG, length=2.6))
write('sw_snare_gated', snare_linn(big=PLATE_BIG, gate=320, length=0.75))
write('sw_snare_midnight', snare_linn(semis=-2.5, dec=150, big=PLATE_BIG, length=2.8, noise_db=-9))
def snare_dark():
    s = tight(pitch(snare, 1.0), 15, 90)
    s = norm(s, 0) + norm(stereo(noise(len(s))) * np.exp(-np.arange(len(s)) / SR / 0.12)[:, None], -5)
    s = np.tanh(eq(s, ('hp', 150), ('peak', 200, 1.0, 5), ('high', 5000, 0.7, 6)) * 4) / np.tanh(4)
    s = pad_to(s, 1.2)
    return trim(norm(verb(gloss(s, 2, 2.0, 0.5), PLATE_MID, 0.6, 200), 0), 1.2)
write('sw_snare_dark', snare_dark())

# ------------------------------------------------------------------------------------------- claps, rims ---
def clap_syn(n, bursts=4, spacing=0.0098, tail=0.16, f=1150):
    t = np.arange(n) / SR
    e = np.zeros(n)
    for k in range(bursts):
        t0 = k * spacing * (1 + 0.12 * (k % 2))
        e = np.maximum(e, np.where(t >= t0, np.exp(-(t - t0) / 0.0045), 0) * (1 if k == bursts - 1 else 0.8))
    t1 = bursts * spacing
    e = np.maximum(e, np.where(t >= t1, 0.6 * np.exp(-(t - t1) / tail), 0))
    y = stereo(noise(n))
    y = biquad(y, 'peak', f, 1.4, 10) * e[:, None]
    return biquad(biquad(y, 'hp', 700, 0.7), 'lp', 10000, 0.7)

c = linn(pad_to(clap_syn(int(0.6 * SR)), 0.6))
write('sw_clap_linn', trim(gloss(c, 3, 1.4, 0.4), 0.6))
write('sw_clap_plate', trim(norm(verb(gloss(pad_to(c, 2.4), 3, 1.4, 0.4), PLATE_BIG, 0.9), 0), 2.4))
r = linn(pad_to(tight(rim, 10, 60), 0.4))
write('sw_rim_linn', trim(gloss(eq(r, ('hp', 300), ('high', 7000, 0.7, 3)), 3, 1.4, 0.3), 0.4))

# ------------------------------------------------------------------------------- Simmons-style toms (synth) ---
def simmons(f0, length=1.6, bend=1.0, verb_amt=0.55):
    n = int(length * SR)
    t = np.arange(n) / SR
    body = 0.6 * osc(n, f0 * 2 ** bend, f0, 0.09) + 0.4 * osc(n, f0 * 2 ** bend, f0, 0.09, 'tri')
    env = np.exp(-t / 0.42) * np.minimum(1, t / 0.0008)
    nz = biquad(stereo(noise(n)), 'peak', f0 * 4, 1.0, 12)[:, 0]
    nz = nz / (np.abs(nz).max() + 1e-9) * np.exp(-t / 0.05) * 0.35
    click = np.where(t < 0.0015, 1 - t / 0.0015, 0) * 0.5
    y = stereo(body * env + nz + click)
    y = eq(y, ('hp', 40), ('peak', f0 * 2.5, 1.0, 3), ('high', 6000, 0.7, 3))
    y = gloss(y, 2, 1.7, 0.5)
    y = verb(y, PLATE_BIG, verb_amt)
    return trim(norm(y, 0), length)

write('sw_simmons_1', simmons(260))
write('sw_simmons_2', simmons(195))
write('sw_simmons_3', simmons(145))
write('sw_simmons_4', simmons(105, 1.9))

# -------------------------------------------------------------------------------------------- the metals ---
hc = linn(pad_to(tight(hat_c, 15, 45), 0.3))
write('sw_hat_closed', trim(gloss(eq(hc, ('hp', 500), ('peak', 4500, 1.8, -2), ('high', 10000, 0.7, 3)), 2, 1.3, 0.3), 0.3))
ho = linn(pad_to(tight(hat_o, 60, 260), 1.0))
write('sw_hat_open', trim(gloss(eq(ho, ('hp', 500), ('peak', 4500, 1.8, -2), ('high', 10000, 0.7, 3)), 2, 1.3, 0.3), 1.0))
def cabasa():
    n = int(0.25 * SR)
    t = np.arange(n) / SR
    y = biquad(stereo(noise(n)), 'hp', 6000, 0.7) * (np.minimum(1, t / 0.006) * np.exp(-t / 0.035))[:, None]
    return trim(gloss(linn(y), 2, 1.2, 0.2), 0.25)
write('sw_cabasa', cabasa())
def tamb():
    n = int(0.45 * SR)
    t = np.arange(n) / SR
    y = stereo(noise(n))
    y = biquad(y, 'hp', 5000, 0.7) + biquad(y, 'peak', 9500, 3, 10) * 0.3
    y = y * (np.exp(-t / 0.11) * (0.6 + 0.4 * np.sin(2 * np.pi * 34 * t) * np.exp(-t / 0.08)))[:, None]
    return trim(gloss(linn(y), 2, 1.2, 0.2), 0.45)
write('sw_tambourine', tamb())
def cowbell():
    n = int(0.4 * SR)
    t = np.arange(n) / SR
    y = np.sign(np.sin(2 * np.pi * 562 * t)) + np.sign(np.sin(2 * np.pi * 845 * t))
    y = biquad(stereo(y), 'peak', 700, 2.0, 8) * (0.6 * np.exp(-t / 0.015) + 0.4 * np.exp(-t / 0.18))[:, None]
    return trim(gloss(linn(biquad(y, 'hp', 300, 0.7)), 1, 1.3, 0.2), 0.4)
write('sw_cowbell', cowbell())
cr = mono(load('crash_17/cr/oh/cr_vl5_rr1.flac'))
cr = linn(pad_to(tight(cr, 300, 900), 3.0))
write('sw_crash', trim(gloss(eq(cr, ('hp', 300), ('high', 10000, 0.7, 2)), 1, 1.2, 0.2), 3.0))
rd = mono(load('ride_22/rd/cl/rd_vl9_rr1.flac'))
write('sw_ride', trim(gloss(linn(pad_to(tight(eq(rd, ('hp', 300)), 200, 700), 2.2)), 1, 1.2, 0.2), 2.2))
