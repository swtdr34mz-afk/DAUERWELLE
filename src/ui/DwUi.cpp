/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
#include "DwUi.h"
#include "BinaryData.h"
#include <cmath>
#include <map>
#include <set>
#include <thread>
#include <atomic>

namespace sui
{
namespace
{
constexpr float PI = 3.14159265f;
struct Store {
    juce::Typeface::Ptr t[5];
    std::map<juce::uint64, juce::Image> knobs;
    Store()
    {
        t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize);
        t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
        t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
        t[4] = juce::Typeface::createSystemTypefaceFor(BinaryData::PermanentMarkerRegular_ttf, BinaryData::PermanentMarkerRegular_ttfSize);
    }
};
Store *store = nullptr;
Store &get()
{
    if (store == nullptr)
        store = new Store();
    return *store;
}
struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed * 2654435761u + 0x9E3779B9u) { if (!s) s = 1; next(); }
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return next() * 2.0f - 1.0f; }
};
inline juce::uint32 hash2(int x, int y, juce::uint32 s)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hf(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, juce::uint32 s)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = hf(hash2(xi, yi, s)), b = hf(hash2(xi + 1, yi, s)), c = hf(hash2(xi, yi + 1, s)), d = hf(hash2(xi + 1, yi + 1, s));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
} // namespace


juce::Font font(Face f, float h) { return juce::Font(juce::FontOptions(get().t[(int)f]).withHeight(h)); }
float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

void print(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j, juce::Colour c, float tracking)
{
    auto f = font(Face::wide, size).withExtraKerningFactor(tracking);
    float w = textWidth(f, t);
    if (w > r.getWidth() && w > 0.0f)   /* too long for its place: a little narrower, never cut */
        f = f.withHorizontalScale(juce::jmax(0.78f, r.getWidth() / w));
    g.setColour(c);
    g.setFont(f);
    g.drawText(t, r, j, false);
}

/* ------------------------------------------------------------------------------------- the knob --- */
/* (BA-55's knob, the same glossy seven-lobed Erica knob: traced as a heightfield, the studio in its gloss by Fresnel,
   the lamp upper right, its shadow down and to the left; the pictures made in the background, 36 angles a size) */
