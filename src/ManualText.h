/* DAUERWELLE's offline manual (short; the homepage manual says more) */
#pragma once
#include "SwtdHelp.h"

static const swtd::ManLine kManual[] = {
    { 'P', "A synthwave drum machine in the spirit of the Alesis SR-16: twelve pads, patterns with A, B and fills, and the big gated 80s drums mixed and ready.", "" },
    { 'H', "A beat in 10 seconds", "" },
    { 'R', "STEP 1", "Put DAUERWELLE on an instrument track and press play in your DAW." },
    { 'R', "STEP 2", "PATTERN - and + pick a groove, the display (click) picks a kit." },
    { 'R', "STEP 3", "Press B for the second part, THAT FILL for a fill." },
    { 'H', "Your own sounds", "" },
    { 'P', "Drop a WAV onto a pad, or right-click a pad. SOUND - and + step through the library. Save the kit from the KIT menu.", "" },
    { 'H', "Recording", "" },
    { 'P', "COPY makes a user copy of the pattern. Arm REC and play the pads, or switch to SEQ and click steps.", "" },
    { 0, nullptr, nullptr },   /* the end: without it the manual reads on behind the list */
};
