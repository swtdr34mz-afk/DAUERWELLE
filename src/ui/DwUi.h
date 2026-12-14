/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DAUERWELLE) */
/* DAUERWELLE's look: a charcoal powder-coated panel between walnut cheeks, sections framed by grey bands, wide white
 * print (Michroma), glossy black seven-lobed knobs over a printed 0-6 dial, square black keys with a red LED, an OLED
 * behind smoked glass, green-yellow-red meter LEDs. One lamp to the left of the synth: its reflection lies in the
 * powder coat's grain and on the knobs' gloss, never over them. Fonts embedded (Michroma, Fira Sans, Anonymous Pro:
 * SIL OFL, fonts/). */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace sui
{
namespace col
{
const juce::Colour panel{0xff2a2b2e}, plate{0xff1f2023}, band{0xff3c3e42}, print{0xffe7e4dc}, printDim{0xffa3a19b},
    red{0xffff2e9a}, glow{0xffff2e9a}, rubber{0xff5c5f65}, button{0xff6a6d73}, oled{0xffffd0ea}, oledBg{0xff07040a};
}
enum class Face { wide, label, mono, heavy, marker };

/* the fonts, the knobs' pictures: alive while an editor is open (a SharedResourcePointer), let go on the message thread */
struct Resources
{
    Resources() = default;
    ~Resources();
};
juce::Font font(Face f, float height);
float textWidth(const juce::Font &, const juce::String &);
/* print: wide letters, spaced */
void print(juce::Graphics &, const juce::String &, juce::Rectangle<float>, float size,
           juce::Justification j = juce::Justification::centred, juce::Colour c = col::print, float tracking = 0.12f);

/* a glossy black seven-lobed knob of diameter d (units) centred at c, turned by 'angle' radians (the whole cap turns),
   seed: this knob's own wear; its pictures come from a background pool (knobGeneration() counts the new ones) */
void paintKnob(juce::Graphics &, juce::Point<float> c, float d, float angle, juce::uint32 seed, bool line = true);
int knobGeneration();
/* the face's powder coat (HOLYMOLY's): the pebbling, the lamp mirrored in it (upper right), at density sc */
void powderCoat(juce::Graphics &, juce::Rectangle<float> r, float sc, juce::Colour base, bool fill = true);
/* its printed dial: the ring of arcs and the numbers 0..6 */
void dial(juce::Graphics &, juce::Point<float> c, float d, bool numbers = true);
/* a square black key with a red LED in its top half (lit 0..1), pressed or not */
void key(juce::Graphics &, juce::Rectangle<float> r, float lit, bool down, juce::uint32 seed, juce::Colour led = col::red);
void ledDot(juce::Graphics &, juce::Point<float> c, float r, float lit, juce::Colour on);
void oledGlass(juce::Graphics &, juce::Rectangle<float> r);
/* DAUERWELLE: a grey rubber pad lit from within (lit 0..1), a small grey button with its LED, the chrome lettering,
   the sunset pinstripe, glowing display text */
void pad(juce::Graphics &, juce::Rectangle<float> r, float lit, bool down, bool selected, juce::uint32 seed);
juce::Image padGlow(juce::Rectangle<float> r, juce::uint32 seed, float scale);   /* the leak round it, full strength */
void button(juce::Graphics &, juce::Rectangle<float> r, float lit, bool down, juce::uint32 seed);
void chromeText(juce::Graphics &, const juce::String &, juce::Rectangle<float> r, float slant);
/* a Juno-style slider in r (the slot, its scale, the cap at value 0..1) */
void fader(juce::Graphics &, juce::Rectangle<float> r, float value, juce::uint32 seed, bool horizontal = false);
void sunsetStripe(juce::Graphics &, juce::Rectangle<float> r);
/* the years: a knob's wear (inside the knob), masking tape with a marker note, a radio sticker, the case's rubbed edges */
void knobWear(juce::Graphics &, juce::Point<float> c, float d, juce::uint32 seed);
void tape(juce::Graphics &, juce::Rectangle<float> r, float angle, const juce::String &text, juce::uint32 seed);
void sticker(juce::Graphics &, juce::Point<float> c, float d, juce::uint32 seed);
void tornSticker(juce::Graphics &, const juce::Image &img, juce::Rectangle<float> r, float angle, juce::uint32 seed);
void caseWear(juce::Graphics &, juce::Rectangle<float> face, juce::uint32 seed);
void glowText(juce::Graphics &, const juce::String &, juce::Rectangle<float> r, float size, juce::Justification j, float bright = 1.0f);
} // namespace sui
