/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "WindowMath.h"
#include "WindowSize.h"
#include "ui/Art.h"
#include "BinaryData.h"
#include <map>
#include "SwtdPicture.h"

using namespace dw;
using Panel = DauerwellePanel;

namespace
{
constexpr float PI = 3.14159265f;
constexpr double SHOW_FOR = 1.6;
inline juce::Point<float> at(float x, float y) { return {x, y}; }
inline juce::Rectangle<float> box(float x0, float y0, float x1, float y1) { return {x0, y0, x1 - x0, y1 - y0}; }
constexpr float KD = 54.0f, KD_BIG = 92.0f, KD_PAD = 44.0f, KD_ROW = 34.0f;

/* the sections: their area and title */
struct Sec { const char *title; float x0, y0, x1, y1; };
const Sec MAIN_SEC[] = {{"MASTER", 60, 165, 330, 330}, {"GROOVE", 60, 345, 330, 500},   {"", 350, 165, 910, 360},       {"", 350, 375, 910, 500},
                        {"GATE '81", 930, 165, 1440, 330}, {"TAPE", 930, 345, 1440, 500}, {"TRANSPORT", 60, 520, 460, 900},
                        {"PADS", 480, 520, 1440, 900}};
const Sec STUDIO_SEC[] = {{"MASTER", 60, 165, 330, 330}, {"GROOVE", 60, 345, 330, 500},   {"", 350, 165, 910, 360},       {"", 350, 375, 910, 500},
                          {"GATE '81", 930, 165, 1440, 330}, {"TAPE", 930, 345, 1440, 500}, {"", 60, 520, 1440, 900}};
const Sec SOUND_SEC[] = {{"MASTER", 60, 165, 330, 330}, {"GROOVE", 60, 345, 330, 500},   {"", 350, 165, 910, 360},       {"", 350, 375, 910, 500},
                         {"GATE '81", 930, 165, 1440, 330}, {"TAPE", 930, 345, 1440, 500}, {"PAD", 60, 520, 400, 900},
                         {"SOUND", 420, 520, 1080, 900},    {"SHAPE", 1100, 520, 1440, 900}};
/* SOUND: the pad keys (3 x 4), the list, the shape faders and keys */
juce::Point<float> sndPadAt(int p) { return {130.0f + 100.0f * (float)(p % 3), 586.0f + 77.0f * (float)(p / 3)}; }
constexpr float SND_PW = 84.0f, SND_PH = 42.0f;
float shapeX(int i) { return 1130.0f + 56.0f * (float)i; }
constexpr float SHAPE_Y0 = 586.0f, SHAPE_Y1 = 790.0f, SHAPE_KY = 836.0f;
float shapeKX(int i) { return 1150.0f + 80.0f * (float)i; }
const char *const SHAPE_KN[4] = {"CHOKE", "LOAD", "CLEAR", "HIT"};
/* the view keys up in the head: PANEL, SOUND, SEQ */
juce::Rectangle<float> viewKey(int i) { return juce::Rectangle<float>(62.0f, 26.0f).withCentre({1165.0f + 76.0f * (float)i, 84.0f}); }
juce::Rectangle<float> undoKey(int i) { return viewKey(i).translated(-182.0f, 0.0f); }
juce::Rectangle<float> stemsKey() { return undoKey(0).translated(-106.0f, 0.0f); }
const char *const VIEW_N[3] = {"PANEL", "SOUND", "SEQ"};
const int VIEW_OF[3] = {0, 2, 1};

/* the faders: where (the slot's centre x, its top and bottom), what */
struct FaderAt { int param; float x, y0, y1; const char *name; };
const FaderAt COMMON_FADERS[] = {
    {G_VOLUME, 110, 222, 318, "VOLUME"}, {G_PITCH, 195, 222, 318, "PITCH"}, {G_WIDTH, 280, 222, 318, "WIDTH"},
    {G_SWING, 110, 394, 492, "SWING"},   {G_HUMAN, 195, 394, 492, "HUMAN"}, {G_DYN, 280, 394, 492, "DYN"},
    {R_SIZE, 968, 222, 318, "SIZE"},     {R_GATE, 1040, 222, 318, "TIME"},  {R_PRE, 1112, 222, 318, "PRE-DLY"},
    {R_TONE, 1184, 222, 318, "TONE"},    {R_MIX, 1256, 222, 318, "MIX"},    {R_REL, 1328, 222, 318, "RELEASE"},
    {T_TAPE, 972, 394, 492, "WOW"},      {T_TONE, 1054, 394, 492, "VHS"},   {T_DRIVE, 1136, 394, 492, "DRIVE"},
    {T_PUNCH, 1218, 394, 492, "PUNCH"},  {T_HISS, 1300, 394, 492, "HISS"},  {T_LOFI, 1382, 394, 492, "LO-FI"}};
constexpr float FW = 52.0f;   /* a fader's width (scale, slot, cap) */
/* the selected pad's knobs (TRANSPORT, bottom): they follow the pad */
constexpr int NPK = 6;
const int PAD_K[NPK] = {PP_LEVEL, PP_PAN, PP_TUNE, PP_DECAY, PP_GATE, PP_TONE};
const char *const PAD_KN[NPK] = {"LEVEL", "PAN", "TUNE", "DECAY", "GATE", "TONE"};
float padKX(int i) { return 98.0f + 62.0f * (float)i; }
constexpr float PAD_FY0 = 794.0f, PAD_FY1 = 894.0f;
/* the pads */
juce::Point<float> padAt(int p) { return {560.0f + 160.0f * (float)(p % 6), p < 6 ? 618.0f : 790.0f}; }
constexpr float PAD_BOX = 154.0f;
/* the keys under the display */
struct KeyAt { float x; const char *name; };
const float FK_Y = 438.0f, FK_W = 44.0f, FK_H = 58.0f;
float fkX(int i) { return 382.0f + 46.0f * (float)i; }
/* the transport's keys */
juce::Rectangle<float> tkey(int col, int row) { return juce::Rectangle<float>(116.0f, 92.0f).withCentre({130.0f + 130.0f * (float)col, row == 0 ? 592.0f : 702.0f}); }
/* STUDIO: the grid */
constexpr float ST_Y0 = 614.0f, ST_ROW = 23.3f, ST_X0 = 640.0f, ST_W = 24.5f;

bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p)
        swtd::MidiLearn::showMenuFor(c, p);
    return true;
}
float pixelScale(juce::Graphics &g)
{
    float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    return juce::jlimit(0.25f, 4.0f, std::round(s * 4.0f) / 4.0f);
}
double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

/* ---------------------------------------------------------------------------------- the knob --- */
class Knob : public juce::Component, public Panel::Live, public juce::SettableTooltipClient
{
public:
    Knob(Panel &p, int prm, float diameter, juce::String nm) : panel(p), index(prm), prmp(p.param(prm)), d(diameter), name(std::move(nm))
    {
        setRepaintsOnMouseActivity(false);
    }
    std::function<int()> follow;   /* (the pad knobs: their parameter follows the selected pad) */
    void bind(int prm)
    {
        if (prm == index)
            return;
        index = prm;
        prmp = panel.param(prm);
        shown = -1.0f;
    }
    void paint(juce::Graphics &g) override
    {
        const auto seed = (juce::uint32)(getX() * 131 + getY() * 7919);
        /* fitted by hand: each knob a little off its spot, its cap pressed on a few degrees turned */
        juce::Random rv((juce::int64)seed);
        const juce::Point<float> off((rv.nextFloat() - 0.5f) * 2.4f, (rv.nextFloat() - 0.5f) * 2.0f);
        const float a = -0.75f * PI + 1.5f * PI * juce::jlimit(0.0f, 1.0f, shown) + (rv.nextFloat() - 0.5f) * 0.09f;
        const auto c = getLocalBounds().toFloat().getCentre() + off;
        sui::paintKnob(g, c, d * 0.9f, a, seed);
        sui::knobWear(g, c, d * 0.9f * 0.98f, seed);
    }
    void poll() override
    {
        if (follow)
            bind(follow());
        float v = prmp ? prmp->getValue() : 0.0f;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.55f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = hostMenu(*this, e, prmp);
        if (right || !prmp)
            return;
        startY = e.position.y;
        startV = prmp->getValue();
        swtd::gestureBegin(prmp);
        panel.touch(index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || !prmp)
            return;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + (startY - e.position.y) / (e.mods.isShiftDown() ? 900.0f : 220.0f)));
        panel.touch(index);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (right) {
            right = false;
            return;
        }
        if (prmp)
            swtd::gestureEnd(prmp);
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (prmp) {
            swtd::gestureBegin(prmp);
            prmp->setValueNotifyingHost(prmp->getDefaultValue());
            swtd::gestureEnd(prmp);
            panel.touch(index);
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (!prmp)
            return;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, prmp->getValue() + w.deltaY * 0.05f));
        swtd::gestureTouch(this, prmp);
        panel.touch(index);
    }
    swtd::Found tip() const
    {
        if (index >= NGLOBAL)
            return {prmp, "PAD " + name};
        return {prmp, name};
    }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    float d, shown = -1.0f, startY = 0.0f, startV = 0.0f;
    bool right = false;
    juce::String name;
};

/* ---------------------------------------------------------------------------------- a fader --- */
class Fader : public juce::Component, public Panel::Live, public juce::SettableTooltipClient
{
public:
    Fader(Panel &p, int prm, juce::String nm, bool horiz = false) : panel(p), index(prm), prmp(p.param(prm)), name(std::move(nm)), horizontal(horiz) {}
    std::function<int()> follow;
    void bind(int prm)
    {
        if (prm == index)
            return;
        index = prm;
        prmp = panel.param(prm);
        shown = -1.0f;
    }
    void paint(juce::Graphics &g) override
    {
        sui::fader(g, getLocalBounds().toFloat(), shown, (juce::uint32)(getX() * 131 + getY() * 7919), horizontal);
    }
    void poll() override
    {
        if (follow)
            bind(follow());
        float v = prmp ? prmp->getValue() : 0.0f;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = hostMenu(*this, e, prmp);
        if (right || !prmp)
            return;
        start = horizontal ? e.position.x : e.position.y;
        startV = prmp->getValue();
        swtd::gestureBegin(prmp);
        panel.touch(index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right || !prmp)
            return;
        const float len = (horizontal ? (float)getWidth() : (float)getHeight()) * 0.85f;
        const float d = horizontal ? e.position.x - start : start - e.position.y;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + d / (e.mods.isShiftDown() ? len * 4.0f : len)));
        panel.touch(index);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (right) {
            right = false;
            return;
        }
        if (prmp)
            swtd::gestureEnd(prmp);
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (prmp) {
            swtd::gestureBegin(prmp);
            prmp->setValueNotifyingHost(prmp->getDefaultValue());
            swtd::gestureEnd(prmp);
            panel.touch(index);
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (!prmp)
            return;
        prmp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, prmp->getValue() + w.deltaY * 0.05f));
        swtd::gestureTouch(this, prmp);
        panel.touch(index);
    }
    swtd::Found tip() const { return {prmp, index >= NGLOBAL ? "PAD " + name : name}; }