namespace
{
constexpr float TWO_PI_ = 6.2831853f;
inline juce::uint32 hashU(juce::uint32 x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
inline float hashF(juce::uint32 x) { return (float)(hashU(x) & 0xffffff) / 16777216.0f; }
struct V3 { float x, y, z; };
inline V3 nrm(V3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l > 0 ? V3{ v.x / l, v.y / l, v.z / l } : V3{ 0, 0, 1 }; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float sstep(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
const V3 LAMP = nrm({ 0.62f, -0.5f, 0.75f });          /* the lamp, upper right (as the toggles see it) */
const V3 VIEW = nrm({ 0.0f, 0.35f, 1.0f });            /* the eye: above, a little in front (as in a photo) */
constexpr float TILT = 0.35f;                           /* a height z shows this much higher on the screen */

/* the studio the gloss mirrors (sharp edges: gloss shows them as they are): a big window upper right behind the lamp
   with its cross bar, a soft box overhead, a pale wall to the left, the dark desk below */
float room(V3 r)
{
    if (r.z < 0.0f) return 0.025f + 0.05f * (1.0f + r.z);
    const float az = std::atan2(r.y, r.x), el = std::asin(juce::jlimit(-1.0f, 1.0f, r.z));
    float v = 0.05f + 0.08f * (1.0f - r.z);
    auto band = [](float x, float lo, float hi, float w) { return sstep(lo - w, lo + w, x) * (1.0f - sstep(hi - w, hi + w, x)); };
    float da = std::remainder(az - (-0.8f), 6.2831853f);
    float win = band(da, -0.6f, 0.6f, 0.012f) * band(el, 0.08f, 1.05f, 0.012f);
    float bar = band(da, -0.03f, 0.03f, 0.006f) + band(el, 0.55f, 0.6f, 0.006f);
    v += 4.5f * win * (1.0f - juce::jmin(1.0f, bar)) * (0.75f + 0.25f * sstep(0.1f, 1.0f, el));
    v += 3.2f * band(r.x, -0.3f, 0.12f, 0.01f) * band(r.y, -0.62f, -0.12f, 0.01f) * sstep(0.6f, 0.62f, r.z);   /* the soft box */
    float dw = std::remainder(az - 2.9f, 6.2831853f);                                             /* a second window, left */
    v += 2.2f * band(dw, -0.35f, 0.35f, 0.012f) * band(el, 0.12f, 0.6f, 0.012f);
    float dl = std::remainder(az - 2.5f, 6.2831853f);
    v += 0.22f * band(dl, -0.8f, 0.8f, 0.15f) * band(el, 0.0f, 0.6f, 0.1f);
    v += 7.0f * sstep(0.985f, 0.995f, dot(r, LAMP));
    return v;
}

/* the knob: a glossy conical skirt, the seven-lobed cap on it (short, nearly upright sides, a flat top with a small
   rounded edge). Heights in units, R the lobes' tips. */
struct KnobShape {
    float R, Rs, rot;
    float lobe(float phi) const                         /* (from a table: the picture is made fast) */
    {
        static const std::vector<float> T = [] {
            std::vector<float> t(4096);
            for (int i = 0; i < 4096; ++i) {
                float c = 0.5f + 0.5f * std::cos(7.0f * (float)i / 4096.0f * 6.2831853f);
                t[(size_t)i] = 0.79f + 0.21f * std::pow(c, 1.5f);
            }
            return t;
        }();
        int i = (int)((phi - rot) * (4096.0f / 6.2831853f)) & 4095;
        return T[(size_t)i];
    }
    float zSkirtTop() const { return 0.22f * R; }
    float zTop() const { return 0.47f * R; }
    float height(float x, float y, int &mat) const
    {
        const float r = std::sqrt(x * x + y * y), phi = std::atan2(x, -y);
        float z = -1.0f;
        mat = 0;
        const float fe = 0.06f * R;
        if (r < Rs) {                                         /* the skirt: a low cone, its edge rounded */
            float zc = 0.22f * R - 0.17f * R * sstep(0.8f * R, Rs - fe, r);
            if (r > Rs - fe) zc *= std::sqrt(juce::jmax(0.0f, 1.0f - std::pow((r - (Rs - fe)) / fe, 2.0f)));
            z = zc;
            mat = 1;
        }
        const float rho = R * lobe(phi), top = 0.97f * rho, zt = zTop(), zs = zSkirtTop(), f = 0.09f * R;
        if (r < rho) {
            float zb;
            auto dome = [&](float rr) { float q = rr / (0.9f * R); return 0.07f * R * (1.0f - q * q); };
            const float zEdge = zt + dome(top - f);              /* (the top's height where its rounded edge begins) */
            if (r <= top - f) zb = zt + dome(r);
            else if (r <= top) {                          /* the rounded top edge */
                float u = (r - (top - f)) / f;
                zb = zEdge - f * (1.0f - std::sqrt(juce::jmax(0.0f, 1.0f - u * u)));
            } else zb = zs + (zEdge - f - zs) * (rho - r) / (rho - top);
            if (zb > z) { z = zb; mat = 2; }
        }
        return z;
    }
};

/* the picture: one sample a pixel - the height seen at each pixel (the eye's ray found in a few steps, the knob being
   low and seen nearly from above), the slope from the neighbours' heights, the edge smoothed by its distance */
juce::Image renderKnob(float d, float rot, float px)
{
    const float S = d * 1.32f + 18.0f;                    /* (the component's size: the picture fills it) */
    const int N = juce::jmax(8, (int)std::ceil(S * px));
    juce::Image img(juce::Image::ARGB, N, N, true, juce::SoftwareImageType());
    KnobShape k{ d * 0.5f, d * 0.59f, rot };
    const float R = k.R, c = (float)N / px * 0.5f, step = 1.0f / px;
    std::vector<float> H((size_t)(N * N), -1.0f);
    std::vector<unsigned char> M((size_t)(N * N), 0);
    for (int py = 0; py < N; ++py)
        for (int pxl = 0; pxl < N; ++pxl) {
            const float X = ((float)pxl + 0.5f) * step - c, Y = ((float)py + 0.5f) * step - c;
            if (X * X + (Y + 0.1f * R) * (Y + 0.1f * R) > k.Rs * k.Rs * 1.06f) continue;   /* (nothing there) */
            int m;
            float z = k.height(X, Y, m);
            for (int it = 0; it < 3 && m != 0; ++it) {    /* the eye's ray: a point z high shows TILT z higher */
                int m2;
                float z2 = k.height(X, Y + TILT * z, m2);
                if (m2 == 0) break;
                z = z2; m = m2;
            }
            H[(size_t)(py * N + pxl)] = m ? z : -1.0f;
            M[(size_t)(py * N + pxl)] = (unsigned char)m;
        }
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    for (int py = 0; py < N; ++py)
        for (int pxl = 0; pxl < N; ++pxl) {
            const float X = ((float)pxl + 0.5f) * step - c, Y = ((float)py + 0.5f) * step - c;
            /* the shadow on the panel, down and to the left */
            float qx = X + 0.14f * R, qy = Y - 0.1f * R;
            float dd = std::sqrt(qx * qx + qy * qy) - k.Rs * 0.98f;
            float edge = c - juce::jmax(std::abs(X), std::abs(Y));
            float sh = 0.7f * std::exp(-juce::jmax(0.0f, dd) / (0.12f * R)) * sstep(0.0f, 7.0f, edge);
            const size_t i = (size_t)(py * N + pxl);
            const int m = M[i];
            if (m == 0) {
                if (sh > 0.004f) bd.setPixelColour(pxl, py, juce::Colour::fromFloatRGBA(0, 0, 0, sh));
                continue;
            }
            auto at = [&](int x, int y) {
                x = juce::jlimit(0, N - 1, x); y = juce::jlimit(0, N - 1, y);
                float h = H[(size_t)(y * N + x)];
                return h < 0.0f ? H[i] : h;
            };
            float gx = (at(pxl + 1, py) - at(pxl - 1, py)) / (2.0f * step);
            float gs = (at(pxl, py + 1) - at(pxl, py - 1)) / (2.0f * step);
            float gy = gs / juce::jmax(0.2f, 1.0f + TILT * gs);   /* (the slope along the panel, not the screen) */
            gx = juce::jlimit(-12.0f, 12.0f, gx); gy = juce::jlimit(-12.0f, 12.0f, gy);
            V3 n = nrm({ -gx, -gy, 1.0f });
            float nv = juce::jmax(0.0f, dot(n, VIEW));
            V3 rr{ 2.0f * nv * n.x - VIEW.x, 2.0f * nv * n.y - VIEW.y, 2.0f * nv * n.z - VIEW.z };
            float F = 0.045f + 0.955f * std::pow(1.0f - nv, 5.0f);
            float diff = juce::jmax(0.0f, dot(n, LAMP));
            const float wy = Y + TILT * H[i];
            float ao = m == 1 ? 0.35f + 0.65f * sstep(0.0f, 0.12f * R, std::sqrt(X * X + wy * wy) - R * 0.8f) : 1.0f;
            float v = (0.008f + 0.025f * diff + (m == 1 ? 0.85f : 1.0f) * F * room(rr)) * ao;
            auto tone = [](float x) { return juce::jlimit(0.0f, 1.0f, x / (1.0f + 0.6f * x) * 1.3f); };
            /* the outline against the panel: smoothed by its distance (the skirt's circle, seen TILT higher) */
            const float ys = Y + TILT * 0.05f * R;
            float a = juce::jlimit(0.0f, 1.0f, (k.Rs - std::sqrt(X * X + ys * ys)) * px + 0.5f);
            float alpha = a + (1.0f - a) * sh, wr = a / juce::jmax(1e-4f, alpha);
            bd.setPixelColour(pxl, py, juce::Colour::fromFloatRGBA(tone(v * 0.97f) * wr, tone(v * 0.98f) * wr, tone(v * 1.02f) * wr, alpha));
        }
    return img;
}

static juce::ThreadPool *pool = nullptr;      /* (made with the first window, ended with the last: no threads in statics) */
static juce::ThreadPool &picturePool() { if (pool == nullptr) pool = new juce::ThreadPool(2); return *pool; }
void releasePool() { if (pool != nullptr) { pool->removeAllJobs(true, 10000); delete pool; pool = nullptr; } }
static std::atomic<int> &pictureGeneration() { static std::atomic<int> g{ 0 }; return g; }

/* the knobs' pictures: made in the background (all 36 angles of a size, two threads), shared by every window; until
   an angle is there, the nearest one made stands in (the first of a size is made at once) */
struct KnobPictures {
    juce::CriticalSection lock;
    std::map<juce::String, juce::Image> made;
    std::set<juce::String> sizesQueued;
    static KnobPictures *&get() { static KnobPictures *k = nullptr; return k; }
    static KnobPictures &instance() { auto *&k = get(); if (k == nullptr) k = new KnobPictures(); return *k; }
    static void release() { auto *&k = get(); if (k) { delete k; k = nullptr; } }
    static juce::String key(float d, float px, int q) { return juce::String(d, 1) + "/" + juce::String(px, 2) + "/" + juce::String(q); }
};
constexpr int KNOB_STEPS = 36;
juce::Image knobPicture(float d, float px, int q)
{
    auto &K = KnobPictures::instance();
    const float period = 2.0f * PI / 7.0f;
    juce::Image found;
    bool queue = false;
    {
        const juce::ScopedLock sl(K.lock);
        auto it = K.made.find(KnobPictures::key(d, px, q));
        if (it != K.made.end()) return it->second;
        for (int o = 1; o <= KNOB_STEPS / 2 && !found.isValid(); ++o)
            for (int sgn : { -1, 1 }) {
                auto j = K.made.find(KnobPictures::key(d, px, ((q + sgn * o) % KNOB_STEPS + KNOB_STEPS) % KNOB_STEPS));
                if (j != K.made.end()) { found = j->second; break; }
            }
        const juce::String sizeKey = juce::String(d, 1) + "/" + juce::String(px, 2);
        if (!K.sizesQueued.count(sizeKey)) { K.sizesQueued.insert(sizeKey); queue = true; }
    }
    if (!found.isValid()) {                               /* (the first of its size: made now) */
        found = renderKnob(d, (float)q * period / (float)KNOB_STEPS, px);
        const juce::ScopedLock sl(K.lock);
        K.made[KnobPictures::key(d, px, q)] = found;
    }
    if (queue)
        for (int a = 0; a < KNOB_STEPS; ++a)
            picturePool().addJob([d, px, a, period] {
                auto &KK = KnobPictures::instance();
                {
                    const juce::ScopedLock sl(KK.lock);
                    if (KK.made.count(KnobPictures::key(d, px, a))) return;
                }
                auto im = renderKnob(d, (float)a * period / (float)KNOB_STEPS, px);
                const juce::ScopedLock sl(KK.lock);
                KK.made[KnobPictures::key(d, px, a)] = im;
                pictureGeneration().fetch_add(1);
            });
    return found;
}


float pixelsPerUnit(juce::Graphics &g)
{
    float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    return s > 2.05f ? 3.0f : s > 1.45f ? 2.0f : 1.5f;
}
} // namespace

int knobGeneration() { return pictureGeneration().load(); }

void paintKnob(juce::Graphics &g, juce::Point<float> c, float d, float angle, juce::uint32 v, bool line)
{
    const float R = d * 0.5f;
    const float rot = angle + (hashF(v * 3u + 1u) - 0.5f) * 0.05f;
    const float period = 2.0f * PI / 7.0f;
    const int STEPS = KNOB_STEPS;
    float m = std::fmod(rot, period);
    if (m < 0)
        m += period;
    /* (rounded up to STEPS means one whole lobe on: the same picture as 0, but the angle must not fall back a lobe) */
    const int qi = juce::roundToInt(m / period * STEPS);
    const int q = qi % STEPS;
    const float qrot = (float)qi * period / (float)STEPS;
    const float px = pixelsPerUnit(g);
    const juce::Image pic = knobPicture(d, px, q);
    const float S = d * 1.32f + 18.0f;
    g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
    g.setOpacity(1.0f);   /* (a knob is solid, whatever colour was set before it) */
    g.drawImage(pic, juce::Rectangle<float>(c.x - S * 0.5f, c.y - S * 0.5f, S, S));
    /* the white line on the flat top (seen TILT higher), each its own paint */
    const float ar = rot - m + qrot;
    const float sx = std::sin(ar), sy = -std::cos(ar);
    const float lift = TILT * 0.52f * R;
    float wear = hashF(v + 5u);
    auto paint = juce::Colour(0xfff3f2ee).interpolatedWith(juce::Colour(0xffd8d2c6), wear * 0.5f);
    const float w = R * 0.085f;
    juce::Path ptr;
    ptr.startNewSubPath(c.x + sx * R * 0.12f, c.y + sy * R * 0.12f - lift);
    ptr.lineTo(c.x + sx * R * 0.74f, c.y + sy * R * 0.74f - lift);
    if (line) {
        g.setColour(juce::Colour(0x50000000));
        g.strokePath(ptr, juce::PathStrokeType(w + 1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation(-0.4f, 0.8f));
        g.setColour(paint);
        g.strokePath(ptr, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }
    /* this knob's own: a thumb's smear on the gloss, dust at the foot of the lobes */
    if (hashF(v + 11u) > 0.45f) {
        juce::Point<float> tc(c.x - R * 0.15f + R * 0.3f * hashF(v + 2u), c.y + R * 0.1f - lift);
        juce::ColourGradient tp(juce::Colour(0x0cffffff), tc.x, tc.y, juce::Colour(0x00ffffff), tc.x + R * 0.28f, tc.y, true);
        g.setGradientFill(tp);
        g.fillEllipse(tc.x - R * 0.28f, tc.y - R * 0.28f, R * 0.56f, R * 0.56f);
    }
    const float liftS = TILT * 0.12f * R;
    for (int k = 0; k < 7; ++k) {
        if ((hashU(v * 7u + (juce::uint32)k) & 3u) != 0u)
            continue;
        float va = ar + ((float)k + 0.5f) * period, vr = R * 0.86f;
        g.setColour(juce::Colour(0x40a7a29a));
        g.fillEllipse(c.x + std::sin(va) * vr - 0.6f, c.y - std::cos(va) * vr - liftS - 0.5f, 1.2f, 1.1f);
    }
}

/* ------------------------------------------------------------------------------ the powder coat --- */
/* (HOLYMOLY's coat: a fine satin pebbling made at the pixel density it is shown at, tiling seamlessly, and the lamp
   mirrored in it pixel by pixel - the crowns of the bumps catching it - here with the lamp upper right) */
namespace
{
static std::vector<float> coatHeight(float sc, juce::Random &rnd)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    const float spacing = jmax(1.6f, 1.05f * sc);
    const int n = (int)((float)T / spacing);
    const float cell = (float)T / (float)n;
    for (int gy = 0; gy < n; gy++)
        for (int gx = 0; gx < n; gx++) {
            float cx = ((float)gx + 0.2f + 0.6f * rnd.nextFloat()) * cell, cy = ((float)gy + 0.2f + 0.6f * rnd.nextFloat()) * cell;
            float rad = cell * (0.42f + 0.18f * rnd.nextFloat()), amp = 0.7f + 0.5f * rnd.nextFloat();
            int x0 = (int)std::floor(cx - rad * 1.8f), x1 = (int)std::ceil(cx + rad * 1.8f);
            int y0 = (int)std::floor(cy - rad * 1.8f), y1 = (int)std::ceil(cy + rad * 1.8f);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float dx = ((float)x - cx) / rad, dy = ((float)y - cy) / rad, e = dx * dx + dy * dy;
                    if (e < 3.2f)
                        h[(size_t)(((y % T + T) % T) * T + ((x % T + T) % T))] += amp * std::exp(-e);
                }
        }
    return h;
}

static juce::Image makeCoat(float sc)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = coatHeight(sc, rnd);
    Image im(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float LX = 0.55f, LY = -0.68f, LZ = 0.48f, ln = std::sqrt(LX * LX + LY * LY + LZ * LZ);
    const float lx = LX / ln, ly = LY / ln, lz = LZ / ln, k = 0.9f;
    const float soft = jlimit(0.55f, 1.0f, sc * 0.5f);   /* (at one pixel a unit the bumps are pixels: quieter) */
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float dx = h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)];
            float dy = h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)];
            float nx = -dx * k, ny = -dy * k, nl = std::sqrt(nx * nx + ny * ny + 1.0f);
            float v = (nx * lx + ny * ly + lz) / nl - lz + (rnd.nextFloat() - 0.5f) * 0.05f;
            /* (a fine satin coat: the grain felt more than seen - never a crinkle or a stone) */
            Colour c = v > 0.0f ? Colour(0xffe8e6e0).withAlpha(soft * jmin(0.04f, v * 0.11f)) : Colours::black.withAlpha(soft * jmin(0.28f, -v * 0.5f));
            bd.setPixelColour(x, y, c);
        }
    return im;
}

