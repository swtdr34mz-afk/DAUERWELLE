/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "../common/SwtdLead.h"
#include "SwtdLink.h"
#include "Welcome.h"
#include "SwtdFolder.h"
#include "SwtdPresets.h"
#include "BinaryData.h"

using namespace dw;

juce::AudioProcessorValueTreeState::ParameterLayout DauerwelleProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NPARAMS; i++) {
        const ParamDef &d = PARAMS[i];
        juce::ParameterID pid{d.id, 1};
        if (d.kind == S) {
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, juce::StringArray{"OFF", "ON"}, d.def >= 0.5f ? 1 : 0));
        } else if (d.kind == I) {
            juce::StringArray ch;
            for (int k = (int)d.min; k <= (int)d.max; k++) {
                char t[32];
                paramText(i, (float)k, t, sizeof t);
                ch.add(t);
            }
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, ch, (int)d.def));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                pid, d.name, juce::NormalisableRange<float>(d.min, d.max), d.def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) {
                    char t[32];
                    paramText(i, v, t, sizeof t);
                    return juce::String(t);
                })));
        }
    }
    return layout;
}

juce::AudioProcessor::BusesProperties DauerwelleProcessor::buses()
{
    auto b = BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true);
    for (int p = 0; p < NPAD; p++)
        b = b.withOutput(juce::String("Pad ") + juce::String(p + 1) + " " + PAD_NAME[p], juce::AudioChannelSet::stereo(), false);
    return b;
}

/* the SYNTHWAVE sounds, built into the plugin (res/kit) */
static void embedKit()
{
    for (int i = 0; i < NSW; i++) {
        int size = 0;
        const char *d = BinaryData::getNamedResource((juce::String(SW_FILE[i]) + "_wav").toRawUTF8(), size);
        setEmbeddedWav(i, d, (size_t)juce::jmax(0, size));
    }
}

DauerwelleProcessor::DauerwelleProcessor() : AudioProcessor(buses()), apvts(*this, nullptr, "DAUERWELLE", createLayout())
{
    embedKit();
    for (int i = 0; i < NPARAMS; i++)
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
    for (auto &l : light)
        l = 0.0f;
    formats.registerBasicFormats();
    welcome::firstRun("DAUERWELLE", false);
    loadUserPresets();
    setCurrentProgram(1);   /* (the first SIGNATURE kit when the plugin opens) */
    history.clear();
    setupRemote();
}

void DauerwelleProcessor::setValue(int i, float v)
{
    if (auto *p = param(i))
        p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(PARAMS[i].min, PARAMS[i].max, v)));
}

/* the phone remote: the twelve pads, the transport, the bus */
void DauerwelleProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (auto [id, label, group] : {std::tuple{"r_mix", "Gate Mix", "GATE '81"}, {"r_size", "Size", "GATE '81"}, {"r_gate", "Gate Time", "GATE '81"},
                                    {"t_tape", "Tape", "TAPE"}, {"t_drive", "Drive", "TAPE"}, {"t_punch", "Punch", "TAPE"},
                                    {"pitch", "Kit Pitch", "MASTER"}, {"volume", "Volume", "MASTER"}})
        remote.addParam(id, label, group, K::knob);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}

/* ----------------------------------------------------------------------------------- programs --- */
juce::File DauerwelleProcessor::presetFolder() { return swtd::folder::of("DAUERWELLE").getChildFile("Kits"); }

void DauerwelleProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    for (auto &f : swtd::presets::files(presetFolder(), "*.dwkit"))
        if (auto xml = juce::XmlDocument::parse(f)) {
            if (!xml->hasTagName("DAUERWELLEKIT"))
                continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize(NPARAMS);
            for (int i = 0; i < NPARAMS; i++)
                u.v[(size_t)i] = juce::jlimit(PARAMS[i].min, PARAMS[i].max, (float)xml->getDoubleAttribute(PARAMS[i].id, PARAMS[i].def));
            for (int p = 0; p < NPAD; p++)
                u.samples.add(xml->getStringAttribute("sample" + juce::String(p + 1)));
            u.file = f;
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
        }
}