private:
    Panel &panel;
    int index;
    juce::RangedAudioParameter *prmp;
    juce::String name;
    bool horizontal, right = false;
    float shown = -1.0f, start = 0.0f, startV = 0.0f;
};

/* ------------------------------------------------------------------------------- a button --- */
/* a grey rubber button with its LED above: a switch, a choice, or something to do */
class Btn : public juce::Component, public Panel::Live
{
public:
    std::function<float()> lit;
    std::function<void(bool, const juce::ModifierKeys &)> press;
    juce::RangedAudioParameter *prmp = nullptr;
    juce::String name;
    explicit Btn(juce::String nm) : name(std::move(nm)) {}
    void paint(juce::Graphics &g) override { sui::button(g, getLocalBounds().toFloat(), shownLit, down, (juce::uint32)(getX() * 31 + getY())); }
    void poll() override
    {
        float l = lit ? lit() : 0.0f;
        if (std::abs(l - shownLit) > 0.01f) {
            shownLit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, prmp))
            return;
        down = true;
        repaint();
        if (press)
            press(true, e.mods);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !down)
            return;
        down = false;
        repaint();
        if (press)
            press(false, e.mods);
    }
    swtd::Found tip() const { return {prmp, name}; }

private:
    bool down = false;
    float shownLit = -1.0f;
};

/* ---------------------------------------------------------------------------------- a pad --- */
/* the rubber pad: hit it (higher on the pad: harder), it lights from within; it selects the pad for the knobs;
   right-click: its sound, your own sample; drop a WAV on it */
class Pad : public juce::Component, public Panel::Live
{
public:
    Pad(Panel &p, int i) : panel(p), idx(i) {}
    void paint(juce::Graphics &g) override
    {
        const auto seed = (juce::uint32)(idx * 977 + 13);
        if (shownLit > 0.01f) {
            const float sc = juce::jlimit(1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
            if (glow.isNull() || glowScale != sc) {
                glow = sui::padGlow(getLocalBounds().toFloat(), seed, sc);
                glowScale = sc;
            }
            g.setOpacity(juce::jmin(1.0f, shownLit * 1.15f));
            g.drawImage(glow, getLocalBounds().toFloat());
            g.setOpacity(1.0f);
        }
        sui::pad(g, getLocalBounds().toFloat(), shownLit, down, selected, seed);
    }
    void poll() override
    {
        float l = panel.proc.light[idx].load();
        bool sel = panel.proc.selectedPad.load() == idx;
        if (std::abs(l - shownLit) > 0.02f || sel != selected) {
            shownLit = l;
            selected = sel;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        panel.selectPad(idx);
        if (e.mods.isPopupMenu()) {
            menu();
            return;
        }
        /* the original's eight steps of pad volume: from the bottom of the pad (soft) to the top (loud) */
        const auto in = getLocalBounds().toFloat().reduced(getWidth() * 0.11f);
        float y = juce::jlimit(0.0f, 1.0f, (in.getBottom() - e.position.y) / in.getHeight());
        float v = (std::floor(y * 8.0f) + 1.0f) / 8.0f;
        panel.proc.command(DauerwelleProcessor::HIT, idx, 0, juce::jlimit(0.125f, 1.0f, v));
        down = true;
        repaint();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
    }
    void menu()
    {
        juce::PopupMenu m;
        m.addSectionHeader(juce::String("PAD ") + juce::String(idx + 1) + "  " + PAD_NAME[idx]);
        m.addItem(1, "Sound ...");
        m.addItem(2, "Load your own sample ...");
        m.addItem(3, "Back to the kit's sound", panel.proc.sampleFile(idx).isNotEmpty());
        juce::Component::SafePointer<Pad> self(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self](int r) {
            if (!self)
                return;
            if (r == 1)
                self->panel.soundMenu(self->idx, self.getComponent());
            else if (r == 2)
                self->panel.loadSampleFor(self->idx);
            else if (r == 3) {
                self->panel.proc.clearSample(self->idx);
                self->panel.say(juce::String("PAD ") + juce::String(self->idx + 1), "KIT SOUND");
            }
        });
    }
    swtd::Found tip() const { return {nullptr, "PAD"}; }
    int idx;

private:
    Panel &panel;
    float shownLit = -1.0f, glowScale = 0.0f;
    bool down = false, selected = false;
    juce::Image glow;
};

/* --------------------------------------------------------------------------------- the display --- */
/* backlit, behind smoked glass: the pattern, A/B/FILL and where it is in the bar, the tempo, the selected pad and its
   sound; a touched control's value; a slow retro sun in the corner */
class Display : public juce::Component, public Panel::Live
{
public:
    explicit Display(Panel &p) : panel(p) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(sui::col::oledBg);
        g.fillRect(r);
        /* the backlight: a faint warm magenta, brighter in the middle */
        juce::ColourGradient bl(sui::col::glow.withAlpha(0.13f), r.getCentreX(), r.getCentreY(), sui::col::glow.withAlpha(0.03f), r.getX(), r.getY(), true);
        g.setGradientFill(bl);
        g.fillRect(r);
        auto in = r.reduced(14.0f, 10.0f);
        /* the sun: stripes rolling down slowly, a grid under it */
        {
            auto s = juce::Rectangle<float>(58.0f, 58.0f).withCentre({in.getRight() - 34.0f, in.getY() + 36.0f});
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path c;
            c.addEllipse(s);
            g.reduceClipRegion(c);
            juce::ColourGradient sun(juce::Colour(0xffffc46b).withAlpha(0.75f), s.getCentreX(), s.getY(), sui::col::glow.withAlpha(0.75f), s.getCentreX(), s.getBottom(), false);
            g.setGradientFill(sun);
            g.fillRect(s);
            g.setColour(sui::col::oledBg);
            for (int k = 0; k < 6; k++) {
                float y = s.getCentreY() + std::fmod(phase * 6.0f + (float)k * 6.0f, 36.0f) - 4.0f;
                float h = 1.0f + (y - s.getCentreY()) * 0.09f;
                if (y > s.getCentreY() - 2.0f)
                    g.fillRect(s.getX(), y, s.getWidth(), juce::jmax(0.6f, h));
            }
        }
        g.setColour(sui::col::glow.withAlpha(0.25f));
        {
            const float gy = in.getY() + 66.0f, gx = in.getRight() - 34.0f;
            for (int k = 0; k < 4; k++)
                g.drawLine(gx - 34.0f, gy + (float)k * (float)k * 1.8f, gx + 34.0f, gy + (float)k * (float)k * 1.8f, 0.6f);
            for (int k = -3; k <= 3; k++)
                g.drawLine(gx + (float)k * 4.0f, gy, gx + (float)k * 11.0f, gy + 16.0f, 0.6f);
        }
        auto text = in.withTrimmedRight(80.0f);
        auto row = [&](float h) { return text.removeFromTop(h); };
        sui::glowText(g, l[0], row(48.0f), 40.0f, juce::Justification::centredLeft);
        sui::glowText(g, l[1], row(30.0f), 22.0f, juce::Justification::centredLeft, 0.85f);
        /* the bar: a square per step, the one that plays bright */
        {
            auto b = row(26.0f).reduced(0.0f, 6.0f);
            const int n = juce::jmax(1, juce::jmin(32, len));
            const float w = juce::jmin(22.0f, b.getWidth() / (float)n);
            for (int k = 0; k < n; k++) {
                auto c = juce::Rectangle<float>(b.getX() + w * (float)k, b.getY(), w - 3.0f, b.getHeight());
                const bool on = k == stepNow % n && playing;
                g.setColour(sui::col::glow.withAlpha(on ? 0.95f : (k % 4 == 0 ? 0.32f : 0.16f)));
                g.fillRect(c);
            }
        }
        sui::glowText(g, l[2], row(30.0f), 21.0f, juce::Justification::centredLeft, 0.8f);
        sui::glowText(g, l[3], in.withTrimmedTop(in.getHeight() - 24.0f).withTrimmedLeft(in.getWidth() - 150.0f), 19.0f, juce::Justification::centredRight, 0.8f);
        sui::oledGlass(g, r);
    }
    void poll() override
    {
        auto &pr = panel.proc;
        juce::String t[4];
        const int pat = (int)std::lround(pr.value(G_PATTERN));
        const int pt = pr.part.load(), q = pr.queued.load();
        static const char *PN[4] = {"A", "B", "FILL A", "FILL B"};
        const bool rec = pr.isRecording.load();
        const bool host = pr.hostRuns.load();
        len = pr.eng().pattern(pat).part[juce::jlimit(0, 3, pt)].length;
        playing = pr.isPlaying.load() || host;
        stepNow = pr.step.load();
        const double tn = now();
        if (tn - panel.shownAt < SHOW_FOR && (panel.shownParam >= 0 || panel.msg[0].isNotEmpty())) {
            if (panel.shownParam >= 0) {
                const int i = panel.shownParam;
                char v[40];
                paramText(i, pr.value(i), v, sizeof v);
                t[0] = v;
                t[1] = juce::String(PARAMS[i].name).toUpperCase();
            } else {
                t[0] = panel.msg[0];
                t[1] = panel.msg[1];
            }
        } else {
            char v[16];
            paramText(G_PATTERN, (float)pat, v, sizeof v);
            t[0] = juce::String(v) + " " + PN[juce::jlimit(0, 3, pt)] + (q >= 0 ? juce::String(" > ") + PN[q] : juce::String());
            t[1] = pat < NUSER0 ? juce::String(patternName(pat)) : juce::String("USER PATTERN");
            if (pr.eng().userEdited(pat))
                t[1] << " *";
        }
        const int sp = pr.selectedPad.load();
        auto smp = pr.sampleFile(sp);
        t[2] = juce::String(sp + 1).paddedLeft('0', 2) + " " + PAD_NAME[sp] + "  " +
               (smp.isNotEmpty() ? juce::File(smp).getFileNameWithoutExtension().toUpperCase().substring(0, 16)
                                 : juce::String(soundName((int)std::lround(pr.value(padParam(sp, PP_SOUND))))));
        t[3] = (pr.value(G_SEQ) > 0.5f ? juce::String("MIDI  ") : juce::String()) + (rec ? juce::String("REC  ") : juce::String()) +
               (host ? juce::String((int)std::lround(pr.hostBpm.load())) + " HOST" : juce::String((int)std::lround(pr.value(G_TEMPO))) + " BPM");
        phase = (float)std::fmod(tn * 0.35, 1.0);
        bool ch = std::abs(phase - drawnPhase) > 0.02f || stepNow != drawnStep;
        for (int k = 0; k < 4; k++)
            if (t[k] != l[k]) {
                l[k] = t[k];
                ch = true;
            }
        if (ch) {
            drawnPhase = phase;
            drawnStep = stepNow;
            repaint();
        }
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (e.mouseWasClicked() && !e.mods.isPopupMenu())
            panel.kitMenu();
    }
    swtd::Found tip() const { return {nullptr, "DISPLAY"}; }

private:
    Panel &panel;
    juce::String l[4];
    int len = 16, stepNow = 0, drawnStep = -1;
    bool playing = false;
    float phase = 0.0f, drawnPhase = -1.0f;
};

