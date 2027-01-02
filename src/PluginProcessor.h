/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* DAUERWELLE as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/dauerwelle.h), all
 * its parameters for the host, the kits as programs (Init and the SIGNATURE kits, then your own: files in
 * Documents/DAUERWELLE/Kits), your own samples on the pads (WAV, AIFF, FLAC), the patterns you change (saved with the
 * project), MIDI in (General MIDI drum notes, 60-71 the twelve pads), a stereo out per pad when OUTS is SPLIT. */
#pragma once
#include <memory>
#include <array>
#include <atomic>
#include <juce_audio_utils/juce_audio_utils.h>
#include "dauerwelle.h"
#include "SwtdMidiLearn.h"
#include "SwtdRemote.h"
#include "../common/SwtdUndo.h"
#include "../common/SwtdStems.h"

class DauerwelleProcessor : public juce::AudioProcessor, public swtd::stems::Host, public swtd::MidiLearnHost
{
public:
    /* STEMS: every track as its own WAV, and the mix (common/SwtdStems.h) */
    swtd::stems::Job stemJob() override;
    void stemSetup(juce::AudioProcessor &copy, bool split) override;
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    DauerwelleProcessor();
    ~DauerwelleProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DAUERWELLE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return dw::numPresets() + (int)userPresets.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    struct UserPreset {
        juce::String name;
        std::vector<float> v;
        juce::StringArray samples;   /* the pads' own samples (paths, empty: the library sound) */
        juce::File file;             /* the .dwkit: its embedded samples are read when the kit is picked */
    };
    std::vector<UserPreset> userPresets;
    std::vector<juce::String> userCategories;
    static juce::File presetFolder();
    void loadUserPresets();
    int writePreset(const juce::String &name);

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String paramId(int i) { return dw::PARAMS[i].id; }
    juce::RangedAudioParameter *param(int i) { return apvts.getParameter(paramId(i)); }
    float value(int i) const { return raw[(size_t)i]->load(); }
    void setValue(int i, float v);   /* in the parameter's own units, told to the host */

    /* your own samples: loaded here (message thread), handed to the engine */
    bool loadSample(int pad, const juce::File &f);
    /* a kit file carries its samples (FLAC inside the .dwkit), so it can be shared as one file */
    static juce::MemoryBlock encodeFlac(const std::vector<float> &mono, double rate);
    bool decodeSample(const juce::MemoryBlock &flac, std::vector<float> &mono, double &rate);
    void clearSample(int pad);
    juce::String sampleFile(int pad) const { return samplePath[(size_t)pad]; }

    /* the panel's commands, run on the audio thread at the next block */
    enum Cmd { HIT, PLAY, STOP, RECORD, PART, FILL, CLEAR_TRACK, CLEAR_PART, LENGTH, STEP, COPY_USER };
    void command(Cmd c, int a = 0, int b = 0, float x = 0.0f);
    /* what the panel shows (read from the message thread) */
    dw::Engine &eng() { return engine; }
    std::atomic<bool> isPlaying{false}, isRecording{false}, hostRuns{false};
    std::atomic<int> part{0}, step{0}, queued{-1};
    std::atomic<float> light[dw::NPAD];
    std::atomic<float> meterL{0.0f}, meterR{0.0f}, hostBpm{0.0f};
    std::atomic<float> uiScale{0.8f};
    std::atomic<bool> uiScaleSet{false};
    std::atomic<int> selectedPad{0};
    std::atomic<int> studio{0};   /* the view: 0 PANEL, 1 SEQ, 2 SOUND */
    /* UNDO | REDO: called ahead of every change of a pattern or the kit (message thread) */
    swtd::History history;
    void beforePattern(int i, const char *what);
    void beforeRecording();
    void beforeKit();
    std::atomic<bool> beat{false};   /* D4WN's BEAT leads: it says when, this machine adds velocity, swing and humanize */
    std::atomic<bool> daw{false}; /* SWTD Link: a host (D4WN) plays the pattern, the own sequencer stays quiet */

    swtd::remote::Remote remote{"DAUERWELLE", juce::Colour(0xffff2e9a), this};

private:
    dw::Engine engine;
    std::vector<std::atomic<float> *> raw;
    float sent[dw::NPARAMS] = {};
    bool fresh = true;
    int program = 0;
    std::array<juce::String, dw::NPAD> samplePath;
    struct Smp { std::vector<float> mono; double rate = 0; juce::String name; };
    std::array<Smp, dw::NPAD> smp;   /* what each pad holds, kept to write it into a kit */
    void setSampleData(int pad, std::vector<float> mono, double rate, const juce::String &name, const juce::String &path);
    void applyKitSamples(const juce::File &kit, const juce::StringArray &paths);
    juce::AudioFormatManager formats;
    struct C { int c, a, b; float x; };
    juce::AbstractFifo fifo{256};
    std::array<C, 256> cmds;
    juce::CriticalSection cmdLock;
    void runCommand(const C &c);
    void handleMidi(const juce::MidiMessage &m, double beats);
    bool hostMessage(const juce::MidiMessage &m);
    void setupRemote();
    void applySamples(const juce::StringArray &paths);
    static BusesProperties buses();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DauerwelleProcessor)
};