int DauerwelleProcessor::writePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 18);
    if (clean.isEmpty())
        return -1;
    juce::XmlElement xml("DAUERWELLEKIT");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    for (int i = 0; i < NPARAMS; i++)
        xml.setAttribute(PARAMS[i].id, raw[(size_t)i]->load());
    xml.setAttribute("version", 2);
    for (int p = 0; p < NPAD; p++) {
        const auto &s = smp[(size_t)p];
        if (samplePath[(size_t)p].isEmpty() || s.mono.empty())
            continue;
        /* only the file's name, never the folder it came from: a shared kit must not carry the user's disk
           layout or user name */
        xml.setAttribute("sample" + juce::String(p + 1), s.name);
        /* the sound itself, lossless: the kit works on any computer */
        auto *e = xml.createNewChildElement("SAMPLE");
        e->setAttribute("pad", p + 1);
        e->setAttribute("name", s.name);
        e->setAttribute("rate", s.rate);
        e->addTextElement(encodeFlac(s.mono, s.rate).toBase64Encoding());
    }
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".dwkit")))
        return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = numPresets() + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

void DauerwelleProcessor::beforePattern(int i, const char *what)
{
    history.before("pattern " + juce::String(i), what, [this, i]() -> swtd::History::Restore {
        return [this, i, p = std::make_shared<PatternData>(engine.pattern(i)), ed = engine.userEdited(i)] {
            engine.pattern(i) = *p;
            engine.markEdited(i, ed);
        };
    });
}

void DauerwelleProcessor::beforeRecording()
{
    history.close();
    history.before("recording", "RECORDING", [this]() -> swtd::History::Restore {
        auto all = std::make_shared<std::vector<PatternData>>();
        std::vector<bool> ed;
        for (int i = 0; i < NPATTERN; i++) {
            all->push_back(engine.pattern(i));
            ed.push_back(engine.userEdited(i));
        }
        return [this, all, ed] {
            for (int i = 0; i < NPATTERN; i++) {
                engine.pattern(i) = (*all)[(size_t)i];
                engine.markEdited(i, ed[(size_t)i]);
            }
        };
    });
    history.close();
}

/* (a kit leaves these alone: they belong to the song, not to the sounds) */
static bool ofTheSong(int i) { return i == G_PATTERN || i == G_TEMPO || i == G_OUTS || i == G_SEQ || i == G_SWING || i == G_QUANT; }

void DauerwelleProcessor::beforeKit()
{
    history.before("kit", "KIT", [this]() -> swtd::History::Restore {
        std::vector<float> v;
        for (int i = 0; i < NPARAMS; i++)
            v.push_back(param(i)->getValue());
        auto s = std::make_shared<std::array<Smp, NPAD>>(smp);
        return [this, v, s, paths = samplePath, k = program] {
            program = k;
            for (int i = 0; i < NPARAMS; i++)
                if (auto *p = param(i); !ofTheSong(i) && p->getValue() != v[(size_t)i]) {
                    swtd::gestureBegin(p);
                    p->setValueNotifyingHost(v[(size_t)i]);
                    swtd::gestureEnd(p);
                }
            for (int p = 0; p < NPAD; p++) {
                const auto &q = (*s)[(size_t)p];
                if (q.mono.empty() && smp[(size_t)p].mono.empty())
                    continue;
                if (q.mono.empty())
                    clearSample(p);
                else
                    setSampleData(p, q.mono, q.rate, q.name, paths[(size_t)p]);
            }
        };
    });
}