/* ---------------------------------------------------------------------------- STUDIO: the grid --- */
/* twelve rows of steps of the part that plays (or is shown): click a step on/off, shift: an accent, alt/ctrl: a ghost */
/* SOUND: every sound in columns by kind, the selected pad's own lit; a click puts it on the pad and plays it.
   Behind glass like the display: a second backlit screen. */
class SoundList : public juce::Component, public Panel::Live
{
public:
    explicit SoundList(Panel &p) : panel(p)
    {
        static const char *const COLS[6][2] = {{"KICK", nullptr}, {"SNARE", nullptr}, {"TOM", nullptr}, {"HAT", "CYMBAL"}, {"PERC", nullptr}, {"CLAP", "FX"}};
        for (int c = 0; c < 6; c++) {
            int row = 0;
            for (int k = 0; k < 2; k++) {
                const char *gname = COLS[c][k];
                if (gname == nullptr)
                    continue;
                if (row > 0)
                    row++;   /* a gap before the second group */
                cells.push_back({c, row++, -1, gname});
                for (int s = 0; s < numSounds(); s++)
                    if (juce::String(soundGroup(s)) == gname)
                        cells.push_back({c, row++, s, soundName(s)});
            }
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(sui::col::oledBg);
        g.fillRoundedRectangle(r, 4.0f);
        const int pad = panel.proc.selectedPad.load();
        const bool smp = panel.proc.sampleFile(pad).isNotEmpty();
        /* the head line: which pad, and a sample of the user's if it has one */
        auto head = r.removeFromTop(HEAD).reduced(10.0f, 0);
        g.setFont(sui::font(sui::Face::mono, 13.0f * k()));
        g.setColour(sui::col::oled);
        g.drawText("PAD " + juce::String(pad + 1) + "  " + PAD_NAME[pad], head, juce::Justification::centredLeft);
        g.setColour(smp ? sui::col::oled : sui::col::oled.withAlpha(0.45f));
        g.drawText(smp ? "SAMPLE: " + juce::File(panel.proc.sampleFile(pad)).getFileNameWithoutExtension().toUpperCase()
                       : juce::String("CLICK A SOUND - OR DROP A WAV ON THE PAD"),
                   head, juce::Justification::centredRight);
        g.setColour(sui::col::oled.withAlpha(0.18f));
        g.fillRect(r.getX() + 8.0f, r.getY(), r.getWidth() - 16.0f, 1.0f);
        for (auto &c : cells) {
            auto b = cellBox(c);
            if (c.sound < 0) {
                g.setFont(sui::font(sui::Face::wide, 11.0f * k()));
                g.setColour(sui::col::glow.withAlpha(0.95f));
                g.drawText(c.name, b, juce::Justification::centredLeft);
                continue;
            }
            const bool on = !smp && c.sound == cur;
            if (on) {
                g.setColour(sui::col::glow.withAlpha(0.28f));
                g.fillRoundedRectangle(b.expanded(3.0f, 0).reduced(0, 1.0f), 3.0f);
                g.setColour(sui::col::glow.withAlpha(0.85f));
                g.drawRoundedRectangle(b.expanded(3.0f, 0).reduced(0, 1.0f), 3.0f, 1.0f);
            } else if (c.sound == hover) {
                g.setColour(sui::col::oled.withAlpha(0.08f));
                g.fillRoundedRectangle(b.expanded(3.0f, 0).reduced(0, 1.0f), 3.0f);
            }
            g.setFont(sui::font(sui::Face::mono, 10.8f * k()));
            const bool analog = c.name.startsWith("A ");
            g.setColour(on ? juce::Colours::white : sui::col::oled.withAlpha(analog ? 0.62f : 0.9f));
            g.drawText(c.name, b, juce::Justification::centredLeft, true);
        }
        /* the glass: a soft sheen at the top, the bezel's shadow below */
        auto gl = getLocalBounds().toFloat();
        juce::ColourGradient sh(juce::Colours::white.withAlpha(0.06f), 0, gl.getY(), juce::Colours::transparentWhite, 0, gl.getY() + gl.getHeight() * 0.35f, false);
        g.setGradientFill(sh);
        g.fillRoundedRectangle(gl, 4.0f);
    }
    void poll() override
    {
        const int pad = panel.proc.selectedPad.load();
        const int s = (int)std::lround(panel.proc.value(padParam(pad, PP_SOUND)));
        const auto smp = panel.proc.sampleFile(pad);
        if (s != cur || pad != shownPad || smp != shownSample) {
            cur = s;
            shownPad = pad;
            shownSample = smp;
            repaint();
        }
    }
    void mouseMove(const juce::MouseEvent &e) override
    {
        const int h = soundAt(e.position);
        if (h != hover) {
            hover = h;
            repaint();
        }
    }
    void mouseExit(const juce::MouseEvent &) override
    {
        hover = -1;
        repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        const int s = soundAt(e.position);
        if (s < 0)
            return;
        const int pad = panel.proc.selectedPad.load();
        panel.proc.clearSample(pad);
        panel.proc.setValue(padParam(pad, PP_SOUND), (float)s);
        panel.touch(padParam(pad, PP_SOUND));
        panel.proc.command(DauerwelleProcessor::HIT, pad, 0, 0.8f);
        poll();
    }

private:
    struct Cell { int col, row, sound; juce::String name; };
    static constexpr float HEAD = 26.0f;
    float k() const { return (float)getWidth() / 640.0f; }
    juce::Rectangle<float> cellBox(const Cell &c) const
    {
        const float sx = (float)getWidth() / 640.0f, sy = (float)getHeight() / 350.0f;
        const float cw = (640.0f - 20.0f) / 6.0f, rh = (350.0f - HEAD - 8.0f) / 16.0f;
        return {(10.0f + cw * (float)c.col + 4.0f) * sx, (HEAD + 4.0f + rh * (float)c.row) * sy, (cw - 8.0f) * sx, rh * sy};
    }
    int soundAt(juce::Point<float> p) const
    {
        for (auto &c : cells)
            if (c.sound >= 0 && cellBox(c).expanded(3.0f, 0).contains(p))
                return c.sound;
        return -1;
    }
    Panel &panel;
    std::vector<Cell> cells;
    int cur = -1, shownPad = -1, hover = -1;
    juce::String shownSample;
};

class Grid : public juce::Component, public Panel::Live
{
public:
    explicit Grid(Panel &p) : panel(p) {}
    void paint(juce::Graphics &g) override
    {
        auto &pr = panel.proc;
        const int pat = (int)std::lround(pr.value(G_PATTERN)), pt = juce::jlimit(0, 3, pr.part.load());
        const auto &q = pr.eng().pattern(pat).part[pt];
        const int len = q.length, off = panel.page * 32;
        for (int r = 0; r < NPAD; r++)
            for (int k = 0; k < 32; k++) {
                const int s = off + k;
                auto c = juce::Rectangle<float>(ST_W * (float)k, ST_ROW * (float)r, ST_W, ST_ROW).reduced(2.0f, 3.0f);
                if (k % 4 == 0)
                    c = c.withTrimmedLeft(1.0f);
                const bool inside = s < len;
                const int v = q.v[r][s];
                const float lit = pr.light[r].load();
                if (!inside) {
                    g.setColour(juce::Colour(0xff151618));
                    g.fillRoundedRectangle(c, 2.0f);
                    continue;
                }
                auto base = (k / 4) % 2 == 0 ? juce::Colour(0xff36383c) : juce::Colour(0xff2e3033);
                g.setColour(base);
                g.fillRoundedRectangle(c, 2.0f);
                if (v > 0) {
                    const float a = 0.35f + 0.65f * (float)v / 127.0f;
                    auto on = sui::col::glow.withMultipliedBrightness(0.55f + 0.45f * a);
                    if (s == shownStep && playing)
                        on = on.interpolatedWith(juce::Colours::white, 0.4f + 0.3f * lit);
                    g.setColour(on);
                    g.fillRoundedRectangle(c.reduced(1.0f), 2.0f);
                    g.setColour(juce::Colour(0x50ffffff));
                    g.drawLine(c.getX() + 2, c.getY() + 1.5f, c.getRight() - 2, c.getY() + 1.5f, 0.7f);
                } else if (s == shownStep && playing) {
                    g.setColour(juce::Colour(0x30ffffff));
                    g.fillRoundedRectangle(c, 2.0f);
                }
            }
    }
    void poll() override
    {
        auto &pr = panel.proc;
        const int st = pr.step.load();
        const bool pl = pr.isPlaying.load() || pr.hostRuns.load();
        if (st != shownStep || pl != playing || ++tick % 8 == 0) {
            shownStep = st;
            playing = pl;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        const int r = (int)(e.position.y / ST_ROW), k = (int)(e.position.x / ST_W);
        if (r < 0 || r >= NPAD || k < 0 || k >= 32)
            return;
        auto &pr = panel.proc;
        const int pat = (int)std::lround(pr.value(G_PATTERN)), pt = juce::jlimit(0, 3, pr.part.load());
        const int s = panel.page * 32 + k;
        if (s >= pr.eng().pattern(pat).part[pt].length)
            return;
        const int v = pr.eng().pattern(pat).part[pt].v[r][s];
        float nv = e.mods.isShiftDown() ? 1.0f : (e.mods.isAltDown() || e.mods.isCtrlDown()) ? 0.3f : 100.0f / 127.0f;
        if (v > 0 && !e.mods.isShiftDown() && !e.mods.isAltDown() && !e.mods.isCtrlDown())
            nv = 0.0f;
        painting = nv;
        lastK = k;
        pr.command(DauerwelleProcessor::STEP, r, s, nv);
        panel.selectPad(r);
        juce::Timer::callAfterDelay(30, [sp = juce::Component::SafePointer<Grid>(this)] { if (sp) sp->repaint(); });
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        /* drag along a row: the same on each step */
        const int r = (int)(e.getMouseDownPosition().y / ST_ROW), k = (int)(e.position.x / ST_W);
        if (r < 0 || r >= NPAD || k < 0 || k >= 32 || k == lastK)
            return;
        const int len = panel.proc.eng().pattern((int)std::lround(panel.proc.value(G_PATTERN))).part[juce::jlimit(0, 3, panel.proc.part.load())].length;
        const int from = lastK < 0 ? k : lastK;   /* a fast swipe skips no step */
        for (int i = juce::jmin(from, k); i <= juce::jmax(from, k); ++i)
            if (panel.page * 32 + i < len) panel.proc.command(DauerwelleProcessor::STEP, r, panel.page * 32 + i, painting);
        lastK = k;
        repaint();
    }
    void mouseUp(const juce::MouseEvent &) override { lastK = -1; }
    swtd::Found tip() const { return {nullptr, "STEP GRID"}; }

private:
    Panel &panel;
    int shownStep = -1, tick = 0, lastK = -1;
    float painting = 0.0f;
    bool playing = false;
};

/* STUDIO: a row's name and sound (click: the sound list) */
class RowName : public juce::Component, public Panel::Live
{
public:
    RowName(Panel &p, int i) : panel(p), idx(i) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        const bool sel = panel.proc.selectedPad.load() == idx;
        g.setColour(sel ? juce::Colour(0xff3a2232) : juce::Colour(0xff1b1c1f));
        g.fillRoundedRectangle(r.reduced(1.0f, 2.0f), 3.0f);
        if (lit > 0.02f) {
            g.setColour(sui::col::glow.withAlpha(0.5f * lit));
            g.fillRoundedRectangle(r.reduced(1.0f, 2.0f).withWidth(5.0f), 2.0f);
        }
        sui::print(g, PAD_NAME[idx], r.withTrimmedLeft(10.0f).withWidth(70.0f), 9.5f, juce::Justification::centredLeft);
        g.setColour(sui::col::printDim);
        g.setFont(sui::font(sui::Face::label, 12.0f));
        g.drawText(text, r.withTrimmedLeft(84.0f).withTrimmedRight(4.0f), juce::Justification::centredLeft, true);
    }
    void poll() override
    {
        auto &pr = panel.proc;
        auto smp = pr.sampleFile(idx);
        juce::String t = smp.isNotEmpty() ? juce::File(smp).getFileNameWithoutExtension().toUpperCase()
                                          : juce::String(soundName((int)std::lround(pr.value(padParam(idx, PP_SOUND)))));
        float l = pr.light[idx].load();
        if (t != text || std::abs(l - lit) > 0.05f || (pr.selectedPad.load() == idx) != sel) {
            text = t;
            lit = l;
            sel = pr.selectedPad.load() == idx;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        panel.selectPad(idx);
        if (e.mods.isPopupMenu() || e.position.x > 80.0f)
            panel.soundMenu(idx, this);
        else
            panel.proc.command(DauerwelleProcessor::HIT, idx, 0, 0.8f);
    }
    swtd::Found tip() const { return {nullptr, "SEQ SOUND"}; }

private:
    Panel &panel;
    int idx;
    juce::String text;
    float lit = 0.0f;
    bool sel = false;
};
} // namespace

/* ======================================================================================= panel === */
Panel::DauerwellePanel(DauerwelleProcessor &p) : proc(p)
{
    setOpaque(true);
    build();
    startTimerHz(30);
}

Panel::~DauerwellePanel() { stopTimer(); }

juce::RangedAudioParameter *Panel::param(int i) const { return proc.apvts.getParameter(DauerwelleProcessor::paramId(i)); }

template <class T, class... A> T *Panel::add(std::vector<std::unique_ptr<juce::Component>> &into, A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    into.push_back(std::move(c));
    return raw;
}

void Panel::build()
{
    auto btnAt = [&](std::vector<std::unique_ptr<juce::Component>> &into, juce::Rectangle<float> r, const char *nm) {
        auto *k = add<Btn>(into, juce::String(nm));
        k->setBounds(r.toNearestInt());
        return k;
    };
    auto stepper = [this](Btn *b, int prm, int d) {
        b->prmp = param(prm);
        b->press = [this, prm, d](bool down, const juce::ModifierKeys &m) {
            if (down)
                stepParam(prm, d * (m.isShiftDown() ? 10 : 1));
        };
    };
    auto placeFader = [&](std::vector<std::unique_ptr<juce::Component>> &into, const FaderAt &f) {
        auto *c = add<Fader>(into, *this, f.param, juce::String(f.name));
        c->setBounds(box(f.x - FW * 0.5f, f.y0, f.x + FW * 0.5f, f.y1).toNearestInt());
        return c;
    };
    for (auto &f : COMMON_FADERS)
        placeFader(commonParts, f);
    /* the GATED / HALL key in GATE '81 */
    {
        auto *b = btnAt(commonParts, juce::Rectangle<float>(48.0f, 60.0f).withCentre({1405.0f, 268.0f}), "HALL");
        auto *p = param(R_MODE);
        b->prmp = p;
        b->lit = [p] { return p->getValue() > 0.5f ? 1.0f : 0.0f; };
        b->press = [this, p](bool down, const juce::ModifierKeys &) {
            if (!down)
                return;
            swtd::gestureBegin(p);
            p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            swtd::gestureEnd(p);
            touch(R_MODE);
        };
    }
    /* the keys under the display */
    const char *FK[12] = {"PAT-", "PAT+", "TEMPO-", "TEMPO+", "SOUND-", "SOUND+", "KIT", "SWING", "QUANT", "COPY", "ERASE", "SAMPLE"};
    for (int i = 0; i < 12; i++) {
        auto *b = btnAt(commonParts, juce::Rectangle<float>(FK_W, FK_H).withCentre({fkX(i), FK_Y}), FK[i]);
        switch (i) {
        case 0: stepper(b, G_PATTERN, -1); break;
        case 1: stepper(b, G_PATTERN, 1); break;
        case 2: stepper(b, G_TEMPO, -1); break;
        case 3: stepper(b, G_TEMPO, 1); break;
        case 4:
        case 5:
            b->press = [this, i](bool down, const juce::ModifierKeys &) {
                if (down)
                    stepParam(padParam(proc.selectedPad.load(), PP_SOUND), i == 4 ? -1 : 1);
            };
            break;
        case 6:
            b->press = [this](bool down, const juce::ModifierKeys &) { if (down) kitMenu(); };
            break;
        case 7:   /* the original's swing steps: off, 54, 58, 62 % (the GROOVE fader goes anywhere between) */
            b->prmp = param(G_SWING);
            b->lit = [this] { return proc.value(G_SWING) > 0.01f ? 1.0f : 0.0f; };
            b->press = [this](bool down, const juce::ModifierKeys &) {
                if (!down)
                    return;
                static const float ST[4] = {0.0f, 0.16f, 0.32f, 0.48f};
                const float v = proc.value(G_SWING);
                int k = 0;
                while (k < 3 && ST[k] <= v + 0.01f)
                    k++;
                proc.setValue(G_SWING, ST[k] <= v + 0.01f ? 0.0f : ST[k]);
                touch(G_SWING);
            };
            break;
        case 8: stepper(b, G_QUANT, 1); break;
        case 9:
            b->press = [this](bool down, const juce::ModifierKeys &) { if (down) copyPattern(); };
            break;
        case 10:
            b->press = [this](bool down, const juce::ModifierKeys &m) { if (down) erase(m.isShiftDown()); };
            break;
        case 11:   /* your own sample on the selected pad */
            b->press = [this](bool down, const juce::ModifierKeys &) { if (down) loadSampleFor(proc.selectedPad.load()); };
            break;
        }
    }
    /* the display */
    add<Display>(commonParts, *this)->setBounds(box(372, 186, 888, 340).toNearestInt());
    for (int i = 0; i < 3; i++) {
        auto *b = btnAt(commonParts, viewKey(i), VIEW_N[i]);
        const int v = VIEW_OF[i];
        b->lit = [this, v] { return view == v ? 1.0f : 0.0f; };
        b->press = [this, v](bool down, const juce::ModifierKeys &) { if (down) setView(v); };
    }
    for (int i = 0; i < 2; i++) {   /* UNDO, REDO: beside the views, on every page */
        auto *b = btnAt(commonParts, undoKey(i), i == 0 ? "UNDO" : "REDO");
        b->lit = [this, i] { return (i == 0 ? proc.history.canUndo() : proc.history.canRedo()) ? 0.6f : 0.0f; };
        b->press = [this, i](bool down, const juce::ModifierKeys &) { if (down) undo(i == 1); };
    }
    {   /* STEMS: every pad as its own WAV (common/SwtdStems.h); its name below says how far it is */
        auto *b = btnAt(commonParts, stemsKey(), "STEMS");
        b->lit = [this] { return proc.stems && proc.stems->state == 0 ? 1.0f : 0.0f; };
        auto *k = add<swtd::stems::Key>(commonParts, proc, proc);
        k->setInterceptsMouseClicks(false, false);
        const auto r = stemsKey();
        k->setBounds(juce::Rectangle<float>(r.getX() - 6.0f, r.getBottom() + 3.0f, r.getWidth() + 12.0f, 12.0f).toNearestInt());
        k->paintFn = [](juce::Graphics &g, juce::Rectangle<float> a, const juce::String &w, bool, bool, bool) { sui::print(g, w.toRawUTF8(), a, 8.5f); };
        b->press = [k](bool down, const juce::ModifierKeys &) { if (down) k->click(); };
    }
    /* TRANSPORT: A, B, THAT FILL / REC, STOP, PLAY */
    auto transport = [&](std::vector<std::unique_ptr<juce::Component>> &into, juce::Rectangle<float> a, juce::Rectangle<float> b,
                         juce::Rectangle<float> f, juce::Rectangle<float> rec, juce::Rectangle<float> stop, juce::Rectangle<float> play) {
        auto *ka = btnAt(into, a, "A");
        ka->lit = [this] { int q = proc.queued.load(); int p = proc.part.load(); return (q >= 0 ? q : p) == 0 ? 1.0f : 0.0f; };
        ka->press = [this](bool d, const juce::ModifierKeys &) { if (d) proc.command(DauerwelleProcessor::PART, 0); };
        auto *kb = btnAt(into, b, "B");
        kb->lit = [this] { int q = proc.queued.load(); int p = proc.part.load(); return (q >= 0 ? q : p) == 1 ? 1.0f : 0.0f; };
        kb->press = [this](bool d, const juce::ModifierKeys &) { if (d) proc.command(DauerwelleProcessor::PART, 1); };
        auto *kf = btnAt(into, f, "THAT FILL");
        kf->lit = [this] { return proc.part.load() >= 2 ? 1.0f : 0.0f; };
        kf->press = [this](bool d, const juce::ModifierKeys &) { if (d) proc.command(DauerwelleProcessor::FILL); };
        auto *kr = btnAt(into, rec, "REC");
        kr->lit = [this] { return proc.isRecording.load() ? (std::fmod(now(), 0.6) < 0.4 ? 1.0f : 0.35f) : 0.0f; };
        kr->press = [this](bool d, const juce::ModifierKeys &) {
            if (d)
                proc.command(DauerwelleProcessor::RECORD, proc.isRecording.load() ? 0 : 1);
        };
        auto *ks = btnAt(into, stop, "STOP");
        ks->press = [this](bool d, const juce::ModifierKeys &) { if (d) proc.command(DauerwelleProcessor::STOP); };
        auto *kp = btnAt(into, play, "PLAY");
        kp->lit = [this] {
            if (!(proc.isPlaying.load() || proc.hostRuns.load()))
                return 0.0f;
            return proc.step.load() % 4 == 0 ? 1.0f : 0.45f;
        };
        kp->press = [this](bool d, const juce::ModifierKeys &) { if (d) proc.command(DauerwelleProcessor::PLAY); };
    };
    transport(mainParts, tkey(0, 0), tkey(1, 0), tkey(2, 0), tkey(0, 1), tkey(1, 1), tkey(2, 1));
    /* the selected pad's knobs */
    for (int i = 0; i < NPK; i++) {
        auto *k = placeFader(mainParts, {padParam(0, PAD_K[i]), padKX(i), PAD_FY0, PAD_FY1, PAD_KN[i]});
        const int kk = PAD_K[i];
        k->follow = [this, kk] { return padParam(proc.selectedPad.load(), kk); };
    }
    /* the pads */
    for (int p = 0; p < NPAD; p++)
        add<Pad>(mainParts, *this, p)->setBounds(juce::Rectangle<float>(PAD_BOX, PAD_BOX).withCentre(padAt(p)).toNearestInt());
    /* STUDIO: the transport in a row, the rows with their mixer, the grid */
    {
        auto r = [](int i) { return juce::Rectangle<float>(52.0f, 56.0f).withCentre({110.0f + 58.0f * (float)i, 552.0f}); };
        transport(studioParts, r(0), r(1), r(2), r(3), r(4), r(5));
        auto *l1 = btnAt(studioParts, r(6).translated(20.0f, 0), "LEN-");
        l1->press = [this](bool d, const juce::ModifierKeys &m) {
            if (!d) return;
            const int pat = (int)std::lround(proc.value(G_PATTERN)), pt = juce::jlimit(0, 3, proc.part.load());
            proc.command(DauerwelleProcessor::LENGTH, juce::jmax(1, proc.eng().pattern(pat).part[pt].length - (m.isShiftDown() ? 1 : 4)));
        };
        auto *l2 = btnAt(studioParts, r(7).translated(20.0f, 0), "LEN+");
        l2->press = [this](bool d, const juce::ModifierKeys &m) {
            if (!d) return;
            const int pat = (int)std::lround(proc.value(G_PATTERN)), pt = juce::jlimit(0, 3, proc.part.load());
            proc.command(DauerwelleProcessor::LENGTH, juce::jmin(NSTEP, proc.eng().pattern(pat).part[pt].length + (m.isShiftDown() ? 1 : 4)));
        };
        auto *pg = btnAt(studioParts, r(8).translated(40.0f, 0), "33-64");
        pg->lit = [this] { return page == 1 ? 1.0f : 0.0f; };
        pg->press = [this](bool d, const juce::ModifierKeys &) {
            if (d) {
                page = 1 - page;
                for (auto &c : studioParts)
                    if (dynamic_cast<Grid *>(c.get()))
                        c->repaint();
                repaint();
            }
        };
        auto *outs = btnAt(studioParts, r(9).translated(60.0f, 0), "OUTS");
        auto *po = param(G_OUTS);
        outs->prmp = po;
        outs->lit = [po] { return po->getValue() > 0.5f ? 1.0f : 0.0f; };
        outs->press = [this, po](bool d, const juce::ModifierKeys &) {
            if (!d) return;
            swtd::gestureBegin(po);
            po->setValueNotifyingHost(po->getValue() > 0.5f ? 0.0f : 1.0f);
            swtd::gestureEnd(po);
            touch(G_OUTS);
        };
        auto *sq = btnAt(studioParts, r(10).translated(80.0f, 0), "MIDI");   /* INT / MIDI: the host's notes only */
        auto *ps = param(G_SEQ);
        sq->prmp = ps;
        sq->lit = [ps] { return ps->getValue() > 0.5f ? 1.0f : 0.0f; };
        sq->press = [this, ps](bool d, const juce::ModifierKeys &) {
            if (!d) return;
            swtd::gestureBegin(ps);
            ps->setValueNotifyingHost(ps->getValue() > 0.5f ? 0.0f : 1.0f);
            swtd::gestureEnd(ps);
            touch(G_SEQ);
        };
        for (int p = 0; p < NPAD; p++) {
            const float y = ST_Y0 + ST_ROW * (float)p;
            add<RowName>(studioParts, *this, p)->setBounds(box(72, y, 290, y + ST_ROW).toNearestInt());
            for (int i = 0; i < NPK; i++) {
                auto *k = add<Fader>(studioParts, *this, padParam(p, PAD_K[i]), juce::String(PAD_KN[i]), true);
                k->setBounds(juce::Rectangle<float>(50.0f, ST_ROW - 2.0f).withCentre({322.0f + 54.0f * (float)i, y + ST_ROW * 0.5f}).toNearestInt());
            }
        }
        add<Grid>(studioParts, *this)->setBounds(box(ST_X0, ST_Y0, ST_X0 + ST_W * 32.0f, ST_Y0 + ST_ROW * 12.0f).toNearestInt());
    }
    /* SOUND: the pad keys, the list, the selected pad's shape */
    for (int p = 0; p < NPAD; p++) {
        auto *b = btnAt(soundParts, juce::Rectangle<float>(SND_PW, SND_PH).withCentre(sndPadAt(p)), PAD_NAME[p]);
        b->lit = [this, p] { return juce::jmax(proc.selectedPad.load() == p ? 1.0f : 0.0f, proc.light[p].load() * 0.6f); };
        b->press = [this, p](bool down, const juce::ModifierKeys &) {
            if (!down)
                return;
            selectPad(p);
            proc.command(DauerwelleProcessor::HIT, p, 0, 0.8f);
        };
    }
    add<SoundList>(soundParts, *this)->setBounds(box(432, 548, 1068, 892).toNearestInt());
    for (int i = 0; i < NPK; i++) {
        auto *k = placeFader(soundParts, {padParam(0, PAD_K[i]), shapeX(i), SHAPE_Y0, SHAPE_Y1, PAD_KN[i]});
        const int kk = PAD_K[i];
        k->follow = [this, kk] { return padParam(proc.selectedPad.load(), kk); };
    }
    for (int i = 0; i < 4; i++) {
        auto *b = btnAt(soundParts, juce::Rectangle<float>(56.0f, 40.0f).withCentre({shapeKX(i), SHAPE_KY}), SHAPE_KN[i]);
        switch (i) {
        case 0:   /* the choke group: off, 1, 2 */
            b->lit = [this] { return proc.value(padParam(proc.selectedPad.load(), PP_CHOKE)) > 0.5f ? 1.0f : 0.0f; };
            b->press = [this](bool down, const juce::ModifierKeys &) {
                if (!down)
                    return;
                const int prm = padParam(proc.selectedPad.load(), PP_CHOKE);
                proc.setValue(prm, (float)(((int)std::lround(proc.value(prm)) + 1) % 3));
                touch(prm);
            };
            break;
        case 1:
            b->press = [this](bool down, const juce::ModifierKeys &) { if (down) loadSampleFor(proc.selectedPad.load()); };
            break;
        case 2:
            b->lit = [this] { return proc.sampleFile(proc.selectedPad.load()).isNotEmpty() ? 1.0f : 0.0f; };
            b->press = [this](bool down, const juce::ModifierKeys &) {
                if (down)
                    proc.clearSample(proc.selectedPad.load());
            };
            break;
        default:
            b->press = [this](bool down, const juce::ModifierKeys &) {
                if (down)
                    proc.command(DauerwelleProcessor::HIT, proc.selectedPad.load(), 0, 0.8f);
            };
        }
    }
    setView(proc.studio.load());
}

void Panel::setView(int v)
{
    view = juce::jlimit(0, 2, v);
    proc.studio = view;
    for (auto &c : mainParts)
        c->setVisible(view == 0);
    for (auto &c : studioParts)
        c->setVisible(view == 1);
    for (auto &c : soundParts)
        c->setVisible(view == 2);
    repaint();
}

void Panel::selectPad(int pad)
{
    proc.selectedPad = juce::jlimit(0, NPAD - 1, pad);
    shownParam = -1;
    msg[0] = {};
}

void Panel::touch(int prm)
{
    shownParam = prm;
    msg[0] = {};
    shownAt = now();
}

void Panel::say(const juce::String &a, const juce::String &b)
{
    shownParam = -1;
    msg[0] = a;
    msg[1] = b;
    shownAt = now();
}

void Panel::stepParam(int prm, int d)
{
    auto *p = param(prm);
    if (p == nullptr)
        return;
    const auto &pd = PARAMS[prm];
    float v = std::round(p->convertFrom0to1(p->getValue())) + (float)d;
    if (pd.kind == I && (prm == G_QUANT || prm == G_PATTERN || prm >= NGLOBAL))   /* (round and round) */
        v = v > pd.max ? pd.min : (v < pd.min ? pd.max : v);
    v = juce::jlimit(pd.min, pd.max, v);
    swtd::gestureBegin(p);
    p->setValueNotifyingHost(p->convertTo0to1(v));
    swtd::gestureEnd(p);
    touch(prm);
}

void Panel::kitMenu()
{
    juce::PopupMenu m, user;
    const int cur = proc.getCurrentProgram();
    for (int i = 0; i < numPresets(); i++)
        m.addItem(1 + i, presetName(i), true, i == cur);
    std::map<juce::String, juce::PopupMenu> cats;
    for (size_t i = 0; i < proc.userPresets.size(); i++) {
        const int idx = numPresets() + (int)i;
        auto &c = proc.userCategories[i];
        if (c.isEmpty())
            user.addItem(1 + idx, proc.userPresets[i].name, true, idx == cur);
        else
            cats[c].addItem(1 + idx, proc.userPresets[i].name, true, idx == cur);
    }
    for (auto &[name, sub] : cats)
        user.addSubMenu(name, sub);
    if (proc.userPresets.size() > 0) {
        m.addSeparator();
        m.addSubMenu("Your kits", user);
    }
    m.addSeparator();
    m.addItem(9001, "Save the kit as ...");
    m.addItem(9002, "Import kits ...");
    m.addItem(9003, "Open the kit folder");
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self](int r) {
        if (!self || r <= 0)
            return;
        if (r == 9001)
            self->saveDialog();
        else if (r == 9002) {
            self->chooser = std::make_unique<juce::FileChooser>("Import DAUERWELLE kits", juce::File(), "*.dwkit");
            self->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
                                           juce::FileBrowserComponent::canSelectMultipleItems,
                                       [self](const juce::FileChooser &fc) {
                                           if (!self)
                                               return;
                                           auto dir = DauerwelleProcessor::presetFolder();
                                           dir.createDirectory();
                                           for (auto &f : fc.getResults())
                                               f.copyFileTo(dir.getChildFile(f.getFileName()));
                                           self->proc.loadUserPresets();
                                       });
        } else if (r == 9003) {
            auto dir = DauerwelleProcessor::presetFolder();
            dir.createDirectory();
            dir.revealToUser();
        } else {
            self->proc.setCurrentProgram(r - 1);
            self->say("KIT", self->proc.getProgramName(r - 1).fromFirstOccurrenceOf("SIGNATURE ", false, false).toUpperCase());
            if (self->msg[1].isEmpty())
                self->msg[1] = self->proc.getProgramName(r - 1).toUpperCase();
        }
    });
}

