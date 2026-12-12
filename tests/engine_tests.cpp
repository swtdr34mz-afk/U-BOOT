/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* U-BOOT's engine alone (no JUCE): the oscillators and their subharmonics play in tune, the sequencers step as their
 * rhythms say (OR and XOR), the quantizers keep their notes, SEQ ASSIGN moves pitch or dividers, the envelopes are as
 * long as they say, no program sounds by itself, every one-cable patch (and a screaming one) stays finite and under
 * -3 dBFS (the ear's guard), every input does something, the host's clock drives the rhythms, CC 74 never holds the
 * cutoff, and nothing costs anything when nothing plays.
 * Run: build-tests/engine_tests (exit 1 on a failure). */
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace ub;
static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL: " __VA_ARGS__);                                                                         \
            std::printf("\n");                                                                                         \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static const float SR = 48000.0f;
struct Run {
    std::vector<float> L;
    float peak = 0.0f;
    bool finite = true;
};
static Run play(Engine &e, int samples)
{
    Run r;
    r.L.resize((size_t)samples);
    std::vector<float> R((size_t)samples);
    for (int at = 0; at < samples; at += 256) {
        int n = std::min(256, samples - at);
        e.render(r.L.data() + at, R.data() + at, n);
    }
    for (size_t i = 0; i < r.L.size(); i++) {
        if (!std::isfinite(r.L[i]) || !std::isfinite(R[i])) r.finite = false;
        r.peak = std::max(r.peak, std::max(std::fabs(r.L[i]), std::fabs(R[i])));
    }
    return r;
}
static float rms(const std::vector<float> &x, size_t a, size_t b)
{
    double s = 0.0;
    for (size_t i = a; i < b && i < x.size(); i++) s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, b - a));
}
/* the pitch by autocorrelation (robust for saws, squares and their mixtures) */
static float pitchHz(const std::vector<float> &x, size_t a, size_t b, float lo = 20.0f, float hi = 2500.0f)
{
    const int minL = (int)(SR / hi), maxL = (int)(SR / lo);
    std::vector<double> c((size_t)maxL + 2, 0.0);
    for (int L = minL; L <= maxL; L++) {
        double s = 0.0, e0 = 0.0, e1 = 0.0;
        for (size_t i = a; i + (size_t)L < b; i++) {
            s += (double)x[i] * x[i + (size_t)L];
            e0 += (double)x[i] * x[i];
            e1 += (double)x[i + (size_t)L] * x[i + (size_t)L];
        }
        c[(size_t)L] = s / std::sqrt(e0 * e1 + 1e-20);
    }
    /* the first lag close to the best: the period (not a multiple of it) */
    double best = 0.0;
    for (int L = minL; L <= maxL; L++) best = std::max(best, c[(size_t)L]);
    for (int L = minL + 1; L < maxL; L++)
        if (c[(size_t)L] > 0.9 * best && c[(size_t)L] >= c[(size_t)L - 1] && c[(size_t)L] >= c[(size_t)L + 1]) {
            double y0 = c[(size_t)L - 1], y1 = c[(size_t)L], y2 = c[(size_t)L + 1];
            double den = y0 - 2.0 * y1 + y2, off = std::fabs(den) > 1e-12 ? 0.5 * (y0 - y2) / den : 0.0;
            return (float)(SR / ((double)L + off));
        }
    return 0.0f;
}
static int hzKnob(float f) { return (int)std::lround(std::log2(f / 16.0f) / 7.0f * 1000.0f); }

/* a voice that sounds steadily: one source, the filter open, the VCA held by TRIGGER with EG hold */
static void steady(Engine &e, Program &p)
{
    programInit(p);
    for (int q : {P_VCO1_LVL, P_SUB11_LVL, P_SUB12_LVL, P_VCO2_LVL, P_SUB21_LVL, P_SUB22_LVL}) p.p[q] = 0;
    p.p[P_CUTOFF] = 1000;
    p.p[P_RES] = 0;
    p.p[P_VCF_EG] = 0;
    p.p[P_EG_HOLD] = 1;
    p.p[P_KBD] = 0;
    e.setProgram(p);
    e.setFinish(false);
}

