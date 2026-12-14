/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* The kits (DAUERWELLE's programs): Init and the SIGNATURE kits - each a set of twelve sounds, their mix, and the
 * bus (gate, tape) that makes the style. Your own kits are saved next to them by the plugin. */
#include "dauerwelle.h"
#include <cstring>

namespace dw
{
namespace
{
int snd(const char *name)
{
    for (int i = 0; i < numSounds(); i++)
        if (!std::strcmp(soundName(i), name))
            return i;
    return -1;   /* (a test catches it) */
}
struct Pad {
    const char *sound;
    float level, pan, tune, decay, gate;
    int choke;
};
struct Kit {
    const char *name;
    Pad pad[NPAD];
    /* the bus */
    float pitch, mode, size, gate, pre, tone, mix, tape, ttone, drive, punch;
};
/* pan: -3..3 (the original's seven places), tune semitones, decay 0..1 (1: the whole sound), gate send 0..1,
   choke group 0 none, 1 the hats */
const Kit KITS[] = {
    {"Init",
     {{"KICK PUNCH", 0.85f, 0, 0, 1, 0, 0},     {"SNARE GATED", 0.80f, 0, 0, 1, 0.05f, 0},
      {"CLAP GATED", 0.70f, 0, 0, 1, 0, 0},     {"HAT CLOSED", 0.55f, 1, 0, 1, 0, 1},
      {"HAT CLOSED", 0.45f, 1, -1, 0.5f, 0, 1}, {"HAT OPEN", 0.50f, 1, 0, 1, 0, 1},
      {"TOM 1 NIGHT", 0.75f, -2, 0, 1, 0, 0},   {"TOM 2 NIGHT", 0.75f, -1, 0, 1, 0, 0},
      {"TOM 3 NIGHT", 0.75f, 1, 0, 1, 0, 0},    {"TOM 4 NIGHT", 0.75f, 2, 0, 1, 0, 0},
      {"CRASH", 0.55f, -1, 0, 1, 0, 0},          {"RIDE", 0.50f, 1, 0, 1, 0, 0}},
     0, 0, 0.55f, 320, 8, 0.55f, 0.2f, 0.0f, 0.75f, 0.1f, 0.25f},
    {"SIGNATURE Neon Highway",   /* synthwave: punchy kick, snare and clap stacked, the night toms */
     {{"KICK PUNCH", 0.90f, 0, 0, 1, 0, 0},      {"SNARE + CLAP", 0.82f, 0, 0, 1, 0.15f, 0},
      {"CLAP GATED", 0.62f, 0, 0, 1, 0.1f, 0},   {"HAT CLOSED", 0.45f, 1, 0.5f, 0.9f, 0, 1},
      {"HAT CLOSED", 0.38f, 1, -1, 0.5f, 0, 1},  {"HAT OPEN", 0.42f, 1, 0, 0.8f, 0, 1},
      {"TOM 1 NIGHT", 0.78f, -2, 0, 1, 0.1f, 0}, {"TOM 2 NIGHT", 0.78f, -1, 0, 1, 0.1f, 0},
      {"TOM 3 NIGHT", 0.80f, 1, 0, 1, 0.1f, 0},  {"TOM 4 NIGHT", 0.80f, 2, 0, 1, 0.1f, 0},
      {"CRASH", 0.50f, -1, 0, 1, 0, 0},           {"A ORCH HIT", 0.50f, 0, 0, 1, 0.3f, 0}},
     0, 0, 0.62f, 300, 10, 0.6f, 0.25f, 0.1f, 0.75f, 0.2f, 0.4f},
    {"SIGNATURE Night Air 1981",   /* the big gated toms: a huge snare, the room slamming shut */
     {{"KICK GATED", 0.88f, 0, 0, 1, 0, 0},      {"SNARE HUGE", 0.84f, 0, 0, 1, 0.2f, 0},
      {"RIMSHOT GATED", 0.60f, 0, 0, 1, 0.1f, 0}, {"HAT CLOSED", 0.42f, 1, 0, 1, 0, 1},
      {"HAT CLOSED", 0.36f, 1, -1, 0.5f, 0, 1},  {"HAT OPEN", 0.40f, 1, 0, 0.7f, 0, 1},
      {"TOM 1 NIGHT", 0.84f, -2, 0, 1, 0.35f, 0}, {"TOM 2 NIGHT", 0.84f, -1, 0, 1, 0.35f, 0},
      {"TOM 3 NIGHT", 0.86f, 1, 0, 1, 0.35f, 0},  {"TOM 4 NIGHT", 0.88f, 2, 0, 1, 0.35f, 0},
      {"CRASH", 0.52f, -1, 0, 1, 0, 0},            {"RIDE", 0.42f, 1, 0, 1, 0, 0}},
     0, 0, 0.78f, 360, 6, 0.5f, 0.35f, 0.05f, 0.7f, 0.2f, 0.45f},
    {"SIGNATURE Mall Memories",   /* vaporwave: slow, pitched down, worn tape, a long hall */
     {{"KICK DEEP", 0.88f, 0, 0, 1, 0, 0},       {"SNARE GATED", 0.80f, 0, 0, 1, 0.4f, 0},
      {"CLAP GATED", 0.55f, 0, 0, 1, 0.4f, 0},   {"HAT CLOSED", 0.44f, 1, 0, 1, 0.1f, 1},
      {"HAT CLOSED", 0.34f, 1, -2, 0.5f, 0, 1},  {"HAT OPEN", 0.36f, 1, -2, 0.6f, 0.2f, 1},
      {"A CONGA HI", 0.55f, -2, -2, 1, 0.3f, 0}, {"A CONGA LO", 0.55f, 2, -2, 1, 0.3f, 0},
      {"TOM 3 NIGHT", 0.70f, 1, -2, 1, 0.3f, 0}, {"A SHAKER", 0.38f, -1, 0, 1, 0.1f, 0},
      {"RIDE", 0.40f, -1, -2, 1, 0.2f, 0},        {"A ORCH HIT", 0.48f, 0, -5, 1, 0.5f, 0}},
     -3, 1, 0.70f, 720, 24, 0.35f, 0.4f, 0.6f, 0.32f, 0.2f, 0.3f},
    {"SIGNATURE Chrome Teeth",   /* darksynth: hard kick, a tight crack, everything driven and squeezed */
     {{"KICK PUNCH", 0.92f, 0, -1, 0.8f, 0, 0},  {"SNARE TIGHT", 0.84f, 0, 0, 1, 0.2f, 0},
      {"CLAP GATED", 0.66f, 0, 0, 1, 0.1f, 0},   {"HAT CLOSED", 0.46f, 1, 1, 0.8f, 0, 1},
      {"HAT CLOSED", 0.38f, 1, 0, 0.45f, 0, 1},  {"HAT OPEN", 0.42f, 1, 0, 0.7f, 0, 1},
      {"A HEX TOM HI", 0.70f, -2, -2, 1, 0.3f, 0}, {"A HEX TOM MID", 0.70f, -1, -2, 1, 0.3f, 0},
      {"A HEX TOM LO", 0.74f, 1, -2, 1, 0.3f, 0},  {"A LASER ZAP", 0.45f, 2, 0, 1, 0.3f, 0},
      {"CRASH", 0.50f, -1, -1, 1, 0, 0},           {"RIMSHOT GATED", 0.55f, 1, 0, 1, 0.1f, 0}},
     -1, 0, 0.55f, 260, 4, 0.45f, 0.25f, 0.1f, 0.6f, 0.55f, 0.65f},
    {"SIGNATURE Stadium Ballad",   /* the power ballad: deep kick, a huge snare, a long hall, slow toms */
     {{"KICK DEEP", 0.88f, 0, 0, 1, 0, 0},       {"SNARE HUGE", 0.84f, 0, -1, 1, 0.3f, 0},
      {"SNARE + CLAP", 0.60f, 0, 0, 1, 0.3f, 0}, {"HAT CLOSED", 0.42f, 1, 0, 1, 0.05f, 1},
      {"HAT CLOSED", 0.36f, 1, -1, 0.5f, 0, 1},  {"HAT OPEN", 0.40f, 1, 0, 1, 0.1f, 1},
      {"TOM 1 NIGHT", 0.80f, -2, -1, 1, 0.3f, 0}, {"TOM 2 NIGHT", 0.80f, -1, -1, 1, 0.3f, 0},
      {"TOM 3 NIGHT", 0.82f, 1, -1, 1, 0.3f, 0},  {"TOM 4 NIGHT", 0.84f, 2, -1, 1, 0.3f, 0},
      {"CRASH", 0.55f, -1, 0, 1, 0.2f, 0},         {"A TAMBOURINE", 0.42f, 1, 0, 1, 0.2f, 0}},
     0, 1, 0.82f, 850, 18, 0.5f, 0.35f, 0.08f, 0.7f, 0.15f, 0.35f},
    {"ANALOG Machine",   /* the ANALOG engine: every sound synthesized, the machine of the time without the studio */
     {{"A KICK 80", 0.85f, 0, 0, 1, 0, 0},       {"A SNARE 80", 0.80f, 0, 0, 1, 0.3f, 0},
      {"A CLAP 80", 0.70f, 0, 0, 1, 0.2f, 0},    {"A CL HAT", 0.55f, 1, 0, 1, 0, 1},
      {"A PD HAT", 0.50f, 1, 0, 1, 0, 1},        {"A OP HAT", 0.50f, 1, 0, 1, 0, 1},
      {"A HEX TOM HI", 0.70f, -2, 0, 1, 0.3f, 0}, {"A HEX TOM MID", 0.70f, -1, 0, 1, 0.3f, 0},
      {"A HEX TOM LO", 0.70f, 1, 0, 1, 0.3f, 0}, {"A TOM SWEEP", 0.60f, 2, 0, 1, 0.3f, 0},
      {"A CRASH", 0.55f, -1, 0, 1, 0, 0},         {"A COWBELL", 0.50f, 1, 0, 1, 0, 0}},
     0, 0, 0.55f, 320, 8, 0.55f, 0.4f, 0.0f, 0.7f, 0.15f, 0.3f},
};
constexpr int NK = (int)(sizeof(KITS) / sizeof(KITS[0]));
} // namespace

int numPresets() { return NK; }
bool presetSoundsOk()
{
    for (auto &k : KITS)
        for (auto &p : k.pad)
            if (snd(p.sound) < 0)
                return false;
    return true;
}
const char *presetName(int i) { return i >= 0 && i < NK ? KITS[i].name : ""; }
void presetValues(int i, float *v)
{
    for (int k = 0; k < NPARAMS; k++)
        v[k] = PARAMS[k].def;
    if (i < 0 || i >= NK)
        return;
    const Kit &k = KITS[i];
    for (int p = 0; p < NPAD; p++) {
        const Pad &q = k.pad[p];
        v[padParam(p, PP_SOUND)] = (float)(snd(q.sound) < 0 ? 0 : snd(q.sound));
        v[padParam(p, PP_LEVEL)] = q.level;
        v[padParam(p, PP_PAN)] = q.pan;
        v[padParam(p, PP_TUNE)] = q.tune;
        v[padParam(p, PP_DECAY)] = q.decay;
        v[padParam(p, PP_GATE)] = q.gate;
        v[padParam(p, PP_CHOKE)] = (float)q.choke;
    }
    v[G_PITCH] = k.pitch;
    v[R_MODE] = k.mode;
    v[R_SIZE] = k.size;
    v[R_GATE] = k.gate;
    v[R_PRE] = k.pre;
    v[R_TONE] = k.tone;
    v[R_MIX] = k.mix;
    v[T_TAPE] = k.tape;
    v[T_TONE] = k.ttone;
    v[T_DRIVE] = k.drive;
    v[T_PUNCH] = k.punch;
}
} // namespace dw