void Panel::soundMenu(int pad, juce::Component *near)
{
    juce::PopupMenu m;
    std::map<juce::String, juce::PopupMenu> groups;
    juce::StringArray order;
    const int cur = (int)std::lround(proc.value(padParam(pad, PP_SOUND)));
    for (int s = 0; s < numSounds(); s++) {
        juce::String gname = soundGroup(s);
        if (!order.contains(gname))
            order.add(gname);
        groups[gname].addItem(1 + s, soundName(s), true, s == cur && proc.sampleFile(pad).isEmpty());
    }
    for (auto &gname : order)
        m.addSubMenu(gname, groups[gname]);
    m.addSeparator();
    m.addItem(9001, "Load your own sample ...");
    if (proc.sampleFile(pad).isNotEmpty())
        m.addItem(9002, "Back to the kit's sound");
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(near), [self, pad](int r) {
        if (!self || r <= 0)
            return;
        if (r == 9001)
            self->loadSampleFor(pad);
        else if (r == 9002)
            self->proc.clearSample(pad);
        else {
            self->proc.clearSample(pad);
            self->proc.setValue(padParam(pad, PP_SOUND), (float)(r - 1));
            self->touch(padParam(pad, PP_SOUND));
            self->proc.command(DauerwelleProcessor::HIT, pad, 0, 0.8f);
        }
    });
}

