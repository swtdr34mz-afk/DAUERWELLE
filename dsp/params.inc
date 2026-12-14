/* DAUERWELLE's global parameters: P(enum, id, name, min, max, default, kind)
 * kind: C continuous, S switch (0/1), I integer choice. Values are in the units the engine uses.
 * The twelve pads' own parameters follow these (see dauerwelle.h: padParam). */
/* MASTER */
P(G_VOLUME,  "volume",   "Volume",        0.0f, 1.0f, 0.8f,  C)
P(G_PITCH,   "pitch",    "Kit Pitch",   -12.0f, 12.0f, 0.0f, C)   /* semitones, the whole kit */
P(G_TEMPO,   "tempo",    "Tempo",        20.0f, 255.0f, 112.0f, C) /* BPM, when the host does not run */
P(G_SWING,   "swing",    "Swing",         0.0f, 1.0f, 0.0f,  C)   /* 50 % (straight) .. 75 % */
P(G_QUANT,   "quant",    "Quantize",      0.0f, 1.0f, 1.0f,  I)   /* 1/8, 1/16 */
P(G_PATTERN, "pattern",  "Pattern",       0.0f, 99.0f, 0.0f, I)   /* 00-49 preset, 50-99 user */
P(G_DYN,     "dynamics", "Dynamics",      0.0f, 1.0f, 0.7f,  C)   /* dynamic articulation: soft hits darker */
P(G_HUMAN,   "humanize", "Humanize",      0.0f, 1.0f, 0.0f,  C)   /* the sequencer's hits a little late and uneven */
P(G_WIDTH,   "width",    "Width",         0.0f, 1.0f, 0.5f,  C)   /* stereo width: mono .. normal (0.5) .. wide */
/* GATE '81: the gated reverb */
P(R_MODE,    "r_mode",   "Gate / Hall",   0.0f, 1.0f, 0.0f,  S)   /* 0 GATED, 1 HALL */
P(R_SIZE,    "r_size",   "Size",          0.0f, 1.0f, 0.6f,  C)
P(R_GATE,    "r_gate",   "Gate Time",    80.0f, 900.0f, 340.0f, C) /* ms (HALL: the tail's length) */
P(R_PRE,     "r_pre",    "Pre-Delay",     0.0f, 80.0f, 8.0f, C)   /* ms */
P(R_TONE,    "r_tone",   "Tone",          0.0f, 1.0f, 0.55f, C)
P(R_MIX,     "r_mix",    "Gate Mix",      0.0f, 1.0f, 0.5f,  C)
P(R_REL,     "r_rel",    "Gate Release",  0.0f, 1.0f, 0.1f,  C)   /* how hard the gate shuts: slam .. soft */
/* TAPE: the bus */
P(T_TAPE,    "t_tape",   "Tape",          0.0f, 1.0f, 0.0f,  C)   /* wow, flutter, hiss */
P(T_TONE,    "t_tone",   "Tape Tone",     0.0f, 1.0f, 0.7f,  C)   /* dark VHS .. bright */
P(T_DRIVE,   "t_drive",  "Drive",         0.0f, 1.0f, 0.15f, C)
P(T_PUNCH,   "t_punch",  "Punch",         0.0f, 1.0f, 0.3f,  C)   /* the bus compressor */
P(T_HISS,    "t_hiss",   "Hiss",          0.0f, 1.0f, 0.0f,  C)   /* tape hiss */
P(T_LOFI,    "t_lofi",   "Lo-Fi",         0.0f, 1.0f, 0.0f,  C)   /* an 80s sampler: fewer bits, a lower rate */
P(G_OUTS,    "outs",     "Outs",          0.0f, 1.0f, 0.0f,  S)   /* MIX / SPLIT (each pad its own stereo out) */
P(G_SEQ,     "seq",      "Sequencer",     0.0f, 1.0f, 0.0f,  S)   /* INT / MIDI: MIDI - the pads only play the notes the host sends */
