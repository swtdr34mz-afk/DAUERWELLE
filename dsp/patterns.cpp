/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* The 50 preset patterns (00-49): twenty grooves of the 80s and of the synthwave and vaporwave that came after them,
 * each with its MAIN A, MAIN B and two fills, and thirty variations of them (other hats, a busier kick, half time).
 * Written as rows of 16ths: '.' nothing, 'g' a ghost, 'o' soft, 'x' normal, 'X' accent. */
#include "dauerwelle.h"
#include <cstdio>
#include <cstring>

namespace dw
{
namespace
{
/* the rows' pads: K kick, S snare, C clap, h closed hat, p pedal hat, O open hat, 1-4 toms (high to floor),
   Y crash, P perc */
int padOf(char c)
{
    switch (c) {
    case 'K': return 0;
    case 'S': return 1;
    case 'C': return 2;
    case 'h': return 3;
    case 'p': return 4;
    case 'O': return 5;
    case '1': return 6;
    case '2': return 7;
    case '3': return 8;
    case '4': return 9;
    case 'Y': return 10;
    case 'P': return 11;
    default: return -1;
    }
}
int velOf(char c)
{
    switch (c) {
    case 'g': return 38;
    case 'o': return 72;
    case 'x': return 100;
    case 'X': return 127;
    default: return 0;
    }
}
/* rows separated by spaces: "K:x...x...x...x... S:....x.......x..." */
void parse(const char *s, PartSeq &p)
{
    p = PartSeq();
    int len = 0;
    while (*s) {
        while (*s == ' ')
            s++;
        if (!*s)
            break;
        int pad = padOf(s[0]);
        s += 2;
        int k = 0;
        while (*s && *s != ' ') {
            if (pad >= 0 && k < NSTEP)
                p.v[pad][k] = (uint8_t)velOf(*s);
            k++;
            s++;
        }
        if (k > len)
            len = k;
    }
    p.length = (uint8_t)(len > 0 ? len : 16);
}
struct Groove {
    const char *name, *a, *b, *fa, *fb;
};
/* the fills run the whole bar; FILL starts them where the main is */
const Groove G[] = {
    {"SYNTHWAVE",
     "K:x.......x.o..... S:....X.......X... h:x.x.x.x.x.x.x.x. Y:x...............",
     "K:x.......x.o...x. S:....X.......X... h:x.x.x.x.x.x.x.O. C:....x.......x...",
     "K:x.......x....... S:....X.......X... h:x.x.x.x......... 1:........x.x..... 2:............x... 3:.............x.. 4:..............xX",
     "K:x.......x....... S:....X......gXgxX h:x.x.x.x.x.x....."},
    {"OUTRUN",
     "K:x...x...x...x... S:....X.......X... h:..x...x...x...x. p:x...x...x...x...",
     "K:x...x...x...x... S:....X.......X... O:..x...x...x...x. C:....x.......x...",
     "K:x...x...x...x... S:....X.......X... h:..x...x......... 1:........xx...... 2:..........xx.... 3:............xx.. 4:..............XX",
     "K:x...x...x...x... S:....X...x.x.XxXX O:..x...x........."},
    {"DARKSYNTH",
     "K:X..x..x...X..... S:....X.......X... h:xoxoxoxoxoxoxoxo C:....x.......x...",
     "K:X..x..x...X..x.. S:....X.......X..g h:xoxoxoxoxoxoxoxo P:..x.......x.....",
     "K:X..x..x...X..... S:....X.......X... h:xoxoxoxo........ 3:........x.x.x... 4:..............XX",
     "K:X..x..x...X..... S:....X.....xxXxXX h:xoxoxoxoxo......"},
    {"VAPORWAVE",
     "K:x.........x..... S:........X....... h:x...x...x...x... P:......x.......o.",
     "K:x.....o...x..... S:........X....... h:x...x...x...x... O:..............x.",
     "K:x.........x..... S:........X....... 3:............x... 4:..............x.",
     "K:x.........x..... S:........X...x.x. h:x...x..........."},
    {"POWER BALLAD",
     "K:x.........x..... S:........X....... h:x...x...x...x... Y:x...............",
     "K:x.....x...x..... S:........X....... O:x...x...x...x...",
     "K:x.........x..... S:........X....... 1:........x.x..... 2:............x.x. 4:..............XX",
     "K:x.........x..... S:........X....... 1:........X....... 2:..........X..... 3:............X... 4:..............X."},
    {"GATED TOMS 81",
     "K:x.......x....... S:....X.......X... h:x.x.x.x.x.x.x.x.",
     "K:x.......x.x..... S:....X.......X... h:x.x.x.x.x.x.x.x. P:......x.......x.",
     "K:x............... S:....X........... 1:........X.X..... 2:............X.X. 3:..............X. 4:...............X",
     "K:x............... 1:....X.x......... 2:........X.x..... 3:............X.x. 4:..............XX"},
    {"80S POP",
     "K:x.......x.x..... S:....X.......X... C:....x.......x... h:x.x.x.x.x.x.x.x.",
     "K:x.......x.x...x. S:....X.......X... C:....x.......x... h:xxx.xxx.xxx.xxx. P:..x...x...x...x.",
     "K:x.......x.x..... S:....X.......X... C:....x.......x... h:x.x.x.x......... 1:........x.x..... 2:............x.x.",
     "K:x.......x.x..... S:....X.......XxXX C:....x.......x... h:x.x.x.x.x.x....."},
    {"NEW WAVE",
     "K:x...x...x...x... S:....X.......X... h:xxxxxxxxxxxxxxxx",
     "K:x...x...x...x... S:....X.......X... h:xxxxxxxxxxxxxxxx P:x.x.x.x.x.x.x.x.",
     "K:x...x...x...x... S:....X.......XXXX h:xxxxxxxxxxxx....",
     "K:x...x...x...x... S:....X...X.X.X.X. h:xxxxxxxx........"},
    {"ITALO",
     "K:x...x...x...x... C:....x.......x... O:..x...x...x...x. P:x.x.x.x.x.x.x.x.",
     "K:x...x...x...x... C:....x.......x... S:....x.......x... O:..x...x...x...x.",
     "K:x...x...x...x... C:....x.......x... 1:........xxxx.... 2:............xxxx",
     "K:x...x...x...x... C:....x...x.x.xxxx O:..x...x........."},
    {"ELECTRO",
     "K:x......x..x..... S:....X.......X... h:x.x.x.x.x.x.x.x. P:.......x..x.....",
     "K:x......x..x...x. S:....X.......X... h:x.x.x.x.x.x.x.x. C:....x.......x...",
     "K:x......x..x..... S:....X.......X... 2:........x.x.x... 3:..............xx",
     "K:x......x..x..... S:....X.....x.XxXX h:x.x.x.x.x......."},
    {"FUNK 84",
     "K:x.....x...x..... S:....X..g.g..X..g h:xoxoxoxoxoxoxoxo",
     "K:x.....x...x.x... S:....X..g.g..X..g h:xoxoxoxoxoxoxoOo",
     "K:x.....x...x..... S:....X..g.g..X... 1:........x.x..... 2:............x.x.",
     "K:x.....x...x..... S:....X..g.g.XgXgX h:xoxoxoxoxoxo...."},
    {"HALFTIME",
     "K:x.........x..... S:........X....... h:x.x.x.x.x.x.x.x.",
     "K:x.....x...x..... S:........X....... h:x.x.x.x.x.x.x.x. P:..o...o...o...o.",
     "K:x.........x..... S:........X....... 3:............x.x. 4:..............x.",
     "K:x.........x..... S:........X...xxxx h:x.x.x.x.x.x....."},
    {"DRIVE",
     "K:x...x...x...x... S:....X.......X... h:x.x.x.x.x.x.x.x. O:..x...x...x...x.",
     "K:x...x...x...x... S:....X.......X... h:xxxxxxxxxxxxxxxx C:....x.......x...",
     "K:x...x...x...x... S:....X.......X... 1:........xx.x.... 2:...........xx... 3:.............xx. 4:...............X",
     "K:x...x...x...x... S:....X...x.x.XXXX"},
    {"CHASE",
     "K:x.x...x.x.x...x. S:....X.......X... h:xxxxxxxxxxxxxxxx",
     "K:x.x...x.x.x...x. S:....X.......X..x h:xxxxxxxxxxxxxxxx P:..x...x...x...x.",
     "K:x.x...x......... S:....X........... 1:........xxxx.... 3:............xx.. 4:..............XX",
     "K:x.x...x.x....... S:....X.......XXXX h:xxxxxxxxxxxx...."},
    {"SLOW JAM",
     "K:x......x..x..... S:........X....... h:x..x..x.x..x..x. P:............o...",
     "K:x......x..x...x. S:........X....... h:x..x..x.x..x..x. O:..............x.",
     "K:x......x..x..... S:........X....... 2:............x... 3:.............x.. 4:..............x.",
     "K:x......x..x..... S:........X.....g. h:x..x..x.x......."},
    {"ARENA",
     "K:x.........x..... S:....X.......X... O:x.x.x.x.x.x.x.x. Y:x...............",
     "K:x.....x...x..... S:....X.......X... O:x.x.x.x.x.x.x.x.",
     "K:x............... S:....X........... 1:........X.X..... 2:............X.X. 4:..............XX",
     "K:x............... S:....X........... 1:........X....... 2:..........X..... 3:............X... 4:..............X."},
    {"MINIMAL WAVE",
     "K:x...x...x...x... P:..x...x...x...x. C:....x.......x...",
     "K:x...x...x...x... P:..x...x...x...x. C:....x.......x... h:x.x.x.x.x.x.x.x.",
     "K:x...x...x...x... P:..x...x...xxxxxx",
     "K:x...x...x...x... C:....x...x.x.xxxx"},
    {"SHUFFLE NIGHT",
     "K:x.....x...x..... S:....X.......X... h:x.xx.xx.xx.xx.xx",
     "K:x.....x...x...x. S:....X.......X... h:x.xx.xx.xx.xx.xx P:......x.......x.",
     "K:x.....x...x..... S:....X.......X... 1:........x..x.... 2:...........x..x. 4:..............x.",
     "K:x.....x...x..... S:....X.......XgXX h:x.xx.xx.xx......"},
    {"BREAKBEAT 88",
     "K:x.........x.x... S:....X..g.x..X... h:x.x.x.x.x.x.x.x.",
     "K:x.x.......x..... S:....X..g.x..X..g h:x.x.x.x.x.x.x.O.",
     "K:x.........x.x... S:....X..g.x..X... 2:............x.x. 3:..............xx",
     "K:x.........x.x... S:....X..g.x.XXXX"},
    {"BALLAD 6/8",
     "K:x.........x..... S:......X......... h:x.xx.xx.xx.x",
     "K:x.....x...x..... S:......X......... h:x.xx.xx.xx.x",
     "K:x.........x..... S:......X......... 1:......x..... 2:........x... 4:..........XX",
     "K:x.........x..... S:......X......... 1:......X..... 3:.........X.. 4:...........X"},
};
constexpr int NG = (int)(sizeof(G) / sizeof(G[0]));
const char *const VAR_NAME[] = {"", " 2", " 3"};
} // namespace

const char *patternName(int i)
{
    static char names[NUSER0][24];
    if (i < 0 || i >= NUSER0)
        return "USER";
    if (!names[i][0]) {
        int g = i % NG, v = i / NG;
        std::snprintf(names[i], sizeof(names[i]), "%s%s", G[g].name, VAR_NAME[v < 3 ? v : 2]);
    }
    return names[i];
}

void presetPattern(int i, PatternData &out)
{
    out = PatternData();
    if (i < 0 || i >= NUSER0)
        return;
    const Groove &g = G[i % NG];
    parse(g.a, out.part[MAIN_A]);
    parse(g.b, out.part[MAIN_B]);
    parse(g.fa, out.part[FILL_A]);
    parse(g.fb, out.part[FILL_B]);
    const int var = i / NG;
    if (var == 0)
        return;
    /* the variations: 2 - the hats as 16ths with accents and the open hat on the off-beats; 3 - a busier kick and
       the clap on the snare */
    for (int p = 0; p < NPART; p++) {
        PartSeq &s = out.part[p];
        const bool fillPart = p >= FILL_A;
        for (int k = 0; k < s.length; k++) {
            if (var == 1 && !fillPart) {
                bool hadHat = s.v[3][k] || s.v[5][k];
                s.v[3][k] = (uint8_t)(k % 4 == 2 ? 0 : (k % 2 == 0 ? 100 : 60));
                s.v[5][k] = (uint8_t)(k % 4 == 2 ? 92 : 0);
                (void)hadHat;
            }
            if (var == 2) {
                if (!fillPart && k % 8 == 6 && !s.v[0][k])
                    s.v[0][k] = 72;
                if (s.v[1][k] >= 100)
                    s.v[2][k] = 84;
            }
        }
    }
}

bool PartSeq::empty() const
{
    for (auto &r : v)
        for (uint8_t x : r)
            if (x)
                return false;
    return true;
}
bool PatternData::empty() const
{
    for (auto &p : part)
        if (!p.empty())
            return false;
    return true;
}
} // namespace dw
