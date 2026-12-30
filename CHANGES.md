# Changes

## Unreleased

## 2.0
- New: drag your pattern into the DAW. Under PLAY and TRIGGER, and in EDIT, are two keys, WAV and MIDI: hold one and drop it on a track. You get the pattern until it comes round, in whole bars where it fits, 16 bars at most
- WAV is the pattern as you hear it. MIDI is the chord at each hit, with the subharmonics at their nearest notes, great for doubling U-BOOT with another synth
- To fit the WAV to your song, set the clock in SETTINGS to Host

## 1.9
- Fix: a note no longer rings on forever when a DAW sends its note-on twice
- With several keys held, letting one go keeps the newest of the others, as on a real keyboard

## 1.8
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 1.7
- SUB 1 LEVEL no longer grabs the mouse at SPACE's edge: the knobs' click areas are round. <!-- no-announce -->

## 1.6
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.5
- The toggle switches are rebuilt as real 3D models: up, down and middle now read at a glance. <!-- no-announce -->

## 1.4
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.3
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.2
- Windows: the plugin no longer needs the Visual C++ runtime installed – fixes U-BOOT not showing up in some DAWs (e.g. Ableton Live on Windows 10).

## 1.1.6
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.1.5
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.1.4
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 1.1.3
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 1.1.2
- Sound: more analogue - the two VCOs drift slowly on their own like real oscillators (they beat gently against each other, their subharmonics follow so every chord stays coherent), the saws are a hair curved like a charging capacitor, the mixer runs hot and a little lopsided (rasp and weight when pushed), the ladder's input rounds off with even harmonics; the Init Patch opens with a little room

## 1.1.1
- Fixed: moving a control in the EDIT view could stall the whole plugin for seconds (Linux/Bitwig) - the view now only redraws what changed, the panel under it rests, and a drag sends each value once

## 1.1.0
- New EDIT view (key under the panel): the four rhythms as lanes over 32 pulses with where both sequencers really step, the step bars with the note each plays, live subharmonic notes and Hz
- New: a chance per step (a step that fails rests) and per rhythm (a pulse that fails is dropped), in the EDIT view

## 1.0.3
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 1.0.2
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.0.1
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.0.0
- First version: a polyrhythmic subharmonic synth with two VCOs, four subharmonics, two 4-step sequencers, four rhythm generators, a ladder filter and a 32-point patch bay
- Patch cables: drag from any output to any input, drag a patched input to pull its cable, right click a jack for its cables
- Three signature sounds, tooltips and a built-in manual
- Traced chrome wave toggles (as on SOLARIUM-23A), SPACE under the SUB LEVEL knobs

