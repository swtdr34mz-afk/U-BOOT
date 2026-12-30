# HANDOFF – U-BOOT

## Stand (13.12.2026)
- 1.0.3 released (MIDI Learn). PR "EDIT view" (branch `edit-view`):
  - `src/ui/EditView.*`: EDIT view over the panel (key EDIT/PANEL under the panel, `proc.uiView` 1 = EDIT, saved with the project).
    RHYTHM lanes over 32 pulses (fires computed from the engine's `rhythmCount` and `ticks`), SEQ 1/2 lanes with the step each lands on,
    step bars with note names (`Engine::stepHz` / `Engine::subDivider`), step and rhythm chances, live SUBHARMONICS.
  - `src/ui/EditLook.h`: the look of HERZRASEN's EDIT (dot text, segment knobs, frames), shared with HOLZWEG.
  - Engine: `P_S1_PR1..P_S2_PR4` (step chance, failed step rests: moves on, no envelope), `P_R1_PR..P_R4_PR` (rhythm chance); tests in `tests/engine_tests.cpp`.
  - Snapshot: `UBOOT_VIEW=1` shows the EDIT view, `UBOOT_NOMENU=1` skips the right-click menus (no display), EDIT layout check.
- Homepage manual (content.py) still without the EDIT line (the offline manual in `src/ManualText.h` has it).

## Nächster Schritt
- swtdr34mz' Rückmeldung zur EDIT-Ansicht abwarten; echter Test in einer DAW (hier nur Linux).

## 30.12.2026: WAV / MIDI in die DAW ziehen
- `UbootProcessor::dragTake`, `Engine::passOf` (Länge, bis alles wieder am Anfang steht) und `Engine::logHits` (Akkord je Treffer); Tasten aus `common/SwtdDrag.h`: unter PLAY/TRIGGER und in EDIT. RESET/EG/NEXT und PLAY/TRIGGER sind dafür etwas nach oben gerückt.
- Prüfung: `tests/engine_tests.cpp` und `UBOOT_DRAG=1 UBOOT_NOMENU=1 UbootShot`.
