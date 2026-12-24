/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* DAUERWELLE's engine: the pads' voices, the sequencer, GATE '81 and the TAPE bus. See dauerwelle.h. */
#include "dauerwelle.h"
#include "../common/SwtdLead.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace dw
{
namespace
{
constexpr float PI = 3.14159265f;
inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float ftanh(float x)
{
    const float x2 = x * x;
    return clampf(x * (27.0f + x2) / (27.0f + 9.0f * x2), -1.0f, 1.0f);
}

/* the parameter table: the globals from params.inc, then per pad SOUND LEVEL PAN TUNE DECAY GATE CHOKE */
struct Table {
    ParamDef p[NPARAMS];
    Table()
    {
        int i = 0;
#define P(e, id, name, mn, mx, def, kind) p[i++] = mk(id, name, mn, mx, def, kind);
#include "params.inc"
#undef P
        for (int pad = 0; pad < NPAD; pad++) {
            char id[16], nm[24];
            const char *pn = PAD_NAME[pad];
            static const char *const KID[NPP] = {"sound", "level", "pan", "tune", "decay", "gate", "choke", "tone"};
            static const char *const KNM[NPP] = {"Sound", "Level", "Pan", "Tune", "Decay", "Gate Send", "Choke", "Tone"};
            for (int k = 0; k < NPP; k++) {
                std::snprintf(id, sizeof(id), "p%d_%s", pad + 1, KID[k]);
                std::snprintf(nm, sizeof(nm), "%s %s", pn, KNM[k]);
                float mn = 0, mx = 1, def = 0;
                int kind = C;
                switch (k) {
                case PP_SOUND: mx = (float)(numSounds() - 1); kind = I; break;
                case PP_LEVEL: def = 0.75f; break;
                case PP_PAN: mn = -3; mx = 3; break;
                case PP_TUNE: mn = -12; mx = 12; break;
                case PP_DECAY: def = 1.0f; break;
                case PP_GATE: def = 0.2f; break;
                case PP_CHOKE: mx = 2; kind = I; break;
                case PP_TONE: def = 1.0f; break;
                }
                p[i++] = mk(id, nm, mn, mx, def, kind);
            }
        }
    }
    static ParamDef mk(const char *id, const char *name, float mn, float mx, float def, int kind)
    {
        ParamDef d{};
        std::snprintf(d.id, sizeof(d.id), "%s", id);
        std::snprintf(d.name, sizeof(d.name), "%s", name);
        d.min = mn;
        d.max = mx;
        d.def = def;
        d.kind = kind;
        return d;
    }
};
const Table &table()
{
    static const Table t;
    return t;
}

struct Rng {
    uint32_t s = 0x9e3779b9u;
    float bi()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float)(int32_t)s * (1.0f / 2147483648.0f);
    }
};

struct Sample {
    std::vector<float> d, r;   /* r empty: mono */
    double rate = 48000.0;
    std::string name;
};
struct Embedded {
    const void *data = nullptr;
    size_t bytes = 0;
};
Embedded embedded[NSW];

struct Voice {
    bool on = false;
    int pad = 0;
    std::shared_ptr<const Sample> keep;   /* a user sample stays alive while it plays */
    const float *d = nullptr, *dr = nullptr;   /* dr: the right channel (= d for mono) */
    int n = 0;
    double pos = 0, inc = 1;
    float gL = 0, gR = 0, send = 0;
    float env = 1, envMul = 1;            /* DECAY */
    float lp = 0, lp2 = 0, lpA = 1;       /* dynamics: soft hits darker */
    float fade = 1, fadeMul = 1;          /* a choke or a steal: out in a few ms */
    float age = 0;
    int wait = 0;                         /* samples before it starts (HUMANIZE) */
};

/* a delay line, a power of two long */
struct Line {
    std::vector<float> b;
    int mask = 0, w = 0;
    void init(int n)
    {
        int m = 16;
        while (m < n)
            m <<= 1;
        b.assign((size_t)m, 0.0f);
        mask = m - 1;
        w = 0;
    }
    void push(float x)
    {
        b[(size_t)w] = x;
        w = (w + 1) & mask;
    }
    float tap(int d) const { return b[(size_t)((w - 1 - d) & mask)]; }
    float tapf(float d) const
    {
        int i = (int)d;
        float f = d - (float)i;
        return tap(i) * (1.0f - f) + tap(i + 1) * f;
    }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); }
};

