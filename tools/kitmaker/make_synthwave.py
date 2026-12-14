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


def nonlin_ir(ms, bright=7000.0, dark=200.0, rise=0.15):
    """the gated reverb of the 80s digital units: a dense burst of reflections that does not decay - it holds (even
    swells a little) for its time, then stops dead in a few milliseconds. This is the gated snare."""
    n = int(ms * 1e-3 * SR)
    t = np.arange(n) / n
    env = (0.85 + rise * t) * np.minimum(1, t * n / (0.003 * SR))
    end = int(0.004 * SR)
    env[-end:] *= np.linspace(1, 0, end) ** 2
    ir = rng.standard_normal((n, 2)) * env[:, None]
    ir = biquad(biquad(ir, 'lp', bright, 0.6), 'hp', dark, 0.7)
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
# real kicks, dry, the way the 80s records had them: damped, the beater up front, the boxy mids scooped out
FS = os.environ.get('FRANKENSNARE', os.path.join(os.path.dirname(src.rstrip('/')), 'src_karoryfer.frankensnare'))


def fload(rel):
    x, sr = sf.read(os.path.join(FS, 'Samples', rel), dtype='float64')
    assert sr == SR
    return x if x.ndim == 2 else np.stack([x, x], 1)


def soft_end(x, keep_ms, fade_ms):
    """a natural end: the sound's own decay, then a gentle fade - no hard cut"""
    n = len(x)
    t = np.arange(n) / SR * 1000
    e = np.where(t < keep_ms, 1.0, np.cos(np.minimum(1.0, (t - keep_ms) / fade_ms) * np.pi / 2) ** 2)
    return x * e[:, None]


def kick_80s(src_x, length, beater, low, scoop, keep, fade, room=0.0):
    k = pad_to(src_x, length)
    k = eq(k, ('hp', 32), ('low', 62, 0.8, low), ('peak', 360, 1.1, -scoop), ('peak', 3400, 1.4, beater), ('lp', 11000, 0.7))
    k = comp(k, -16, 4, 6, 90, 4)          # slow attack: the beater stays sharp
    if room:
        rm = mono(load('kick_24/kick/oh/k_vl14_rr1.flac'))
        rm = comp(pad_to(rm, length), -30, 10, 1, 60, 12) * gate_env(int(length * SR), 70, 12)
        k = norm(k, 0) + norm(rm, 0) * room
    k = soft_end(tape(norm(k, 0), 1.25), keep, fade)
    return trim(k, length)

kick_d = mono(load('kick_24/kick/kick/k_vl14_rr1.flac'))
kick_n = mono(load('kick_24_nodamp/kick/kick/k_nodamp_vl6_rr4.flac'))
write('sw_kick_dry', kick_80s(kick_d, 0.5, 5, 3, 6, 180, 220))
write('sw_kick_punch', kick_80s(kick_d, 0.5, 7, 2, 7, 140, 160, room=0.35))
write('sw_kick_deep', kick_80s(kick_n, 0.8, 4, 4, 5, 300, 350))
def kick_dark(length=0.9, drive=6.0):
    n = int(length * SR)
    t = np.arange(n) / SR
    body = osc(n, 240, 46, 0.018) * np.exp(-t / 0.42)
    click = biquad(stereo(noise(n)), 'hp', 2500, 0.7)[:, 0] * np.exp(-t / 0.004) * 0.6
    k = stereo(body + click)
    k = np.tanh(k * drive) / np.tanh(drive)
    k = eq(k, ('peak', 300, 1.0, -5), ('peak', 3000, 1.2, 4), ('hp', 30))
    return trim(gloss(k, 2, 2.2, 0.4), length)
write('sw_kick_dark', kick_dark())

# ------------------------------------------------------------------------------------------------ snares ---
# real snares (top, bottom wires, a little of the overheads): the crack, the body, then the 80s space around it
def snare_src(name):
    d = name + '_basic/'
    f = sorted(os.listdir(os.path.join(FS, 'Samples', d, 'top')))[-1]
    return mono(fload(d + 'top/' + f) + fload(d + 'btm/' + f) * 0.4 + fload(d + 'oh/' + f) * 0.45)