void DauerwelleProcessor::setCurrentProgram(int index)
{
    if (index >= 0 && index < programCount() && juce::MessageManager::existsAndIsCurrentThread())
        beforeKit();
    std::vector<float> v((size_t)NPARAMS);
    juce::StringArray smp;
    juce::File kitFile;
    if (index >= 0 && index < numPresets())
        presetValues(index, v.data());
    else if (index >= numPresets() && index < programCount()) {
        v = userPresets[(size_t)(index - numPresets())].v;
        smp = userPresets[(size_t)(index - numPresets())].samples;
        kitFile = userPresets[(size_t)(index - numPresets())].file;
    } else
        return;
    program = index;
    /* a kit keeps the pattern, the tempo and the outs: they belong to the song, not to the sounds */
    for (int i = 0; i < NPARAMS; i++)
        if (!ofTheSong(i))
            setValue(i, v[(size_t)i]);
    applyKitSamples(kitFile, smp);
}

void DauerwelleProcessor::applyKitSamples(const juce::File &kit, const juce::StringArray &paths)
{
    std::unique_ptr<juce::XmlElement> xml;
    if (kit.existsAsFile())
        xml = juce::XmlDocument::parse(kit);
    for (int p = 0; p < NPAD; p++) {
        const auto path = paths[p];
        if (path.isEmpty()) {
            clearSample(p);
            continue;
        }
        /* the original file where it still is; else the copy inside the kit, written out once to
           Documents/DAUERWELLE/Samples/<kit> so the project can find it again */
        if (juce::File::isAbsolutePath(path) && juce::File(path).existsAsFile() && loadSample(p, juce::File(path)))
            continue;   /* an older kit that only knew the path */
        bool ok = false;
        if (xml != nullptr)
            for (auto *e : xml->getChildWithTagNameIterator("SAMPLE")) {
                if (e->getIntAttribute("pad") != p + 1)
                    continue;
                juce::MemoryBlock mb;
                std::vector<float> mono;
                double rate = 0;
                if (!mb.fromBase64Encoding(e->getAllSubText().trim()) || !decodeSample(mb, mono, rate))
                    break;
                auto name = e->getStringAttribute("name", "pad" + juce::String(p + 1) + ".wav");
                auto dir = swtd::folder::of("DAUERWELLE").getChildFile("Samples").getChildFile(juce::File::createLegalFileName(kit.getFileNameWithoutExtension()));
                dir.createDirectory();
                auto out = dir.getChildFile(juce::File::createLegalFileName(juce::File(name).getFileNameWithoutExtension()) + ".flac");
                if (!out.existsAsFile())
                    out.replaceWithData(mb.getData(), mb.getSize());
                setSampleData(p, std::move(mono), rate, name, out.existsAsFile() ? out.getFullPathName() : name);
                ok = true;
                break;
            }
        if (!ok)
            clearSample(p);
    }
}

juce::MemoryBlock DauerwelleProcessor::encodeFlac(const std::vector<float> &mono, double rate)
{
    juce::MemoryBlock mb;
    auto *os = new juce::MemoryOutputStream(mb, false);
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatWriter> w(flac.createWriterFor(os, rate, 1, 24, {}, 0));
    if (w == nullptr) {
        delete os;
        return {};
    }
    const float *ch[1] = {mono.data()};
    w->writeFromFloatArrays(ch, 1, (int)mono.size());
    w.reset();   /* flushes and frees the stream */
    return mb;
}

bool DauerwelleProcessor::decodeSample(const juce::MemoryBlock &flac, std::vector<float> &mono, double &rate)
{
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(flac, false)));
    if (!r || r->lengthInSamples <= 0 || r->sampleRate < 1000)
        return false;
    const int n = (int)juce::jmin<juce::int64>(r->lengthInSamples, (juce::int64)(r->sampleRate * 20.0));
    juce::AudioBuffer<float> b((int)juce::jmax(1u, r->numChannels), n);
    r->read(&b, 0, n, 0, true, true);
    mono.assign((size_t)n, 0.0f);
    const float k = 1.0f / (float)b.getNumChannels();
    for (int c = 0; c < b.getNumChannels(); c++)
        for (int i = 0; i < n; i++)
            mono[(size_t)i] += b.getSample(c, i) * k;
    rate = r->sampleRate;
    return true;
}