/* the studio lamp mirrored in the powder coat, worked out per pixel of the sheet at the coat tile's own density (so
 * every bump of the coat is the bump that catches it): the lamp a soft box up to the left, a little above the panel;
 * the eye in front of it at a desk's distance. Each point mirrors the way between the two (its half vector); the
 * coat's satin top blurs the box into a broad soft patch (a wide lobe), and inside it the crowns of the coat's bumps
 * turned to that way catch more of it than the hollows - the structure shows in the light, as on a real coat.
 * Dielectric: the reflection is the lamp's own white, not the coat's colour. Premultiplied white, over the coat */
static juce::Image makeGlint(float tileSc, int W, int H)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = coatHeight(tileSc, rnd);
    std::vector<float> nxs((size_t)(T * T)), nys((size_t)(T * T));
    const float k = 0.9f;
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            nxs[(size_t)(y * T + x)] = -(h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)]) * k;
            nys[(size_t)(y * T + x)] = -(h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)]) * k;
        }
    Image im(Image::ARGB, W, H, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float Wf = (float)W, Hf = (float)H;
    /* (the lamp: up left, a little in front, about half the sheet's width above it; the eye: in front, above the
     *  middle, a panel's width and a half away - all in the sheet's own pixels) */
    const float D = 1.5f * Wf, Ex = 0.5f * Wf, Ey = 0.5f * Hf + D * 0.36f, Ez = D;
    /* (the lamp placed where the flat sheet mirrors it at the left side, by the logo: P mirrored about the sheet along
     *  the eye's line, a third of the way to the eye's height) */
    const float Px = 0.86f * Wf, Py = 0.3f * Hf, t = 0.36f;   /* (DAUERWELLE: the lamp upper right, as BA-55) */
    const float Lx = Px - t * (Ex - Px), Ly = Py - t * (Ey - Py), Lz = t * Ez;
    auto nrm3 = [](float &x, float &y, float &z) { float l = std::sqrt(x * x + y * y + z * z); x /= l; y /= l; z /= l; };
    const int nThreads = jlimit(1, 8, (int)std::thread::hardware_concurrency());
    std::vector<std::thread> th;
    for (int t = 0; t < nThreads; t++)
        th.emplace_back([&, t] {
            for (int y = t; y < H; y += nThreads) {
                for (int x = 0; x < W; x++) {
                    float lx = Lx - x, ly = Ly - y, lz = Lz, vx = Ex - x, vy = Ey - y, vz = Ez;
                    nrm3(lx, ly, lz); nrm3(vx, vy, vz);
                    float hx = lx + vx, hy = ly + vy, hz = lz + vz;
                    nrm3(hx, hy, hz);
                    /* the satin top: a broad lobe round the flat sheet's mirror way */
                    float macro = std::pow(jmax(0.0f, hz), 60.0f);
                    if (macro < 0.004f) continue;
                    /* the bumps: their own normals tilt the lobe; crowns towards the half vector brighter */
                    size_t ti = (size_t)((y % T) * T + (x % T));
                    float nx = nxs[ti], ny = nys[ti], nz = 1.0f;
                    nrm3(nx, ny, nz);
                    float nh = jmax(0.0f, nx * hx + ny * hy + nz * hz);
                    float micro = std::pow(nh, 70.0f) / jmax(0.02f, std::pow(hz, 70.0f));   /* (relative to the flat: >1 on a crown) */
                    float fres = 0.04f + 0.96f * std::pow(1.0f - jmax(0.0f, vz), 5.0f);
                    float a = macro * (0.12f + 0.07f * jlimit(0.0f, 2.5f, micro)) * (0.8f + 4.0f * fres);
                    a = jlimit(0.0f, 0.30f, a);
                    if (a < 0.003f) continue;
                    uint8 A = (uint8)(a * 255.0f);
                    auto *p = bd.getPixelPointer(x, y);
                    p[0] = (uint8)(A * 0.98f); p[1] = A; p[2] = A; p[3] = A;   /* (B, G, R, A: the lamp a hair warm) */
                }
            }
        });
    for (auto &t : th) t.join();
    return im;
}

std::map<int, juce::Image> *coatCache = nullptr;
std::map<juce::int64, juce::Image> *glintCache = nullptr;
} // namespace

void powderCoat(juce::Graphics &g, juce::Rectangle<float> r, float sc, juce::Colour base, bool fill)
{
    using namespace juce;
    if (coatCache == nullptr) coatCache = new std::map<int, Image>();
    if (glintCache == nullptr) glintCache = new std::map<juce::int64, Image>();
    if (fill) {
    g.setColour(base);
    g.fillRect(r);
    }
    Random rnd(1923);   /* the coat thicker and thinner in large soft patches */
    for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 30000.0f); i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        float s = 40.0f + rnd.nextFloat() * 180.0f;
        Colour c = rnd.nextFloat() < 0.5f ? base.brighter(0.25f) : base.darker(0.35f);
        ColourGradient cg(c.withAlpha(0.10f), x, y, c.withAlpha(0.0f), x + s, y, true);
        g.setGradientFill(cg);
        g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
    }
    {
        int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
        auto it = coatCache->find(key);
        if (it == coatCache->end())
            it = coatCache->emplace(key, makeCoat((float)key / 4.0f)).first;
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(r.toNearestInt());
        float k = 4.0f / (float)key;
        g.setFillType(FillType(it->second, AffineTransform::scale(k).translated(r.getX(), r.getY())));
        g.fillRect(r);
        const int W = (int)std::ceil(r.getWidth() / k), H = (int)std::ceil(r.getHeight() / k);
        const juce::int64 gk = ((juce::int64)key << 40) | ((juce::int64)W << 20) | (juce::int64)H;
        auto gi = glintCache->find(gk);
        if (gi == glintCache->end()) {
            glintCache->clear();
            gi = glintCache->emplace(gk, makeGlint((float)key / 4.0f, W, H)).first;
        }
        g.drawImageTransformed(gi->second, AffineTransform::scale(k).translated(r.getX(), r.getY()));
    }
    /* the light across the sheet: brighter toward the lamp (upper right), falling away to the lower left */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), r.getRight(), r.getY(), Colours::black.withAlpha(0.20f), r.getX(), r.getBottom(), false));
    g.fillRect(r);
}

