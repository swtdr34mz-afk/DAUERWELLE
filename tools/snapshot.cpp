/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing. Before it, the processor runs
 * as a host drives it (notes, state out and in). Right-click on every knob must change nothing (the host's menu).
 *   DauerwelleShot out.png [scale] [program] [view 0 PANEL / 1 SEQ / 2 SOUND]      ZOOM=n: section n alone */
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "ui/DwUi.h"
#include "SwtdLink.h"
#include "../common/tools/link_test.h"
#include "../common/tools/undo_test.h"

/* SWTD Link: led by a host = alone; UNDO | REDO */
static int linkTest()
{
    auto make = [](int blk) -> std::unique_ptr<juce::AudioProcessor> {
        auto p = std::make_unique<DauerwelleProcessor>();
        p->setPlayConfigDetails(0, p->getTotalNumOutputChannels(), 48000.0, blk);
        p->prepareToPlay(48000.0, blk);
        dw::PartSeq a;
        for (int s = 0; s < 16; s += 4) a.v[0][s] = (juce::uint8)(100 + s);
        a.v[1][4] = a.v[1][12] = 90; a.v[1][13] = 40;
        for (int s = 0; s < 16; s++) a.v[3][s] = (juce::uint8)(s % 2 ? 50 : 100);
        p->eng().pattern(0).part[dw::MAIN_A] = a;
        p->eng().markEdited(0, true);
        p->setValue(dw::G_SWING, 0.6f);
        return p;
    };
    linktest::Machine m{make, [](juce::AudioProcessor &p, int i) { return static_cast<DauerwelleProcessor &>(p).eng().firedNum(i); }, dw::NPAD, "2"};
    int fails = linktest::run(m);
    auto ap = make(512);
    auto &p = static_cast<DauerwelleProcessor &>(*ap);
    juce::AudioBuffer<float> buf(p.getTotalNumOutputChannels(), 512);
    juce::MidiBuffer none;
    auto on = [&](int s) { return p.eng().pattern(0).part[dw::MAIN_A].v[5][s] != 0; };
    return fails + undotest::run(p.history, p, [&](int s) { p.command(DauerwelleProcessor::STEP, 5, s, on(s) ? 0.0f : 0.8f); p.processBlock(buf, none); }, on);
}

/* the manual behind the "?": it opens with all of its text, and ends where its list ends, with the closing line and without */
static int manualTest()
{
    DauerwelleProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    static const swtd::ManLine open[] = { { 'H', "One", "" }, { 'P', "the last line", "" } };
    const int n = (int)std::size(kManual);
    int fails = 0;
    auto read = [&](const swtd::ManLine *l, int count, const juce::String &last) {
        swtd::ManualView::show(*ed->getChildComponent(0), l, "TEST", count);
        juce::String text;
        for (int i = ed->getNumChildComponents(); --i >= 0;)
            if (auto *v = dynamic_cast<swtd::ManualView *>(ed->getChildComponent(i))) {
                for (auto *c : v->getChildren()) if (auto *t = dynamic_cast<juce::TextEditor *>(c)) text = t->getText();
                delete v;
            }
        const bool ok = text.trimEnd().endsWith(last);
        std::printf("%s manual: ends with \"%s\"\n", ok ? "ok  " : "FAIL", text.trimEnd().getLastCharacters(40).toRawUTF8());
        fails += !ok;
    };
    read(kManual, 1 << 30, juce::String::fromUTF8(kManual[n - 2].a));
    read(open, (int)std::size(open), "the last line");
    if (kManual[n - 1].a != nullptr) { std::printf("FAIL manual: no closing line\n"); ++fails; }
    return fails;
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (std::getenv("LINKTEST") != nullptr)
        return linkTest() + manualTest();
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int prog = argc > 3 ? std::atoi(argv[3]) : 1;
    int view = argc > 4 ? std::atoi(argv[4]) : 0;
    DauerwelleProcessor proc;
    proc.setCurrentProgram(prog);
    {
        /* SWTD Link: twelve pads with their knobs and the playing pattern; "daw" quiets the own sequencer */
        juce::MemoryBlock mb;
        proc.getStateInformation(mb);
        auto x = juce::AudioProcessor::getXmlFromBinary(mb.getData(), (int)mb.getSize());
        auto st = juce::ValueTree::fromXml(*x);
        auto vs = swtd::link::read(st);
        int hits = 0;
        for (auto &v : vs)
            for (int q : v.steps)
                hits += q > 0;
        std::printf("SWTD Link: %d voices, %d hits, %d knobs on pad 1, %s\n", (int)vs.size(), hits,
                    vs.empty() ? 0 : vs[0].params.size(), swtd::link::dawProperty(st).toRawUTF8());
        if (vs.size() != 12 || hits == 0 || vs[0].params.size() < 6 || vs[0].note != 36 || swtd::link::dawProperty(st) != "daw") {
            std::printf("FAIL: SWTD Link\n");
            return 1;
        }
        proc.daw = true;
        proc.command(DauerwelleProcessor::PLAY);
        proc.setPlayConfigDetails(0, 2, 48000.0, 512);
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        float peak = 0.0f;
        for (int b = 0; b < 100; b++) {
            juce::MidiBuffer m;
            proc.processBlock(buf, m);
            peak = juce::jmax(peak, buf.getMagnitude(0, 512));
        }
        if (peak > 0.0f) {
            std::printf("FAIL: the own sequencer plays while the host has it (peak %f)\n", peak);
            return 1;
        }
        proc.daw = false;
    }
    {
        proc.setPlayConfigDetails(0, 2, 48000.0, 512);
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        float peak = 0.0f;
        for (int b = 0; b < 200; b++) {
            juce::MidiBuffer m;
            if (b == 2)
                for (int n : {36, 38, 42})
                    m.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8)100), 10);
            if (b == 150)
                for (int n : {36, 38, 42})
                    m.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            buf.clear();
            proc.processBlock(buf, m);
            peak = juce::jmax(peak, buf.getMagnitude(0, 512));
        }
        juce::MemoryBlock st;
        proc.getStateInformation(st);
        proc.setStateInformation(st.getData(), (int)st.getSize());
        std::printf("processed: peak %.3f, state %d bytes\n", peak, (int)st.getSize());
    }
    if (!std::getenv("WELCOME"))
        welcome::seen("DAUERWELLE");
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    std::printf("first window: %d x %d\n", ed->getWidth(), ed->getHeight());
    ed->setSize(DauerwellePanel::W, DauerwellePanel::H);
    DauerwellePanel *panel = nullptr;
    for (auto *c : ed->getChildren())
        if (auto *p = dynamic_cast<DauerwellePanel *>(c))
            panel = p;
    if (panel && view)
        panel->setView(view);
    if (std::getenv("LIT"))   /* a few pads just hit, for the picture */
        for (auto [p, l] : {std::pair{1, 1.0f}, {6, 0.75f}, {3, 0.45f}})
            proc.light[p] = l;
    if (panel)
        panel->pollAll();
    /* right-clicks change nothing (RCLICK=1: they open menus, which needs a real desktop) */
    if (panel && std::getenv("RCLICK")) {
        int changed = 0;
        std::vector<float> before;
        for (int i = 0; i < dw::NPARAMS; i++)
            before.push_back(panel->param(i)->getValue());
        for (auto *c : panel->getChildren()) {
            auto mods = juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier);
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            juce::Point<float> pos = c->getLocalBounds().getCentre().toFloat();
            juce::MouseEvent e(src, pos, mods, 1.0f, 0, 0, 0, 0, c, c, juce::Time::getCurrentTime(), pos, juce::Time::getCurrentTime(), 1, false);
            if (c->isVisible() && dynamic_cast<juce::Button *>(c) == nullptr) {
                c->mouseDown(e);
                c->mouseUp(e);
            }
        }
        for (int i = 0; i < dw::NPARAMS; i++)
            changed += panel->param(i)->getValue() != before[(size_t)i];
        std::printf("right-clicks changed %d parameters\n", changed);
    }
    {   /* the knobs' pictures come from a background pool: paint once, let it finish, then the real picture */
        juce::Image warm(juce::Image::ARGB, (int)(DauerwellePanel::W * scale), (int)(DauerwellePanel::H * scale), true);
        juce::Graphics g(warm);
        g.addTransform(juce::AffineTransform::scale(scale));
        ed->paintEntireComponent(g, true);
        int last = -1;
        juce::Thread::sleep(1500);
        for (int i = 0; i < 100 && sui::knobGeneration() != last; i++) {
            last = sui::knobGeneration();
            juce::Thread::sleep(300);
        }
    }
    juce::Image img(juce::Image::ARGB, (int)(DauerwellePanel::W * scale), (int)(DauerwellePanel::H * scale), true);
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        ed->paintEntireComponent(g, true);
    }
    if (std::getenv("KTEST")) {
        for (float dd : {66.06f, 73.4f})
            for (int i = 0; i < 8; i++) {
                juce::Image t(juce::Image::ARGB, 120, 120, true);
                { juce::Graphics g(t); g.fillAll(juce::Colour(0xff808080)); sui::paintKnob(g, {60, 60}, dd, -2.4f + 0.6f * i, 4242u); }
                double m = 0; for (int y = 50; y < 70; y++) for (int x = 40; x < 80; x++) m += t.getPixelAt(x, y).getBrightness();
                std::printf("d %.1f a %.1f mean %.3f\n", dd, -2.4f + 0.6f * i, m / 800);
            }
    }
    if (std::getenv("DUMP") && panel) {
        std::function<void(juce::Component &, int)> dump = [&](juce::Component &c, int dpt) {
            auto b = c.getBoundsInParent();
            if (b.intersects(juce::Rectangle<int>(800, 750, 130, 130)) || dpt == 0)
                std::printf("%*s%s %d,%d %dx%d op%d a%.2f\n", dpt * 2, "", typeid(c).name(), b.getX(), b.getY(), b.getWidth(), b.getHeight(), c.isOpaque(), c.getAlpha());
            for (auto *ch : c.getChildren()) dump(*ch, dpt + 1);
        };
        dump(*panel, 0);
    }
    if (std::getenv("HIDPI")) {   /* the host's HiDPI scale: the scaled window must fit the screen */
        auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        for (float hs : {1.0f, 1.5f, 2.0f, 3.0f}) {
            ed->setScaleFactor(hs);
            std::printf("host scale %.1f: editor %dx%d -> on screen %.0fx%.0f, screen %dx%d (display scale %.2f)\n", hs, ed->getWidth(), ed->getHeight(),
                        ed->getWidth() * hs, ed->getHeight() * hs, d->userArea.getWidth(), d->userArea.getHeight(), d->scale);
        }
    }
    if (auto *z = std::getenv("ZOOM"); z && panel) {   /* one section, 2x */
        auto secs = panel->zoomSections();
        int k = std::atoi(z);
        if (k >= 0 && k < (int)secs.size()) {
            auto a = secs[(size_t)k].area.expanded(6.0f);
            img = img.getClippedImage((a * scale).toNearestInt());
        }
    }
    juce::File f(juce::File::getCurrentWorkingDirectory().getChildFile(out));
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s\n", out.toRawUTF8());
    return 0;
}
