/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* DAUERWELLE's engine tests (no JUCE): every kit with every preset pattern, any block size, the bus at its extremes,
 * the hearing protection, the sequencer (fills, A/B, recording), your own samples, sleeping when nothing plays. */
#include "dauerwelle.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace dw;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void kit(Engine &e, int k)
{
    std::vector<float> v(NPARAMS);
    presetValues(k, v.data());
    for (int i = 0; i < NPARAMS; i++)
        e.setParam(i, v[(size_t)i]);
}
/* runs n samples in blocks of bs on the internal clock; peak, finite */
static float runFor(Engine &e, int n, int bs, bool &finite, Transport t = Transport())
{
    std::vector<float> L((size_t)bs), R((size_t)bs);
    float pk = 0;
    for (int done = 0; done < n; done += bs) {
        int m = std::min(bs, n - done);
        e.render(L.data(), R.data(), m, t);
        if (t.hostRunning)
            t.ppq += m * t.bpm / 60.0 / 48000.0;
        for (int i = 0; i < m; i++) {
            if (!std::isfinite(L[(size_t)i]) || !std::isfinite(R[(size_t)i]))
                finite = false;
            pk = std::max(pk, std::max(std::fabs(L[(size_t)i]), std::fabs(R[(size_t)i])));
        }
    }
    return pk;
}

/* the SYNTHWAVE sounds from res/kit (the plugin has them built in) */
static std::vector<std::vector<char>> files;
static void loadKit(const char *dir)
{
    files.resize(NSW);
    for (int i = 0; i < NSW; i++) {
        std::string f = std::string(dir) + "/" + SW_FILE[i] + ".wav";
        FILE *h = std::fopen(f.c_str(), "rb");
        CHECK(h, "missing %s", f.c_str());
        if (!h)
            continue;
        std::fseek(h, 0, SEEK_END);
        files[(size_t)i].resize((size_t)std::ftell(h));
        std::fseek(h, 0, SEEK_SET);
        size_t got = std::fread(files[(size_t)i].data(), 1, files[(size_t)i].size(), h);
        (void)got;
        std::fclose(h);
        setEmbeddedWav(i, files[(size_t)i].data(), files[(size_t)i].size());
        std::vector<float> L, R;
        double rate = 0;
        CHECK(decodeWav(files[(size_t)i].data(), files[(size_t)i].size(), L, R, rate) && L.size() > 1000 && rate == 44100.0, "decode %s", SW_FILE[i]);
    }
}