void Panel::loadSampleFor(int pad)
{
    chooser = std::make_unique<juce::FileChooser>("A sample for pad " + juce::String(pad + 1), juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    juce::Component::SafePointer<Panel> self(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self, pad](const juce::FileChooser &fc) {
        if (!self || fc.getResult() == juce::File())
            return;
        if (self->proc.loadSample(pad, fc.getResult())) {
            self->say(juce::String("PAD ") + juce::String(pad + 1), fc.getResult().getFileNameWithoutExtension().toUpperCase());
            self->proc.command(DauerwelleProcessor::HIT, pad, 0, 0.8f);
        } else
            self->say("NO SAMPLE", "WAV AIFF FLAC ONLY");
    });
}

bool Panel::isInterestedInFileDrag(const juce::StringArray &files)
{
    for (auto &f : files)
        if (juce::File(f).hasFileExtension("wav;aif;aiff;flac"))
            return true;
    return false;
}

void Panel::filesDropped(const juce::StringArray &files, int x, int y)
{
    /* onto a pad (or a STUDIO row): that pad; elsewhere: the selected one */
    int pad = proc.selectedPad.load();
    auto pt = getLocalPoint(nullptr, localPointToGlobal(juce::Point<int>(x, y)));
    for (auto *c : getChildren())
        if (c->isVisible() && c->getBounds().contains(pt)) {
            if (auto *p = dynamic_cast<Pad *>(c))
                pad = p->idx;
            else if (dynamic_cast<RowName *>(c))
                pad = juce::jlimit(0, NPAD - 1, (int)(((float)pt.y * (float)H / (float)getHeight() - ST_Y0) / ST_ROW));
        }
    for (auto &f : files)
        if (proc.loadSample(pad, juce::File(f))) {
            selectPad(pad);
            say(juce::String("PAD ") + juce::String(pad + 1), juce::File(f).getFileNameWithoutExtension().toUpperCase());
            proc.command(DauerwelleProcessor::HIT, pad, 0, 0.8f);
            break;
        }
}

