/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* DAUERWELLE: a synthwave drum machine in the spirit of the Alesis SR-16.
 *
 *   12 PADS      each plays one sound of the library (all made here by synthesis, nobody's samples) or your own WAV;
 *                level, pan, tune, decay, its send to the gate and a choke group; soft hits are darker (dynamics)
 *   PATTERNS     100 patterns (00-49 preset, 50-99 user), each with MAIN A, MAIN B, FILL A, FILL B, 1-64 steps of
 *                a 16th; FILL plays the fill from where it is to the end, then the main (A/B: then the other one)
 *   GATE '81     the gated reverb of the big 80s toms and snares (or a plain hall)
 *   TAPE         wow, flutter, hiss and a dark VHS tone, drive and a punch compressor on the bus
 *
 * No JUCE in here. All calls from the audio thread except prepare(), setSample(). */
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace dw
{
enum Kind { C, S, I };

constexpr int NPAD = 12;
#define P(e, id, name, mn, mx, def, kind) e,
enum GlobalId {
#include "params.inc"
    NGLOBAL
};
#undef P
/* each pad's parameters, after the globals */
enum PadParam { PP_SOUND, PP_LEVEL, PP_PAN, PP_TUNE, PP_DECAY, PP_GATE, PP_CHOKE, PP_TONE, NPP };
constexpr int NPARAMS = NGLOBAL + NPAD * NPP;
constexpr int padParam(int pad, int k) { return NGLOBAL + pad * NPP + k; }

struct ParamDef {
    char id[16], name[24];
    float min, max, def;
    int kind;
};
extern const ParamDef *const PARAMS;   /* NPARAMS of them */
int paramIndex(const char *id);
void paramText(int i, float v, char *out, int n);

/* the sound library: the SYNTHWAVE sounds (produced from CC0 recordings of a real kit, WAVs in res/kit, handed in
   by the host with setEmbeddedWav before prepare), then the ANALOG ones (synthesized here) */
constexpr int NSW = 28;
extern const char *const SW_FILE[NSW];             /* res/kit/<name>.wav */
void setEmbeddedWav(int sw, const void *data, size_t bytes);   /* the bytes stay valid (static data) */
/* a WAV (16/24 bit PCM or 32 bit float, mono or stereo): false if it is none */
bool decodeWav(const void *data, size_t bytes, std::vector<float> &L, std::vector<float> &R, double &rate);
int numSounds();
const char *soundName(int s);
const char *soundGroup(int s);         /* KICK, SNARE, CLAP, HAT, TOM, CYMBAL, PERC, FX */
void renderSound(int s, double sr, std::vector<float> &out);   /* an ANALOG sound (s >= NSW), mono, at sr */

/* the pads' names on the panel and their MIDI notes (General MIDI; 60-71: pads 1-12 too) */
extern const char *const PAD_NAME[NPAD];
extern const int PAD_NOTE[NPAD];
int padForNote(int note);              /* -1: none */

/* the kits (the programs): Init and the SIGNATURE kits */
int numPresets();
const char *presetName(int i);
void presetValues(int i, float *v);    /* fills all NPARAMS */
bool presetSoundsOk();                 /* (every kit names sounds that exist) */

/* the patterns */
constexpr int NSTEP = 64, NPATTERN = 100, NUSER0 = 50;
enum Part { MAIN_A, MAIN_B, FILL_A, FILL_B, NPART };
struct PartSeq {
    uint8_t length = 16;               /* steps (16ths), 1..64 */
    uint8_t v[NPAD][NSTEP] = {};       /* velocity 1..127 per hit, 0: none */
    bool empty() const;
};
struct PatternData {
    PartSeq part[NPART];
    bool empty() const;
};
void presetPattern(int i, PatternData &out);   /* 0..49 */
const char *patternName(int i);                /* the preset patterns' styles */

struct Transport {
    bool hostRunning = false;          /* the host plays: follow its position */
    double ppq = 0.0;                  /* in beats, at the block's start */
    double bpm = 120.0;
};

class Engine
{
  public:
    Engine();
    ~Engine();
    void prepare(double sampleRate, int maxBlock);   /* renders the library at this rate */
    void reset();
    void setParam(int i, float v);
    float param(int i) const;

    /* your own sample on a pad (any rate, mono or stereo folded): empty = the library sound */
    void setSample(int pad, const std::vector<float> &mono, double rate, const std::string &name);
    const std::string &sampleName(int pad) const;

    void hit(int pad, float vel);                    /* a pad or a note: plays now, records when armed */
    void noteOn(int note, float vel);
    void allOff();

    /* the sequencer (internal play when the host does not run) */
    void play(bool on);
    bool playing() const;
    void setRecord(bool on);
    bool recording() const;
    void selectPart(int mainAB);                      /* 0 A, 1 B: while playing, through the fill */
    void fill();                                       /* the fill now, then the same main */
    int currentPart() const;
    int currentStep() const;
    int queuedPart() const;                            /* -1: none */
    PatternData &pattern(int i);
    bool userEdited(int i) const;
    void copyToUser(int from, int to);
    void clearTrack(int pattern, int part, int pad);
    void clearPart(int pattern, int part);
    void setLength(int pattern, int part, int steps);
    int editPart() const;                              /* the part the panel shows and records into */

    /* A HOST LEADS (D4WN's BEAT, SWTD Link): it says with a note when a step plays; velocity, swing and humanize come from
       here. A slot is a part: 0-3 the chosen pattern's A, B and fills, 4-15 those of the user patterns 97-99. beats: the
       note's place in the song. false: no hit there */
    void lead(bool on);
    bool hostHit(int pad, int slot, double beats);
    PartSeq *slotPart(int slot, int *patternIndex = nullptr);
    uint32_t firedNum(int pad) const;                  /* the sequencer's hits so far (for the tests) */
    void markEdited(int i, bool on);

    /* L, R: the main out. split (optional): per pad its own stereo pair, when OUTS is SPLIT */
    void render(float *L, float *R, int n, const Transport &t, float *const *split = nullptr);
    float padLight(int pad) const;                     /* 0..1, for the panel */
    bool sleeping() const;
    int latency() const;

    struct Impl;

  private:
    std::unique_ptr<Impl> d;
};
} // namespace dw
