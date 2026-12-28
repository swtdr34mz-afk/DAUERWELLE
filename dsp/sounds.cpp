/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* DAUERWELLE's sound library: every sound is synthesized here, once, when the plugin starts (at the host's rate).
 * The models: a pitched sine body with a pitch envelope and a click (kicks), drum membranes as a few tuned modes with
 * a falling pitch and a stick noise (snares, toms, congas), bursts of band-passed noise (claps), six square
 * oscillators at inharmonic ratios through band-pass and high-pass filters (hats, cymbals, cowbell), resonators
 * (rims, claves) and a few 80s extras (the orchestra hit, the laser). Each sound is a little different on purpose -
 * no two analog voices of that time sounded alike. */
#include "dauerwelle.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace dw
{
namespace
{
constexpr double PI = 3.14159265358979323846;

struct R {
    uint32_t s;
    explicit R(uint32_t seed) : s(seed * 2654435761u + 12345u) {}
    double n()   /* -1..1 */
    {
        s = s * 1664525u + 1013904223u;
        return (double)(int32_t)s / 2147483648.0;
    }
};
/* a state-variable filter (double, for the offline render) */
struct F {
    double s1 = 0, s2 = 0, g = 0, k = 1;
    void set(double f, double q, double sr)
    {
        f = std::min(f, sr * 0.45);
        g = std::tan(PI * f / sr);
        k = 1.0 / q;
    }
    void tick(double x, double &lp, double &bp, double &hp)
    {
        double a1 = 1.0 / (1.0 + g * (g + k));
        hp = (x - (g + k) * s1 - s2) * a1;
        double v1 = g * hp;
        bp = v1 + s1;
        s1 = bp + v1;
        double v2 = g * bp;
        lp = v2 + s2;
        s2 = lp + v2;
    }
    double lp(double x) { double a, b, c; tick(x, a, b, c); return a; }
    double bp(double x) { double a, b, c; tick(x, a, b, c); return b; }
    double hp(double x) { double a, b, c; tick(x, a, b, c); return c; }
};
inline double ex(double t, double tau) { return std::exp(-t / std::max(1e-6, tau)); }
inline double sat(double x, double d) { return std::tanh(x * d) / std::tanh(d); }

/* the six square oscillators of the metal sounds (the classic inharmonic set, scaled by base) */
struct Metal {
    double ph[6] = {}, f[6];
    /* start: where the squares begin, in samples */
    explicit Metal(double base, double start = 0.0, double sr = 1.0)
    {
        static const double rat[6] = {1.0, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637};
        for (int i = 0; i < 6; i++) {
            f[i] = base * rat[i];
            ph[i] = start * f[i] / sr;
        }
    }
    double tick(double sr)
    {
        double y = 0;
        for (int i = 0; i < 6; i++) {
            ph[i] += f[i] / sr;
            ph[i] -= std::floor(ph[i]);
            y += ph[i] < 0.5 ? 1.0 : -1.0;
        }
        return y / 6.0;
    }
};

enum Model { KICK, SNARE, CLAP, HAT, TOM, ETOM, CYM, COWB, TAMB, SHAKE, CONGA, RES, ORCH, ZAP, SNAP };
struct Spec {
    const char *name, *group;
    Model m;
    double f;       /* the main frequency */
    double dec;     /* the main decay (s) */
    double a, b, c; /* the model's own */
    int crush;      /* 0, or the bits of a lo-fi copy */
};
/* a, b, c - KICK: pitch sweep (octaves), sweep time, click; SNARE: noise level, noise decay, gated tail;
   TOM: drop (fraction), noise, second mode; CYM: high-pass, ping, noise; CLAP: bursts, spread, tail */
const Spec SND[] = {
    {"KICK 80",       "KICK",   KICK,  54, 0.34, 1.6, 0.030, 0.55, 0},
    {"KICK FAT",      "KICK",   KICK,  48, 0.62, 1.9, 0.040, 0.45, 0},
    {"KICK PUNCH",    "KICK",   KICK,  60, 0.24, 2.3, 0.018, 0.9, 0},
    {"KICK BOOM",     "KICK",   KICK,  44, 1.25, 1.4, 0.060, 0.30, 0},
    {"KICK STADIUM",  "KICK",   KICK,  58, 0.42, 1.2, 0.022, 1.2, 0},
    {"KICK LOFI",     "KICK",   KICK,  52, 0.40, 1.7, 0.030, 0.6, 8},
    {"SNARE 80",      "SNARE",  SNARE, 186, 0.16, 0.85, 0.20, 0.0, 0},
    {"SNARE FAT",     "SNARE",  SNARE, 162, 0.22, 1.0, 0.34, 0.0, 0},
    {"SNARE GATED",   "SNARE",  SNARE, 175, 0.18, 1.05, 0.55, 0.34, 0},
    {"SNARE PICCOLO", "SNARE",  SNARE, 262, 0.10, 0.75, 0.14, 0.0, 0},
    {"SNARE CRACK",   "SNARE",  SNARE, 205, 0.12, 1.1, 0.18, 0.0, 0},
    {"SNARE VAPOR",   "SNARE",  SNARE, 150, 0.24, 0.9, 0.42, 0.0, 10},
    {"CLAP 80",       "CLAP",   CLAP,  1150, 0.20, 4, 0.0095, 0.8, 0},
    {"CLAP BIG",      "CLAP",   CLAP,  980, 0.42, 5, 0.0120, 1.0, 0},
    {"SNAP",          "CLAP",   SNAP,  2400, 0.05, 0, 0, 0, 0},
    {"RIMSHOT",       "PERC",   RES,   1720, 0.035, 460, 0.6, 0, 0},
    {"CL HAT",        "HAT",    HAT,   410, 0.055, 7200, 0, 0.35, 0},
    {"PD HAT",        "HAT",    HAT,   400, 0.10, 6200, 0, 0.45, 0},
    {"OP HAT",        "HAT",    HAT,   405, 0.48, 7000, 0, 0.35, 0},
    {"HAT LOFI",      "HAT",    HAT,   390, 0.07, 5200, 0, 0.5, 6},
    {"TOM DRAMA HI",  "TOM",    TOM,   218, 0.72, 0.16, 0.30, 1.59, 0},
    {"TOM DRAMA MID", "TOM",    TOM,   158, 0.82, 0.17, 0.30, 1.59, 0},
    {"TOM DRAMA LO",  "TOM",    TOM,   114, 0.95, 0.18, 0.32, 1.59, 0},
    {"TOM DRAMA FLR", "TOM",    TOM,   82,  1.15, 0.19, 0.34, 1.59, 0},
    {"HEX TOM HI",    "TOM",    ETOM,  210, 0.45, 0.85, 0.25, 0, 0},
    {"HEX TOM MID",   "TOM",    ETOM,  145, 0.52, 0.85, 0.25, 0, 0},
    {"HEX TOM LO",    "TOM",    ETOM,  98,  0.62, 0.9, 0.25, 0, 0},
    {"CRASH",         "CYMBAL", CYM,   470, 1.9, 4200, 0.0, 0.55, 0},
    {"RIDE",          "CYMBAL", CYM,   560, 1.5, 5200, 0.5, 0.25, 0},
    {"RIDE BELL",     "CYMBAL", CYM,   780, 1.1, 2400, 1.0, 0.10, 0},
    {"COWBELL",       "PERC",   COWB,  540, 0.30, 0, 0, 0, 0},
    {"TAMBOURINE",    "PERC",   TAMB,  0, 0.22, 0, 0, 0, 0},
    {"SHAKER",        "PERC",   SHAKE, 0, 0.12, 0, 0, 0, 0},
    {"CONGA HI",      "PERC",   CONGA, 330, 0.22, 0, 0, 0, 0},
    {"CONGA LO",      "PERC",   CONGA, 215, 0.30, 0, 0, 0, 0},
    {"CLAVE",         "PERC",   RES,   2480, 0.045, 0, 0.0, 0, 0},
    {"ORCH HIT",      "FX",     ORCH,  261.6, 0.55, 0, 0, 0, 0},
    {"LASER ZAP",     "FX",     ZAP,   2800, 0.30, 0, 0, 0, 0},
    {"TOM SWEEP",     "FX",     ETOM,  320, 0.70, 2.2, 0.1, 0, 0},
};
constexpr int NS = (int)(sizeof(SND) / sizeof(SND[0]));


/* an RBJ biquad (double, offline) */
struct BQ {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void set(int type, double f, double q, double db, double sr)   /* 0 peak, 1 low shelf, 2 high shelf, 3 hp */
    {
        double A = std::pow(10.0, db / 40.0), w = 2 * PI * std::min(f, sr * 0.45) / sr, cw = std::cos(w), sw = std::sin(w);
        double al = sw / (2 * q), a0;
        if (type == 0) {
            b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A;
        } else if (type == 3) {
            b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al;
        } else {
            double sA = 2 * std::sqrt(A) * al, s = type == 1 ? -1 : 1;
            b0 = A * ((A + 1) + s * (A - 1) * cw + sA);
            b1 = -2 * s * A * ((A - 1) + s * (A + 1) * cw);
            b2 = A * ((A + 1) + s * (A - 1) * cw - sA);
            a0 = (A + 1) - s * (A - 1) * cw + sA;
            a1 = 2 * s * ((A - 1) - s * (A + 1) * cw);
            a2 = (A + 1) - s * (A - 1) * cw - sA;
        }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    double tick(double x)
    {
        double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};
/* the studio chain every sound goes through once: what the engineers of the time did to these machines' thin
   outputs - EQ, tape-like saturation, parallel compression, a little more attack - so each pad is mix-ready */
struct Strip {
    struct E { int type; double f, q, db; };
    E eq[4];
    double drive, pcomp, punch;
};
Strip stripFor(const char *g)
{
    if (!std::strcmp(g, "KICK"))
        return {{{1, 58, 0.7, 5.0}, {0, 360, 1.1, -4.0}, {0, 3600, 1.4, 3.5}, {3, 24, 0.7, 0}}, 2.2, 0.55, 0.5};
    if (!std::strcmp(g, "SNARE"))
        return {{{0, 210, 1.0, 3.0}, {0, 520, 1.3, -2.5}, {2, 7800, 0.7, 4.5}, {3, 90, 0.7, 0}}, 1.9, 0.6, 0.45};
    if (!std::strcmp(g, "CLAP"))
        return {{{0, 900, 1.0, 1.5}, {0, 2600, 1.6, -1.5}, {2, 7000, 0.7, 3.5}, {3, 160, 0.7, 0}}, 1.5, 0.5, 0.3};
    if (!std::strcmp(g, "TOM"))
        return {{{1, 110, 0.7, 4.0}, {0, 420, 1.2, -3.5}, {0, 4200, 1.3, 3.5}, {3, 40, 0.7, 0}}, 2.0, 0.6, 0.5};
    if (!std::strcmp(g, "HAT") || !std::strcmp(g, "CYMBAL"))
        return {{{0, 4200, 1.8, -2.5}, {2, 11000, 0.7, 2.5}, {0, 1000, 1, 0}, {3, 320, 0.7, 0}}, 1.15, 0.2, 0.15};
    if (!std::strcmp(g, "PERC"))
        return {{{0, 300, 1, 1.5}, {2, 9000, 0.7, 2.0}, {0, 1000, 1, 0}, {3, 80, 0.7, 0}}, 1.4, 0.35, 0.3};
    return {{{1, 90, 0.7, 2.0}, {2, 8000, 0.7, 2.0}, {0, 1000, 1, 0}, {3, 40, 0.7, 0}}, 1.5, 0.3, 0.2};
}
void studio(std::vector<double> &y, const char *group, double sr)
{
    const Strip st = stripFor(group);
    BQ bq[4];
    for (int k = 0; k < 4; k++)
        bq[k].set(st.eq[k].type, st.eq[k].f, st.eq[k].q, st.eq[k].db, sr);
    double pk = 1e-9;
    for (double v : y)
        pk = std::max(pk, std::fabs(v));
    /* attack: the fast envelope over the slow one lifts the first milliseconds */
    double ef = 0, es = 0, ce = 0;
    const double aF = std::exp(-1.0 / (0.0008 * sr)), aS = std::exp(-1.0 / (0.02 * sr));
    const double cA = std::exp(-1.0 / (0.001 * sr)), cR = std::exp(-1.0 / (0.08 * sr));
    const double thr = 0.1;
    for (auto &v : y) {
        double x = v / pk;
        for (auto &b : bq)
            x = b.tick(x);
        const double a = std::fabs(x);
        ef = a > ef ? a : ef * aF;
        es = es * aS + a * (1 - aS);
        const double tr = 1.0 + st.punch * std::min(1.5, std::max(0.0, ef - es) * 3.0);
        x *= tr;
        x = std::tanh(x * st.drive) / std::tanh(st.drive);
        /* the parallel compressor: squeezed hard, mixed under */
        ce = a > ce ? cA * ce + (1 - cA) * a : cR * ce + (1 - cR) * a;
        const double g = ce > thr ? std::pow(thr / ce, 0.875) : 1.0;
        v = x + st.pcomp * x * g * 3.0;
    }
}

void render(const Spec &s, int idx, double sr, std::vector<float> &o)
{
    R rn((uint32_t)(idx * 7919 + 17));
    double len = s.dec * 7.0 + 0.05;
    if (s.m == CYM || s.m == ORCH)
        len = s.dec * 5.0;
    len = std::min(len, 4.5);
    const int N = (int)(len * sr);
    std::vector<double> y((size_t)N, 0.0);
    const double dt = 1.0 / sr;
    switch (s.m) {
    case KICK: {
        double ph = 0;
        F click, lp;
        click.set(3800, 0.9, sr);
        lp.set(9000, 0.7, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double f = s.f * std::pow(2.0, s.a * ex(t, s.b));
            ph += f * dt;
            double body = std::sin(2 * PI * ph) * ex(t, s.dec);
            /* a second, softer harmonic: the head's own boom */
            body += 0.12 * std::sin(4 * PI * ph + 0.4) * ex(t, s.dec * 0.35);
            double c = click.bp(rn.n()) * ex(t, 0.0035) * s.c * 1.6 + (t < 0.0012 ? s.c * 0.5 : 0.0);
            double attack = std::min(1.0, t / 0.0006);
            y[(size_t)i] = lp.lp(sat(body * attack * 1.25, 1.6) + c);
        }
        break;
    }
    case SNARE: {
        double p1 = 0, p2 = 0, p3 = 0;
        F nb, nh, lp;
        nb.set(4200, 0.55, sr);
        nh.set(1400, 0.7, sr);
        lp.set(s.crush ? 5200 : 12500, 0.7, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double drop = 1.0 + 0.35 * ex(t, 0.012);
            p1 += s.f * drop * dt;
            p2 += s.f * 1.84 * drop * dt;
            p3 += s.f * 2.7 * dt;
            double body = (std::sin(2 * PI * p1) + 0.55 * std::sin(2 * PI * p2) + 0.18 * std::sin(2 * PI * p3)) *
                          ex(t, s.dec);
            double nz = rn.n();
            double wires = nh.hp(nb.bp(nz) * 1.8 + nz * 0.3);
            double ne = ex(t, s.b) * s.a;
            if (s.c > 0) {   /* a big room around it, cut off sharp: the gated snare */
                double room = 0.42 * (t < s.c ? std::min(1.0, t / 0.02) : ex(t - s.c, 0.012));
                ne = std::max(ne, room * s.a * (0.85 + 0.15 * std::sin(t * 37.0)));
            }
            double stick = t < 0.004 ? (1.0 - t / 0.004) * 0.6 * rn.n() : 0.0;
            y[(size_t)i] = lp.lp(sat(body * 0.9 + wires * ne + stick, 1.3));
        }
        break;
    }
    case CLAP: {
        F b1, b2;
        b1.set(s.f, 1.6, sr);
        b2.set(s.f * 1.9, 1.1, sr);
        const int bursts = (int)s.a;
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double e = 0;
            for (int k = 0; k < bursts; k++) {
                double t0 = k * s.b * (1.0 + 0.13 * (k % 2));
                if (t >= t0)
                    e = std::max(e, ex(t - t0, 0.0042) * (k == bursts - 1 ? 1.0 : 0.85));
            }
            double tail0 = bursts * s.b;
            if (t >= tail0)
                e = std::max(e, 0.55 * s.c * ex(t - tail0, s.dec * 0.45));
            double nz = rn.n();
            y[(size_t)i] = (b1.bp(nz) * 1.4 + b2.bp(nz) * 0.6) * e;
        }
        break;
    }
    case SNAP: {
        F b;
        b.set(s.f, 2.5, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            y[(size_t)i] = b.bp(rn.n()) * ex(t, s.dec * 0.4) * 2.2 + std::sin(2 * PI * 1250 * t) * ex(t, 0.008) * 0.4;
        }
        break;
    }
    case RES: {   /* rim / clave: struck resonators */
        F r1, r2, hp;
        r1.set(s.f, 30, sr);
        r2.set(s.a > 0 ? s.a : s.f * 1.5, 18, sr);
        hp.set(180, 0.7, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double ex0 = i < 3 ? 1.0 : 0.0;
            double nz = t < 0.002 ? rn.n() * 0.5 : 0.0;
            double a = r1.bp(ex0 * 8 + nz), b = r2.bp(ex0 * 8 * s.b + nz);
            y[(size_t)i] = hp.hp((a + b) * ex(t, s.dec) * 1.5);
        }
        break;
    }
    case HAT: {
        Metal m(s.f);
        F b1, h1, b2;
        b1.set(s.a * 1.05, 1.3, sr);
        b2.set(10500, 1.0, sr);
        h1.set(s.a, 0.8, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double x = m.tick(sr) + rn.n() * s.c;
            double e = ex(t, s.dec) * std::min(1.0, t / 0.0004);
            y[(size_t)i] = h1.hp(b1.bp(x) + b2.bp(x) * 0.6) * e * 1.8;
        }
        break;
    }
    case CYM: {
        /* m runs an octave over s.f: the cymbals were tuned by ear that way (it starts half a sample back: the same
         * sound as before, when it was ticked twice) */
        Metal m(s.f * 2.0, -0.5, sr), m2(s.f * 1.37);
        F h1, b1, h2;
        h1.set(s.a, 0.7, sr);
        b1.set(s.f * 3.2, 4.0, sr);
        h2.set(s.a * 1.6, 0.7, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double x = m.tick(sr) * 0.7 + m2.tick(sr) * 0.5 + rn.n() * s.c;
            double wash = h1.hp(x) * ex(t, s.dec) * std::min(1.0, t / 0.002);
            double sizzle = h2.hp(x) * ex(t, s.dec * 0.25) * 0.6;
            double ping = b1.bp(x) * ex(t, s.dec * 0.5) * s.b;
            y[(size_t)i] = wash * 1.3 + sizzle + ping * 2.0;
        }
        break;
    }
    case COWB: {
        double p1 = 0, p2 = 0;
        F b;
        b.set(s.f * 1.3, 1.8, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            p1 += s.f * dt;
            p2 += s.f * 1.4815 * dt;
            p1 -= std::floor(p1);
            p2 -= std::floor(p2);
            double x = (p1 < 0.5 ? 1 : -1) + (p2 < 0.5 ? 1 : -1);
            double e = 0.6 * ex(t, 0.012) + 0.4 * ex(t, s.dec);
            y[(size_t)i] = b.bp(x) * e * 1.4;
        }
        break;
    }
    case TAMB: {
        F h, b;
        h.set(6500, 0.8, sr);
        b.set(9800, 3.0, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double jangle = 0.5 + 0.5 * std::sin(2 * PI * 38 * t) * ex(t, 0.08);
            double nz = rn.n();
            y[(size_t)i] = (h.hp(nz) + b.bp(nz) * 2.0) * ex(t, s.dec) * jangle * 1.3;
        }
        break;
    }
    case SHAKE: {
        F h;
        h.set(5200, 0.7, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double e = std::min(1.0, t / 0.025) * ex(std::max(0.0, t - 0.025), s.dec * 0.5);
            y[(size_t)i] = h.hp(rn.n()) * e;
        }
        break;
    }
    case CONGA: {
        double ph = 0;
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            ph += s.f * (1.0 + 0.18 * ex(t, 0.008)) * dt;
            y[(size_t)i] = std::sin(2 * PI * ph) * ex(t, s.dec) + (t < 0.0015 ? rn.n() * 0.3 : 0.0);
        }
        break;
    }
    case TOM: {   /* an acoustic tom under a big room: two head modes, a falling pitch, the stick */
        double p1 = 0, p2 = 0;
        F st, lp;
        st.set(2600, 0.8, sr);
        lp.set(7000, 0.7, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double drop = 1.0 + s.a * ex(t, 0.09);
            p1 += s.f * drop * dt;
            p2 += s.f * s.c * drop * dt;
            double body = std::sin(2 * PI * p1) * ex(t, s.dec) + 0.35 * std::sin(2 * PI * p2) * ex(t, s.dec * 0.3);
            double stick = st.bp(rn.n()) * ex(t, 0.006) * s.b * 3.0;
            double skin = rn.n() * ex(t, 0.05) * 0.06;
            y[(size_t)i] = lp.lp(sat(body * 1.1 + stick + skin, 1.4));
        }
        break;
    }
    case ETOM: {   /* the hexagonal-pad synth tom: a triangle that falls, noise on top */
        double ph = 0;
        F nb;
        nb.set(s.f * 6, 0.8, sr);
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double f = s.f * std::pow(2.0, s.a * ex(t, s.dec * 0.45) - 0.15);
            ph += f * dt;
            ph -= std::floor(ph);
            double tri = 4.0 * std::fabs(ph - 0.5) - 1.0;
            double sine = std::sin(2 * PI * ph);
            double body = (0.55 * tri + 0.45 * sine) * ex(t, s.dec);
            double nz = nb.bp(rn.n()) * ex(t, 0.03) * s.b;
            y[(size_t)i] = sat(body + nz, 1.2);
        }
        break;
    }
    case ORCH: {   /* the orchestra hit: a stack of brassy saws and a timpani thump, fast fall */
        static const double iv[] = {-12, 0, 3, 7, 12, 15, 19};
        double ph[7] = {};
        F lp, hp;
        hp.set(90, 0.7, sr);
        double thump = 0;
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            double x = 0;
            for (int k = 0; k < 7; k++) {
                ph[k] += s.f * std::pow(2.0, iv[k] / 12.0) * (1.0 + 0.003 * (k - 3)) * dt;
                ph[k] -= std::floor(ph[k]);
                x += 2.0 * ph[k] - 1.0;
            }
            lp.set(400 + 7000 * ex(t, 0.09), 1.2, sr);
            thump += 65.0 * (1.0 + ex(t, 0.02)) * dt;
            double e = std::min(1.0, t / 0.003) * (0.25 * ex(t, s.dec) + 0.75 * ex(t, s.dec * 0.25));
            y[(size_t)i] = hp.hp(lp.lp(x / 5.0) * e + std::sin(2 * PI * thump) * ex(t, 0.18) * 0.6);
        }
        break;
    }
    case ZAP: {
        double ph = 0;
        for (int i = 0; i < N; i++) {
            double t = i * dt;
            ph += (90.0 + s.f * ex(t, 0.035)) * dt;
            y[(size_t)i] = std::sin(2 * PI * ph) * ex(t, s.dec * 0.5);
        }
        break;
    }
    }
    /* the lo-fi ones: fewer bits, a lower rate */
    if (s.crush) {
        const double q = std::pow(2.0, s.crush - 1);
        const int hold = std::max(1, (int)(sr / 11025.0));
        double h = 0;
        for (int i = 0; i < N; i++) {
            if (i % hold == 0)
                h = std::round(y[(size_t)i] * q) / q;
            y[(size_t)i] = h;
        }
        F lp;
        lp.set(5200, 0.7, sr);
        for (auto &v : y)
            v = lp.lp(v);
    }
    studio(y, s.group, sr);
    /* trim the silence at the end, a short fade, peak at about -1 dBFS */
    double pk = 1e-9;
    for (double v : y)
        pk = std::max(pk, std::fabs(v));
    int last = N - 1;
    while (last > 0 && std::fabs(y[(size_t)last]) < pk * 6e-4)
        last--;
    const int M = std::min(N, last + (int)(0.01 * sr));
    o.assign((size_t)M, 0.0f);
    const int fade = std::min(M, (int)(0.01 * sr));
    for (int i = 0; i < M; i++) {
        double g = i >= M - fade ? (double)(M - i) / fade : 1.0;
        o[(size_t)i] = (float)(y[(size_t)i] / pk * 0.89 * g);
    }
}
} // namespace