void DauerwelleProcessor::setSampleData(int pad, std::vector<float> mono, double rate, const juce::String &name, const juce::String &path)
{
    engine.setSample(pad, mono, rate, name.toStdString());
    smp[(size_t)pad] = {std::move(mono), rate, name};
    samplePath[(size_t)pad] = path;
}

void DauerwelleProcessor::applySamples(const juce::StringArray &paths)
{
    for (int p = 0; p < NPAD; p++) {
        auto path = paths[p];
        if (path.isEmpty())
            clearSample(p);
        else if (!loadSample(p, juce::File(path)))
            clearSample(p);
    }
}

const juce::String DauerwelleProcessor::getProgramName(int index)
{
    if (index >= 0 && index < numPresets())
        return presetName(index);
    if (index >= numPresets() && index < programCount())
        return userPresets[(size_t)(index - numPresets())].name;
    return {};
}

/* ------------------------------------------------------------------------------------ samples --- */
bool DauerwelleProcessor::loadSample(int pad, const juce::File &f)
{
    if (pad < 0 || pad >= NPAD || !f.existsAsFile())
        return false;
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(f));
    if (!r || r->lengthInSamples <= 0 || r->sampleRate < 1000)
        return false;
    /* at most 20 s, folded to mono */
    const int n = (int)juce::jmin<juce::int64>(r->lengthInSamples, (juce::int64)(r->sampleRate * 20.0));
    juce::AudioBuffer<float> b((int)juce::jmax(1u, r->numChannels), n);
    r->read(&b, 0, n, 0, true, true);
    std::vector<float> mono((size_t)n, 0.0f);
    const float k = 1.0f / (float)b.getNumChannels();
    for (int c = 0; c < b.getNumChannels(); c++)
        for (int i = 0; i < n; i++)
            mono[(size_t)i] += b.getSample(c, i) * k;
    setSampleData(pad, std::move(mono), r->sampleRate, f.getFileName(), f.getFullPathName());
    return true;
}

void DauerwelleProcessor::clearSample(int pad)
{
    if (pad < 0 || pad >= NPAD)
        return;
    engine.setSample(pad, {}, 0, "");
    samplePath[(size_t)pad] = {};
    smp[(size_t)pad] = {};
}

/* ----------------------------------------------------------------------------------- commands --- */
void DauerwelleProcessor::command(Cmd c, int a, int b, float x)
{
    if (juce::MessageManager::existsAndIsCurrentThread()) {
        const int pat = juce::jlimit(0, NPATTERN - 1, (int)std::lround(value(G_PATTERN)));
        if (c == STEP) beforePattern(pat, "STEPS");
        else if (c == CLEAR_TRACK || c == CLEAR_PART) beforePattern(pat, "ERASE");
        else if (c == LENGTH) beforePattern(pat, "LENGTH");
        else if (c == COPY_USER) beforePattern(b, "COPY");
        else if (c == RECORD && a != 0) beforeRecording();
    }
    const juce::ScopedLock sl(cmdLock);
    const auto w = fifo.write(1);
    if (w.blockSize1 > 0)
        cmds[(size_t)w.startIndex1] = {(int)c, a, b, x};
}

void DauerwelleProcessor::runCommand(const C &c)
{
    const int pat = (int)std::lround(raw[G_PATTERN]->load());
    switch (c.c) {
    case HIT: engine.hit(c.a, c.x); break;
    case PLAY: if (!daw.load() && !(beat.load() && hostRuns.load())) engine.play(true); break;
    case STOP: engine.play(false); engine.allOff(); break;
    case RECORD: engine.setRecord(c.a != 0); break;
    case PART: engine.selectPart(c.a); break;
    case FILL: engine.fill(); break;
    case CLEAR_TRACK: engine.clearTrack(pat, engine.editPart(), c.a); break;
    case CLEAR_PART: engine.clearPart(pat, engine.editPart()); break;
    case LENGTH: engine.setLength(pat, engine.editPart(), c.a); break;
    case STEP: {   /* a: pad, b: step, x: velocity (0: off) */
        auto &q = engine.pattern(pat).part[engine.editPart()];
        if (c.a >= 0 && c.a < NPAD && c.b >= 0 && c.b < NSTEP) {
            q.v[c.a][c.b] = (uint8_t)juce::jlimit(0, 127, (int)std::lround(c.x * 127.0f));
            engine.copyToUser(pat, pat);   /* (marks it changed) */
        }
        break;
    }
    case COPY_USER: engine.copyToUser(c.a, c.b); break;
    default: break;
    }
}