int main()
{
    /* ---- tuning: VCO 1 at 110 Hz, its subharmonic at 1/3 */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        steady(e, p);
        e.setParam(P_VCO1_FREQ, hzKnob(110.0f));
        e.setParam(P_VCO1_LVL, 800);
        e.button(Engine::B_TRIGGER_DOWN);
        auto r = play(e, 24000);
        float f = pitchHz(r.L, 8000, 24000);
        CHECK(std::fabs(f / 110.0f - 1.0f) < 0.02f, "VCO 1 at 110 Hz plays %.2f Hz", f);
        e.setParam(P_VCO1_LVL, 0);
        e.setParam(P_SUB11_LVL, 800);
        e.setParam(P_SUB11_DIV, 3);
        r = play(e, 36000);
        f = pitchHz(r.L, 12000, 36000);
        CHECK(std::fabs(f / (110.0f / 3.0f) - 1.0f) < 0.03f, "SUB 1 at 1/3 plays %.2f Hz (want %.2f)", f, 110.0f / 3.0f);
        for (int w = 0; w < NWAVE; w++) {
            e.setParam(P_VCO1_WAVE, w);
            r = play(e, 12000);
            CHECK(r.finite && r.peak > 0.05f, "wave %d sounds (%.3f)", w, r.peak);
        }
    }
    /* ---- the sequencer: RHYTHM 1 (/1) clocks SEQ 1, it walks 0 1 2 3 0; RHYTHM 2 (/3) moves SEQ 2 every third */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        programInit(p);
        p.p[P_TEMPO] = 1000;                           /* 600 pulses a minute: a pulse every 0.1 s */
        p.p[P_R1] = 1; p.p[P_R1_S1] = 1; p.p[P_R1_S2] = 0;
        p.p[P_R2] = 3; p.p[P_R2_S2] = 1; p.p[P_R2_S1] = 0;
        e.setProgram(p);
        e.setParam(P_PLAY, 1);
        std::vector<int> s1, s2;
        play(e, 2400);                                 /* (half way to the second pulse: the reads fall between) */
        for (int k = 0; k < 7; k++) {
            if (k > 0) play(e, 4800);                  /* 0.1 s: one pulse */
            s1.push_back(e.seqStep(0));
            s2.push_back(e.seqStep(1));
        }
        CHECK(s1[0] == 0 && s1[1] == 1 && s1[2] == 2 && s1[3] == 3 && s1[4] == 0, "SEQ 1 walks: %d %d %d %d %d", s1[0], s1[1], s1[2], s1[3], s1[4]);
        CHECK(s2[0] == 0 && s2[2] == 0 && s2[3] == 1 && s2[6] == 2, "SEQ 2 every third pulse: %d %d %d %d %d %d %d", s2[0], s2[1], s2[2], s2[3], s2[4], s2[5], s2[6]);
        e.button(Engine::B_RESET);
        play(e, 100);
        CHECK(e.seqStep(0) == 0 && e.seqStep(1) == 0, "RESET: back to step 1");
        /* XOR: RHYTHM 1 (/1) and RHYTHM 2 (/2) both on SEQ 1 - where they meet, no step */
        e.setParam(P_PLAY, 0);
        e.setParam(P_R2, 2);
        e.setParam(P_R2_S1, 1);
        e.setParam(P_R2_S2, 0);
        e.setParam(P_LOGIC, LG_XOR);
        e.button(Engine::B_RESET);
        e.setParam(P_PLAY, 1);
        play(e, 2400);
        int moves = 0, last = e.seqStep(0);
        for (int k = 0; k < 8; k++) {
            play(e, 4800);
            if (e.seqStep(0) != last) moves++;
            last = e.seqStep(0);
        }
        CHECK(moves >= 3 && moves <= 4, "XOR: SEQ 1 moves on every other pulse (%d of 8)", moves);
    }
    /* ---- the quantizers and SEQ OCT */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        programInit(p);
        p.p[P_S1_1] = 150;                         /* 0.3 of +-1 oct: 3.6 semitones */
        for (int q = 0; q < NQUANT; q++) {
            p.p[P_QUANT] = q;
            e.setProgram(p);
            play(e, 64);
            float v = e.seqVolts(0);
            float want = q == Q_OFF ? 0.3f : q == Q_12ET ? 4.0f / 12.0f : q == Q_8ET ? 2.0f / 8.0f : q == Q_12JI ? std::log2(5.0f / 4.0f) : std::log2(5.0f / 4.0f);
            CHECK(std::fabs(v - want) < 0.002f, "quantizer %s: %.4f V (want %.4f)", QUANT_NAME[q], v, want);
        }
        p.p[P_QUANT] = Q_OFF;
        p.p[P_SEQ_OCT] = OCT_5;
        p.p[P_S1_1] = 500;
        e.setProgram(p);
        play(e, 64);
        CHECK(std::fabs(e.seqVolts(0) - 5.0f) < 0.01f, "SEQ OCT +-5: full step is 5 V (%.3f)", e.seqVolts(0));
    }
    /* ---- SEQ ASSIGN: a step moves VCO 1's pitch, or (assigned to SUB 1) its divider */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        steady(e, p);
        p.p[P_VCO1_FREQ] = (int16_t)hzKnob(220.0f);
        p.p[P_S1_1] = 250;                          /* half of +-1 oct: 6 semitones */
        p.p[P_QUANT] = Q_12ET;
        p.p[P_A1_OSC] = 1;
        p.p[P_VCO1_LVL] = 800;
        e.setProgram(p);
        e.button(Engine::B_TRIGGER_DOWN);
        auto r = play(e, 24000);
        float f = pitchHz(r.L, 8000, 24000);
        CHECK(std::fabs(f / (220.0f * std::exp2(0.5f)) - 1.0f) < 0.02f, "SEQ 1 on OSC 1: a tritone up (%.1f Hz)", f);
        p.p[P_A1_OSC] = 0;
        p.p[P_A1_SUB1] = 1;
        p.p[P_VCO1_LVL] = 0;
        p.p[P_SUB11_LVL] = 800;
        p.p[P_SUB11_DIV] = 2;                       /* 2 + round(0.5 * 3) = 4 */
        e.setProgram(p);
        e.button(Engine::B_TRIGGER_DOWN);
        r = play(e, 36000);
        f = pitchHz(r.L, 12000, 36000);
        CHECK(std::fabs(f / 55.0f - 1.0f) < 0.03f, "SEQ 1 on SUB 1: divider 2 -> 4 (%.1f Hz, want 55)", f);
    }
    /* ---- the envelopes: the longest VCA decay still sounds a second after the trigger */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        steady(e, p);
        p.p[P_EG_HOLD] = 0;
        p.p[P_VCO1_LVL] = 800;
        p.p[P_VCA_DEC] = 1000;
        p.p[P_VCF_DEC] = 1000;
        e.setProgram(p);
        e.button(Engine::B_TRIGGER_DOWN);
        e.button(Engine::B_TRIGGER_UP);
        auto r = play(e, (int)SR * 2);
        float a = rms(r.L, 2400, 7200), b = rms(r.L, (size_t)SR, (size_t)SR + 4800);
        CHECK(b > a * 0.3f, "VCA decay at max: after 1 s still %.4f (start %.4f)", b, a);
        p.p[P_VCA_DEC] = 0;
        e.setProgram(p);
        e.button(Engine::B_TRIGGER_DOWN);
        e.button(Engine::B_TRIGGER_UP);
        r = play(e, (int)SR / 2);
        CHECK(rms(r.L, 12000, 24000) < 1e-4f, "VCA decay at min: silent after 0.25 s");
        /* the attack: as long as it says (half a second at 0.73) */
        p.p[P_VCA_DEC] = 800;
        p.p[P_VCA_ATK] = 730;
        e.setProgram(p);
        e.panic();
        e.button(Engine::B_TRIGGER_DOWN);
        r = play(e, (int)SR);
        float early = rms(r.L, 0, 2400), mid = rms(r.L, 21600, 26400);
        CHECK(mid > early * 3.0f, "VCA attack 0.5 s rises slowly (%.4f -> %.4f)", early, mid);
    }
    /* ---- no program sounds by itself, every program plays */
    for (int i = 0; i < NFACTORY; i++) {
        Engine e;
        e.prepare(SR);
        e.setProgram(FACTORY[i]);
        auto r = play(e, (int)SR * 2);
        CHECK(r.peak < 1e-5f, "%s sounds by itself (%.5f)", FACTORY[i].name, r.peak);
        e.setParam(P_PLAY, 1);
        r = play(e, (int)SR * 4);
        CHECK(r.finite && r.peak > 0.02f && r.peak <= 0.7080f, "%s playing: peak %.3f", FACTORY[i].name, r.peak);
    }
    /* ---- every one-cable patch, at once on a playing program, and a screaming patch: finite, <= -3 dBFS */
    {
        int worst = -1;
        float wp = 0.0f;
        for (int o = 0; o < NOUT; o++)
            for (int in = 0; in < NIN; in++) {
                Engine e;
                e.prepare(SR);
                Program p = FACTORY[1];
                p.p[P_PLAY] = 1;
                p.p[P_RES] = 1000;
                p.cab[0] = Cable{(int8_t)o, (int8_t)in};
                e.setProgram(p);
                auto r = play(e, (int)SR);
                if (!r.finite || r.peak > 0.7080f) { worst = o * 100 + in; wp = r.peak; }
            }
        CHECK(worst < 0, "one-cable patch %d > %d: peak %.3f", worst / 100, worst % 100, wp);
        Engine e;
        e.prepare(SR);
        Program p = FACTORY[1];
        p.p[P_PLAY] = 1;
        p.p[P_RES] = 1000;
        p.p[P_VOLUME] = 1000;
        for (int q : {P_VCO1_LVL, P_SUB11_LVL, P_SUB12_LVL, P_VCO2_LVL, P_SUB21_LVL, P_SUB22_LVL}) p.p[q] = 1000;
        p.p[P_TEMPO] = 1000;
        p.p[P_SEQ_OCT] = OCT_5;
        p.cab[0] = Cable{O_VCA, I_VCO1};
        p.cab[1] = Cable{O_VCO2, I_CUTOFF};
        p.cab[2] = Cable{O_VCO1, I_VCO2};
        p.cab[3] = Cable{O_SUB11, I_VCA};
        p.cab[4] = Cable{O_VCA, I_VCO2_PWM};
        e.setProgram(p);
        auto r = play(e, (int)SR * 3);
        CHECK(r.finite && r.peak <= 0.7080f, "screaming patch: peak %.3f", r.peak);
    }
    /* ---- every input does something: a cable into it changes the sound of a playing program */
    {
        const int SRC[NIN] = {O_VCF_EG, O_VCF_EG, O_VCF_EG, O_VCF_EG, O_VCF_EG, O_VCF_EG, O_VCF_EG, O_VCF_EG,
                              O_SEQ1_CLK, O_SEQ1_CLK, O_SUB12, O_SUB12, O_SUB12, O_SUB12, O_SUB12, O_SUB12, -1};
        Engine e0;
        e0.prepare(SR);
        Program base = FACTORY[1];
        base.p[P_PLAY] = 1;
        e0.setProgram(base);
        e0.setFinish(false);
        auto r0 = play(e0, (int)SR * 3);
        for (int in = 0; in < NIN; in++) {
            if (SRC[in] < 0) continue;
            Engine e;
            e.prepare(SR);
            Program p = base;
            p.cab[0] = Cable{(int8_t)SRC[in], (int8_t)in};
            if (in == I_VCO1_PWM) p.p[P_VCO1_WAVE] = W_SQUARE;
            e.setProgram(p);
            e.setFinish(false);
            auto r = play(e, (int)SR * 3);
            double diff = 0.0;
            for (size_t i = 0; i < r.L.size(); i++) diff += std::fabs(r.L[i] - r0.L[i]);
            CHECK(diff / (double)r.L.size() > 1e-4, "input %s does nothing (%.6f)", IN_NAME[in], diff / (double)r.L.size());
        }
    }
    /* ---- the host's clock: playing, the rhythms follow it; stopped, nothing moves */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        programInit(p);
        p.p[P_CLOCK] = CK_HOST_16;
        e.setProgram(p);
        double ppq = 0.0;
        int moves = 0, last = e.seqStep(0);
        for (int b = 0; b < 40; b++) {
            e.host(true, ppq, 120.0);
            play(e, 480);                         /* 10 ms; a sixteenth at 120 is 125 ms */
            ppq += 120.0 / 60.0 * 480.0 / SR;
            if (e.seqStep(0) != last) moves++;
            last = e.seqStep(0);
        }
        CHECK(moves >= 2 && moves <= 4, "host 1/16: SEQ 1 moved %d times in 0.4 s", moves);
        e.host(false, ppq, 120.0);
        last = e.seqStep(0);
        play(e, 24000);
        CHECK(e.seqStep(0) == last, "host stopped: no step");
    }
    /* ---- CC 74 moves the cutoff around its knob, never holds it */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        steady(e, p);
        p.p[P_VCO1_LVL] = 800;
        p.p[P_CUTOFF] = 300;
        e.setProgram(p);
        e.button(Engine::B_TRIGGER_DOWN);
        e.cutoffCC(0.5f);
        float a = rms(play(e, 12000).L, 6000, 12000);
        e.cutoffCC(1.0f);
        float b = rms(play(e, 12000).L, 6000, 12000);
        e.setParam(P_CUTOFF, 700);
        float c = rms(play(e, 12000).L, 6000, 12000);
        CHECK(b > a * 1.05f && c > b * 1.02f, "CC 74 opens (%.4f -> %.4f), the knob still moves it (%.4f)", a, b, c);
    }
    /* ---- idle: silent and nearly free */
    {
        Engine e;
        e.prepare(SR);
        Program p;
        programInit(p);
        e.setProgram(p);
        play(e, (int)SR * 2);
        auto t0 = std::chrono::steady_clock::now();
        auto r = play(e, (int)SR * 10);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        CHECK(r.peak == 0.0f && ms < 20.0, "idle: peak %.6f, 10 s took %.1f ms", r.peak, ms);
        /* the cost playing: well under a core */
        p = FACTORY[1];
        p.p[P_PLAY] = 1;
        e.setProgram(p);
        t0 = std::chrono::steady_clock::now();
        play(e, (int)SR * 10);
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("10 s playing: %.0f ms (%.1f %% of a core)\n", ms, ms / 100.0);
        CHECK(ms < 2000.0, "too slow: %.0f ms for 10 s", ms);
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
