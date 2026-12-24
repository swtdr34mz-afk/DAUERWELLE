# HANDOFF - DAUERWELLE (synthwave drum machine in the spirit of the Alesis SR-16)

## Stand (14.12.2026)
- Branch `first-version`, Entwurfs-PR #1 (draft = kein Auto-Merge). Workflows (build, automerge, auto-release mit
  0.0.0-Schutz, strip-standalone) liegen auf `main`. VERSION 0.0.0, CHANGES.md mit `[major]` -> erster Release 1.0.0.
- Basis kopiert von SAUNA (Prozessor/Editor-Infrastruktur, Art, Section Zoom, Help, Welcome, Remote, Packaging).
- dsp/: engine.cpp (32 Stimmen, Stereo-Samples, Choke, Dynamics, GATE '81 = 8-Line-FDN mit Gate/Hall, TAPE-Bus,
  Drive, Punch, Gehoerschutz), sequencer (100 Pattern: 00-49 Preset aus patterns.cpp, 50-99 User; A/B/FILL A/FILL B,
  1-64 Steps, Swing, Host-Sync, REC mit Quantize), sounds.cpp (ANALOG-Engine: 39 synthetisierte Sounds mit
  Studio-Kette; Namen mit "A "), presets.cpp (Kits: Init, 5 SIGNATURE, ANALOG Machine).
- SYNTHWAVE-Sounds: res/kit/*.wav (23 Stueck), gebaut mit tools/kitmaker/make_synthwave.py aus CC0-Quellen
  (Karoryfer Big Rusty Drums, git clone github.com/sfzinstruments/karoryfer.big-rusty-drums mit --filter=blob:limit=200k
  und nur die benoetigten Dateien auschecken; NIE `git ls-tree -l` - laedt alle Blobs). Plugin bettet sie via BinaryData ein.
- swtdr34mz' Feedback: Runde 1 (rein synthetisch) "abgrundtief schlecht" -> bleibt als ANALOG-Engine. Runde 1b (akustisch,
  gated room) "nicht Synthwave". Referenzen: The Midnight/FM-84, Gunship/Timecop1983, Perturbator/Carpenter Brut;
  fehlt: Drum-Machine-Charakter, riesiger Hall, Simmons-Toms, Glanz/Druck. Runde 2 (Linn-artig 8 Bit/28 kHz, Dattorro-
  Plate, Simmons-Synth-Toms, Darksynth-Kicks) geschickt - Feedback steht aus.
- Panel (1500x960 Einheiten) steht: MASTER, Display (Retro-Sonne), Funktionstasten, GATE '81, TAPE, TRANSPORT mit
  Selected-Pad-Knoepfen, 12 Pads (Magenta-Glow, Drag&Drop WAV, Rechtsklick-Menue), STUDIO (Grid + Mixer).
  Vorschau geschickt. Snapshot: cmake -DDW_JUCE_DIR=... -DDAUERWELLE_SNAPSHOT=ON, xvfb-run -s "-screen 0 1920x1080x24",
  Env LIT=1 (Pads leuchten), RCLICK=1 (Rechtsklick-Test, braucht echten Desktop).

## Stand 14.12. vormittags (Runden 3-4)
- Klang: swtdr34mz gefaellt der Sound jetzt (nach Runde 4: Kick/Snare aus echten CC0-Drums, Snares holzig mit Nonlin-Gated-
  Reverb, TOM 81 nur Nahmikro + gestimmter Koerper + Nonlin-Gate; Frankensnare CC0 als zweite Quelle).
- GUI: Plastikpads mit ungleichem Licht aus dem Spalt (padGlow, je Pad gecacht), alles leicht versetzt/verdreht,
  Krepp-Band + Radio-Aufkleber + Gebrauchsspuren; alle Drehregler durch Juno-106-Fader ersetzt (sui::fader, im STUDIO
  waagerecht).

- Danach (09:40-10:15): Fader mit 80s-Look (breite Schlitze, dicke Kappen, Skala 0/5/10), 23 Fader inkl. neuer
  Parameter HUMAN, WIDTH, Gate RELEASE, HISS, LO-FI, Pad TONE; Taster dunkel/eckig; Pads dunkel; alle Aufkleber/Tapes
  auf swtdr34mz' Wunsch wieder entfernt. res/kit/*.wav waren durch .gitignore ausgeschlossen -> Ausnahme ergaenzt.
- CI gruen (Tests, Linux, Windows inkl. pluginval); Windows-Testversion an swtdr34mz geschickt. Feedback steht aus.

## Stand 14.12. nachmittags: RELEASED 1.0.0
- Snares trocken (keine eingebackenen Hallfahnen, Tail < -60 dB nach 300 ms), Hall kommt spaeter als eigener Schritt.
- Kits neu: INIT, SIGNATURE Neon Highway, Night Air 1981, Mall Memories, Stadium Ballad (Chrome Teeth, ANALOG Machine geloescht); jedes Pad spielt, was es heisst (Test).
- MASTER geteilt in MASTER (VOLUME PITCH WIDTH) und GROOVE (SWING-Fader 50-75 %, HUMAN, DYN).
- FL-Studio-Fix: Pattern-Loop des Hosts (Ruecksprung) -> sequence() erkennt Spruenge, Test "looping host".
- Mehr Staub (Koerner an Sektionskanten, Haerchen), Aufkleber alle entfernt.
- Ansichtsknopf heisst SEQ (Standard PANEL | SOUND | SEQ; eine SOUND-Ansicht gibt es noch nicht).
- Release v1.0.0 mit Win/Mac(.pkg)/Linux; Homepage-Karte + Manual (manuals/dauerwelle, PR #146 der Homepage).

## Stand 14.12. abends: v1.0.3
- SOUND-Ansicht (PAD-Tasten, Soundliste nach Art, SHAPE-Fader, CHOKE/LOAD/CLEAR/HIT), Ansichtstasten PANEL | SOUND | SEQ oben im Kopf, Taste 12 unter dem Display = SAMPLE.
- GATE '81 gated richtig: Gate oeffnet nur bei neuem Schlag (Onset gegen langsamen Peak-Folger), Raum stirbt mit dem Gate (Feedback runter), Burst lauter; Test "GATE '81".
- Kits: Snares/Claps/Toms mit GATE-Sends, Mall Memories mit kurzem Hall.
- SEQ-Seite: Taste MIDI (Param G_SEQ, INT/MIDI): eigener Sequencer ruht, nur Host-Noten; Test "SEQ MIDI". Wunsch eines Discord-Users.
- MIDI: 36-56 GM, 60-71 Pads 1-12 in Reihe (Discord-Frage dazu beantwortet).
- Manual (Homepage) mit SOUND-Seite und MIDI-Taste ist live.

## Offen
- Tooltips (src/TipsText.h) sind von Hand, nicht per tips.py aus dem Manual erzeugt.
- MIDI-Noten: GM (36 Kick, 38 Snare ...), 60-71 Pads 1-12.

## Naechster Schritt
- swtdr34mz' Feedback zu 1.0.0 abwarten; Aenderungen als PR mit Notiz unter "## Unreleased".
