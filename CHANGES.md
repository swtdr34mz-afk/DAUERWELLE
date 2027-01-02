# Changes

## Unreleased
- **STEMS**: one click and every drum is a WAV of its own, plus the whole mix, all the same length from the first beat on. They land in Documents/swtdr34mz/DAUERWELLE/Stems [minor] <!-- no-announce -->

## 1.8
- Fixed: opening the manual behind the ? could take the DAW down <!-- no-announce -->

## 1.7
- In D4WN: patterns BEAT can't show (odd lengths) are safe now. BEAT could take one for an empty pattern and write over it <!-- no-announce -->

## 1.6
- UNDO and REDO beside the views, for steps, patterns and kit (Ctrl/Cmd + Z, with Shift to go forward). <!-- no-announce -->
- In D4WN, BEAT shows the parts A, B and both fills: the machine adds its swing and humanize. <!-- no-announce -->

## 1.5
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.4
- Step grid: a fast swipe along a row no longer skips steps. <!-- no-announce -->

## 1.3
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.2
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.1
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.0.8
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.0.7
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.0.6
- Kits no longer store where your samples came from: only the file name and the sound itself go into the .dwkit, so a shared kit shows no folders or user names.

## 1.0.5
- Kits carry their samples: saving a kit packs each pad's own sample into the .dwkit (lossless FLAC), so one file is the whole kit and can be shared. On another computer the samples unpack to Documents/DAUERWELLE/Samples.

## 1.0.4
- CLAP and CLAP STACK are real hand claps now: a few hands, the body around 1 kHz, a short room. Before, they were thin and fizzy like a hat.
- MIDI: note 70 (A#3) plays CRASH again; C3 to B3 are the twelve pads in order.

## 1.0.3
- SWTD Link: in D4WN the rack shows the pads and the playing pattern, and the own sequencer stays quiet while D4WN plays the steps

## 1.0.2
- MIDI key in SEQ: the own sequencer rests and the pads play only the notes the DAW sends. Saved with the project, the display shows MIDI.

## 1.0.1
- New SOUND view: every sound at a glance for the selected pad, its shape faders, choke group and your own sample. The view keys PANEL, SOUND and SEQ sit up top.
- The SIGNATURE kits now send snares, claps and toms into GATE '81 (gated room; Mall Memories: a short hall). Kick and hats stay dry, the tails stop short.
- GATE '81 now really gates: a loud, flat burst of room that stops dead after GATE TIME. Before, the drum's own ringing kept the gate open and it sounded like a plain short reverb.
- The last key under the display loads your own sample onto the selected pad.

## 1.0.0
- DAUERWELLE: a synthwave drum machine in the spirit of the Alesis SR-16. Twelve pads, 100 patterns with A, B and fills, the SYNTHWAVE engine (dry, mix-ready 80s drums with big toms) and the ANALOG engine, GATE '81, TAPE, your own samples on every pad, a SEQ step grid, a stereo out per pad.