void dial(juce::Graphics &g, juce::Point<float> c, float d, bool numbers)
{
    /* the ring: seven short arcs between the numbers, as printed on the original */
    const float r = d * 0.62f;
    g.setColour(col::print.withAlpha(0.92f));
    for (int i = 0; i < 6; i++) {
        float a0 = -0.75f * PI + 1.5f * PI * ((float)i + 0.22f) / 6.0f, a1 = -0.75f * PI + 1.5f * PI * ((float)i + 0.78f) / 6.0f;
        juce::Path p;
        p.addCentredArc(c.x, c.y, r, r, 0.0f, a0, a1, true);
        g.strokePath(p, juce::PathStrokeType(1.1f));
    }
    if (!numbers)
        return;
    auto f = font(Face::wide, d * 0.12f);
    g.setFont(f);
    for (int i = 0; i <= 6; i++) {
        float a = -0.75f * PI + 1.5f * PI * (float)i / 6.0f, rr = r + d * 0.11f;
        g.drawText(juce::String(i), juce::Rectangle<float>(c.x + std::sin(a) * rr - 8, c.y - std::cos(a) * rr - 6, 16, 12),
                   juce::Justification::centred, false);
    }
}

void ledDot(juce::Graphics &g, juce::Point<float> c, float r, float lit, juce::Colour on)
{
    lit = juce::jlimit(0.0f, 1.0f, lit);
    g.setColour(juce::Colour(0xff0a0a0a));
    g.fillEllipse(c.x - r - 1.2f, c.y - r - 1.2f, 2 * r + 2.4f, 2 * r + 2.4f);
    auto off = on.withMultipliedBrightness(0.22f).withMultipliedSaturation(0.8f);
    if (lit > 0.02f) {   /* the glow, inside its own little box */
        juce::ColourGradient glow(on.withAlpha(0.45f * lit), c.x, c.y, on.withAlpha(0.0f), c.x + r * 3.2f, c.y, true);
        g.setGradientFill(glow);
        g.fillEllipse(c.x - r * 3.2f, c.y - r * 3.2f, r * 6.4f, r * 6.4f);
    }
    juce::ColourGradient body(off.interpolatedWith(juce::Colours::white, 0.9f * lit).interpolatedWith(on, lit * 0.3f), c.x + r * 0.25f, c.y - r * 0.3f,
                              off.interpolatedWith(on, lit), c.x + r, c.y + r, true);
    g.setGradientFill(body);
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(juce::Colour(0x70ffffff));
    g.fillEllipse(c.x - r * 0.05f, c.y - r * 0.65f, r * 0.55f, r * 0.4f);
}

void key(juce::Graphics &g, juce::Rectangle<float> r, float lit, bool down, juce::uint32 seed, juce::Colour led)
{
    Rng rv(seed);
    auto b = r.reduced(r.getWidth() * 0.08f);
    /* the hole: dark, a soft shadow */
    g.setColour(juce::Colour(0xff0b0c0d));
    g.fillRoundedRectangle(b.expanded(2.0f), 2.5f);
    auto cap = b.reduced(1.5f).translated(rv.bi() * 0.4f, (down ? 1.0f : 0.0f) + rv.bi() * 0.3f);
    /* the cap: black, a satin top, a lit upper edge (the lamp is left and above) */
    juce::ColourGradient top(juce::Colour(0xff2a2b2d), cap.getRight(), cap.getY(), juce::Colour(0xff121314), cap.getX(), cap.getBottom(), false);
    g.setGradientFill(top);
    g.fillRoundedRectangle(cap, 2.0f);
    g.setColour(juce::Colour(0x38ffffff));
    g.drawLine(cap.getX() + 2, cap.getY() + 0.6f, cap.getRight() - 2, cap.getY() + 0.6f, 0.8f);
    g.setColour(juce::Colour(0x26ffffff));
    g.drawLine(cap.getRight() - 0.6f, cap.getY() + 2, cap.getRight() - 0.6f, cap.getBottom() - 2, 0.7f);
    /* the step between its two halves, as on the original keys */
    float mid = cap.getY() + cap.getHeight() * 0.42f;
    g.setColour(juce::Colour(0x66000000));
    g.drawLine(cap.getX() + 1, mid, cap.getRight() - 1, mid, 1.0f);
    g.setColour(juce::Colour(0x16ffffff));
    g.drawLine(cap.getX() + 1, mid + 1.0f, cap.getRight() - 1, mid + 1.0f, 0.7f);
    /* wear: the middle of the lower half rubbed smooth, a grain of dust */
    g.setColour(juce::Colour(0x0cffffff).withAlpha(0.03f + 0.05f * rv.next()));
    g.fillEllipse(cap.getCentreX() - cap.getWidth() * 0.25f, mid + cap.getHeight() * 0.15f, cap.getWidth() * 0.5f, cap.getHeight() * 0.3f);
    ledDot(g, {cap.getCentreX(), cap.getY() + cap.getHeight() * 0.21f}, juce::jmax(2.0f, cap.getWidth() * 0.1f), lit, led);
}

void oledGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    /* smoked glass: a soft, edgeless streak of the lamp from the left, brighter at the top, the bezel's shadow below */
    juce::ColourGradient streak(juce::Colour(0x10ffffff), r.getRight(), r.getY(), juce::Colour(0x00ffffff), r.getRight() - r.getWidth() * 0.55f, r.getBottom(), false);
    g.setGradientFill(streak);
    g.fillRect(r);
    juce::ColourGradient top(juce::Colour(0x0affffff), r.getX(), r.getY(), juce::Colour(0x00ffffff), r.getX(), r.getY() + r.getHeight() * 0.35f, false);
    g.setGradientFill(top);
    g.fillRect(r);
    juce::ColourGradient shade(juce::Colour(0x00000000), r.getX(), r.getBottom() - r.getHeight() * 0.2f, juce::Colour(0x50000000), r.getX(), r.getBottom(), false);
    g.setGradientFill(shade);
    g.fillRect(r);
}

/* ============================================================================ DAUERWELLE's own parts === */
namespace
{
juce::uint32 mixSeed(juce::uint32 s) { s ^= s >> 16; s *= 0x7feb352du; s ^= s >> 15; s *= 0x846ca68bu; return s ^ (s >> 16); }
}

