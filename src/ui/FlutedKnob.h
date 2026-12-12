/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* The Moog knob (from KONSEQUENT 73): knurled black skirt, spun-aluminium cap. */
#pragma once
#include <juce_graphics/juce_graphics.h>

namespace mknob {
constexpr float SCALE = 3.0f;            /* the images' pixels per panel unit */
/* the knob without its pointer, d its diameter; the image is d + 26 square, its knob centred 2 units above the middle */
juce::Image knob(float d, juce::uint32 variant);
void release();                          /* (freed with the last window) */
/* the Labyrinth's knobs, drawn where they stand: c the centre, d the skirt's diameter, angle the pointer's (radians,
 * 0 up, clockwise). Big: a glossy black fluted skirt (it turns: its flutes and its white dot) under a big spun-
 * aluminium cap (its wedges stay with the light). Small: a glossy black dome with a white line. */
/* the light where the knob stands on the panel: lamp, the direction it comes from (radians, 0 up, clockwise); dark,
 * how much of it the room's dimness takes away there (0: in the lamp's pool, ~0.6 in the far corner) - the same as
 * the panel gets, so knob and panel sit in one picture */
struct Light {
    float lamp = -0.79f, dark = 0.0f, dist = 1.0f;   /* dist: how far from the lamp (longer shadows), 0.6..1.6 */
};
void drawBig(juce::Graphics &g, juce::Point<float> c, float d, float angle, juce::uint32 seed, const Light &l);
void drawSmall(juce::Graphics &g, juce::Point<float> c, float d, float angle, juce::uint32 seed, const Light &l);
} // namespace mknob