const char *const SW_FILE[NSW] = {"sw_kick_dry", "sw_kick_punch", "sw_kick_deep", "sw_kick_dark", "sw_snare_maple", "sw_snare_alu", "sw_snare_fat", "sw_snare_deep", "sw_snare_crack", "sw_snare_rusty", "sw_clap_dry", "sw_clap_stack", "sw_rim", "sw_tom81_1", "sw_tom81_2", "sw_tom81_3", "sw_tom81_4", "sw_simmons_1", "sw_simmons_2", "sw_simmons_3", "sw_simmons_4", "sw_hat_closed", "sw_hat_open", "sw_cabasa", "sw_tambourine", "sw_cowbell", "sw_crash", "sw_ride"};
namespace
{
const char *const SW_NAME[NSW] = {"KICK DRY", "KICK PUNCH", "KICK DEEP", "KICK DARK", "SNARE MAPLE", "SNARE ALU", "SNARE FAT", "SNARE DEEP", "SNARE CRACK", "SNARE RUSTY", "CLAP", "CLAP STACK", "RIMSHOT", "TOM 81 HI", "TOM 81 MID", "TOM 81 LO", "TOM 81 FLOOR", "SIM TOM 1", "SIM TOM 2", "SIM TOM 3", "SIM TOM 4", "HAT CLOSED", "HAT OPEN", "CABASA", "TAMBOURINE", "COWBELL", "CRASH", "RIDE"};
const char *const SW_GROUP[NSW] = {"KICK", "KICK", "KICK", "KICK", "SNARE", "SNARE", "SNARE", "SNARE", "SNARE", "SNARE", "CLAP", "CLAP", "PERC", "TOM", "TOM", "TOM", "TOM", "TOM", "TOM", "TOM", "TOM", "HAT", "HAT", "PERC", "PERC", "PERC", "CYMBAL", "CYMBAL"};
char anaName[64][24];
}
int numSounds() { return NSW + NS; }
const char *soundName(int s)
{
    if (s >= 0 && s < NSW)
        return SW_NAME[s];
    s -= NSW;
    if (s < 0 || s >= NS)
        return "";
    if (!anaName[s][0])
        std::snprintf(anaName[s], sizeof(anaName[s]), "A %s", SND[s].name);
    return anaName[s];
}
const char *soundGroup(int s)
{
    if (s >= 0 && s < NSW)
        return SW_GROUP[s];
    s -= NSW;
    return s >= 0 && s < NS ? SND[s].group : "";
}
void renderSound(int s, double sr, std::vector<float> &out)
{
    s -= NSW;
    if (s < 0 || s >= NS) {
        out.clear();
        return;
    }
    render(SND[s], s, sr, out);
}

const char *const PAD_NAME[NPAD] = {"KICK", "SNARE", "CLAP", "CL HAT", "PD HAT", "OP HAT",
                                    "TOM 1", "TOM 2", "TOM 3", "TOM 4", "CRASH", "PERC"};
const int PAD_NOTE[NPAD] = {36, 38, 39, 42, 44, 46, 50, 47, 45, 41, 49, 56};
int padForNote(int note)
{
    for (int i = 0; i < NPAD; i++)
        if (PAD_NOTE[i] == note)
            return i;
    if (note >= 60 && note < 60 + NPAD)   /* the octave C3-B3: the twelve pads in order - before any GM extra */
        return note - 60;
    switch (note) {   /* the other General MIDI names onto the nearest pad */
    case 35: return 0;
    case 37: case 40: return 1;
    case 43: return 9;
    case 48: return 6;
    case 57: case 52: case 55: return 10;
    case 51: case 53: case 59: case 54: case 75: return 11;
    default: break;
    }
    return -1;
}
} // namespace dw