/* GATE '81: a dense 8-line feedback network, a gate that opens with each hit and slams shut (or a plain hall) */
struct GateVerb {
    static constexpr int NL = 8;
    Line pre, l[NL], dif[4];
    int len[NL] = {}, dlen[4] = {};
    float lpS[NL] = {}, fb = 0.8f, damp = 0.3f;
    float gate = 0, hold = 0, det = 0;
    int rearm = 0;
    float energy = 0;
    int quiet = 0;
    bool asleep = true;
    float sr = 48000;
    void init(float rate)
    {
        sr = rate;
        pre.init((int)(0.1f * sr) + 4);
        static const float ms[NL] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f};
        for (int i = 0; i < NL; i++)
            l[i].init((int)(ms[i] * 2.2f * 0.001f * sr) + 8);
        static const float dm[4] = {4.7f, 3.6f, 12.7f, 9.3f};
        for (int i = 0; i < 4; i++) {
            dlen[i] = (int)(dm[i] * 0.001f * sr);
            dif[i].init(dlen[i] + 4);
        }
        clear();
    }
    void clear()
    {
        pre.clear();
        for (auto &x : l)
            x.clear();
        for (auto &x : dif)
            x.clear();
        std::fill(lpS, lpS + NL, 0.0f);
        gate = hold = det = energy = 0;
        rearm = 0;
        quiet = 0;
        asleep = true;
    }
    void setup(float size, float gateMs, bool hall, float tone)
    {
        static const float ms[NL] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f};
        const float sc = 0.45f + 1.7f * size;
        for (int i = 0; i < NL; i++)
            len[i] = std::min(l[i].mask - 2, (int)(ms[i] * sc * 0.001f * sr));
        /* the tail: gated - long and dense, the gate cuts it; hall - its time follows GATE TIME (x4) */
        const float mean = 0.05f * sc;
        const float t60 = hall ? gateMs * 0.004f * (0.6f + size) : 1.4f + 1.6f * size;
        fb = std::pow(10.0f, -3.0f * mean / t60);
        fb = clampf(fb, 0.0f, 0.97f);
        damp = 0.05f + 0.6f * (1.0f - tone);
    }
    /* in: the sum of the sends (mono); the gate's detector listens to it */
    float relMs = 15.0f;
    void run(float in, float preSmp, float gateSmp, bool hall, float &oL, float &oR)
    {
        pre.push(in);
        float x = pre.tap((int)preSmp);
        /* the gate: opens at a hit, stays GATE TIME, closes in ~15 ms */
        /* only a new hit opens it - not the sound's own ringing: the hit must jump well above the recent level, so
           the gate time counts from the hit and the room is cut off then, however long the snare rings */
        const float a = std::fabs(in);
        const bool onset = a > 0.006f && a > det * 2.5f && rearm <= 0;
        /* the level it listens against: follows the peaks up in ~10 ms, falls slowly (~200 ms) - a ringing tail stays
           under it, a new hit jumps over it */
        det = a > det ? det + (a - det) * (1.0f - std::exp(-1.0f / (0.01f * sr))) : det * std::exp(-1.0f / (0.2f * sr));
        if (rearm > 0)
            rearm--;
        if (onset) {
            hold = gateSmp;
            rearm = (int)(0.03f * sr);
        }
        float target = 1.0f;
        if (!hall) {
            if (hold > 0) {
                hold -= 1.0f;
                target = 1.0f;
            } else
                target = 0.0f;
            const float att = 1.0f - std::exp(-1.0f / (0.002f * sr)), rel = 1.0f - std::exp(-1.0f / (relMs * 0.001f * sr));
            gate += (target - gate) * (target > gate ? att : rel);
        } else
            gate = 1.0f;
        /* diffusion: four allpasses */
        for (int i = 0; i < 4; i++) {
            float dv = dif[i].tap(dlen[i]);
            float v = x + 0.62f * dv;
            dif[i].push(v);
            x = dv - 0.62f * v;
        }
        float o[NL];
        for (int i = 0; i < NL; i++) {
            float y = l[i].tap(len[i]);
            lpS[i] += (y - lpS[i]) * (1.0f - damp);
            o[i] = lpS[i];
        }
        /* Hadamard 8 */
        float h[NL];
        for (int i = 0; i < NL; i++)
            h[i] = o[i];
        for (int s = 1; s < NL; s <<= 1)
            for (int i = 0; i < NL; i += s * 2)
                for (int j = i; j < i + s; j++) {
                    float u = h[j], v = h[j + s];
                    h[j] = u + v;
                    h[j + s] = u - v;
                }
        const float nrm = 0.35355339f;
        /* gated: when the gate shuts, the room inside dies too (like a Nonlin): the next hit starts a fresh, clean burst
           instead of opening onto the old tail */
        const float fbNow = hall ? fb : fb * (0.35f + 0.65f * gate);
        for (int i = 0; i < NL; i++)
            l[i].push(h[i] * nrm * fbNow + x * (i & 1 ? 0.5f : -0.5f));
        float L = o[0] + o[2] + o[4] + o[6], R = o[1] + o[3] + o[5] + o[7];
        oL = L * 0.5f * gate;
        oR = R * 0.5f * gate;
        energy = energy * 0.999f + (oL * oL + oR * oR + in * in) * 0.001f;
    }
};
} // namespace

const ParamDef *const PARAMS = table().p;

void setEmbeddedWav(int sw, const void *data, size_t bytes)
{
    if (sw >= 0 && sw < NSW) {
        embedded[sw].data = data;
        embedded[sw].bytes = bytes;
    }
}