void Panel::undo(bool redo)
{
    auto &h = proc.history;
    const auto what = redo ? h.redoLabel() : h.undoLabel();
    const bool any = redo ? h.redo() : h.undo();
    say(redo ? "REDO" : "UNDO", any ? what : juce::String("NOTHING LEFT"));
    for (auto &c : studioParts)
        if (dynamic_cast<Grid *>(c.get()))
            c->repaint();
}

void Panel::copyPattern()
{
    const int pat = (int)std::lround(proc.value(G_PATTERN));
    int to = -1;
    for (int i = NUSER0; i < NPATTERN && to < 0; i++)
        if (!proc.eng().userEdited(i) && proc.eng().pattern(i).empty())
            to = i;
    if (to < 0) {
        say("NO ROOM", "ALL USER PATTERNS USED");
        return;
    }
    proc.command(DauerwelleProcessor::COPY_USER, pat, to);
    proc.setValue(G_PATTERN, (float)to);
    char v[16];
    paramText(G_PATTERN, (float)to, v, sizeof v);
    say(juce::String("COPIED > ") + juce::String(v), "EDIT IT, RECORD INTO IT");
}

void Panel::erase(bool whole)
{
    const int sp = proc.selectedPad.load();
    if (whole) {
        proc.command(DauerwelleProcessor::CLEAR_PART);
        say("ERASED", "THE WHOLE PART");
    } else {
        proc.command(DauerwelleProcessor::CLEAR_TRACK, sp);
        say("ERASED", juce::String(PAD_NAME[sp]) + " IN THIS PART");
    }
}

void Panel::saveDialog()
{
    if (dialog != nullptr)
        return;
    auto *w = new juce::AlertWindow("Save the kit", "A name for it:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("name", proc.getProgramName(proc.getCurrentProgram()));
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog = w;
    juce::Component::SafePointer<Panel> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && r == 1)
                               self->proc.writePreset(w->getTextEditorContents("name"));
                       }),
                       true);
}

void Panel::pollAll()
{
    for (auto *l : live)
        l->poll();
}

void Panel::timerCallback()
{
    for (auto *l : live)
        if (auto *c = dynamic_cast<juce::Component *>(l); c && c->isVisible())
            l->poll();
    if (const int gen = sui::knobGeneration(); gen != knobGen) {
        knobGen = gen;
        for (auto *c : getChildren())
            c->repaint();
    }
    if (lastResize > 0.0 && now() - lastResize > 0.25) {
        lastResize = 0.0;
        bgScale[0] = bgScale[1] = bgScale[2] = 0.0f;
        repaint();
    }
}

void Panel::resized() { lastResize = now(); }

std::vector<szoom::Section> Panel::zoomSections()
{
    std::vector<szoom::Section> v;
    for (auto &s : MAIN_SEC)
        if (s.title[0]) {
            auto a = box(s.x0, s.y0, s.x1, s.y1);
            float w = sui::textWidth(sui::font(sui::Face::wide, 12.0f).withExtraKerningFactor(0.3f), s.title) + 24.0f;
            v.push_back({a, juce::Rectangle<float>(w, 18.0f).withCentre({a.getCentreX(), a.getY() + 13.0f})});
        }
    return v;
}

