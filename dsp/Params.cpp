/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "Params.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ub
{
static const char *const ONOFF[] = {"Off", "On"};
static const char *const ROOMS[] = {"Room", "Hall", "Space"};
static const char *const TONES[] = {"Dark", "Warm", "Bright"};
static const char *const LOGIC[] = {"OR", "XOR"};
static const char *const EGM[] = {"Off", "On", "Held"};
const char *const WAVE_NAME[NWAVE] = {"Saw", "Saw + Square", "Square"};
const char *const OCT_NAME[NOCT] = {"+-1 Oct", "+-2 Oct", "+-5 Oct"};
const char *const QUANT_NAME[NQUANT] = {"Off", "12-ET", "8-ET", "12-JI", "8-JI"};
const char *const CLOCK_NAME[NCLOCK] = {"Internal", "Host 1/4", "Host 1/8", "Host 1/16", "Host 1/32", "Host 1/8T", "Host 1/16T"};
const char *const OUT_NAME[NOUT] = {"VCA", "VCO 1", "VCO 1 SUB 1", "VCO 1 SUB 2", "VCA EG", "VCO 2", "VCO 2 SUB 1", "VCO 2 SUB 2",
                                    "VCF EG", "SEQ 1", "SEQ 1 CLK", "SEQ 2", "SEQ 2 CLK", "CLOCK", "TRIGGER"};
const char *const IN_NAME[NIN] = {"VCO 1", "VCO 1 SUB", "VCO 1 PWM", "VCA", "VCO 2", "VCO 2 SUB", "VCO 2 PWM", "CUTOFF",
                                  "PLAY", "RESET", "TRIGGER", "RHYTHM 1", "RHYTHM 2", "RHYTHM 3", "RHYTHM 4", "CLOCK", "MIDI IN"};

#define KN(id, nm, def) {id, nm, 0, 1000, def, K_KNOB, nullptr}
#define BI(id, nm, def) {id, nm, -500, 500, def, K_BIPOLAR, nullptr}
#define NU(id, nm, def) {id, nm, 1, 16, def, K_NUM, nullptr}
#define CH(id, nm, n, def, list) {id, nm, 0, (n) - 1, def, K_CHOICE, list}
#define PC(id, nm, def) {id, nm, 0, 100, def, K_PCT, nullptr}
#define OO(id, nm, def) {id, nm, 0, 1, def, K_ONOFF, ONOFF}

const ParamDef PARAMS[NPARAM] = {
    KN("vco1_freq", "VCO 1 Freq", 0), CH("vco1_wave", "VCO 1 Wave", NWAVE, W_SAW, WAVE_NAME),
    NU("sub11_div", "VCO 1 Sub 1 Freq", dpos(2)), NU("sub12_div", "VCO 1 Sub 2 Freq", dpos(3)),
    KN("vco1_lvl", "VCO 1 Level", 700), KN("sub11_lvl", "VCO 1 Sub 1 Level", 450), KN("sub12_lvl", "VCO 1 Sub 2 Level", 0),
    KN("vco2_freq", "VCO 2 Freq", 146), CH("vco2_wave", "VCO 2 Wave", NWAVE, W_SQUARE, WAVE_NAME),
    NU("sub21_div", "VCO 2 Sub 1 Freq", dpos(2)), NU("sub22_div", "VCO 2 Sub 2 Freq", dpos(4)),
    KN("vco2_lvl", "VCO 2 Level", 0), KN("sub21_lvl", "VCO 2 Sub 1 Level", 0), KN("sub22_lvl", "VCO 2 Sub 2 Level", 0),
    OO("a1_osc", "SEQ 1 Assign Osc 1", 1), OO("a1_sub1", "SEQ 1 Assign Sub 1", 0), OO("a1_sub2", "SEQ 1 Assign Sub 2", 0),
    OO("a2_osc", "SEQ 2 Assign Osc 2", 1), OO("a2_sub1", "SEQ 2 Assign Sub 1", 0), OO("a2_sub2", "SEQ 2 Assign Sub 2", 0),
    CH("seq_oct", "Seq Oct", NOCT, OCT_1, OCT_NAME), CH("quant", "Quantize", NQUANT, Q_12ET, QUANT_NAME),
    BI("s1_1", "SEQ 1 Step 1", 0), BI("s1_2", "SEQ 1 Step 2", 0), BI("s1_3", "SEQ 1 Step 3", 0), BI("s1_4", "SEQ 1 Step 4", 0),
    BI("s2_1", "SEQ 2 Step 1", 0), BI("s2_2", "SEQ 2 Step 2", 0), BI("s2_3", "SEQ 2 Step 3", 0), BI("s2_4", "SEQ 2 Step 4", 0),
    NU("r1", "Rhythm 1", dpos(1)), NU("r2", "Rhythm 2", dpos(2)), NU("r3", "Rhythm 3", dpos(3)), NU("r4", "Rhythm 4", dpos(4)),
    OO("r1_s1", "Rhythm 1 > SEQ 1", 1), OO("r1_s2", "Rhythm 1 > SEQ 2", 0), OO("r2_s1", "Rhythm 2 > SEQ 1", 0), OO("r2_s2", "Rhythm 2 > SEQ 2", 0),
    OO("r3_s1", "Rhythm 3 > SEQ 1", 0), OO("r3_s2", "Rhythm 3 > SEQ 2", 0), OO("r4_s1", "Rhythm 4 > SEQ 1", 0), OO("r4_s2", "Rhythm 4 > SEQ 2", 0),
    KN("tempo", "Tempo", 560), OO("play", "Play", 0), CH("eg", "EG", NEGMODE, EG_ON, EGM),
    KN("cutoff", "Cutoff", 560), KN("res", "Resonance", 200), BI("vcf_eg", "VCF EG Amt", 180),
    KN("vcf_atk", "VCF Attack", 0), KN("vcf_dec", "VCF Decay", 420), KN("vca_atk", "VCA Attack", 0), KN("vca_dec", "VCA Decay", 480),
    KN("volume", "Volume", 700),
    CH("clock", "Clock", NCLOCK, CK_INT, CLOCK_NAME), CH("logic", "Rhythm Logic", NLOGIC, LG_OR, LOGIC), OO("kbd", "Keyboard Pitch", 1),
    KN("space", "Space", 0), CH("space_room", "Space Room", 3, 1, ROOMS), CH("space_tone", "Space Tone", 3, 1, TONES),
    PC("s1_pr1", "SEQ 1 Step 1 Chance", 100), PC("s1_pr2", "SEQ 1 Step 2 Chance", 100), PC("s1_pr3", "SEQ 1 Step 3 Chance", 100), PC("s1_pr4", "SEQ 1 Step 4 Chance", 100),
    PC("s2_pr1", "SEQ 2 Step 1 Chance", 100), PC("s2_pr2", "SEQ 2 Step 2 Chance", 100), PC("s2_pr3", "SEQ 2 Step 3 Chance", 100), PC("s2_pr4", "SEQ 2 Step 4 Chance", 100),
    PC("r1_pr", "Rhythm 1 Chance", 100), PC("r2_pr", "Rhythm 2 Chance", 100), PC("r3_pr", "Rhythm 3 Chance", 100), PC("r4_pr", "Rhythm 4 Chance", 100),
};

/* the knobs' laws (the engine uses the same) */
float vcoHz(float x) { return 261.63f * std::pow(2.0f, 4.0f * x); }            /* middle C .. the top C, four octaves */
float cutoffHz(float x) { return 20.0f * std::pow(1000.0f, x); }
float attackMs(float x) { return 1.0f * std::pow(10000.0f, x); }                 /* 1 ms .. 10 s */
float decayMs(float x) { return 5.0f * std::pow(2000.0f, x); }                   /* 5 ms .. 10 s */
float tempoBpm(float x) { return 20.0f * std::pow(30.0f, x); }                   /* 20 .. 600 pulses a minute */

void paramText(int p, int v, char *out, int n)
{
    if (p < 0 || p >= NPARAM) { std::snprintf(out, (size_t)n, "%d", v); return; }
    const ParamDef &d = PARAMS[p];
    switch (d.kind) {
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", d.choice[v < d.lo ? d.lo : v > d.hi ? d.hi : v]); return;
    case K_NUM:
        if (p >= P_R1 && p <= P_R4) std::snprintf(out, (size_t)n, "/%d", divOf(v));
        else std::snprintf(out, (size_t)n, "1/%d", divOf(v));
        return;
    case K_PCT: std::snprintf(out, (size_t)n, "%d %%", v); return;
    case K_BIPOLAR:
        if (p >= P_S1_1 && p <= P_S2_4) { std::snprintf(out, (size_t)n, "%+.2f", v / 500.0); return; }
        std::snprintf(out, (size_t)n, "%+.1f", v / 50.0);
        return;
    default: break;
    }
    float x = v / 1000.0f;
    switch (p) {
    case P_VCO1_FREQ:
    case P_VCO2_FREQ: std::snprintf(out, (size_t)n, "%.1f Hz", vcoHz(x)); return;
    case P_CUTOFF: std::snprintf(out, (size_t)n, "%.0f Hz", cutoffHz(x)); return;
    case P_VCF_ATK:
    case P_VCA_ATK: std::snprintf(out, (size_t)n, "%.0f ms", attackMs(x)); return;
    case P_VCF_DEC:
    case P_VCA_DEC: std::snprintf(out, (size_t)n, "%.0f ms", decayMs(x)); return;
    case P_TEMPO: std::snprintf(out, (size_t)n, "%.0f BPM", tempoBpm(x)); return;
    default: break;
    }
    std::snprintf(out, (size_t)n, "%.1f", v / 100.0);
}

std::string tipName(int p) { return p >= 0 && p < NPARAM ? PARAMS[p].name : std::string(); }

void programInit(Program &p)
{
    p = Program{};
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++) p.p[i] = (int16_t)PARAMS[i].def;
}
} // namespace ub