bool decodeWav(const void *data, size_t bytes, std::vector<float> &L, std::vector<float> &R, double &rate)
{
    const uint8_t *b = (const uint8_t *)data;
    auto u32 = [&](size_t o) { return (uint32_t)b[o] | (uint32_t)b[o + 1] << 8 | (uint32_t)b[o + 2] << 16 | (uint32_t)b[o + 3] << 24; };
    auto u16 = [&](size_t o) { return (uint16_t)(b[o] | b[o + 1] << 8); };
    if (!b || bytes < 44 || std::memcmp(b, "RIFF", 4) || std::memcmp(b + 8, "WAVE", 4))
        return false;
    int fmt = 0, ch = 0, bits = 0;
    size_t o = 12;
    while (o + 8 <= bytes) {
        const uint32_t len = u32(o + 4);
        const size_t body = o + 8;
        if (!std::memcmp(b + o, "fmt ", 4) && body + 16 <= bytes) {
            fmt = u16(body);
            ch = u16(body + 2);
            rate = (double)u32(body + 4);
            bits = u16(body + 14);
            if (fmt == 0xFFFE && body + 26 <= bytes)
                fmt = u16(body + 24);
        } else if (!std::memcmp(b + o, "data", 4)) {
            if (ch < 1 || ch > 2 || !(fmt == 1 || fmt == 3))
                return false;
            const int bps = bits / 8;
            if (bps < 2 || bps > 4)
                return false;
            const size_t n = std::min<size_t>(len, bytes - body) / (size_t)(bps * ch);
            L.assign(n, 0.0f);
            if (ch == 2)
                R.assign(n, 0.0f);
            else
                R.clear();
            for (size_t i = 0; i < n; i++)
                for (int c = 0; c < ch; c++) {
                    const uint8_t *q = b + body + (i * (size_t)ch + (size_t)c) * (size_t)bps;
                    float v;
                    if (fmt == 3 && bps == 4) {
                        uint32_t u = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16 | (uint32_t)q[3] << 24;
                        std::memcpy(&v, &u, 4);
                    } else if (bps == 2)
                        v = (float)(int16_t)(q[0] | q[1] << 8) / 32768.0f;
                    else if (bps == 3)
                        v = (float)((int32_t)((uint32_t)q[0] << 8 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 24) >> 8) / 8388608.0f;
                    else
                        v = (float)(int32_t)((uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16 | (uint32_t)q[3] << 24) / 2147483648.0f;
                    (c == 0 ? L : R)[i] = std::isfinite(v) ? v : 0.0f;
                }
            return rate > 1000.0 && n > 0;
        }
        o = body + len + (len & 1);
    }
    return false;
}
int paramIndex(const char *id)
{
    for (int i = 0; i < NPARAMS; i++)
        if (!std::strcmp(PARAMS[i].id, id))
            return i;
    return -1;
}

struct Engine::Impl {
    float p[NPARAMS];
    double sr = 48000;
    std::vector<Sample> lib;
    /* the user samples: swapped in from the message thread under a small lock, freed there */
    std::shared_ptr<const Sample> user[NPAD], pend[NPAD];
    bool pendSet[NPAD] = {};
    std::atomic_flag lock = ATOMIC_FLAG_INIT;
    std::vector<std::shared_ptr<const Sample>> grave;
    std::string userName[NPAD];

    static constexpr int NV = 32;
    Voice v[NV];
    float light[NPAD] = {};
    Rng rng;

    /* the sequencer */
    PatternData pat[NPATTERN];
    bool edited[NPATTERN] = {};
    bool run = false, rec = false, wasHost = false;
    double clock = 0;                 /* beats, internal */
    long lastStep = -1;
    int part = MAIN_A, target = 0, curPat = 0, nextPat = -1;
    int stepShown = 0;
    bool led = false;                 /* a host leads: its notes are the steps */
    struct Due { float vel; int wait; };
    swtd::LeadGrid grid;
    swtd::LeadQueue<Due> due;
    struct Now { int at, pad; float vel; int wait; };
    Now nows[128];
    int nnow = 0;
    std::atomic<uint32_t> fired[NPAD] = {};
    long barStart = 0;                /* the global step where the current part began */

    GateVerb gv;
    /* the bus */
    Line tapeL, tapeR;
    float wowPh = 0, flPh = 0, drift = 0, driftTo = 0;
    float toneL = 0, toneR = 0, hissLp = 0, lfPh = 0, lfA = 0, lfB = 0;
    float compEnv = 0;
    float hpL = 0, hpR = 0, hpxL = 0, hpxR = 0;
    /* the hearing protection */
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, dcA = 0.999f, hfL = 0, hfR = 0, hfA = 0.5f, hfEnv = 0;
    static constexpr int LA = 48;
    float laL[LA] = {}, laR[LA] = {};
    int laPos = 0;
    float limG = 1, limT = 1, limRel = 0.0005f, limAtt = 0.2f;
    int idle = 0;

    Impl()
    {
        for (int i = 0; i < NPARAMS; i++)
            p[i] = PARAMS[i].def;
        for (int i = 0; i < NPATTERN; i++)
            presetPattern(i, pat[i]);
    }
    void prepare(double rate)
    {
        sr = rate;
        lib.resize((size_t)numSounds());
        for (int s = 0; s < numSounds(); s++) {
            Sample &q = lib[(size_t)s];
            q.r.clear();
            if (s < NSW) {
                if (!embedded[s].data || !decodeWav(embedded[s].data, embedded[s].bytes, q.d, q.r, q.rate))
                    q.d.clear();
            } else {
                renderSound(s, rate, q.d);
                q.rate = rate;
            }
            if (!q.d.empty()) {   /* (a guard sample at the end for the interpolation) */
                q.d.push_back(0.0f);
                if (!q.r.empty())
                    q.r.push_back(0.0f);
            }
        }
        gv.init((float)rate);
        tapeL.init((int)(0.03 * rate));
        tapeR.init((int)(0.03 * rate));
        dcA = 1.0f - 2.0f * PI * 8.0f / (float)rate;
        hfA = 1.0f - std::exp(-2.0f * PI * 5000.0f / (float)rate);
        reset();
    }
    void reset()
    {
        for (auto &x : v)
            x = Voice();
        gv.clear();
        tapeL.clear();
        tapeR.clear();
        toneL = toneR = hissLp = compEnv = 0;
        hpL = hpR = hpxL = hpxR = 0;
        dcL = dcR = dcxL = dcxR = hfL = hfR = hfEnv = 0;
        std::fill(laL, laL + LA, 0.0f);
        std::fill(laR, laR + LA, 0.0f);
        limG = limT = 1;
    }

    void takePending()
    {
        if (lock.test_and_set(std::memory_order_acquire))
            return;
        for (int i = 0; i < NPAD; i++)
            if (pendSet[i]) {
                user[i].swap(pend[i]);   /* the old one goes back to pend: freed by the message thread */
                pendSet[i] = false;
            }
        lock.clear(std::memory_order_release);
    }

    void trigger(int pad, float vel, int wait = 0)
    {
        if (pad < 0 || pad >= NPAD || vel <= 0.0f)
            return;
        vel = clampf(vel, 0.0f, 1.0f);
        light[pad] = std::max(light[pad], 0.35f + 0.65f * vel);
        const int choke = (int)std::lround(p[padParam(pad, PP_CHOKE)]);
        const float stepFade = std::exp(-1.0f / (0.004f * (float)sr));
        int same = 0;
        for (auto &x : v)
            if (x.on) {
                bool choked = choke > 0 && x.pad != pad && (int)std::lround(p[padParam(x.pad, PP_CHOKE)]) == choke;
                if (x.pad == pad && ++same >= 2)
                    choked = true;   /* at most two of the same pad ring together */
                if (choked)
                    x.fadeMul = stepFade;
            }
        /* a free voice, or the oldest */
        Voice *w = nullptr;
        for (auto &x : v)
            if (!x.on) {
                w = &x;
                break;
            }
        if (!w) {
            w = &v[0];
            for (auto &x : v)
                if (x.age > w->age)
                    w = &x;
        }
        *w = Voice();
        w->on = true;
        w->pad = pad;
        w->wait = wait;
        double rate = sr;
        const Sample *src = nullptr;
        if (user[pad] && !user[pad]->d.empty()) {
            w->keep = user[pad];
            src = w->keep.get();
        } else {
            int s = (int)std::lround(p[padParam(pad, PP_SOUND)]);
            s = std::max(0, std::min(numSounds() - 1, s));
            if (s < (int)lib.size() && !lib[(size_t)s].d.empty())
                src = &lib[(size_t)s];
        }
        if (!src) {
            w->on = false;
            return;
        }
        w->d = src->d.data();
        w->dr = src->r.empty() ? w->d : src->r.data();
        w->n = (int)src->d.size();
        rate = src->rate;
        const float semis = p[padParam(pad, PP_TUNE)] + p[G_PITCH];
        w->inc = rate / sr * std::pow(2.0, semis / 12.0);
        const float lev = p[padParam(pad, PP_LEVEL)];
        const float amp = lev * lev * 1.6f * std::pow(vel, 1.25f) * (0.9f + 0.2f * (rng.bi() * 0.5f + 0.5f) * 0.25f);
        const float pan = clampf(p[padParam(pad, PP_PAN)] / 3.0f, -1.0f, 1.0f);
        const float ang = (pan + 1.0f) * 0.25f * PI;
        w->gL = amp * std::cos(ang) * 1.4142f;
        w->gR = amp * std::sin(ang) * 1.4142f;
        w->send = p[padParam(pad, PP_GATE)];
        const float dec = p[padParam(pad, PP_DECAY)];
        if (dec < 0.999f) {
            const float len = (float)w->n / (float)(w->inc * sr);
            const float tau = 0.012f + len * dec * dec * 0.35f;
            w->envMul = std::exp(-1.0f / (tau * (float)sr));
        }
        /* dynamics: soft hits are darker (the original's dynamic articulation) */
        const float open = 1.0f - p[G_DYN] * (1.0f - vel);
        const float fc = std::min(700.0f * std::pow(28.0f, clampf(open, 0.0f, 1.0f)),
                                  300.0f * std::pow(70.0f, clampf(p[padParam(pad, PP_TONE)], 0.0f, 1.0f)));
        w->lpA = fc > 0.45f * (float)sr ? 1.0f : 1.0f - std::exp(-2.0f * PI * fc / (float)sr);
    }

    int slotNow = 0;
    PartSeq &slotSeq(int slot) { return pat[slot < 4 ? curPat : NPATTERN - 4 + slot / 4].part[slot & 3]; }
    bool hostHit(int pad, int slot, double beats)
    {
        if (pad < 0 || pad >= NPAD || slot < 0 || slot >= 16)
            return false;
        const PartSeq &q = slotSeq(slot);
        const int len = std::max(1, (int)q.length);
        const int at = grid.place(slot, std::max(16, swtd::leadRound(16, len)), beats, [&](int k) { return q.v[pad][k % len] != 0; });
        if (at < 0)
            return false;
        slotNow = slot;
        part = slot & 3;
        float v = q.v[pad][at % len] / 127.0f;
        int wait = 0;
        const float hu = p[G_HUMAN];
        if (hu > 0.001f) {
            v = clampf(v * (1.0f - 0.25f * hu * (rng.bi() * 0.5f + 0.5f)), 0.05f, 1.0f);
            wait = (int)((rng.bi() * 0.5f + 0.5f) * hu * 0.012f * (float)sr);
        }
        due.push(stepBeat(swtd::LeadGrid::sixteenth(beats)), pad, {v, wait});
        return true;
    }

    /* the sequencer's step: play it (or record into it) */
    int partLen(int pt) const { return std::max(1, (int)pat[curPat].part[pt].length); }
    void playStep(long g)
    {
        /* where we are in the current part */
        long rel = g - barStart;
        int len = partLen(part);
        if (rel >= len) {
            /* the end of the part: the fill gives way to its main, a new pattern comes in */
            if (part >= FILL_A)
                part = target;
            if (nextPat >= 0) {
                curPat = nextPat;
                nextPat = -1;
            }
            barStart = g;
            rel = 0;
            len = partLen(part);
        }
        const int s = (int)(rel % len);
        stepShown = s;
        const PartSeq &q = pat[curPat].part[part];
        const float hu = p[G_HUMAN];
        for (int pad = 0; pad < NPAD; pad++)
            if (q.v[pad][s]) {
                float v = q.v[pad][s] / 127.0f;
                int wait = 0;
                if (hu > 0.001f) {   /* a drummer: a few ms late now and then, never two hits alike */
                    v = clampf(v * (1.0f - 0.25f * hu * (rng.bi() * 0.5f + 0.5f)), 0.05f, 1.0f);
                    wait = (int)((rng.bi() * 0.5f + 0.5f) * hu * 0.012f * (float)sr);
                }
                fired[pad].fetch_add(1, std::memory_order_relaxed);
                trigger(pad, v, wait);
            }
    }
    double stepBeat(long g) const   /* the beat a step plays on, with the swing */
    {
        const float sw = 0.5f + 0.25f * clampf(p[G_SWING], 0.0f, 1.0f);
        double b = (double)g * 0.25;
        if (g & 1)
            b += (sw - 0.5f) * 0.5;
        return b;
    }

    long nowStep = 0;
    double nowBeat = 0;
    void sequence(int n, const Transport &t, int &firstAt, long &firstStep, int lim[], long stp[], int &cnt)
    {
        (void)firstAt;
        (void)firstStep;
        cnt = 0;
        const bool host = t.hostRunning;
        nnow = 0;
        if (led && host) {
            const double bps = std::max(1.0, t.bpm) / 60.0 / sr;
            if (!wasHost)
                part = target;
            wasHost = run = true;
            nowBeat = t.ppq;
            due.take(t.ppq + bps * n - 1.0e-9, [&](double at, int pad, const Due &h) {
                if (nnow < 128)
                    nows[nnow++] = {std::max(0, std::min(n - 1, (int)((at - t.ppq) / bps))), pad, h.vel, h.wait};
            });
            const long here = swtd::LeadGrid::sixteenth(t.ppq);
            const int slot = slotNow, len = std::max(1, (int)slotSeq(slot).length);
            const int at = grid.pos(slot, std::max(16, swtd::leadRound(16, len)), here) % len;
            stepShown = at;
            barStart = here - at;
            lastStep = nowStep = here;
            return;
        }
        due.clear();
        if (p[G_SEQ] > 0.5f) {   /* MIDI: the host's notes play the pads, the own sequencer rests */
            run = false;
            wasHost = host;
            return;
        }
        double bpm = host ? t.bpm : (double)p[G_TEMPO];
        if (!(bpm > 1.0))
            bpm = 120.0;
        const double beatsPerSmp = bpm / 60.0 / sr;
        double b0;
        if (host) {
            if (!wasHost) {   /* the host starts: from its position */
                run = true;
                part = target;
                barStart = (long)std::floor(t.ppq * 4.0 + 1e-6);
                barStart -= barStart % std::max(1, partLen(part));
                lastStep = (long)std::floor(t.ppq * 4.0 - 1e-6) - 1;
            }
            b0 = t.ppq;
        } else {
            if (wasHost) {
                run = false;
            }
            if (!run) {
                wasHost = host;
                return;
            }
            b0 = clock;
            clock += beatsPerSmp * n;
        }
        wasHost = host;
        if (!run)
            return;
        nowBeat = b0;
        const double b1 = b0 + beatsPerSmp * n;
        /* every step whose (swung) beat falls in [b0, b1) */
        const long here = (long)std::floor(b0 * 4.0);
        if (here < lastStep - 1 || here > lastStep + 64) {
            /* the host jumped - backwards when it loops a bar (FL Studio's pattern mode), or somewhere else: go on from
               here, the pattern lined up with the host's bars */
            lastStep = here - 1;
            const int len = std::max(1, partLen(part));
            barStart = here - (((here % len) + len) % len);
        }
        long g = here - 1;
        if (g <= lastStep)
            g = lastStep + 1;
        for (; cnt < 64; g++) {
            const double sb = stepBeat(g);
            if (sb >= b1)
                break;
            if (sb < b0 - 1e-9) {
                lastStep = g;
                continue;
            }
            lim[cnt] = std::max(0, std::min(n - 1, (int)((sb - b0) / beatsPerSmp)));
            stp[cnt++] = g;
            lastStep = g;
        }
        nowStep = (long)std::floor(b0 * 4.0);
    }

    void recordHit(int pad, float vel)
    {
        if (!(rec && run))
            return;
        const int q = (int)std::lround(p[G_QUANT]) == 0 ? 2 : 1;
        /* the nearest grid step to now */
        const double beat = nowBeat;
        long g = (long)std::floor(beat * 4.0 / q + 0.5) * q;
        long rel = g - barStart;
        const int len = partLen(part);
        int s = (int)(((rel % len) + len) % len);
        pat[curPat].part[part].v[pad][s] = (uint8_t)std::max(1, std::min(127, (int)std::lround(vel * 127.0f)));
        edited[curPat] = true;
        /* the step just passed is recorded, not doubled now: if it lies ahead, it plays by itself */
    }

    void render(float *L, float *R, int n, const Transport &t, float *const *split)
    {
        takePending();
        const int pp = (int)std::lround(p[G_PATTERN]);
        if (pp != curPat && pp >= 0 && pp < NPATTERN) {
            if (run && !led)
                nextPat = pp;
            else
                curPat = pp;
        }
        int lim[64];
        long stp[64];
        int cnt = 0, fa = 0;
        long fs = 0;
        sequence(n, t, fa, fs, lim, stp, cnt);

        const bool hall = p[R_MODE] > 0.5f;
        gv.setup(p[R_SIZE], p[R_GATE], hall, p[R_TONE]);
        gv.relMs = 8.0f + 200.0f * p[R_REL] * p[R_REL];
        const float preS = clampf(p[R_PRE], 0, 80) * 0.001f * (float)sr;
        const float gateS = p[R_GATE] * 0.001f * (float)sr;
        /* gated: a burst as loud as the drum itself (the 80s sound), the hall sits lower */
        const float wet = p[R_MIX] * (hall ? 1.1f : 3.5f);
        const float vol = p[G_VOLUME] * p[G_VOLUME] * 1.2f;
        const bool doSplit = split && p[G_OUTS] > 0.5f;
        const float tape = p[T_TAPE], drive = p[T_DRIVE], punch = p[T_PUNCH];
        const float tcut = 2200.0f * std::pow(9.0f, p[T_TONE]) * (1.0f - 0.3f * tape) + 0.0f;
        const float tA = 1.0f - std::exp(-2.0f * PI * std::min(tcut, 0.45f * (float)sr) / (float)sr);
        const float dg = 1.0f + drive * 5.0f;
        const float dMake = 1.0f / ftanh(dg * 0.5f) * 0.5f;
        const float cAtt = std::exp(-1.0f / (0.008f * (float)sr)), cRel = std::exp(-1.0f / (0.14f * (float)sr));
        const float cThr = 0.6f - 0.5f * punch, cRatio = 1.0f + 5.0f * punch;
        const float hpA = std::exp(-2.0f * PI * 28.0f / (float)sr);
        const float hissAmt = p[T_HISS], lofi = p[T_LOFI], wid = p[G_WIDTH] * 2.0f;
        const float lfRate = 44100.0f * std::pow(0.24f, lofi);              /* 44.1 kHz .. ~10.6 kHz */
        const float lfStep = std::min(1.0f, lfRate / (float)sr);
        const float lfQ = std::pow(2.0f, 15.0f - 8.0f * lofi);              /* 16 .. 8 bits */
        bool any = false;
        int si = 0;
        for (int i = 0; i < n; i++) {
            while (si < cnt && lim[si] <= i)
                playStep(stp[si++]);
            for (int k = 0; k < nnow; k++)
                if (nows[k].at == i) {
                    fired[nows[k].pad].fetch_add(1, std::memory_order_relaxed);
                    trigger(nows[k].pad, nows[k].vel, nows[k].wait);
                }
            float a = 0, b = 0, send = 0;
            for (auto &x : v) {
                if (!x.on)
                    continue;
                any = true;
                if (x.wait > 0) {
                    x.wait--;
                    continue;
                }
                const int ip = (int)x.pos;
                if (ip >= x.n - 1 || x.fade < 0.0005f || x.env < 0.0002f) {
                    x.on = false;
                    x.keep.reset();
                    continue;
                }
                const float f = (float)(x.pos - ip);
                float s = x.d[ip] + (x.d[ip + 1] - x.d[ip]) * f;
                float s2 = x.dr[ip] + (x.dr[ip + 1] - x.dr[ip]) * f;
                x.lp += (s - x.lp) * x.lpA;
                x.lp2 += (s2 - x.lp2) * x.lpA;
                const float amp = x.env * x.fade;
                s = x.lp * amp;
                s2 = x.lp2 * amp;
                x.env *= x.envMul;
                x.fade *= x.fadeMul;
                x.pos += x.inc;
                x.age += 1;
                const float sl = s * x.gL, sr2 = s2 * x.gR;
                if (doSplit && split[2 * x.pad]) {
                    split[2 * x.pad][i] += sl * vol;
                    split[2 * x.pad + 1][i] += sr2 * vol;
                } else {
                    a += sl;
                    b += sr2;
                }
                send += (x.gL * s + x.gR * s2) * 0.5f * x.send;
            }
            /* GATE '81 */
            if (any || !gv.asleep) {
                gv.asleep = false;
                float wl, wr;
                gv.run(send, preS, gateS, hall, wl, wr);
                a += wl * wet;
                b += wr * wet;
            }
            /* the bus: drive, punch, tape */
            if (drive > 0.001f) {
                a = ftanh(a * dg * 0.5f) * dMake * 2.0f;
                b = ftanh(b * dg * 0.5f) * dMake * 2.0f;
            }
            if (punch > 0.001f) {
                const float lev = std::max(std::fabs(a), std::fabs(b));
                compEnv = lev > compEnv ? cAtt * compEnv + (1 - cAtt) * lev : cRel * compEnv + (1 - cRel) * lev;
                float g = 1.0f;
                if (compEnv > cThr)
                    g = std::pow(cThr / compEnv, 1.0f - 1.0f / cRatio);
                g *= 1.0f + punch * 0.9f;   /* the make-up */
                a *= g;
                b *= g;
            }
            if (tape > 0.001f) {
                wowPh += 0.55f / (float)sr;
                flPh += 6.8f / (float)sr;
                if (wowPh > 1)
                    wowPh -= 1;
                if (flPh > 1)
                    flPh -= 1;
                if (((i + (int)idle) & 1023) == 0)
                    driftTo = rng.bi();
                drift += (driftTo - drift) * 0.00002f;
                const float dms = 4.0f + tape * (1.6f * std::sin(2 * PI * wowPh) + 0.9f * drift) +
                                  tape * 0.18f * std::sin(2 * PI * flPh);
                const float ds = std::max(1.0f, dms * 0.001f * (float)sr);
                tapeL.push(a);
                tapeR.push(b);
                const float wa = tapeL.tapf(ds), wb = tapeR.tapf(ds);
                const float mix = std::min(1.0f, tape * 2.5f);
                a = a + (wa - a) * mix;
                b = b + (wb - b) * mix;
                a = ftanh(a * (1.0f + tape)) / (1.0f + tape * 0.4f);
                b = ftanh(b * (1.0f + tape)) / (1.0f + tape * 0.4f);
            }
            if (hissAmt > 0.001f) {
                hissLp += (rng.bi() - hissLp) * 0.35f;
                a += hissLp * hissAmt * 0.006f;
                b += hissLp * hissAmt * 0.0055f;
            }
            if (lofi > 0.001f) {   /* the 80s sampler: held samples at a lower rate, fewer bits */
                lfPh += lfStep;
                if (lfPh >= 1.0f) {
                    lfPh -= 1.0f;
                    lfA = std::round(a * lfQ) / lfQ;
                    lfB = std::round(b * lfQ) / lfQ;
                }
                a = a + (lfA - a) * std::min(1.0f, lofi * 3.0f);
                b = b + (lfB - b) * std::min(1.0f, lofi * 3.0f);
            }
            {   /* the width */
                const float m = (a + b) * 0.5f, sd = (a - b) * 0.5f * wid;
                a = m + sd;
                b = m - sd;
            }
            toneL += (a - toneL) * tA;
            toneR += (b - toneR) * tA;
            a = toneL;
            b = toneR;
            /* rumble out */
            float ya = hpA * (hpL + a - hpxL);
            hpxL = a;
            hpL = ya;
            float yb = hpA * (hpR + b - hpxR);
            hpxR = b;
            hpR = yb;
            a = ya * vol;
            b = yb * vol;
            guard(a, b);
            L[i] = a;
            R[i] = b;
        }
        while (si < cnt)
            playStep(stp[si++]);
        for (auto &l : light)
            l *= std::pow(0.5f, (float)n / (0.09f * (float)sr));
        if (!any && !gv.asleep) {
            if (gv.energy < 1e-9f) {
                if (++gv.quiet > (int)(0.5 * sr / std::max(1, n))) {
                    gv.clear();
                }
            } else
                gv.quiet = 0;
        }
        idle += n;
    }
    /* hearing protection: DC out, shrill highs ridden down, a ceiling at -3 dBFS */
    void guard(float &a, float &b)
    {
        float ya = dcA * (dcL + a - dcxL);
        dcxL = a;
        dcL = ya;
        float yb = dcA * (dcR + b - dcxR);
        dcxR = b;
        dcR = yb;
        hfL += hfA * (ya - hfL);
        hfR += hfA * (yb - hfR);
        float hl = ya - hfL, hr = yb - hfR;
        float hlev = std::max(std::fabs(hl), std::fabs(hr));
        hfEnv = hlev > hfEnv ? hfEnv + 0.01f * (hlev - hfEnv) : hfEnv * 0.9995f;
        float hg = hfEnv > 0.3f ? 0.3f / hfEnv : 1.0f;
        ya = hfL + hl * hg;
        yb = hfR + hr * hg;
        const float LIM = 0.62f, KNEE = 0.6f, CEIL = 0.7071f;
        float pk = std::max(std::fabs(ya), std::fabs(yb));
        const float need = pk > LIM ? LIM / pk : 1.0f;
        limT = need < limT ? need : limT + (1.0f - limT) * limRel;
        limG += (limT - limG) * limAtt;
        const float da = laL[laPos], db = laR[laPos];
        laL[laPos] = ya;
        laR[laPos] = yb;
        if (++laPos >= LA)
            laPos = 0;
        ya = da * limG;
        yb = db * limG;
        auto soft = [&](float x) {
            float ax = std::fabs(x);
            if (ax < KNEE)
                return x;
            float y = KNEE + (CEIL - KNEE) * ftanh((ax - KNEE) / (CEIL - KNEE));
            return x < 0.0f ? -y : y;
        };
        ya = soft(ya);
        yb = soft(yb);
        if (!std::isfinite(ya) || !std::isfinite(yb)) {
            ya = yb = 0.0f;
            reset();
        }
        a = ya;
        b = yb;
    }
};

Engine::Engine() : d(new Impl) {}
Engine::~Engine() = default;
void Engine::prepare(double sr, int) { d->prepare(sr); }
void Engine::reset() { d->reset(); }
void Engine::setParam(int i, float x)
{
    if (i >= 0 && i < NPARAMS && std::isfinite(x))
        d->p[i] = clampf(x, PARAMS[i].min, PARAMS[i].max);
}
float Engine::param(int i) const { return i >= 0 && i < NPARAMS ? d->p[i] : 0.0f; }
void Engine::setSample(int pad, const std::vector<float> &mono, double rate, const std::string &name)
{
    if (pad < 0 || pad >= NPAD)
        return;
    std::shared_ptr<const Sample> s;
    if (!mono.empty()) {
        auto ns = std::make_shared<Sample>();
        ns->d = mono;
        ns->d.push_back(0.0f);   /* (user samples arrive folded to mono) */
        ns->rate = rate > 1000 ? rate : 48000.0;
        ns->name = name;
        s = ns;
    }
    while (d->lock.test_and_set(std::memory_order_acquire)) {
    }
    d->pend[pad] = s;   /* (what was pending before is let go here, on this thread) */
    d->pendSet[pad] = true;
    d->lock.clear(std::memory_order_release);
    d->userName[pad] = mono.empty() ? std::string() : name;
}
const std::string &Engine::sampleName(int pad) const
{
    static const std::string none;
    return pad >= 0 && pad < NPAD ? d->userName[pad] : none;
}
void Engine::hit(int pad, float vel)
{
    d->trigger(pad, vel);
    d->recordHit(pad, vel);
}
void Engine::noteOn(int note, float vel) { hit(padForNote(note), vel); }
void Engine::allOff()
{
    for (auto &x : d->v)
        x.fadeMul = std::exp(-1.0f / (0.005f * (float)d->sr));
}
void Engine::lead(bool on)
{
    if (on && !d->led) {
        d->grid = {};
        d->slotNow = d->part;
    }
    if (!on && d->led) {
        d->due.clear();
        d->run = false;
        d->part = d->part < FILL_A ? d->part : d->target;
        d->wasHost = false;
    }
    d->led = on;
}
bool Engine::hostHit(int pad, int slot, double beats) { return d->led && d->hostHit(pad, slot, beats); }
PartSeq *Engine::slotPart(int slot, int *pi)
{
    if (slot < 0 || slot >= 16)
        return nullptr;
    if (pi)
        *pi = slot < 4 ? d->curPat : NPATTERN - 4 + slot / 4;
    return &d->slotSeq(slot);
}
uint32_t Engine::firedNum(int pad) const { return pad >= 0 && pad < NPAD ? d->fired[pad].load() : 0; }
void Engine::markEdited(int i, bool on) { if (i >= 0 && i < NPATTERN) d->edited[i] = on; }
void Engine::play(bool on)
{
    if (on && !d->run) {
        d->clock = 0;
        d->lastStep = -1;
        d->barStart = 0;
        d->part = d->target;
    }
    d->run = on;
    if (!on)
        d->rec = false;
}
bool Engine::playing() const { return d->run; }
void Engine::setRecord(bool on) { d->rec = on; }
bool Engine::recording() const { return d->rec; }
void Engine::selectPart(int ab)
{
    ab = ab ? 1 : 0;
    if (!d->run) {
        d->target = ab;
        d->part = ab;
        return;
    }
    if (ab == d->target && d->part < FILL_A)
        return;
    /* the fill of what plays, then the other main */
    if (d->part < FILL_A)
        d->part = FILL_A + d->part;
    d->target = ab;
}
void Engine::fill()
{
    if (!d->run) {
        d->part = FILL_A + d->target;   /* (shown and edited until A or B) */
        return;
    }
    if (d->part < FILL_A)
        d->part = FILL_A + d->part;
}
int Engine::currentPart() const { return d->part; }
int Engine::editPart() const { return d->part; }
int Engine::currentStep() const { return d->stepShown; }
int Engine::queuedPart() const { return d->part >= FILL_A ? d->target : -1; }
PatternData &Engine::pattern(int i) { return d->pat[std::max(0, std::min(NPATTERN - 1, i))]; }
bool Engine::userEdited(int i) const { return i >= 0 && i < NPATTERN && d->edited[i]; }
void Engine::copyToUser(int from, int to)
{
    if (from < 0 || from >= NPATTERN || to < 0 || to >= NPATTERN)
        return;
    d->pat[to] = d->pat[from];
    d->edited[to] = true;
}
void Engine::clearTrack(int pt, int part, int pad)
{
    if (pt < 0 || pt >= NPATTERN || part < 0 || part >= NPART || pad < 0 || pad >= NPAD)
        return;
    std::memset(d->pat[pt].part[part].v[pad], 0, NSTEP);
    d->edited[pt] = true;
}
void Engine::clearPart(int pt, int part)
{
    if (pt < 0 || pt >= NPATTERN || part < 0 || part >= NPART)
        return;
    uint8_t len = d->pat[pt].part[part].length;
    d->pat[pt].part[part] = PartSeq();
    d->pat[pt].part[part].length = len;
    d->edited[pt] = true;
}
void Engine::setLength(int pt, int part, int steps)
{
    if (pt < 0 || pt >= NPATTERN || part < 0 || part >= NPART)
        return;
    d->pat[pt].part[part].length = (uint8_t)std::max(1, std::min(NSTEP, steps));
    d->edited[pt] = true;
}
void Engine::render(float *L, float *R, int n, const Transport &t, float *const *split)
{
    d->render(L, R, n, t, split);
}
float Engine::padLight(int pad) const { return pad >= 0 && pad < NPAD ? d->light[pad] : 0.0f; }
bool Engine::sleeping() const
{
    for (auto &x : d->v)
        if (x.on)
            return false;
    return d->gv.asleep && !d->run;
}
int Engine::latency() const { return Impl::LA; }

void paramText(int i, float v, char *out, int n)
{
    if (i < 0 || i >= NPARAMS)
        return;
    const ParamDef &pd = PARAMS[i];
    if (i >= NGLOBAL) {
        const int k = (i - NGLOBAL) % NPP;
        switch (k) {
        case PP_SOUND: std::snprintf(out, (size_t)n, "%s", soundName((int)std::lround(v))); return;
        case PP_LEVEL: std::snprintf(out, (size_t)n, "%02d", (int)std::lround(v * 99.0f)); return;
        case PP_PAN: {
            int q = (int)std::lround(v);
            if (q == 0)
                std::snprintf(out, (size_t)n, "C");
            else
                std::snprintf(out, (size_t)n, "%c%d", q < 0 ? 'L' : 'R', std::abs(q));
            return;
        }
        case PP_TUNE: std::snprintf(out, (size_t)n, "%+.1f st", v); return;
        case PP_CHOKE: std::snprintf(out, (size_t)n, "%s", (int)std::lround(v) == 0 ? "OFF" : ((int)std::lround(v) == 1 ? "HATS" : "GROUP 2")); return;
        default: std::snprintf(out, (size_t)n, "%02d", (int)std::lround(v * 99.0f)); return;
        }
    }
    switch (i) {
    case G_TEMPO: std::snprintf(out, (size_t)n, "%d BPM", (int)std::lround(v)); return;
    case G_SWING: std::snprintf(out, (size_t)n, "%d %%", (int)std::lround(50.0f + 25.0f * v)); return;
    case G_QUANT: std::snprintf(out, (size_t)n, "%s", std::lround(v) == 0 ? "1/8" : "1/16"); return;
    case G_PATTERN: {
        int q = (int)std::lround(v);
        std::snprintf(out, (size_t)n, "%c%02d", q < NUSER0 ? 'P' : 'U', q % NUSER0);
        return;
    }
    case G_PITCH: std::snprintf(out, (size_t)n, "%+.1f st", v); return;
    case R_MODE: std::snprintf(out, (size_t)n, "%s", v > 0.5f ? "HALL" : "GATED"); return;
    case R_GATE: case R_PRE: std::snprintf(out, (size_t)n, "%d ms", (int)std::lround(v)); return;
    case G_OUTS: std::snprintf(out, (size_t)n, "%s", v > 0.5f ? "SPLIT" : "MIX"); return;
    case G_SEQ: std::snprintf(out, (size_t)n, "%s", v > 0.5f ? "MIDI" : "INT"); return;
    default: break;
    }
    if (pd.kind == S)
        std::snprintf(out, (size_t)n, "%s", v > 0.5f ? "ON" : "OFF");
    else
        std::snprintf(out, (size_t)n, "%02d", (int)std::lround((v - pd.min) / (pd.max - pd.min) * 99.0f));
}
} // namespace dw
