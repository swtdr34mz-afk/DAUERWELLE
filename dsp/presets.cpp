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
/* every pad plays what its name says: 1 KICK, 2 SNARE, 3 CLAP, 4-6 the hats, 7-10 the toms, 11 CRASH, 12 PERC.
   The sounds are dry; the room comes from GATE '81, each pad's GATE send: snares, claps and toms into the gate, the
   kick and hats dry */
const Kit KITS[] = {
    {"Init",
     {{"KICK PUNCH", 0.85f, 0, 0, 1, 0, 0},     {"SNARE ALU", 0.80f, 0, 0, 1, 0.15f, 0},
      {"CLAP", 0.70f, 0, 0, 1, 0.15f, 0},           {"HAT CLOSED", 0.55f, 1, 0, 1, 0, 1},
      {"HAT CLOSED", 0.45f, 1, -1, 0.5f, 0, 1}, {"HAT OPEN", 0.50f, 1, 0, 1, 0, 1},
      {"TOM 81 HI", 0.75f, -2, 0, 1, 0.25f, 0},     {"TOM 81 MID", 0.75f, -1, 0, 1, 0.25f, 0},
      {"TOM 81 LO", 0.75f, 1, 0, 1, 0.25f, 0},      {"TOM 81 FLOOR", 0.75f, 2, 0, 1, 0.25f, 0},
      {"CRASH", 0.55f, -1, 0, 1, 0, 0},          {"COWBELL", 0.45f, 1, 0, 1, 0, 0}},
     0, 0, 0.55f, 320, 8, 0.55f, 0.35f, 0.0f, 0.8f, 0.1f, 0.25f},
    {"SIGNATURE Neon Highway",   /* the night drive: a punchy kick, a fat snare tuned down with the clap stack on it,
                                    tight 16th hats, the Simmons-style toms for the fills */
     {{"KICK PUNCH", 0.92f, 0, 0, 0.9f, 0, 0},   {"SNARE FAT", 0.84f, 0, -1, 0.85f, 0.50f, 0},
      {"CLAP STACK", 0.58f, 0, 0, 0.9f, 0.40f, 0},   {"HAT CLOSED", 0.42f, 1, 0.5f, 0.7f, 0, 1},
      {"HAT CLOSED", 0.34f, 1, -1, 0.45f, 0, 1}, {"HAT OPEN", 0.38f, 1, 0, 0.7f, 0, 1},
      {"SIM TOM 1", 0.76f, -2, 0, 0.85f, 0.45f, 0},  {"SIM TOM 2", 0.76f, -1, 0, 0.85f, 0.45f, 0},
      {"SIM TOM 3", 0.78f, 1, 0, 0.85f, 0.45f, 0},   {"SIM TOM 4", 0.80f, 2, 0, 0.9f, 0.45f, 0},
      {"CRASH", 0.48f, -1, 0, 0.8f, 0.10f, 0},        {"TAMBOURINE", 0.38f, 1, 0, 1, 0.15f, 0}},
     0, 0, 0.6f, 300, 10, 0.6f, 0.35f, 0.08f, 0.8f, 0.22f, 0.45f},
    {"SIGNATURE Night Air 1981",   /* the big toms of the early 80s, a woody snare a little low, the dry damped kick */
     {{"KICK DRY", 0.90f, 0, 0, 1, 0, 0},        {"SNARE RUSTY", 0.84f, 0, -1, 0.9f, 0.45f, 0},
      {"CLAP", 0.55f, 0, 0, 0.9f, 0.35f, 0},         {"HAT CLOSED", 0.40f, 1, 0, 0.8f, 0, 1},
      {"HAT CLOSED", 0.34f, 1, -1, 0.45f, 0, 1}, {"HAT OPEN", 0.38f, 1, 0, 0.7f, 0, 1},
      {"TOM 81 HI", 0.84f, -2, 0, 1, 0.60f, 0},       {"TOM 81 MID", 0.84f, -1, 0, 1, 0.60f, 0},
      {"TOM 81 LO", 0.86f, 1, 0, 1, 0.60f, 0},        {"TOM 81 FLOOR", 0.88f, 2, 0, 1, 0.60f, 0},
      {"CRASH", 0.50f, -1, 0, 0.8f, 0.10f, 0},         {"RIMSHOT", 0.48f, 1, 0, 1, 0.20f, 0}},
     0, 0, 0.7f, 340, 6, 0.5f, 0.5f, 0.05f, 0.75f, 0.2f, 0.45f},
    {"SIGNATURE Mall Memories",   /* vaporwave: everything pitched down, worn tape, a little lo-fi */
     {{"KICK DEEP", 0.88f, 0, 0, 0.9f, 0, 0},    {"SNARE MAPLE", 0.80f, 0, -1, 0.8f, 0.30f, 0},
      {"CLAP", 0.52f, 0, 0, 0.8f, 0.30f, 0},         {"HAT CLOSED", 0.40f, 1, 0, 0.8f, 0, 1},
      {"HAT CLOSED", 0.32f, 1, -2, 0.45f, 0, 1}, {"HAT OPEN", 0.34f, 1, -2, 0.6f, 0.10f, 1},
      {"SIM TOM 1", 0.70f, -2, -1, 0.8f, 0.30f, 0},  {"SIM TOM 2", 0.70f, -1, -1, 0.8f, 0.30f, 0},
      {"SIM TOM 3", 0.72f, 1, -1, 0.8f, 0.30f, 0},   {"SIM TOM 4", 0.72f, 2, -1, 0.85f, 0.30f, 0},
      {"CRASH", 0.40f, -1, -2, 0.7f, 0.15f, 0},       {"CABASA", 0.38f, 1, 0, 1, 0.20f, 0}},
     -3, 1, 0.55f, 450, 10, 0.4f, 0.4f, 0.35f, 0.4f, 0.2f, 0.3f},
    {"SIGNATURE Stadium Ballad",   /* the power ballad: a deep kick, a deep snare, slow floor toms */
     {{"KICK DEEP", 0.90f, 0, 0, 1, 0, 0},       {"SNARE DEEP", 0.84f, 0, 0, 0.9f, 0.45f, 0},
      {"CLAP STACK", 0.50f, 0, 0, 0.9f, 0.40f, 0},   {"HAT CLOSED", 0.40f, 1, 0, 0.9f, 0, 1},
      {"HAT CLOSED", 0.34f, 1, -1, 0.45f, 0, 1}, {"HAT OPEN", 0.38f, 1, 0, 0.9f, 0, 1},
      {"TOM 81 HI", 0.80f, -2, -1, 1, 0.55f, 0},      {"TOM 81 MID", 0.80f, -1, -1, 1, 0.55f, 0},
      {"TOM 81 LO", 0.82f, 1, -1, 1, 0.55f, 0},       {"TOM 81 FLOOR", 0.84f, 2, -1, 1, 0.55f, 0},
      {"CRASH", 0.52f, -1, 0, 1, 0.15f, 0},            {"TAMBOURINE", 0.40f, 1, 0, 1, 0.20f, 0}},
     0, 0, 0.8f, 380, 12, 0.5f, 0.5f, 0.05f, 0.75f, 0.15f, 0.35f},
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
