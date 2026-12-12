/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* a real miniature toggle (from ULIS-DMNA): toggleMount its nut, washer and bushing at c; toggleBat the lever leaning
 * by tilt (a unit-ish vector, up is -y), length its length; variant: its own wear */
#pragma once
#include <juce_graphics/juce_graphics.h>

namespace tgl
{
void toggleMount(juce::Graphics &g, juce::Point<float> c, float nut, juce::uint32 variant);
void toggleBat(juce::Graphics &g, juce::Point<float> c, juce::Point<float> tilt, float length, juce::uint32 variant);
} // namespace tgl

namespace tg
{
/* the toggle as on SOLARIUM-23A (and HEXENKESSEL): traced pixel by pixel - washer, hex nut, threaded bushing, a polished
 * chrome bat; a 40 x 54 unit picture at sc pixels a unit, the switch 5 units above its middle. position 0 .. positions-1
 * (0 up), variant 0..2 the nut's turn, panelUnder the coat its shadow falls on */
juce::Image renderToggle(float sc, int position, int positions, int variant, juce::Colour panelUnder);
} // namespace tg
