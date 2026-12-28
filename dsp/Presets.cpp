/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "Presets.h"
#include "EnvReach.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace ub
{
namespace
{
struct Set {
    int p, v;
};
Program make(const char *name, std::initializer_list<Set> sets, std::initializer_list<Cable> cables = {})
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &s : sets) p.p[s.p] = (int16_t)s.v;
    int c = 0;
    for (auto &k : cables) p.cab[c++] = k;
    return p;
}
/* a step knob for a number of semitones at SEQ OCT +-1 (at +-2 halve it) */
constexpr int st(int semis, int oct = 1) { return semis * 500 / (12 * oct); }
/* the knob for a frequency */
int hz(float f) { return std::max(0, (int)std::lround(std::log2(f / 261.63f) / 4.0f * 1000.0f)); }

std::vector<Program> build()
{
    std::vector<Program> v;
    /* the home base: VCO 1 with its first subharmonic an octave down, RHYTHM 1 clocking SEQ 1 - press PLAY, turn the
       steps */
    v.push_back(make("Init Patch", {{P_SPACE, 160}}));          /* (a little room, so the first note already breathes) */
    /* SIGNATURE 1, the classic: both oscillators and all four subharmonics in a slow minor chord that walks; four
       rhythms (/1, /3, /4, /5) braid the two sequencers into a pattern that comes round only every sixty pulses */
    v.push_back(make("SIG Deep Dive",
                     {{P_VCO1_FREQ, hz(261.63f)}, {P_VCO1_WAVE, W_SAW}, {P_SUB11_DIV, dpos(2)}, {P_SUB12_DIV, dpos(4)},
                      {P_VCO1_LVL, 380}, {P_SUB11_LVL, 560}, {P_SUB12_LVL, 520},
                      {P_VCO2_FREQ, hz(392.0f)}, {P_VCO2_WAVE, W_SQUARE}, {P_SUB21_DIV, dpos(3)}, {P_SUB22_DIV, dpos(6)},
                      {P_VCO2_LVL, 260}, {P_SUB21_LVL, 420}, {P_SUB22_LVL, 360},
                      {P_A1_OSC, 1}, {P_A2_OSC, 1}, {P_QUANT, Q_12ET},
                      {P_S1_1, st(0)}, {P_S1_2, st(3)}, {P_S1_3, st(-2)}, {P_S1_4, st(7)},
                      {P_S2_1, st(0)}, {P_S2_2, st(-5)}, {P_S2_3, st(2)}, {P_S2_4, st(-9)},
                      {P_R1, dpos(1)}, {P_R2, dpos(3)}, {P_R3, dpos(4)}, {P_R4, dpos(5)},
                      {P_R1_S1, 1}, {P_R2_S2, 1}, {P_R3_S1, 1}, {P_R3_S2, 0}, {P_R4_S2, 1},
                      {P_TEMPO, 600}, {P_CUTOFF, 470}, {P_RES, 380}, {P_VCF_EG, 210},
                      {P_VCF_ATK, 120}, {P_VCF_DEC, 520}, {P_VCA_ATK, 60}, {P_VCA_DEC, 620},
                      {P_VOLUME, 640}, {P_SPACE, 300}}));
    /* SIGNATURE 2, the ping: short square blips in just intonation, the filter ringing, rhythms in XOR so the hits
       cancel where they meet - SEQ 2 moves VCO 2's subharmonics instead of its pitch */
    v.push_back(make("SIG Sonar Ping",
                     {{P_VCO1_FREQ, hz(261.6f)}, {P_VCO1_WAVE, W_SQUARE}, {P_SUB11_DIV, dpos(2)}, {P_SUB12_DIV, dpos(6)},
                      {P_VCO1_LVL, 560}, {P_SUB11_LVL, 300}, {P_SUB12_LVL, 220},
                      {P_VCO2_FREQ, hz(392.0f)}, {P_VCO2_WAVE, W_BOTH}, {P_SUB21_DIV, dpos(3)}, {P_SUB22_DIV, dpos(7)},
                      {P_VCO2_LVL, 0}, {P_SUB21_LVL, 460}, {P_SUB22_LVL, 340},
                      {P_A1_OSC, 1}, {P_A2_OSC, 0}, {P_A2_SUB1, 1}, {P_A2_SUB2, 1}, {P_QUANT, Q_12JI}, {P_SEQ_OCT, OCT_2},
                      {P_S1_1, st(12, 2)}, {P_S1_2, st(7, 2)}, {P_S1_3, st(19, 2)}, {P_S1_4, st(4, 2)},
                      {P_S2_1, 0}, {P_S2_2, 140}, {P_S2_3, -140}, {P_S2_4, 280},
                      {P_R1, dpos(2)}, {P_R2, dpos(3)}, {P_R3, dpos(5)}, {P_R4, dpos(7)}, {P_LOGIC, LG_XOR},
                      {P_R1_S1, 1}, {P_R2_S1, 1}, {P_R3_S2, 1}, {P_R4_S2, 1}, {P_R2_S2, 1},
                      {P_TEMPO, 700}, {P_CUTOFF, 560}, {P_RES, 690}, {P_VCF_EG, 260},
                      {P_VCF_ATK, 0}, {P_VCF_DEC, 300}, {P_VCA_ATK, 0}, {P_VCA_DEC, 380},
                      {P_VOLUME, 640}, {P_SPACE, 420}}));
    /* SIGNATURE 3, the bass: a saw with its subharmonics four and six down, SEQ 1 moving the dividers so the bass
       line comes from the subharmonic series itself; patched: the VCF EG widens the pulse of VCO 2's first subharmonic, SEQ 2 opens the
       filter step by step */
    v.push_back(make("SIG Ballast",
                     {{P_VCO1_FREQ, hz(293.7f)}, {P_VCO1_WAVE, W_SAW}, {P_SUB11_DIV, dpos(4)}, {P_SUB12_DIV, dpos(6)},
                      {P_VCO1_LVL, 160}, {P_SUB11_LVL, 640}, {P_SUB12_LVL, 460},
                      {P_VCO2_FREQ, hz(293.7f)}, {P_VCO2_WAVE, W_SQUARE}, {P_SUB21_DIV, dpos(6)}, {P_SUB22_DIV, dpos(8)},
                      {P_VCO2_LVL, 0}, {P_SUB21_LVL, 380}, {P_SUB22_LVL, 0},
                      {P_A1_OSC, 0}, {P_A1_SUB1, 1}, {P_A1_SUB2, 1}, {P_A2_OSC, 0}, {P_QUANT, Q_12ET},
                      {P_S1_1, 0}, {P_S1_2, 170}, {P_S1_3, 330}, {P_S1_4, 170},
                      {P_S2_1, 0}, {P_S2_2, 220}, {P_S2_3, -120}, {P_S2_4, 380},
                      {P_R1, dpos(1)}, {P_R2, dpos(2)}, {P_R3, dpos(3)}, {P_R4, dpos(8)},
                      {P_R1_S1, 1}, {P_R2_S2, 1}, {P_R3_S2, 1}, {P_R4_S1, 0},
                      {P_TEMPO, 640}, {P_CUTOFF, 380}, {P_RES, 300}, {P_VCF_EG, 300},
                      {P_VCF_ATK, 0}, {P_VCF_DEC, 330}, {P_VCA_ATK, 0}, {P_VCA_DEC, 420},
                      {P_VOLUME, 660}, {P_SPACE, 120}},
                     {Cable{O_VCF_EG, I_VCO2_PWM}, Cable{O_SEQ2, I_CUTOFF}}));
    for (auto &p : v)   /* (made with the envelope's shorter reach: the same sound on the longer one) */
        for (int i : {(int)P_VCF_EG}) p.p[i] = (int16_t)swtd_reach_upgrade(&ENV_REACH, (float)p.p[i]);
    return v;
}
const std::vector<Program> &all()
{
    static const std::vector<Program> v = build();
    return v;
}
} // namespace
const int NFACTORY = (int)all().size();
const Program *const FACTORY = all().data();
} // namespace ub