def snare_wood(name, wires=0.25):
    """the top mic: stick and wood; only a little of the wires underneath"""
    d = name + '_basic/'
    f = sorted(os.listdir(os.path.join(FS, 'Samples', d, 'top')))[-1]
    return mono(fload(d + 'top/' + f) + fload(d + 'btm/' + f) * wires)


def attack(x, amount, ms=6):
    """more crack: the first milliseconds of each hit lifted (the fast envelope over the slow one)"""
    lev = np.abs(x).max(1)
    f = signal.lfilter([1 - np.exp(-1 / (0.0005 * SR))], [1, -np.exp(-1 / (0.0005 * SR))], lev)
    sl = signal.lfilter([1 - np.exp(-1 / (ms * 1e-3 * SR))], [1, -np.exp(-1 / (ms * 1e-3 * SR))], lev)
    g = 1 + amount * np.clip((f - sl) / (f + 1e-9), 0, 1)
    return x * g[:, None]


def snare_80s(x, length, gate_ms=None, wet=0.0, wood=4.0, stick=3.0, crack=1.0, bright=7000.0):
    s = pad_to(x, length)
    s = eq(s, ('hp', 100), ('peak', 230, 1.0, wood), ('peak', 750, 1.4, -2.5), ('peak', 2600, 1.3, stick),
           ('high', 8000, 0.7, 1.5), ('lp', 14000, 0.7))
    s = attack(s, crack)
    s = comp(s, -16, 4, 10, 90, 4)        # a slow attack: the crack goes through untouched
    s = tape(norm(s, 0), 1.35)
    if gate_ms:
        ir = nonlin_ir(gate_ms, bright)
        w = signal.fftconvolve(mono(s), ir, axes=0)[: len(s)]
        w = comp(w, -24, 6, 1, 60, 8)     # squashed flat, like the room mics of the time
        s = norm(s, 0) + norm(w, 0) * wet
        end = int((gate_ms + 25) * 1e-3 * SR)   # dead after the gate: no tail
        s = fit(s, max(end, 1))
        return trim(norm(s, 0), min(length, (gate_ms + 25) / 1000))
    return trim(soft_end(norm(s, 0), 150, 200), length)

# all dry: real snares of the 80s as they came off the close mics - no reverb baked in (that comes afterwards)
sn_maple, sn_alu, sn_steel, sn_deep = snare_wood('14p'), snare_wood('14a'), snare_wood('14s'), snare_wood('14t', 0.35)
sn_rusty = mono(load('snare_14/center/top/sn_center_vl10_rr1.flac') + load('snare_14/center/btm/sn_center_vl10_rr1.flac') * 0.3)
write('sw_snare_maple', snare_80s(sn_maple, 0.5))
write('sw_snare_alu', snare_80s(sn_alu, 0.5, wood=4.5, crack=1.4))
write('sw_snare_fat', snare_80s(pitch(sn_alu, -1.5), 0.55, wood=5.5, stick=2.5, crack=1.2))
write('sw_snare_deep', snare_80s(sn_deep, 0.6, wood=5.0, stick=2.0))
write('sw_snare_crack', snare_80s(sn_steel, 0.45, wood=2.0, stick=4.0, crack=2.0))
write('sw_snare_rusty', snare_80s(sn_rusty, 0.55, wood=4.0, stick=3.0, crack=1.3))