void pad(juce::Graphics &g, juce::Rectangle<float> r, float lit, bool down, bool selected, juce::uint32 seed)
{
    /* a hard plastic pad of the 80s, fitted by hand: it sits a little off and a hair turned, and the light behind it
       leaks out of the gap unevenly - here mostly top left, there stronger bottom right - never through the pad */
    Rng rv(mixSeed(seed * 7 + 3));
    lit = juce::jlimit(0.0f, 1.0f, lit);
    const auto ctr = r.getCentre();
    const float dx = rv.bi() * 2.2f, dy = rv.bi() * 1.8f, rot = rv.bi() * 0.012f;
    auto hole = r.reduced(r.getWidth() * 0.13f);
    const float cr = hole.getWidth() * 0.06f;
    /* the leak: each side of the gap its own strength (the soft glow outside is padGlow's picture) */
    float side[4];
    for (auto &w : side)
        w = 0.15f + 0.85f * rv.next() * rv.next();
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::rotation(rot, ctr.x, ctr.y));
    /* the gap in the case, and the light right in it */
    g.setColour(juce::Colour(0xff09090a));
    g.fillRoundedRectangle(hole.expanded(3.0f), cr + 2.5f);
    if (lit > 0.01f) {
        g.setColour(col::glow.withAlpha(0.35f * lit));
        g.drawRoundedRectangle(hole.expanded(1.8f).translated(dx * 0.5f, dy * 0.5f), cr + 1.5f, 1.6f);
    }
    /* the cap: hard satin plastic, a bevel round the top, each one a slightly different grey */
    auto cap = hole.translated(dx, dy + (down ? 1.4f : 0.0f));
    const float tone = 0.92f + 0.1f * rv.next();
    auto plastic = juce::Colour(0xff1d1e21).withMultipliedBrightness(tone).interpolatedWith(juce::Colour(0xff7d7563), 0.1f * rv.next());
    g.setColour(plastic.darker(0.55f));
    g.fillRoundedRectangle(cap.translated(0, 2.0f), cr);
    juce::ColourGradient body(plastic.brighter(0.14f), cap.getRight(), cap.getY(), plastic.darker(0.22f), cap.getX(), cap.getBottom(), false);
    g.setGradientFill(body);
    g.fillRoundedRectangle(cap, cr);
    auto top = cap.reduced(cap.getWidth() * 0.06f);
    juce::ColourGradient face(plastic.brighter(0.06f), top.getX(), top.getY(), plastic.darker(0.08f), top.getX(), top.getBottom(), false);
    g.setGradientFill(face);
    g.fillRoundedRectangle(top, cr * 0.8f);
    {
        juce::Graphics::ScopedSaveState s2(g);
        g.reduceClipRegion(top.toNearestInt());
        /* the mould's fine grain, the lamp's soft reflection (top right), a worn shiny centre, grime at the rim */
        juce::Random rnd((juce::int64)seed);
        for (int i = 0, n = (int)(top.getWidth() * top.getHeight() / 14.0f); i < n; i++) {
            g.setColour(rnd.nextBool() ? juce::Colour(0x08ffffff) : juce::Colour(0x0a000000));
            g.fillRect(top.getX() + rnd.nextFloat() * top.getWidth(), top.getY() + rnd.nextFloat() * top.getHeight(), 0.7f, 0.7f);
        }
        juce::ColourGradient lamp(juce::Colours::white.withAlpha(0.07f), top.getRight(), top.getY(), juce::Colours::white.withAlpha(0.0f), top.getCentreX(), top.getCentreY(), true);
        g.setGradientFill(lamp);
        g.fillRect(top);
        const float sx = top.getCentreX() + rv.bi() * 5.0f, sy = top.getCentreY() + rv.bi() * 4.0f;
        juce::ColourGradient worn(juce::Colours::white.withAlpha(0.04f + 0.03f * rv.next()), sx, sy, juce::Colours::white.withAlpha(0.0f), sx + top.getWidth() * 0.35f, sy, true);
        g.setGradientFill(worn);
        g.fillRect(top);
        juce::ColourGradient grime(juce::Colour(0x00000000), top.getCentreX(), top.getCentreY(), juce::Colour(0x3a140e08), top.getRight(), top.getBottom(), true);
        g.setGradientFill(grime);
        g.fillRect(top);
        for (int k = 0; k < 2; k++)
            if (rv.next() < 0.5f) {
                float x = top.getX() + top.getWidth() * (0.15f + 0.7f * rv.next()), y = top.getY() + top.getHeight() * (0.15f + 0.7f * rv.next());
                g.setColour(juce::Colour(0x1effffff));
                g.drawLine(x, y, x + 5.0f + 9.0f * rv.next(), y + 3.0f * rv.bi(), 0.5f);
            }
    }
    /* the bevel catches the lamp on its upper right edges */
    g.setColour(juce::Colour(0x38ffffff));
    g.drawLine(cap.getX() + cr, cap.getY() + 0.6f, cap.getRight() - cr, cap.getY() + 0.6f, 0.8f);
    g.drawLine(cap.getRight() - 0.6f, cap.getY() + cr, cap.getRight() - 0.6f, cap.getBottom() - cr, 0.6f);
    /* the glow from the gap shows on the cap's side walls - only where it leaks */
    if (lit > 0.01f) {
        const juce::Point<float> ends[4][2] = {{cap.getTopLeft(), cap.getTopRight()}, {cap.getTopRight(), cap.getBottomRight()},
                                               {cap.getBottomRight(), cap.getBottomLeft()}, {cap.getBottomLeft(), cap.getTopLeft()}};
        for (int k = 0; k < 4; k++) {
            g.setColour(col::glow.withAlpha(0.5f * lit * side[k]));
            g.drawLine({ends[k][0], ends[k][1]}, 1.2f);
        }
    }
    if (selected) {
        g.setColour(col::glow.withAlpha(0.7f));
        g.drawRoundedRectangle(hole.expanded(3.6f), cr + 3.0f, 1.0f);
    }
}

juce::Image padGlow(juce::Rectangle<float> r, juce::uint32 seed, float scale)
{
    /* the light leaking out round a pad, drawn once (full strength) and blurred: each side its own, one spot where it
       pours out; the pad draws it at its brightness */
    Rng rv(mixSeed(seed * 7 + 3));
    const float dx = rv.bi() * 2.2f, dy = rv.bi() * 1.8f;
    (void)rv.bi();
    float side[4];
    for (auto &w : side)
        w = 0.15f + 0.85f * rv.next() * rv.next();
    const float hotA = rv.next() * 6.2832f, hotW = 0.6f + 0.6f * rv.next();
    const int W = juce::jmax(8, (int)std::ceil(r.getWidth() * scale)), H = juce::jmax(8, (int)std::ceil(r.getHeight() * scale));
    juce::Image img(juce::Image::ARGB, W, H, true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::translation(-r.getX(), -r.getY()).scaled(scale));
        auto h = r.reduced(r.getWidth() * 0.13f).translated(dx, dy).expanded(2.0f);
        const juce::Point<float> c[4][2] = {{h.getTopLeft(), h.getTopRight()}, {h.getTopRight(), h.getBottomRight()},
                                            {h.getBottomRight(), h.getBottomLeft()}, {h.getBottomLeft(), h.getTopLeft()}};
        for (int k = 0; k < 4; k++) {
            g.setColour(col::glow.withAlpha(juce::jlimit(0.0f, 1.0f, side[k])));
            g.drawLine({c[k][0], c[k][1]}, 10.0f);
        }
        const float hx = h.getCentreX() + std::cos(hotA) * h.getWidth() * 0.5f, hy = h.getCentreY() + std::sin(hotA) * h.getHeight() * 0.5f;
        g.setColour(col::glow.withAlpha(juce::jlimit(0.0f, 1.0f, 0.8f * hotW)));
        g.fillEllipse(hx - 10.0f, hy - 10.0f, 20.0f, 20.0f);
    }
    /* soft: a few passes of a wide blur, inside the picture (it ends well inside the pad's own box) */
    juce::ImageConvolutionKernel k(juce::jmax(7, (int)(13 * scale) | 1));
    k.createGaussianBlur(6.5f * scale);
    for (int i = 0; i < 2; i++)
        k.applyToImage(img, img, img.getBounds());
    return img;
}

void button(juce::Graphics &g, juce::Rectangle<float> r, float lit, bool down, juce::uint32 seed)
{
    Rng rv(seed);
    auto hole = r.reduced(r.getWidth() * 0.12f, r.getHeight() * 0.16f);
    hole.removeFromTop(hole.getHeight() * 0.28f);   /* the LED sits above the cap */
    const float cr = juce::jmax(1.2f, hole.getHeight() * 0.07f);   /* square-ish, as the keys of the time */
    ledDot(g, {hole.getCentreX(), r.getY() + r.getHeight() * 0.2f}, juce::jmax(1.8f, r.getHeight() * 0.055f), lit, col::glow);
    g.setColour(juce::Colour(0xff060607));
    g.fillRoundedRectangle(hole.expanded(2.0f), cr + 1.0f);
    juce::Graphics::ScopedSaveState turned(g);
    g.addTransform(juce::AffineTransform::rotation(rv.bi() * 0.02f, hole.getCentreX(), hole.getCentreY()));
    auto cap = hole.reduced(1.2f).translated(rv.bi() * 1.3f, rv.bi() * 0.9f + (down ? 1.0f : 0.0f));
    /* forty years: the grey plastic yellowed a little (each its own), the edge grimy */
    auto c = juce::Colour(0xff2a2b2e).withMultipliedBrightness(0.9f + 0.15f * rv.next()).interpolatedWith(juce::Colour(0xff3a3528), 0.1f + 0.2f * rv.next());
    juce::ColourGradient body(c.brighter(0.2f), cap.getRight(), cap.getY(), c.darker(0.4f), cap.getX(), cap.getBottom(), false);
    g.setGradientFill(body);
    g.fillRoundedRectangle(cap, cr);
    {
        juce::ColourGradient grime(juce::Colour(0x00000000), cap.getCentreX(), cap.getCentreY(), juce::Colour(0x38201608), cap.getRight(), cap.getBottom(), true);
        g.setGradientFill(grime);
        g.fillRoundedRectangle(cap, cr);
    }
    g.setColour(juce::Colour(0x34ffffff));
    g.drawLine(cap.getX() + cr, cap.getY() + 0.6f, cap.getRight() - cr, cap.getY() + 0.6f, 0.7f);
    {
        juce::ColourGradient sh(juce::Colours::white.withAlpha(0.025f + 0.025f * rv.next()), cap.getCentreX(), cap.getCentreY(), juce::Colours::white.withAlpha(0.0f), cap.getRight(), cap.getCentreY(), true);
        g.setGradientFill(sh);
        g.fillRoundedRectangle(cap, cr);
    }
}

