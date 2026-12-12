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