# ------------------------------------------------------------------------------------------- claps, rims ---
# a hand clap, 80s drum machine style: a few hands a few ms apart, the body around 1-1.5 kHz, a short room tail -
# the recorded claps alone were thin and fizzy (they sounded like hats), so they only add the skin's snap on top
clap_real = mono(fload('xtra_claps/clap_stack_rr1.flac') + fload('xtra_claps/clap_stack_rr2.flac') * 0.8)
snap = eq(pad_to(clap_real, 0.6), ('hp', 900), ('lp', 5500))
body = clap(int(0.6 * SR), bursts=4, spacing=0.0098, tail=0.16)
body = eq(body, ('peak', 1250, 1.2, 4), ('lp', 6000))
c = norm(body, 0) + norm(snap, 0) * 0.35
c = comp(eq(c, ('hp', 420), ('peak', 1100, 0.9, 2.5)), -18, 4, 2, 80, 4)
write('sw_clap_dry', trim(soft_end(tape(norm(c, 0), 1.3), 200, 220), 0.6))
body2 = clap(int(0.6 * SR), bursts=5, spacing=0.0115, tail=0.22) + np.roll(clap(int(0.6 * SR), bursts=4, spacing=0.009, tail=0.2), int(0.003 * SR), 0) * 0.7
body2 = eq(body2, ('peak', 1000, 1.0, 4), ('low', 400, 0.7, 2), ('lp', 5500))
c2 = norm(body2, 0) + norm(snap, 0) * 0.3
c2 = comp(eq(c2, ('hp', 350)), -18, 4, 2, 80, 4)
write('sw_clap_stack', trim(soft_end(tape(norm(c2, 0), 1.4), 240, 260), 0.6))
r = pad_to(tight(rim, 10, 80), 0.45)
write('sw_rim', trim(tape(norm(comp(eq(r, ('hp', 250), ('high', 7000, 0.7, 3)), -16, 4, 2, 60, 3), 0), 1.3), 0.45))

# --------------------------------------------------------------------------------- the 81 toms (the classic) ---
# big real toms, the way the famous early-80s records did them: the close mic with its stick attack, the room mics
# squashed flat by a listen-mic compressor so the room swells up behind the hit, a gate slamming it shut - and under
# it a tuned body falling in pitch, the hint of synth that gives the low ones their belly
def fundamental(x):
    m = x.mean(1)[int(0.03 * SR): int(0.4 * SR)]
    spec = np.abs(np.fft.rfft(m * np.hanning(len(m)), 1 << 16))
    f = np.fft.rfftfreq(1 << 16, 1 / SR)
    band = (f > 50) & (f < 400)
    return float(f[band][np.argmax(spec[band])])

def tom81(name, file, length, gate, belly, bite_f, bite, low_f, low, wet=0.75, bright=4200.0):
    T = f'{name}/center/'
    n = int(length * SR)
    close = mono(pad_to(load(T + 'cl/' + file), length))   # (the room mics carry the snare's wires: not used)
    f0 = fundamental(close)
    c = eq(close, ('hp', 45), ('low', low_f, 0.8, low), ('peak', 480, 1.0, -6), ('peak', bite_f, 1.1, bite),
           ('lp', 9000, 0.7))
    c = attack(c, 1.2, 8)
    c = comp(c, -18, 4, 8, 140, 5)
    t = np.arange(n) / SR
    body = osc(n, f0 * 1.5, f0, 0.06) * np.exp(-t / (0.22 + 0.4 * belly)) * np.minimum(1, t / 0.002)
    c = norm(c, 0) + norm(stereo(body), 0) * belly
    c = tape(norm(c, 0), 1.5)
    w = signal.fftconvolve(mono(c), nonlin_ir(gate, bright, 70, 0.25), axes=0)[:n]
    w = comp(w, -26, 6, 1, 80, 8)
    y = norm(c, 0) + norm(w, 0) * wet
    end = int((gate + 30) * 1e-3 * SR)
    return trim(norm(fit(y, min(n, end)), 0), min(length, (gate + 30) / 1000))

ROOM81 = room_ir(1.4, 1.6, 9000, 0.7)
write('sw_tom81_1', tom81('tom_14', 't14_vl6_rr1.flac', 0.85, 380, 0.15, 1800, 6, 180, 3))
write('sw_tom81_2', tom81('tom_15', 't15_vl6_rr1.flac', 0.9, 400, 0.22, 1600, 5, 150, 4))
write('sw_tom81_3', tom81('tom_18', 't18_vl6_rr1.flac', 1.0, 430, 0.35, 1400, 3, 110, 6, bright=3600))
write('sw_tom81_4', tom81('tom_22', 't22_vl7_rr1.flac', 1.15, 470, 0.5, 1200, 2, 80, 7, bright=3200))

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