void chromeText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float slant)
{
    auto f = font(Face::heavy, r.getHeight() * 0.92f).withExtraKerningFactor(0.02f);
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    juce::Path p;
    ga.createPath(p);
    auto bb = p.getBounds();
    const float sx = r.getWidth() / (bb.getWidth() + bb.getHeight() * slant), sy = r.getHeight() / bb.getHeight();
    const float s = juce::jmin(sx, sy);
    p.applyTransform(juce::AffineTransform::translation(-bb.getX(), -bb.getY()).scaled(s).sheared(-slant, 0.0f));
    auto pb = p.getBounds();
    p.applyTransform(juce::AffineTransform::translation(r.getX() - pb.getX() + (r.getWidth() - pb.getWidth()) * 0.0f, r.getCentreY() - pb.getCentreY()));
    pb = p.getBounds();
    /* the shadow, a dark outline, the chrome: sky above the horizon, the sunset glowing in the lower half */
    g.setColour(juce::Colour(0x90000000));
    g.fillPath(p, juce::AffineTransform::translation(1.4f, 2.0f));
    g.setColour(juce::Colour(0xff15080f));
    g.strokePath(p, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved));
    const float y0 = pb.getY(), y1 = pb.getBottom(), h = y1 - y0;
    juce::ColourGradient ch(juce::Colour(0xff2a3c5e), 0.0f, y0, juce::Colour(0xff5a1032), 0.0f, y1, false);
    ch.addColour(0.12, juce::Colour(0xff9fd2f0));
    ch.addColour(0.40, juce::Colour(0xfff4fbff));
    ch.addColour(0.50, juce::Colour(0xff1d1830));   /* the horizon */
    ch.addColour(0.56, juce::Colour(0xff6a2350));
    ch.addColour(0.74, juce::Colour(0xffff4f9a));
    ch.addColour(0.90, juce::Colour(0xffffb35c));
    g.setGradientFill(ch);
    g.fillPath(p);
    /* the bevel: a bright rim on the upper edges */
    g.setColour(juce::Colour(0x70ffffff));
    g.strokePath(p, juce::PathStrokeType(0.7f), juce::AffineTransform::translation(-0.4f, -0.5f));
    /* a star glint on one letter, small */
    const float gx = pb.getX() + pb.getWidth() * 0.16f, gy = y0 + h * 0.18f, gl = h * 0.22f;
    juce::ColourGradient star(juce::Colours::white.withAlpha(0.9f), gx, gy, juce::Colours::white.withAlpha(0.0f), gx + gl * 0.5f, gy, true);
    g.setGradientFill(star);
    g.fillEllipse(gx - gl * 0.5f, gy - gl * 0.5f, gl, gl);
    g.setColour(juce::Colours::white.withAlpha(0.8f));
    g.drawLine(gx - gl, gy, gx + gl, gy, 0.6f);
    g.drawLine(gx, gy - gl * 0.7f, gx, gy + gl * 0.7f, 0.6f);
}

void sunsetStripe(juce::Graphics &g, juce::Rectangle<float> r)
{
    /* three thin lines, printed: magenta, orange, cyan - as on cassette decks of the time */
    const juce::Colour c[3] = {juce::Colour(0xffe0287f), juce::Colour(0xffe88a3a), juce::Colour(0xff2bb8d8)};
    const float h = r.getHeight() / 5.0f;
    for (int i = 0; i < 3; i++) {
        auto l = juce::Rectangle<float>(r.getX(), r.getY() + h * (float)(i * 2), r.getWidth(), h);
        juce::ColourGradient cg(c[i].withAlpha(0.0f), l.getX(), 0, c[i].withAlpha(0.0f), l.getRight(), 0, false);
        cg.addColour(0.06, c[i].withMultipliedBrightness(0.85f));
        cg.addColour(0.94, c[i].withMultipliedBrightness(0.85f));
        g.setGradientFill(cg);
        g.fillRect(l);
    }
}

void glowText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j, float bright)
{
    auto f = font(Face::mono, size);
    g.setFont(f);
    /* a soft glow behind the bright segments */
    for (int k = 3; k >= 1; k--) {
        g.setColour(col::glow.withAlpha(0.07f * bright));
        for (int dx = -k; dx <= k; dx += k)
            for (int dy = -k; dy <= k; dy += k)
                g.drawText(t, r.translated((float)dx * 0.6f, (float)dy * 0.6f), j, false);
    }
    g.setColour(col::glow.interpolatedWith(juce::Colours::white, 0.35f).withAlpha(juce::jlimit(0.0f, 1.0f, bright)));
    g.drawText(t, r, j, false);
}

void knobWear(juce::Graphics &g, juce::Point<float> c, float d, juce::uint32 seed)
{
    /* a knob used since the 80s: a dust film on the skirt, grime in the ribs at the bottom, the top rubbed shiny -
       all inside the knob, never a crack */
    Rng rv(mixSeed(seed));
    const float r = d * 0.5f;
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addEllipse(c.x - r, c.y - r, d, d);
    g.reduceClipRegion(clip);
    juce::ColourGradient film(juce::Colour(0x00c8c0b0), c.x, c.y, juce::Colour(0xffc8c0b0).withAlpha(0.06f + 0.06f * rv.next()), c.x + r, c.y, true);
    g.setGradientFill(film);
    g.fillEllipse(c.x - r, c.y - r, d, d);
    juce::ColourGradient grime(juce::Colour(0x00000000), c.x, c.y - r * 0.2f, juce::Colour(0x5a1a1208), c.x, c.y + r, false);
    g.setGradientFill(grime);
    g.fillEllipse(c.x - r, c.y - r, d, d);
    for (int i = 0, n = 6 + (int)(rv.next() * 10.0f); i < n; i++) {   /* dust caught on the skirt */
        const float a = rv.next() * 6.2832f, rr = r * (0.82f + 0.16f * rv.next());
        const float s = 0.3f + 0.4f * rv.next();
        g.setColour(juce::Colour(0xffd2cbbd).withAlpha(0.25f + 0.35f * rv.next()));
        g.fillEllipse(c.x + std::cos(a) * rr - s, c.y + std::sin(a) * rr - s, 2 * s, 2 * s);
    }
}

void tape(juce::Graphics &g, juce::Rectangle<float> r, float angle, const juce::String &text, juce::uint32 seed)
{
    /* a strip of masking tape, written on with a marker: torn ends, a little see-through, aged to cream */
    Rng rv(mixSeed(seed));
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::rotation(angle, r.getCentreX(), r.getCentreY()));
    juce::Path p;
    const int teeth = 7;
    p.startNewSubPath(r.getX(), r.getY());
    p.lineTo(r.getRight(), r.getY());
    for (int i = 1; i <= teeth; i++)
        p.lineTo(r.getRight() + (i % 2 ? 2.5f : -1.0f) * (0.5f + rv.next()), r.getY() + r.getHeight() * (float)i / (float)teeth);
    p.lineTo(r.getX(), r.getBottom());
    for (int i = teeth - 1; i >= 1; i--)
        p.lineTo(r.getX() + (i % 2 ? -2.5f : 1.0f) * (0.5f + rv.next()), r.getY() + r.getHeight() * (float)i / (float)teeth);
    p.closeSubPath();
    g.setColour(juce::Colour(0x50000000));
    g.fillPath(p, juce::AffineTransform::translation(0.6f, 1.2f));
    juce::ColourGradient body(juce::Colour(0xffe9dfc0).withAlpha(0.9f), r.getX(), r.getY(), juce::Colour(0xffcfc19a).withAlpha(0.88f), r.getRight(), r.getBottom(), false);
    g.setGradientFill(body);
    g.fillPath(p);
    /* its crepe texture and a few dirty fingerprints */
    {
        juce::Graphics::ScopedSaveState s2(g);
        g.reduceClipRegion(p);
        for (float x = r.getX(); x < r.getRight(); x += 1.6f) {
            g.setColour(juce::Colour(0x0d000000).withMultipliedAlpha(0.5f + rv.next()));
            g.drawLine(x, r.getY(), x + 0.6f, r.getBottom(), 0.4f);
        }
        for (int i = 0; i < 2; i++) {
            const float px = r.getX() + r.getWidth() * rv.next(), py = r.getY() + r.getHeight() * rv.next(), pr = r.getHeight() * 0.6f;
            juce::ColourGradient fp(juce::Colour(0x18302010), px, py, juce::Colour(0x00302010), px + pr, py, true);
            g.setGradientFill(fp);
            g.fillEllipse(px - pr, py - pr, pr * 2, pr * 2);
        }
        g.setColour(juce::Colour(0xff15121a).withAlpha(0.86f));
        auto f = font(Face::marker, r.getHeight() * 0.62f);
        float w = textWidth(f, text);
        if (w > r.getWidth() * 0.92f)
            f = f.withHorizontalScale(r.getWidth() * 0.92f / w);
        g.setFont(f);
        g.drawText(text, r.reduced(4.0f, 0.0f).translated(0, r.getHeight() * 0.04f), juce::Justification::centred, false);
    }
}

