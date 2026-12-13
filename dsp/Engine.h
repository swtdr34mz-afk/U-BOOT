/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* U-BOOT's engine: a polyrhythmic subharmonic synthesizer.
 *
 *   VCO 1, VCO 2   saw, square (PWM in) or both, 16 Hz - 2 kHz, 1V/OCT in; each with two subharmonic oscillators that
 *                  sound the VCO's frequency divided by 1..16 (the same wave), a SUB CV in shifting both dividers
 *   MIXER          six levels into the filter, overdriving when pushed
 *   VCF            a four-pole transistor-ladder style low pass, resonance to self-oscillation, its own AD envelope
 *                  (bipolar amount), CUTOFF CV in, CC 74
 *   VCA            its own AD envelope (VCA CV in replaces it), VOLUME
 *   SEQ 1, SEQ 2   four steps each, +-1 / +-2 / +-5 octaves, quantized (12-ET, 8-ET, 12-JI, 8-JI or off); each moves
 *                  the pitch of its oscillator and / or the dividers of its subharmonics (SEQ ASSIGN)
 *   RHYTHM 1..4    each divides the clock by 1..16 and clocks SEQ 1 and / or SEQ 2; the pulses meet in OR (or XOR);
 *                  every step a sequencer takes fires both envelopes
 *   patch bay      15 outputs, 17 inputs; cables read the outputs of the sample before (any out to any in)
 *   clock          TEMPO, the CLOCK in, or the host's (a division)
 *
 * The audio runs at twice the rate. All calls from the audio thread. */
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace ub
{
class Engine
{
public:
    Engine();
    ~Engine();
    void prepare(double sampleRate);
    void setProgram(const Program &p);       /* the knobs and the cables */
    void setParam(int p, int v);
    void setCables(const Cable *c);
    void setFinish(bool on) { finishOn = on; }
    void noteOn(int note, float vel);
    void noteOff(int note);
    void cutoffCC(float v);                  /* CC 74, 0..1: the cutoff around its knob */
    void allOff();
    void panic();
    /* the panel's keys */
    enum Button { B_TRIGGER_DOWN, B_TRIGGER_UP, B_RESET_DOWN, B_RESET_UP, B_NEXT };
    void button(Button b);
    /* the host's transport */
    void host(bool playing, double ppq, double bpm);
    void render(float *L, float *R, int n);

    /* the panel's lights */
    int seqStep(int s) const;                /* the step a sequencer stands on (0..3) */
    bool stepRests(int s) const;             /* that step failed its chance (the envelopes stayed quiet) */
    long long ticks() const;                 /* clock pulses since the last reset */
    int rhythmCount(int r) const;            /* where a rhythm's divider stands (it fires at 0) */
    static float stepHz(const Program &p, int vco, int step);         /* the pitch an oscillator plays on a step (-1: none) */
    static int subDivider(const Program &p, int vco, int sub, int step);
    float led(int what) const;               /* 0 clock, 1 VCF EG, 2 VCA EG, 3 playing, 4..7 rhythm 1..4 fired */
    float jackLevel(int out) const { return out >= 0 && out < NOUT ? outShow[out] : 0.0f; }
    float meter() const { return meterLvl; }
    float seqVolts(int s) const;             /* the sequencer's CV out, volts */
    bool running() const;
    struct Impl;

private:
    Program prog;
    float sr = 44100.0f;
    bool finishOn = true;
    float outShow[NOUT] = {}, meterLvl = 0.0f;
    Impl *d = nullptr;
    friend struct Impl;
};
} // namespace ub