/* -------------------------------------------------------------------------------------- audio --- */
bool DauerwelleProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (int i = 1; i < layouts.outputBuses.size(); i++) {
        auto s = layouts.outputBuses[i];
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo())
            return false;
    }
    return layouts.inputBuses.isEmpty();
}

void DauerwelleProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, juce::jmax(16, samplesPerBlock));
    setLatencySamples(engine.latency());
    fresh = true;
}

/* SWTD Link: a pad of one of the parts as the host has it now, or a part copied (audio thread). Where the host's grid shows a
   step several times (a part of 12), the place that changed counts, and the others follow it */
bool DauerwelleProcessor::hostMessage(const juce::MidiMessage &m)
{
    int slot = 0, note = 0, len = 0, pi = 0;
    juce::uint8 vel[NSTEP], prob[NSTEP];
    const int kind = swtd::link::readHost(m, slot, note, len, vel, prob, NSTEP);
    if (kind == 0)
        return false;
    if (kind == 3) {
        if (auto *to = engine.slotPart(note, &pi); to != nullptr) {
            *to = *engine.slotPart(slot);
            engine.markEdited(pi, true);
        }
        return true;
    }
    auto *q = engine.slotPart(slot, &pi);
    const int pad = padForNote(note);
    if (q == nullptr || pad < 0)
        return true;
    const PartSeq was = *q;
    const int own = juce::jlimit(1, NSTEP, (int)was.length);
    for (int i = 0; i < len; i++)
        if (vel[i] != was.v[pad][i % own]) {
            q->v[pad][i % own] = vel[i];
            engine.markEdited(pi, true);
        }
    return true;
}

void DauerwelleProcessor::handleMidi(const juce::MidiMessage &m, double beats)
{
    if (m.isSysEx()) {
        hostMessage(m);
        return;
    }
    if (m.isNoteOn() && beat.load() && engine.hostHit(padForNote(m.getNoteNumber()), m.getChannel() - 1, beats))
        return;
    if (midiLearn.handle(m, *this, false))
        return;
    if (m.isNoteOn())
        engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allOff();
}

void DauerwelleProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    for (int i = 0; i < NPARAMS; i++) {
        float v = raw[(size_t)i]->load();
        if (fresh || v != sent[i]) {
            engine.setParam(i, v);
            sent[i] = v;
        }
    }
    fresh = false;
    {
        const auto r = fifo.read(fifo.getNumReady());
        for (int i = 0; i < r.blockSize1; i++)
            runCommand(cmds[(size_t)(r.startIndex1 + i)]);
        for (int i = 0; i < r.blockSize2; i++)
            runCommand(cmds[(size_t)(r.startIndex2 + i)]);
    }
    dw::Transport t;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto bpm = pos->getBpm())
                t.bpm = *bpm;
            if (auto q = pos->getPpqPosition())
                t.ppq = *q;
            t.hostRunning = pos->getIsPlaying() && pos->getPpqPosition().hasValue() && wrapperType != wrapperType_Standalone;
        }
    engine.lead(beat.load() && t.hostRunning);
    if (daw.load()) {   /* the host plays the pattern itself (SWTD Link): only the notes it sends sound */
        t.hostRunning = false;
        if (engine.playing())
            engine.play(false);
    }
    hostRuns = t.hostRunning;
    hostBpm = (float)(t.hostRunning ? t.bpm : 0.0);
    /* the pads' own outs: the buses that are on */
    float *split[2 * NPAD] = {};
    for (int p = 0; p < NPAD; p++)
        if (getBusCount(false) > p + 1) {
            auto *bus = getBus(false, p + 1);
            if (bus && bus->isEnabled() && bus->getNumberOfChannels() == 2) {
                const int ch = getChannelIndexInProcessBlockBuffer(false, p + 1, 0);
                if (ch + 1 < buffer.getNumChannels()) {
                    split[2 * p] = buffer.getWritePointer(ch);
                    split[2 * p + 1] = buffer.getWritePointer(ch + 1);
                }
            }
        }
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(1);
    int done = 0;
    auto run = [&](int to) {
        float *sp[2 * NPAD];
        for (int k = 0; k < 2 * NPAD; k++)
            sp[k] = split[k] ? split[k] + done : nullptr;
        engine.render(L + done, R + done, to - done, t, sp);
        t.ppq += (to - done) * t.bpm / 60.0 / getSampleRate();
        done = to;
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done)
            run(at);
        handleMidi(meta.getMessage(), t.ppq);
    }
    if (n > done)
        run(n);
    midi.clear();
    float pl = 0.0f, pr = 0.0f;
    for (int i = 0; i < n; i++) {
        pl = juce::jmax(pl, std::abs(L[i]));
        pr = juce::jmax(pr, std::abs(R[i]));
    }
    meterL = juce::jmax(pl, meterL.load() * 0.9f);
    meterR = juce::jmax(pr, meterR.load() * 0.9f);
    isPlaying = engine.playing();
    isRecording = engine.recording();
    part = engine.currentPart();
    step = engine.currentStep();
    queued = engine.queuedPart();
    for (int p = 0; p < NPAD; p++)
        light[p] = engine.padLight(p);
}