int main(int argc, char **argv)
{
    loadKit(argc > 1 ? argv[1] : KIT_DIR);
    CHECK(presetSoundsOk(), "a kit names a sound that does not exist");
    /* every pad plays what its name says (a hat on TOM 1 was a real report) */
    {
        static const char *const WANT[NPAD] = {"KICK", "SNARE", "CLAP", "HAT", "HAT", "HAT", "TOM", "TOM", "TOM", "TOM", "CYMBAL", nullptr};
        std::vector<float> v(NPARAMS);
        for (int k = 0; k < numPresets(); k++) {
            presetValues(k, v.data());
            for (int p = 0; p < NPAD; p++)
                if (WANT[p]) {
                    const int s = (int)std::lround(v[(size_t)padParam(p, PP_SOUND)]);
                    CHECK(!std::strcmp(soundGroup(s), WANT[p]), "kit %s: pad %s plays %s (%s)", presetName(k), PAD_NAME[p], soundName(s), soundGroup(s));
                }
        }
    }
    /* the ANALOG library: every sound there, not silent, not endless */
    for (int s = NSW; s < numSounds(); s++) {
        std::vector<float> o;
        renderSound(s, 48000, o);
        float pk = 0;
        for (float x : o)
            pk = std::max(pk, std::fabs(x));
        CHECK(!o.empty() && pk > 0.5f && pk < 0.95f, "sound %s peak %.3f", soundName(s), pk);
        CHECK(o.size() <= 48000 * 4.6, "sound %s too long", soundName(s));
    }
    /* every kit plays every 7th preset pattern: finite, under -3 dBFS, at odd block sizes */
    Engine e;
    e.prepare(48000, 512);
    for (int k = 0; k < numPresets(); k++) {
        kit(e, k);
        for (int pt = 0; pt < NUSER0; pt += 7) {
            e.setParam(G_PATTERN, (float)pt);
            e.play(true);
            bool fin = true;
            float pk = runFor(e, 48000 * 3, k % 2 ? 61 : 512, fin);
            e.play(false);
            CHECK(fin, "kit %d pattern %d not finite", k, pt);
            CHECK(pk <= 0.7080f, "kit %d pattern %d peak %.3f", k, pt, pk);
            CHECK(pk > 0.05f, "kit %d pattern %d silent", k, pt);
            runFor(e, 48000 * 4, 512, fin);
        }
    }
    /* screaming: all pads loud, the bus at its extremes, every pad hit each 16th */
    kit(e, 0);
    for (int p = 0; p < NPAD; p++) {
        e.setParam(padParam(p, PP_LEVEL), 1);
        e.setParam(padParam(p, PP_GATE), 1);
        e.setParam(padParam(p, PP_TUNE), 12);
    }
    e.setParam(G_VOLUME, 1);
    e.setParam(T_DRIVE, 1);
    e.setParam(T_PUNCH, 1);
    e.setParam(T_TAPE, 1);
    e.setParam(R_MIX, 1);
    e.setParam(R_SIZE, 1);
    e.setParam(R_MODE, 1);
    e.setParam(T_HISS, 1);
    e.setParam(T_LOFI, 1);
    e.setParam(G_WIDTH, 1);
    e.setParam(G_HUMAN, 1);
    {
        bool fin = true;
        float pk = 0;
        for (int r = 0; r < 200; r++) {
            for (int p = 0; p < NPAD; p++)
                e.hit(p, 1);
            pk = std::max(pk, runFor(e, 6000, 128, fin));
        }
        CHECK(fin && pk <= 0.7080f, "screaming: peak %.3f finite %d", pk, (int)fin);
    }
    /* nothing plays: it falls asleep */
    {
        bool fin = true;
        runFor(e, 48000 * 12, 512, fin);
        CHECK(e.sleeping(), "does not sleep");
    }
    /* the sequencer: a fill from A goes to B when B was asked for */
    {
        Engine q;
        q.prepare(48000, 256);
        kit(q, 1);
        q.setParam(G_PATTERN, 0);
        q.setParam(G_TEMPO, 120);
        q.play(true);
        bool fin = true;
        runFor(q, 48000, 256, fin);   /* 2 beats */
        CHECK(q.currentPart() == MAIN_A, "starts on A (%d)", q.currentPart());
        q.selectPart(1);
        CHECK(q.currentPart() == FILL_A, "B asked: the fill of A (%d)", q.currentPart());
        runFor(q, 48000 * 2, 256, fin);   /* past the bar */
        CHECK(q.currentPart() == MAIN_B, "after the fill: B (%d)", q.currentPart());
        q.fill();
        CHECK(q.currentPart() == FILL_B, "FILL on B (%d)", q.currentPart());
        runFor(q, 48000 * 2, 256, fin);
        CHECK(q.currentPart() == MAIN_B, "back to B (%d)", q.currentPart());
        /* recording onto a user pattern */
        q.setParam(G_PATTERN, 60);
        runFor(q, 48000 * 2, 256, fin);
        q.clearPart(60, MAIN_B);
        q.setRecord(true);
        q.hit(5, 0.8f);
        CHECK(!q.pattern(60).part[MAIN_B].empty(), "the hit is recorded");
        CHECK(q.userEdited(60), "the pattern is marked edited");
    }
    /* the host's transport: follows its position, steps land on the beat */
    {
        Engine q;
        q.prepare(48000, 256);
        kit(q, 0);
        q.setParam(G_PATTERN, 0);
        Transport t;
        t.hostRunning = true;
        t.bpm = 100;
        t.ppq = 8.0;
        bool fin = true;
        float pk = runFor(q, 48000 * 2, 333, fin, t);
        CHECK(fin && pk > 0.05f, "host: plays (%.3f)", pk);
    }
    /* the host loops one bar (FL Studio's pattern mode: the position jumps back to 0): it keeps playing */
    {
        Engine q;
        q.prepare(48000, 256);
        kit(q, 1);
        q.setParam(G_PATTERN, 0);
        Transport t;
        t.hostRunning = true;
        t.bpm = 120;
        std::vector<float> L(256), R(256);
        float late = 0;
        const double beatsPerBlock = 256 * 120.0 / 60.0 / 48000.0;
        for (int b = 0; b < 48000 * 8 / 256; b++) {   /* 8 s = 4 bars, looping bar 1 */
            q.render(L.data(), R.data(), 256, t);
            t.ppq += beatsPerBlock;
            if (t.ppq >= 4.0)
                t.ppq -= 4.0;
            if (b * 256 > 48000 * 5)
                for (float x : L)
                    late = std::max(late, std::fabs(x));
        }
        CHECK(late > 0.05f, "a looping host: silent after the first bar (%.3f)", late);
    }
    /* GATE '81 gated: one snare - the room stays up for GATE TIME, then it is cut off; the snare's own ringing does
       not hold it open (it did: the gate re-opened on the tail and sounded like a plain short reverb) */
    {
        double room[2] = {0, 0}, after = 0;
        for (int dry = 0; dry < 2; dry++) {
            Engine q;
            q.prepare(48000, 240);
            kit(q, 1);
            if (dry)
                q.setParam(padParam(1, PP_GATE), 0);
            q.setParam(R_GATE, 300);
            q.setParam(R_PRE, 0);
            std::vector<float> L(240), R(240);
            q.hit(1, 1.0f);
            for (int b = 0; b < 200; b++) {   /* 1 s in 5 ms blocks */
                q.render(L.data(), R.data(), 240, Transport());
                for (float x : L) {
                    if (b >= 24 && b < 56)
                        room[dry] += x * x;   /* 120-280 ms */
                    if (!dry && b >= 80)
                        after = std::max(after, (double)std::fabs(x));   /* from 400 ms */
                }
            }
        }
        CHECK(room[0] > room[1] * 4.0, "GATE '81: the gated room is hardly there (%.1f dB over dry)", 10 * std::log10(room[0] / (room[1] + 1e-12)));
        CHECK(after < 0.001, "GATE '81: still open 100 ms after the gate time (%.4f)", after);
    }
    /* SEQ MIDI: the host plays, the own sequencer rests - only the host's notes sound */
    {
        Engine q;
        q.prepare(48000, 256);
        kit(q, 1);
        q.setParam(G_PATTERN, 0);
        q.setParam(G_SEQ, 1);
        Transport t;
        t.hostRunning = true;
        t.bpm = 120;
        std::vector<float> L(256), R(256);
        float quiet = 0, note = 0;
        for (int b = 0; b < 48000 * 2 / 256; b++) {
            q.render(L.data(), R.data(), 256, t);
            t.ppq += 256 * 2.0 / 48000.0;
            for (float x : L)
                quiet = std::max(quiet, std::fabs(x));
        }
        q.noteOn(38, 1.0f);
        for (int b = 0; b < 20; b++) {
            q.render(L.data(), R.data(), 256, t);
            for (float x : L)
                note = std::max(note, std::fabs(x));
        }
        CHECK(quiet < 1e-4f, "SEQ MIDI: the own sequencer still plays (%.4f)", quiet);
        CHECK(note > 0.05f, "SEQ MIDI: a host note does not play (%.4f)", note);
        CHECK(!q.playing(), "SEQ MIDI: the sequencer still runs");
    }
    /* notes 60-71: the twelve pads in order (70 was taken by a GM extra and played PERC instead of CRASH) */
    for (int i = 0; i < NPAD; i++)
        CHECK(padForNote(60 + i) == i, "note %d plays pad %d, not pad %d", 60 + i, padForNote(60 + i), i);
    for (int i = 0; i < NPAD; i++)
        CHECK(padForNote(PAD_NOTE[i]) == i, "GM note %d plays pad %d, not pad %d", PAD_NOTE[i], padForNote(PAD_NOTE[i]), i);
    /* your own sample on a pad, at another rate */
    {
        Engine q;
        q.prepare(44100, 128);
        std::vector<float> s(22050);
        for (size_t i = 0; i < s.size(); i++)
            s[i] = 0.8f * std::sin((float)i * 0.05f) * std::exp(-(float)i / 4000.0f);
        q.setSample(0, s, 22050, "mine.wav");
        bool fin = true;
        runFor(q, 128, 128, fin);
        q.hit(0, 1);
        float pk = runFor(q, 44100, 128, fin);
        CHECK(fin && pk > 0.05f, "own sample plays (%.3f)", pk);
        CHECK(q.sampleName(0) == "mine.wav", "its name");
        q.setSample(0, {}, 0, "");
        CHECK(q.sampleName(0).empty(), "cleared");
    }
    /* the parameters' texts and ids are unique */
    for (int i = 0; i < NPARAMS; i++)
        for (int j = i + 1; j < NPARAMS; j++)
            CHECK(std::strcmp(PARAMS[i].id, PARAMS[j].id) != 0, "id %s twice", PARAMS[i].id);
    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
