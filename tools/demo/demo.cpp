/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* Renders each kit playing a pattern (A, fill, B) as a WAV:  demo out_dir [pattern] */
#include "dauerwelle.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
using namespace dw;
static void wav(const std::string &f, const std::vector<float> &L, const std::vector<float> &R, int sr)
{
    FILE *o = std::fopen(f.c_str(), "wb");
    if (!o)
        return;
    uint32_t n = (uint32_t)L.size(), bytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, o); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, o); };
    std::fwrite("RIFF", 1, 4, o); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, o);
    u32(16); u16(1); u16(2); u32((uint32_t)sr); u32((uint32_t)sr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, o); u32(bytes);
    for (uint32_t i = 0; i < n; i++) {
        int16_t a = (int16_t)std::lround(std::fmax(-1.f, std::fmin(1.f, L[i])) * 32767), b = (int16_t)std::lround(std::fmax(-1.f, std::fmin(1.f, R[i])) * 32767);
        std::fwrite(&a, 2, 1, o); std::fwrite(&b, 2, 1, o);
    }
    std::fclose(o);
}
static std::vector<std::vector<char>> files;
int main(int argc, char **argv)
{
    files.resize(NSW);
    for (int i = 0; i < NSW; i++) {
        FILE *h = std::fopen((std::string(KIT_DIR) + "/" + SW_FILE[i] + ".wav").c_str(), "rb");
        if (!h)
            continue;
        std::fseek(h, 0, SEEK_END);
        files[(size_t)i].resize((size_t)std::ftell(h));
        std::fseek(h, 0, SEEK_SET);
        if (std::fread(files[(size_t)i].data(), 1, files[(size_t)i].size(), h)) {}
        std::fclose(h);
        setEmbeddedWav(i, files[(size_t)i].data(), files[(size_t)i].size());
    }
    std::string dir = argc > 1 ? argv[1] : ".";
    const int sr = 48000;
    static const int PAT[] = {0, 0, 5, 3, 4, 15, 6};
    for (int k = 0; k < numPresets(); k++) {
        Engine e;
        e.prepare(sr, 256);
        std::vector<float> v(NPARAMS);
        presetValues(k, v.data());
        for (int i = 0; i < NPARAMS; i++)
            e.setParam(i, v[(size_t)i]);
        int pt = argc > 2 ? std::atoi(argv[2]) : PAT[k % 7];
        e.setParam(G_PATTERN, (float)pt);
        e.setParam(G_TEMPO, k == 3 ? 84.0f : 108.0f);
        e.play(true);
        std::vector<float> L, R, bl(256), br(256);
        const double spb = 60.0 / e.param(G_TEMPO) * sr;
        int total = (int)(spb * 4 * 6);
        for (int done = 0; done < total; done += 256) {
            double bar = done / (spb * 4);
            if (bar >= 1.5 && bar < 1.5 + 256 / (spb * 4))
                e.selectPart(1);
            if (bar >= 3.5 && bar < 3.5 + 256 / (spb * 4))
                e.fill();
            if (bar >= 5.0)
                e.play(false);
            e.render(bl.data(), br.data(), 256, Transport());
            L.insert(L.end(), bl.begin(), bl.end());
            R.insert(R.end(), br.begin(), br.end());
        }
        char name[128];
        std::snprintf(name, sizeof name, "%s/kit%d.wav", dir.c_str(), k);
        wav(name, L, R, sr);
        std::printf("%s  %s / %s\n", name, presetName(k), patternName(pt));
    }
}