void sticker(juce::Graphics &g, juce::Point<float> c, float d, juce::uint32 seed)
{
    /* a round radio sticker of the time: a sunset over a grid, the call letters around it, worn at the edge */
    Rng rv(mixSeed(seed));
    const float r = d * 0.5f;
    juce::Graphics::ScopedSaveState ss(g);
    g.setColour(juce::Colour(0x60000000));
    g.fillEllipse(c.x - r + 0.8f, c.y - r + 1.4f, d, d);
    juce::Path disc;
    disc.addEllipse(c.x - r, c.y - r, d, d);
    g.reduceClipRegion(disc);
    juce::ColourGradient sky(juce::Colour(0xff1a0f2e), c.x, c.y - r, juce::Colour(0xff4a1240), c.x, c.y + r * 0.1f, false);
    g.setGradientFill(sky);
    g.fillRect(c.x - r, c.y - r, d, d);
    /* the sun with its stripes */
    const float sr = r * 0.48f, sy = c.y + r * 0.08f;
    juce::ColourGradient sun(juce::Colour(0xffffcf6a), c.x, sy - sr, juce::Colour(0xffff3d8f), c.x, sy + sr * 0.2f, false);
    g.setGradientFill(sun);
    g.fillEllipse(c.x - sr, sy - sr, sr * 2, sr * 2);
    g.setColour(juce::Colour(0xff1a0f2e));
    for (int k = 0; k < 4; k++)
        g.fillRect(c.x - sr, sy - sr * 0.1f + (float)k * sr * 0.22f, sr * 2, sr * (0.05f + 0.03f * (float)k));
    /* the grid */
    g.setColour(juce::Colour(0xff0d0818));
    g.fillRect(c.x - r, sy + sr * 0.12f, d, r);
    g.setColour(juce::Colour(0xff2bd8ff).withAlpha(0.8f));
    for (int k = 0; k < 4; k++) {
        const float y = sy + sr * 0.12f + (float)(k * k + 1) * r * 0.045f;
        g.drawLine(c.x - r, y, c.x + r, y, 0.6f);
    }
    for (int k = -4; k <= 4; k++)
        g.drawLine(c.x + (float)k * r * 0.06f, sy + sr * 0.12f, c.x + (float)k * r * 0.3f, c.y + r, 0.6f);
    /* the print: around the top */
    auto f = font(Face::heavy, d * 0.13f);
    g.setColour(juce::Colour(0xfff3ead8));
    juce::String t = "NEON NIGHTS FM 84.7";
    const float arc = 2.3f, start = -arc * 0.5f - 1.5708f;
    for (int i = 0; i < t.length(); i++) {
        const float a = start + arc * ((float)i + 0.5f) / (float)t.length();
        juce::GlyphArrangement ga;
        ga.addLineOfText(f, t.substring(i, i + 1), 0, 0);
        auto bb = ga.getBoundingBox(0, -1, true);
        juce::Path gp;
        ga.createPath(gp);
        gp.applyTransform(juce::AffineTransform::translation(-bb.getCentreX(), 0).rotated(a + 1.5708f).translated(c.x + std::cos(a) * r * 0.78f, c.y + std::sin(a) * r * 0.78f));
        g.fillPath(gp);
    }
    /* worn: the edge rubbed white, a scuff, a corner of dirt */
    g.setColour(juce::Colour(0x50ffffff));
    g.drawEllipse(c.x - r + 0.8f, c.y - r + 0.8f, d - 1.6f, d - 1.6f, 1.2f);
    for (int i = 0; i < 18; i++) {
        const float a = rv.next() * 6.283f, rr = r * (0.88f + 0.12f * rv.next());
        g.setColour(juce::Colour(0xffe8e0d0).withAlpha(0.2f + 0.4f * rv.next()));
        g.fillEllipse(c.x + std::cos(a) * rr - 0.7f, c.y + std::sin(a) * rr - 0.7f, 1.4f, 1.4f);
    }
    juce::ColourGradient dirt(juce::Colour(0x00000000), c.x, c.y, juce::Colour(0x40281a0a), c.x + r, c.y + r, true);
    g.setGradientFill(dirt);
    g.fillRect(c.x - r, c.y - r, d, d);
}

void caseWear(juce::Graphics &g, juce::Rectangle<float> face, juce::uint32 seed)
{
    /* the case after forty years: the edges rubbed lighter where it was carried, a few scuffs on the top slope,
       a ring where a cup stood once */
    Rng rv(mixSeed(seed));
    for (int i = 0; i < 26; i++) {
        const bool top = rv.next() < 0.5f;
        const float x = face.getX() + 20.0f + rv.next() * (face.getWidth() - 40.0f);
        const float y = top ? face.getY() + 1.5f + rv.next() * 2.0f : face.getBottom() - 2.0f - rv.next() * 2.0f;
        const float w = 6.0f + rv.next() * 30.0f;
        g.setColour(juce::Colour(0xffbdb7aa).withAlpha(0.05f + 0.08f * rv.next()));
        g.fillRoundedRectangle(x, y - 1.0f, w, 2.0f, 1.0f);
    }
    for (int i = 0; i < 9; i++) {
        const float x = face.getX() + 40.0f + rv.next() * (face.getWidth() - 80.0f), y = face.getY() + 8.0f + rv.next() * 100.0f;
        const float len = 5.0f + rv.next() * 18.0f, a = rv.bi() * 0.5f;
        g.setColour(juce::Colour(0x22ffffff));
        g.drawLine(x, y, x + std::cos(a) * len, y + std::sin(a) * len, 0.5f);
        g.setColour(juce::Colour(0x30000000));
        g.drawLine(x, y + 0.5f, x + std::cos(a) * len, y + 0.5f + std::sin(a) * len, 0.4f);
    }
}

void fader(juce::Graphics &g, juce::Rectangle<float> r, float value, juce::uint32 seed, bool horizontal)
{
    /* a slider of the 80s (Juno, the mixing desks of the time): a wide slot with a metal lip, a bold scale with its
       numbers, a chunky black cap with a white line - pressed on by hand, each a hair off and turned, worn on top */
    Rng rv(mixSeed(seed * 13 + 5));
    value = juce::jlimit(0.0f, 1.0f, value);
    const float L = horizontal ? r.getWidth() : r.getHeight();
    const float capL = horizontal ? juce::jmin(14.0f, L * 0.2f) : 20.0f;
    const float capW = horizontal ? r.getHeight() * 0.92f : juce::jmin(34.0f, r.getWidth() * 0.66f);
    const float travel = L - capL - 4.0f;
    const float sx = horizontal ? 0.0f : r.getX() + r.getWidth() * 0.58f;   /* the slot right of the scale */
    juce::Rectangle<float> slot;
    juce::Point<float> capC;
    if (!horizontal) {
        slot = juce::Rectangle<float>(7.0f, travel + 6.0f).withCentre({sx, r.getCentreY()});
        capC = {sx + rv.bi() * 1.0f, r.getY() + 2.0f + capL * 0.5f + (1.0f - value) * travel};
        /* the scale: bold ticks left of the slot, 0, 5 and 10 with their numbers */
        const auto f = font(Face::wide, 7.5f);
        g.setFont(f);
        for (int i = 0; i <= 10; i++) {
            const float t = (float)i / 10.0f, y = r.getY() + 2.0f + capL * 0.5f + (1.0f - t) * travel;
            const bool major = i % 5 == 0;
            const float x1 = slot.getX() - capW * 0.5f + 12.0f, x0 = x1 - (major ? 9.0f : 5.0f);
            g.setColour(col::print.withAlpha(major ? 0.9f : 0.6f));
            g.drawLine(x0, y, x1, y, major ? 1.4f : 1.0f);
            if (major)
                g.drawText(juce::String(i), juce::Rectangle<float>(x0 - 14.0f, y - 5.0f, 12.0f, 10.0f), juce::Justification::centredRight, false);
        }
    } else {
        slot = juce::Rectangle<float>(travel + 4.0f, 5.0f).withCentre(r.getCentre());
        capC = {r.getX() + 2.0f + capL * 0.5f + value * travel, r.getCentreY() + rv.bi() * 0.6f};
    }
    /* the slot: a metal lip round a dark channel */
    g.setColour(juce::Colour(0xff6c6d70));
    g.fillRoundedRectangle(slot.expanded(1.6f), 2.6f);
    g.setColour(juce::Colour(0xff2a2b2e));
    g.drawRoundedRectangle(slot.expanded(1.6f), 2.6f, 0.6f);
    g.setColour(juce::Colour(0xff040405));
    g.fillRoundedRectangle(slot, 2.0f);
    juce::ColourGradient deep(juce::Colour(0x30ffffff), slot.getRight(), slot.getY(), juce::Colour(0x00ffffff), slot.getCentreX(), slot.getCentreY(), false);
    g.setGradientFill(deep);
    g.fillRoundedRectangle(slot.reduced(0.8f), 1.6f);
    for (int i = 0; i < 7; i++) {   /* dust gathered at the slot's ends */
        const bool lo = rv.next() < 0.6f;
        const float px = horizontal ? (lo ? slot.getX() : slot.getRight()) + rv.bi() * 4.0f : slot.getCentreX() + rv.bi() * 3.0f;
        const float py = horizontal ? slot.getCentreY() + rv.bi() * 3.0f : (lo ? slot.getBottom() : slot.getY()) + rv.bi() * 4.0f;
        g.setColour(juce::Colour(0xffcfc8ba).withAlpha(0.25f + 0.35f * rv.next()));
        g.fillEllipse(px - 0.55f, py - 0.55f, 1.1f, 1.1f);
    }
    /* the cap: chunky, ribbed along its front edge, a shallow hollow on top for the finger */
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::rotation(rv.bi() * 0.025f, capC.x, capC.y));
    auto cap = horizontal ? juce::Rectangle<float>(capL, capW).withCentre(capC) : juce::Rectangle<float>(capW, capL).withCentre(capC);
    g.setColour(juce::Colour(0x80000000));
    g.fillRoundedRectangle(cap.translated(1.0f, 3.0f).expanded(0.8f), 2.6f);
    const auto black = juce::Colour(0xff1b1b1d).withMultipliedBrightness(0.9f + 0.25f * rv.next());
    juce::ColourGradient side(black.brighter(0.3f), cap.getX(), cap.getY(), black.darker(0.5f), cap.getX(), cap.getBottom(), false);
    g.setGradientFill(side);
    g.fillRoundedRectangle(cap, 2.6f);
    auto top = cap.reduced(horizontal ? 1.8f : 2.4f, horizontal ? 2.4f : 2.2f).translated(0, -0.8f);
    juce::ColourGradient face(black.brighter(0.2f), top.getCentreX(), top.getY(), black.brighter(0.02f), top.getCentreX(), top.getBottom(), false);
    face.addColour(0.45, black.darker(0.2f));
    g.setGradientFill(face);
    g.fillRoundedRectangle(top, 1.8f);
    /* ribs on the lower lip */
    g.setColour(juce::Colour(0x30000000));
    if (!horizontal)
        for (float x = cap.getX() + 3.0f; x < cap.getRight() - 2.0f; x += 2.2f)
            g.drawLine(x, cap.getBottom() - 2.4f, x, cap.getBottom() - 0.8f, 0.6f);
    g.setColour(juce::Colour(0x2cffffff));
    g.drawLine(top.getX() + 2.0f, top.getY() + 0.5f, top.getRight() - 2.0f, top.getY() + 0.5f, 0.8f);
    juce::ColourGradient worn(juce::Colours::white.withAlpha(0.05f + 0.05f * rv.next()), top.getCentreX() + rv.bi() * 3.0f, top.getCentreY(), juce::Colours::white.withAlpha(0.0f), top.getRight(), top.getCentreY(), true);
    g.setGradientFill(worn);
    g.fillRoundedRectangle(top, 1.8f);
    const auto white = juce::Colour(0xffece5d6).withAlpha(0.9f - 0.3f * rv.next());   /* (rubbed off a little on some) */
    g.setColour(white);
    if (!horizontal)
        g.fillRect(top.getX() + 2.0f, top.getCentreY() - 1.0f, top.getWidth() - 4.0f, 2.0f);
    else
        g.fillRect(top.getCentreX() - 0.9f, top.getY() + 1.5f, 1.8f, top.getHeight() - 3.0f);
    if (rv.next() < 0.5f) {
        g.setColour(juce::Colour(0xffd8d0c0).withAlpha(0.5f));
        g.fillEllipse(top.getX() + top.getWidth() * rv.next(), top.getY() + top.getHeight() * rv.next(), 1.0f, 1.0f);
    }
}