/* -------------------------------------------------------------------------------------- state --- */
void DauerwelleProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("uiScale", uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("studio", studio.load(), nullptr);
    for (int p = 0; p < NPAD; p++)
        state.setProperty("sample" + juce::String(p + 1), samplePath[(size_t)p], nullptr);
    /* the patterns you changed */
    juce::ValueTree pats("PATTERNS");
    for (int i = 0; i < NPATTERN; i++)
        if (engine.userEdited(i)) {
            juce::MemoryBlock mb(&engine.pattern(i), sizeof(PatternData));
            juce::ValueTree t("P");
            t.setProperty("n", i, nullptr);
            t.setProperty("d", mb.toBase64Encoding(), nullptr);
            pats.appendChild(t, nullptr);
        }
    state.removeChild(state.getChildWithName("PATTERNS"), nullptr);
    state.appendChild(pats, nullptr);
    midiLearn.save(state, *this);
    state.setProperty("daw", beat.load() ? 2 : daw.load() ? 1 : 0, nullptr);
    {
        /* SWTD Link: a host (D4WN) reads the pads, their knobs and the playing pattern from here */
        std::vector<swtd::link::Voice> vs((size_t)NPAD);
        const int pi = juce::jlimit(0, NPATTERN - 1, (int)std::lround(value(dw::G_PATTERN)));
        const int ep = engine.editPart();
        const auto &ps = engine.pattern(pi).part[ep == dw::MAIN_B ? dw::MAIN_B : dw::MAIN_A];
        for (int p = 0; p < NPAD; p++) {
            auto &v = vs[(size_t)p];
            v.name = dw::PAD_NAME[p];
            v.note = dw::PAD_NOTE[p];
            for (int k = 0; k < dw::NPP; k++)
                if (auto *prm = param(dw::padParam(p, k)))
                    v.params.add(prm->getName(128));
            v.length = juce::jlimit(1, dw::NSTEP, (int)ps.length);
            for (int st = 0; st < v.length; st++)
                v.steps.push_back((int)ps.v[p][st]);
        }
        swtd::link::write(state, vs, "daw", "2");
        /* for a host that leads: the four parts (and those of the user patterns 97-99, where copies go) */
        std::vector<swtd::link::Pattern> ls;
        std::vector<int> none;
        auto add = [&](int slot) {
            int n = 0;
            const PartSeq *q = engine.slotPart(slot, &n);
            const int len = juce::jlimit(1, NSTEP, (int)q->length), all = swtd::leadRound(16, len);
            if (slot != (ep & 3) && ((all == 0 && !q->empty()) || (slot >= 4 && n == pi)))
                none.push_back(slot);                              /* (no grid can show it, or it is the one that plays: a host must not write over it) */
            if (all == 0 || (q->empty() && slot != (ep & 3)) || (slot >= 4 && n == pi))
                return;
            swtd::link::Pattern l;
            char nm[16];
            paramText(G_PATTERN, (float)n, nm, sizeof nm);
            static const char *const PN[] = {" A", " B", " FILL A", " FILL B"};
            l.n = slot;
            l.length = all;
            l.name = juce::String(nm) + PN[slot & 3];
            for (int p = 0; p < NPAD; p++) {
                swtd::link::Row w;
                w.note = dw::PAD_NOTE[p];
                for (int s = 0; s < all; s++) {
                    w.steps.push_back((int)q->v[p][s % len]);
                    w.chance.push_back(100);
                }
                l.rows.push_back(w);
            }
            ls.push_back(l);
        };
        const bool fits = swtd::leadRound(16, juce::jlimit(1, NSTEP, (int)engine.pattern(pi).part[ep & 3].length)) > 0;
        swtd::link::extras(state, !fits);
        if (fits) {
            add(ep & 3);
            for (int s = 0; s < 16; s++)
                if (s != (ep & 3))
                    add(s);
            swtd::link::whole(state, ls, {});
            swtd::link::taken(state, none);
        }
        swtd::link::seqView(state, "studio", "1");
    }
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void DauerwelleProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            auto state = juce::ValueTree::fromXml(*xml);
            program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
            uiScale = juce::jlimit(0.3f, 2.0f, (float)state.getProperty("uiScale", 0.8f));
            uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
            studio = juce::jlimit(0, 2, (int)state.getProperty("studio", 0));
            daw = (int)state.getProperty("daw", 0) == 1;
            beat = (int)state.getProperty("daw", 0) == 2;
            if (juce::MessageManager::existsAndIsCurrentThread())
                history.clear();
            juce::StringArray smp;
            for (int p = 0; p < NPAD; p++)
                smp.add(state.getProperty("sample" + juce::String(p + 1)).toString());
            applySamples(smp);
            auto pats = state.getChildWithName("PATTERNS");
            for (auto t : pats) {
                const int i = (int)t.getProperty("n", -1);
                juce::MemoryBlock mb;
                if (i >= 0 && i < NPATTERN && mb.fromBase64Encoding(t.getProperty("d").toString()) && mb.getSize() == sizeof(PatternData)) {
                    std::memcpy(&engine.pattern(i), mb.getData(), sizeof(PatternData));
                    engine.copyToUser(i, i);
                }
            }
            midiLearn.load(state, *this);
            apvts.replaceState(state);
        }
}

/* ---------------------------------------------------------------------------------------- the stems --- */
swtd::stems::Job DauerwelleProcessor::stemJob()
{
    swtd::stems::Job j;
    const int i = juce::jlimit(0, NPATTERN - 1, (int)std::lround(value(G_PATTERN))), b = part.load() & 1;
    j.product = "DAUERWELLE";
    j.bpm = hostBpm.load() > 0.0f ? (double)hostBpm.load() : (double)value(G_TEMPO);
    j.beats = juce::jmax(1, (int)engine.pattern(i).part[b].length) * 0.25;
    j.name = "Pattern " + juce::String(i).paddedLeft('0', 2) + (b ? " B" : " A");
    return j;
}

void DauerwelleProcessor::stemSetup(juce::AudioProcessor &copy, bool split)
{
    auto &c = static_cast<DauerwelleProcessor &>(copy);
    c.beat = false;
    c.daw = false;
    c.command(PART, part.load() & 1);
    c.setValue(G_OUTS, split ? 1.0f : 0.0f);
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new DauerwelleProcessor(); }