/* ------------------------------------------------------------------------------- the picture --- */
void Panel::paint(juce::Graphics &g)
{
    const int pg = view;
    const float sc = pixelScale(g) * (float)getWidth() / (float)W;
    if (bg[pg].isNull() || (bgScale[pg] != sc && lastResize == 0.0)) {
        const float s2 = juce::jlimit(0.5f, 3.0f, sc);
        bg[pg] = swtd::picture(juce::Image::RGB, (int)std::lround(W * s2), (int)std::lround(H * s2), true);
        juce::Graphics gg(bg[pg]);
        gg.addTransform(juce::AffineTransform::scale(s2));
        bgScale[pg] = sc;
        renderBackground(gg, view);
    }
    g.drawImage(bg[pg], getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

void Panel::renderBackground(juce::Graphics &g, int pageView)
{
    const bool studioPage = pageView == 1, soundPage = pageView == 2;
    const float sc = juce::jlimit(1.0f, 3.0f, bgScale[pageView] > 0 ? bgScale[pageView] : 1.0f);
    /* the desk under it, the case's shadow */
    g.fillAll(juce::Colour(0xff0b0b0d));
    const auto face = box(30, 30, 1470, 930);
    {
        juce::DropShadow ds(juce::Colour(0xa0000000), 26, {0, 10});
        juce::Path p;
        p.addRoundedRectangle(face, 30.0f);
        ds.drawForPath(g, p);
    }
    /* the case: textured plastic, the wedge's top slope a shade lighter, a bevel at the edge */
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path p;
        p.addRoundedRectangle(face, 30.0f);
        g.reduceClipRegion(p);
        g.setColour(sui::col::panel);
        g.fillRect(face);
        g.setColour(sui::col::panel.brighter(0.06f));
        g.fillRect(box(30, 30, 1470, 150));
        sui::powderCoat(g, face, sc, sui::col::panel, false);
        juce::ColourGradient slope(juce::Colour(0x00000000), 0, 140, juce::Colour(0x40000000), 0, 156, false);
        g.setGradientFill(slope);
        g.fillRect(box(30, 140, 1470, 156));
        g.setColour(juce::Colour(0x18ffffff));
        g.fillRect(box(30, 156, 1470, 157));
    }
    g.setColour(juce::Colour(0x40ffffff));
    g.drawRoundedRectangle(face.reduced(1.0f), 30.0f, 1.2f);
    g.setColour(juce::Colour(0x90000000));
    g.drawRoundedRectangle(face.reduced(3.0f).translated(0, 1.5f), 28.0f, 1.0f);
    sui::caseWear(g, face, 1985);
    /* the lettering and the pinstripe */
    sui::chromeText(g, "DAUERWELLE", box(74, 48, 520, 120), 0.2f);
    sui::print(g, "SYNTHWAVE DRUM MACHINE", box(548, 92, 900, 112), 11.0f, juce::Justification::centredLeft, sui::col::print, 0.4f);
    sui::sunsetStripe(g, box(70, 128, 1430, 138));
    /* the sections: a darker plate, a thin band around it */
    const Sec *secs = studioPage ? STUDIO_SEC : soundPage ? SOUND_SEC : MAIN_SEC;
    const int nsec = studioPage ? (int)std::size(STUDIO_SEC) : soundPage ? (int)std::size(SOUND_SEC) : (int)std::size(MAIN_SEC);
    for (int i = 0; i < nsec; i++) {
        auto r = box(secs[i].x0, secs[i].y0, secs[i].x1, secs[i].y1);
        g.setColour(sui::col::band);
        g.fillRoundedRectangle(r.expanded(3.0f), 12.0f);
        g.setColour(sui::col::plate);
        g.fillRoundedRectangle(r, 10.0f);
        g.setColour(juce::Colour(0x28000000));
        g.drawRoundedRectangle(r.reduced(0.6f), 10.0f, 1.2f);
    }
    sui::powderCoat(g, face, sc, sui::col::plate, false);
    for (int i = 0; i < nsec; i++) {
        auto r = box(secs[i].x0, secs[i].y0, secs[i].x1, secs[i].y1);
        if (secs[i].title[0])
            sui::print(g, secs[i].title, juce::Rectangle<float>(r.getX(), r.getY() + 5.0f, r.getWidth(), 16.0f), 12.5f,
                       juce::Justification::centred, sui::col::print, 0.45f);
    }
    /* the knobs' dials and names */
    auto faderName = [&](const FaderAt &f) {
        sui::print(g, f.name, juce::Rectangle<float>(f.x - 28.0f, f.y0 - 17.0f, 56.0f, 13.0f), 9.5f, juce::Justification::centred, sui::col::print, 0.05f);
    };
    for (auto &f : COMMON_FADERS)
        faderName(f);
    sui::print(g, "HALL", box(1381, 218, 1429, 232), 9.5f);
    /* the keys under the display: their names, the groups */
    {
        const char *FK[12] = {"-", "+", "-", "+", "-", "+", "KIT", "SWING", "QUANT", "COPY", "ERASE", "SAMPLE"};
        for (int i = 0; i < 12; i++)
            sui::print(g, FK[i], juce::Rectangle<float>(fkX(i) - 23.0f, FK_Y + FK_H * 0.5f + 2.0f, 46.0f, 13.0f), i < 6 ? 12.0f : 8.5f);
        const char *GN[3] = {"PATTERN", "TEMPO", "SOUND"};
        for (int k = 0; k < 3; k++) {
            float x0 = fkX(2 * k) - 20.0f, x1 = fkX(2 * k + 1) + 20.0f;
            sui::print(g, GN[k], juce::Rectangle<float>(x0, FK_Y - FK_H * 0.5f - 16.0f, x1 - x0, 13.0f), 9.0f);
            g.setColour(sui::col::print.withAlpha(0.45f));
            g.drawLine(x0 + 2.0f, FK_Y - FK_H * 0.5f - 2.0f, x1 - 2.0f, FK_Y - FK_H * 0.5f - 2.0f, 0.8f);
        }
    }
    /* the display's bezel */
    {
        auto o = box(372, 186, 888, 340);
        g.setColour(juce::Colour(0xff060607));
        g.fillRoundedRectangle(o.expanded(6.0f), 5.0f);
        g.setColour(juce::Colour(0x26ffffff));
        g.drawRoundedRectangle(o.expanded(6.0f).translated(0, 0.8f), 5.0f, 0.8f);
    }
    for (int i = 0; i < 2; i++) {
        auto r = undoKey(i);
        sui::print(g, i == 0 ? "UNDO" : "REDO", juce::Rectangle<float>(r.getX() - 6.0f, r.getBottom() + 3.0f, r.getWidth() + 12.0f, 12.0f), 8.5f);
    }
    for (int i = 0; i < 3; i++) {   /* the view keys' names */
        auto r = viewKey(i);
        sui::print(g, VIEW_N[i], juce::Rectangle<float>(r.getX() - 6.0f, r.getBottom() + 3.0f, r.getWidth() + 12.0f, 12.0f), 8.5f);
    }
    if (soundPage) {
        for (int p = 0; p < NPAD; p++) {
            auto c = sndPadAt(p);
            sui::print(g, PAD_NAME[p], juce::Rectangle<float>(c.x - 50.0f, c.y + SND_PH * 0.5f + 3.0f, 100.0f, 12.0f), 9.0f);
        }
        for (int i = 0; i < NPK; i++)
            faderName({0, shapeX(i), SHAPE_Y0, SHAPE_Y1, PAD_KN[i]});
        for (int i = 0; i < 4; i++)
            sui::print(g, SHAPE_KN[i], juce::Rectangle<float>(shapeKX(i) - 34.0f, SHAPE_KY + 23.0f, 68.0f, 12.0f), 8.5f);
        auto o = box(432, 548, 1068, 892);   /* the list's bezel */
        g.setColour(juce::Colour(0xff060607));
        g.fillRoundedRectangle(o.expanded(6.0f), 5.0f);
        g.setColour(juce::Colour(0x26ffffff));
        g.drawRoundedRectangle(o.expanded(6.0f).translated(0, 0.8f), 5.0f, 0.8f);
    } else if (!studioPage) {
        /* the transport keys' names, the pad knobs, the pads' names */
        const char *TN[6] = {"A", "B", "THAT FILL", "REC", "STOP", "PLAY"};
        for (int i = 0; i < 6; i++) {
            auto r = tkey(i % 3, i / 3);
            sui::print(g, TN[i], juce::Rectangle<float>(r.getX(), r.getBottom() - 6.0f, r.getWidth(), 14.0f), 10.5f);
        }
        sui::print(g, "SELECTED PAD", box(70, 760, 450, 772), 8.5f, juce::Justification::centred, sui::col::printDim, 0.3f);
        g.setColour(sui::col::print.withAlpha(0.18f));
        g.drawLine(80.0f, 766.0f, 192.0f, 766.0f, 0.8f);
        g.drawLine(328.0f, 766.0f, 440.0f, 766.0f, 0.8f);
        for (int i = 0; i < NPK; i++)
            faderName({0, padKX(i), PAD_FY0, PAD_FY1, PAD_KN[i]});
        for (int p = 0; p < NPAD; p++) {
            auto c = padAt(p);
            sui::print(g, PAD_NAME[p], juce::Rectangle<float>(c.x - 70.0f, c.y + PAD_BOX * 0.5f - 12.0f, 140.0f, 14.0f), 10.5f);
            sui::print(g, juce::String(p + 1), juce::Rectangle<float>(c.x - PAD_BOX * 0.38f, c.y - PAD_BOX * 0.5f + 0.0f, 20.0f, 12.0f), 8.0f,
                       juce::Justification::centredLeft, sui::col::printDim);
        }
    } else {
        const char *TN[11] = {"A", "B", "FILL", "REC", "STOP", "PLAY", "LEN -", "LEN +", "PAGE", "OUTS", "MIDI"};
        for (int i = 0; i < 11; i++) {
            float x = 110.0f + 58.0f * (float)i + (i >= 6 ? 20.0f : 0.0f) + (i >= 8 ? 20.0f : 0.0f) + (i >= 9 ? 20.0f : 0.0f) + (i >= 10 ? 20.0f : 0.0f);
            sui::print(g, TN[i], juce::Rectangle<float>(x - 30.0f, 576.0f, 60.0f, 12.0f), 8.0f, juce::Justification::centred, sui::col::printDim);
        }
        for (int i = 0; i < NPK; i++)
            sui::print(g, PAD_KN[i], juce::Rectangle<float>(322.0f + 54.0f * (float)i - 27.0f, ST_Y0 - 1.0f - 14.0f, 54.0f, 12.0f), 8.0f,
                       juce::Justification::centred, sui::col::printDim);
        for (int k = 0; k < 32; k += 4)
            sui::print(g, juce::String(k + 1), juce::Rectangle<float>(ST_X0 + ST_W * (float)k, ST_Y0 - 15.0f, ST_W * 2.0f, 12.0f), 8.0f,
                       juce::Justification::centredLeft, sui::col::printDim);
        sui::print(g, "CLICK A STEP  .  SHIFT: ACCENT  .  ALT: GHOST  .  DRAG ALONG A ROW", box(640, 905, 1280, 917), 7.5f,
                   juce::Justification::centredLeft, sui::col::printDim, 0.05f);
        sui::print(g, "SEQ", box(1200, 545, 1430, 562), 12.5f, juce::Justification::centredRight, sui::col::print, 0.45f);
    }
    /* the studio's notes: masking tape on the case, a radio station's sticker */
    /* the maker's tag, bottom right of the face */
    {
        auto tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
        if (tag.isValid()) {
            auto r = box(1300, 904, 1440, 926);
            g.setOpacity(0.85f);
            g.drawImage(tag, r, juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
    }
    /* dust: grains everywhere between the parts, gathered thicker along the plates' edges and in their corners, and
       hairs - thin fibres lying about, a few curled. Never on a fader, key, pad or the display. */
    {
        auto onPart = [&](juce::Point<float> p) {
            for (auto &f : COMMON_FADERS)
                if (box(f.x - FW * 0.5f - 3.0f, f.y0 - 3.0f, f.x + FW * 0.5f + 3.0f, f.y1 + 3.0f).contains(p))
                    return true;
            if (box(362, 178, 898, 348).contains(p))
                return true;
            for (int i = 0; i < 12; i++)
                if (juce::Rectangle<float>(FK_W + 4.0f, FK_H + 4.0f).withCentre({fkX(i), FK_Y}).contains(p))
                    return true;
            if (juce::Rectangle<float>(56.0f, 66.0f).withCentre({1405.0f, 268.0f}).contains(p))
                return true;
            for (int i = 0; i < 3; i++)
                if (viewKey(i).expanded(4.0f).contains(p) || undoKey(juce::jmin(i, 1)).expanded(4.0f).contains(p))
                    return true;
            if (soundPage) {
                if (box(420, 520, 1080, 900).contains(p))
                    return true;
                for (int q = 0; q < NPAD; q++)
                    if (juce::Rectangle<float>(SND_PW + 6.0f, SND_PH + 6.0f).withCentre(sndPadAt(q)).contains(p))
                        return true;
                for (int i = 0; i < NPK; i++)
                    if (box(shapeX(i) - FW * 0.5f - 3.0f, SHAPE_Y0 - 3.0f, shapeX(i) + FW * 0.5f + 3.0f, SHAPE_Y1 + 3.0f).contains(p))
                        return true;
                for (int i = 0; i < 4; i++)
                    if (juce::Rectangle<float>(62.0f, 46.0f).withCentre({shapeKX(i), SHAPE_KY}).contains(p))
                        return true;
            } else if (!studioPage) {
                for (int q = 0; q < NPAD; q++)
                    if (juce::Rectangle<float>(PAD_BOX * 0.86f, PAD_BOX * 0.86f).withCentre(padAt(q)).contains(p))
                        return true;
                for (int c = 0; c < 3; c++)
                    for (int r = 0; r < 2; r++)
                        if (tkey(c, r).reduced(8.0f, 10.0f).contains(p))
                            return true;
                for (int i = 0; i < NPK; i++)
                    if (box(padKX(i) - FW * 0.5f - 3.0f, PAD_FY0 - 3.0f, padKX(i) + FW * 0.5f + 3.0f, PAD_FY1 + 3.0f).contains(p))
                        return true;
            } else if (box(66, 520, 1440, 900).contains(p))
                return true;
            return false;
        };
        juce::Random rnd(4711);
        const Sec *sc2 = studioPage ? STUDIO_SEC : soundPage ? SOUND_SEC : MAIN_SEC;
        const int ns2 = studioPage ? (int)std::size(STUDIO_SEC) : soundPage ? (int)std::size(SOUND_SEC) : (int)std::size(MAIN_SEC);
        auto grain = [&](juce::Point<float> p, float big) {
            if (!face.contains(p) || onPart(p))
                return;
            const float r = (0.22f + rnd.nextFloat() * 0.4f) * big;
            const bool dark = rnd.nextFloat() < 0.15f;
            g.setColour((dark ? juce::Colour(0xff3a342c) : juce::Colour(0xffd2ccc0)).withAlpha(0.18f + 0.35f * rnd.nextFloat()));
            g.fillEllipse(p.x - r, p.y - r * (0.7f + 0.3f * rnd.nextFloat()), 2 * r, 2 * r);
        };
        for (int i = 0; i < 2800; i++)   /* scattered */
            grain({face.getX() + rnd.nextFloat() * face.getWidth(), face.getY() + rnd.nextFloat() * face.getHeight()}, 1.0f);
        for (int k = 0; k < ns2; k++) {   /* gathered along each plate's edge, thickest in the lower corners */
            auto r = box(sc2[k].x0, sc2[k].y0, sc2[k].x1, sc2[k].y1);
            for (int i = 0; i < 280; i++) {
                const float t = rnd.nextFloat();
                const int side = rnd.nextInt(4);
                const float in = std::pow(rnd.nextFloat(), 2.0f) * 7.0f + 2.0f;
                juce::Point<float> p = side == 0 ? juce::Point<float>(r.getX() + t * r.getWidth(), r.getY() + in)
                                     : side == 1 ? juce::Point<float>(r.getX() + t * r.getWidth(), r.getBottom() - in)
                                     : side == 2 ? juce::Point<float>(r.getX() + in, r.getY() + t * r.getHeight())
                                                 : juce::Point<float>(r.getRight() - in, r.getY() + t * r.getHeight());
                grain(p, side == 1 ? 1.2f : 0.9f);
            }
            for (int c = 0; c < 2; c++)
                for (int i = 0; i < 40; i++) {
                    const float a = rnd.nextFloat() * 1.5708f, d = std::pow(rnd.nextFloat(), 1.5f) * 16.0f + 3.0f;
                    grain(c == 0 ? juce::Point<float>(r.getX() + std::cos(a) * d, r.getBottom() - std::sin(a) * d)
                                 : juce::Point<float>(r.getRight() - std::cos(a) * d, r.getBottom() - std::sin(a) * d), 1.1f);
                }
        }
        /* the hairs */
        for (int i = 0, made = 0; i < 900 && made < 80; i++) {
            const juce::Point<float> p0(face.getX() + 20.0f + rnd.nextFloat() * (face.getWidth() - 40.0f), face.getY() + 20.0f + rnd.nextFloat() * (face.getHeight() - 40.0f));
            const float len = 7.0f + std::pow(rnd.nextFloat(), 1.6f) * 30.0f, a = rnd.nextFloat() * 6.2832f;
            const float curl = (rnd.nextFloat() - 0.5f) * (rnd.nextFloat() < 0.25f ? 3.0f : 1.0f);
            const juce::Point<float> p3(p0.x + std::cos(a) * len, p0.y + std::sin(a) * len);
            const juce::Point<float> p1(p0.x + std::cos(a + curl) * len * 0.4f, p0.y + std::sin(a + curl) * len * 0.4f);
            const juce::Point<float> p2(p3.x - std::cos(a - curl) * len * 0.4f, p3.y - std::sin(a - curl) * len * 0.4f);
            bool clear = true;
            for (float t = 0.0f; t <= 1.0f && clear; t += 0.1f) {
                const float u = 1.0f - t;
                const juce::Point<float> q = p0 * (u * u * u) + p1 * (3 * u * u * t) + p2 * (3 * u * t * t) + p3 * (t * t * t);
                clear = face.reduced(6.0f).contains(q) && !onPart(q);
            }
            if (!clear)
                continue;
            juce::Path h;
            h.startNewSubPath(p0);
            h.cubicTo(p1, p2, p3);
            const bool dark = rnd.nextFloat() < 0.3f;
            const float w = 0.38f + rnd.nextFloat() * 0.4f;
            g.setColour(juce::Colour(0x40000000));
            g.strokePath(h, juce::PathStrokeType(w * 1.2f), juce::AffineTransform::translation(0.4f, 0.6f));
            g.setColour((dark ? juce::Colour(0xff2e2a26) : juce::Colour(0xffd8d2c6)).withAlpha(0.35f + 0.3f * rnd.nextFloat()));
            g.strokePath(h, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            made++;
        }
    }
}

/* ======================================================================================= editor === */
DauerwelleEditor::DauerwelleEditor(DauerwelleProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    setWantsKeyboardFocus(true);
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, DauerwellePanel::W, DauerwellePanel::H);
    zoom.setSections(panel.zoomSections());
    const double W = DauerwellePanel::W, H = DauerwellePanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    const double first = juce::jmin(1.0, 0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H);
    const double last = winsize::last("DAUERWELLE", -1.0);
    const auto sc = winmath::start(W, H, area.getWidth(), area.getHeight(), proc.uiScaleSet.load(), (double)proc.uiScale.load(), last > 0.0 ? last : first);
    setResizable(true, true);
    setResizeLimits((int)(W * 0.35), (int)(H * 0.35), (int)(W * sc.most), (int)(H * sc.most));
    getConstrainer()->setFixedAspectRatio(W / H);
    sized = true;
    setSize((int)std::lround(W * sc.start), (int)std::lround(H * sc.start));
    help.withManual(kManual, juce::String::fromUTF8("DAUERWELLE"));
    addAndMakeVisible(help);
    help.kofiSide(-1);   /* Ko-fi left of the ?, the pair centred between SEQ and the edge */
    help.place(0.9476f, 0.095f, 0.018f);
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Fader *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Btn *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Pad *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Display *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Grid *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<RowName *>(&c)) return k->tip();
        return {};
    });
    if (welcome::pending("DAUERWELLE")) {
        welcome::Card::Info wi;
        wi.plugin = "DAUERWELLE";
        wi.title = "DAUERWELLE";
        wi.glow = sui::col::glow;
        wi.signature = {"NEON HIGHWAY", "NIGHT AIR 1981", "MALL MEMORIES"};
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<DauerwelleEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

void DauerwelleEditor::setScaleFactor(float newScale)
{
    AudioProcessorEditor::setScaleFactor(newScale);
    const double W = DauerwellePanel::W, H = DauerwellePanel::H;
    auto &ds = juce::Desktop::getInstance().getDisplays();
    const auto *d = isShowing() ? ds.getDisplayForRect(getScreenBounds()) : ds.getPrimaryDisplay();
    if (d != nullptr) {
        const double eff = juce::jmax(1.0, (double)newScale / juce::jmax(0.25, d->scale > 0.0 ? d->scale : 1.0));
        const auto a = d->userArea;
        const double most = juce::jmax(0.35, juce::jmin((a.getWidth() - 40.0) / W, (a.getHeight() - 90.0) / H) / eff);
        setResizeLimits((int)(W * 0.35), (int)(H * 0.35), (int)(W * most), (int)(H * most));
    }
    swtd::fitToScreen(*this);
}

void DauerwelleEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(0.9476f, 0.095f, 0.018f);
    const float s = (float)getWidth() / (float)DauerwellePanel::W;
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("DAUERWELLE", (double)s);
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<sui::Resources> r0;
};

} // namespace

juce::AudioProcessorEditor *DauerwelleProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new DauerwelleEditor(*this); }