void tornSticker(juce::Graphics &g, const juce::Image &img, juce::Rectangle<float> r, float angle, juce::uint32 seed)
{
    /* a square vinyl sticker with a white border, stuck on a little crooked: its lower right corner torn off (white
       paper fibres along the tear, a scrap of it left behind), the edges rubbed, a lifted corner casting a shadow */
    Rng rv(mixSeed(seed));
    juce::Graphics::ScopedSaveState ss(g);
    g.addTransform(juce::AffineTransform::rotation(angle, r.getCentreX(), r.getCentreY()));
    const float cr = r.getWidth() * 0.05f;
    /* the outline with the tear: a jagged line across the lower right corner */
    juce::Path outline;
    const float tx0 = r.getRight() - r.getWidth() * (0.30f + 0.08f * rv.next()), ty1 = r.getBottom() - r.getHeight() * (0.34f + 0.08f * rv.next());
    outline.startNewSubPath(r.getX() + cr, r.getY());
    outline.lineTo(r.getRight() - cr, r.getY());
    outline.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + cr);
    outline.lineTo(r.getRight(), ty1);
    std::vector<juce::Point<float>> tear;
    const int steps = 14;
    for (int i = 1; i < steps; i++) {
        const float t = (float)i / (float)steps;
        juce::Point<float> p(r.getRight() + (tx0 - r.getRight()) * t, ty1 + (r.getBottom() - ty1) * t);
        p += juce::Point<float>(rv.bi() * 2.2f, rv.bi() * 2.2f);
        tear.push_back(p);
        outline.lineTo(p);
    }
    outline.lineTo(tx0, r.getBottom());
    outline.lineTo(r.getX() + cr, r.getBottom());
    outline.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - cr);
    outline.lineTo(r.getX(), r.getY() + cr);
    outline.quadraticTo(r.getX(), r.getY(), r.getX() + cr, r.getY());
    outline.closeSubPath();
    /* a scrap of the torn part still stuck to the case, mostly gone */
    {
        juce::Path scrap;
        scrap.startNewSubPath(r.getRight(), ty1 + (r.getBottom() - ty1) * 0.35f);
        scrap.lineTo(r.getRight(), r.getBottom() - cr);
        scrap.lineTo(r.getRight() - r.getWidth() * 0.12f, r.getBottom());
        scrap.lineTo(r.getRight() - r.getWidth() * 0.2f, r.getBottom() - 2.0f);
        for (int i = (int)tear.size() - 4; i >= (int)tear.size() / 2 && i >= 0; i--)
            scrap.lineTo(tear[(size_t)i] + juce::Point<float>(2.5f, 1.5f));
        scrap.closeSubPath();
        g.setColour(juce::Colour(0xffd9d3c6).withAlpha(0.5f));
        g.fillPath(scrap);
        g.setColour(juce::Colour(0x30000000));
        g.strokePath(scrap, juce::PathStrokeType(0.5f));
    }
    g.setColour(juce::Colour(0x70000000));
    g.fillPath(outline, juce::AffineTransform::translation(0.8f, 1.6f));
    /* the white vinyl border, the logo inside it */
    g.setColour(juce::Colour(0xffeeeae2));
    g.fillPath(outline);
    {
        juce::Graphics::ScopedSaveState s2(g);
        g.reduceClipRegion(outline);
        auto in = r.reduced(r.getWidth() * 0.07f);
        if (img.isValid())
            g.drawImage(img, in, juce::RectanglePlacement::stretchToFit);
        g.setColour(juce::Colour(0xffeeeae2));
        g.setFont(font(Face::heavy, r.getHeight() * 0.11f));
        g.drawText("ERROR KIT", juce::Rectangle<float>(in.getX() + 3.0f, in.getBottom() - r.getHeight() * 0.17f, in.getWidth(), r.getHeight() * 0.14f),
                   juce::Justification::centredLeft, false);
        /* rubbed: the print worn at the edges, specks of the paper showing, a film of dust */
        for (int i = 0; i < 60; i++) {
            const bool edge = rv.next() < 0.7f;
            float x = r.getX() + r.getWidth() * rv.next(), y = r.getY() + r.getHeight() * rv.next();
            if (edge) {
                if (rv.next() < 0.5f) x = rv.next() < 0.5f ? r.getX() + rv.next() * 5.0f : r.getRight() - rv.next() * 5.0f;
                else y = rv.next() < 0.5f ? r.getY() + rv.next() * 5.0f : r.getBottom() - rv.next() * 5.0f;
            }
            g.setColour(juce::Colour(0xffe9e3d6).withAlpha(0.2f + 0.5f * rv.next()));
            const float sz = 0.5f + rv.next() * 1.2f;
            g.fillEllipse(x, y, sz, sz);
        }
        juce::ColourGradient film(juce::Colour(0x18c8c0b0), r.getX(), r.getY(), juce::Colour(0x05c8c0b0), r.getRight(), r.getBottom(), false);
        g.setGradientFill(film);
        g.fillRect(r);
        /* a lifted upper left corner: the lamp catches it */
        juce::ColourGradient lift(juce::Colour(0x40ffffff), r.getX(), r.getY(), juce::Colour(0x00ffffff), r.getX() + r.getWidth() * 0.18f, r.getY() + r.getHeight() * 0.18f, false);
        g.setGradientFill(lift);
        g.fillRect(r);
    }
    /* the white paper fibres along the tear */
    for (size_t i = 0; i + 1 < tear.size(); i++) {
        g.setColour(juce::Colour(0xfff4f0e8).withAlpha(0.75f));
        g.drawLine(tear[i].x, tear[i].y, tear[i + 1].x, tear[i + 1].y, 1.3f);
        if (rv.next() < 0.6f) {
            g.setColour(juce::Colour(0xfff4f0e8).withAlpha(0.5f));
            g.drawLine(tear[i].x, tear[i].y, tear[i].x + rv.bi() * 2.0f + 1.0f, tear[i].y + rv.bi() * 2.0f + 1.0f, 0.5f);
        }
    }
}

Resources::~Resources()
{
    releasePool();
    KnobPictures::release();
    delete coatCache;
    coatCache = nullptr;
    delete glintCache;
    glintCache = nullptr;
    delete store;
    store = nullptr;
    juce::Typeface::clearTypefaceCache();
    juce::ImageCache::releaseUnusedImages();
}
} // namespace sui
