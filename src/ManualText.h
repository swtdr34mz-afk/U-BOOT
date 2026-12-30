/* The offline manual of U-BOOT: made by mantext.py from the homepage manual (uboot) - do not edit. */
#pragma once
#include "SwtdHelp.h"

static const swtd::ManLine kManual[] = {
    { 'P', "A polyrhythmic subharmonic synthesizer: two VCOs, each with two subharmonic oscillators, two 4-step sequencers driven by four rhythm generators, a ladder filter, two envelopes and a 32-point patch bay with cables.", "" },
    { 'H', "A sound in 10 seconds", "" },
    { 'R', "STEP 1 Load it", "Put U-BOOT on an instrument track. It's under the maker swtdr34mz." },
    { 'R', "STEP 2 Press PLAY", "The clock starts, RHYTHM 1 moves SEQ 1, VCO 1 plays its four steps. In your DAW: SETTINGS > Clock: Host follows the DAW's transport." },
    { 'R', "STEP 3 Light more RHYTHM pads", "Each rhythm divides the clock by its knob (/1 fully clockwise, /16 left). Two or three on one sequencer: a polyrhythm." },
    { 'H', "The panel, section by section", "" },
    { 'R', "OSCILLATORS", "VCO 1 and VCO 2, four octaves up from middle C, each with a wave toggle (up square, down saw, middle a pulse moved by SUB 1) and two subharmonics that divide its pitch by 1 (fully clockwise) to 16. The mixer levels sit under the frequencies." },
    { 'R', "SEQUENCER 1 / 2", "Four step knobs each. The red light shows the step that plays. SEQ OCT sets their reach (+/-1, 2 or 5 octaves), QUANTIZE the scale." },
    { 'R', "SEQ ASSIGN", "Which voices a sequencer plays: OSC (the VCO's pitch), SUB 1, SUB 2 (their dividers)." },
    { 'R', "POLYRHYTHM", "TEMPO and four RHYTHM knobs. Under each rhythm two pads send it to SEQ 1 and / or SEQ 2. Rhythms on the same sequencer add up (OR) or cancel (XOR, SETTINGS)." },
    { 'R', "EDIT", "EDIT under the panel: all of it on one screen. RHYTHM: the four rhythms as lanes over 32 clock pulses and, below them, where SEQ 1 and SEQ 2 really step (OR / XOR applied) with the step each lands on; per rhythm its divider (drag), its chance (a pulse that fails is dropped) and S1 / S2. SEQ 1 / SEQ 2: drag a step's bar, read the note it plays, set its chance (a step that fails rests: the sequencer moves on, no envelope). SUBHARMONICS: every oscillator and sub as note and Hz, live with the step; drag a divider. Double click: default, right click: MIDI Learn. PANEL goes back." },
    { 'R', "WAV / MIDI", "Under PLAY and TRIGGER, and in EDIT. Hold one, drag it onto a track in your DAW: the pattern until it comes round, made up to whole bars, at most 16. WAV is the sound as you hear it. MIDI is the chord at each hit, the subharmonics at their nearest notes: made for other synths. Set SETTINGS > Clock to Host so the WAV fits your song's tempo." },
    { 'R', "Transport", "PLAY, RESET (held: the sequencers wait at step 1), NEXT (one step by hand), TRIGGER, and EG: on, each step fires the envelopes; off, only TRIGGER does, as a gate; held a moment (blinking), the envelopes stay open." },
    { 'R', "FILTER and envelopes", "CUTOFF, RESONANCE, EG AMT, then attack and decay for the filter and for the amplifier, VOLUME and SPACE." },
    { 'R', "PATCH BAY", "Drag from any output (dark labels) to any input: the cable changes the sound at once. Drag a patched input away to pull its cable; right click a jack for the cables on it." },
    { 'H', "Tips", "" },
    { 'R', "Deep bass", "SUB 1 on /2 and SUB 2 on /4, VCO level low: the subharmonics carry the bass." },
    { 'R', "Melody from dividers", "Assign SUB 1 instead of OSC: each step plays a new interval below the VCO." },
    { 'R', "Filter sequence", "Cable SEQ 2 OUT into CUTOFF IN: the second sequencer plays the filter." },
    { 'S', "SIGNATURE sounds", "" },
    { 'R', "SIG Deep Dive", "Two rhythms on one sequencer, low subharmonics, a slow filter." },
    { 'R', "SIG Sonar Ping", "Just-intonation steps, XOR rhythms, a ringing filter." },
    { 'R', "SIG Ballast", "A divider bassline; SEQ 2 plays the filter by a cable." },
    { 'P', "U-BOOT by swtdr34mz.", "" },
    { 0, nullptr, nullptr }
};
