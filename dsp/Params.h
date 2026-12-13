/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* U-BOOT's parameters: the panel's knobs (0..1000, bipolar -500..500, the subharmonic dividers and rhythm dividers
 * 1..16), its keys (SEQ ASSIGN, the rhythms' SEQ 1 / SEQ 2, SEQ OCT, QUANTIZE, PLAY, EG) and U-BOOT's own (the clock
 * source, the rhythms' logic, the keyboard, SPACE). A program also keeps the patch cables. */
#pragma once
#include <cstdint>
#include <string>

namespace ub
{
enum WaveForm { W_SAW, W_BOTH, W_SQUARE, NWAVE };
enum SeqOct { OCT_1, OCT_2, OCT_5, NOCT };
enum Quant { Q_OFF, Q_12ET, Q_8ET, Q_12JI, Q_8JI, NQUANT };
enum ClockSrc { CK_INT, CK_HOST_4, CK_HOST_8, CK_HOST_16, CK_HOST_32, CK_HOST_8T, CK_HOST_16T, NCLOCK };
enum Logic { LG_OR, LG_XOR, NLOGIC };
enum EgMode { EG_OFF, EG_ON, EG_HELD, NEGMODE };   /* the EG key: steps fire the envelopes (ON), not (OFF), or held open (HELD) */
/* the dividers (SUB FREQ, RHYTHM) are kept as the knob's position 1..16, clockwise the higher: a divider of 1 fully clockwise */
constexpr int divOf(int pos) { return 17 - pos; }
constexpr int dpos(int div) { return 17 - div; }

enum Param {
    /* oscillator 1 and its two subharmonics */
    P_VCO1_FREQ, P_VCO1_WAVE, P_SUB11_DIV, P_SUB12_DIV, P_VCO1_LVL, P_SUB11_LVL, P_SUB12_LVL,
    /* oscillator 2 */
    P_VCO2_FREQ, P_VCO2_WAVE, P_SUB21_DIV, P_SUB22_DIV, P_VCO2_LVL, P_SUB21_LVL, P_SUB22_LVL,
    /* which of each oscillator's three the sequencer moves */
    P_A1_OSC, P_A1_SUB1, P_A1_SUB2, P_A2_OSC, P_A2_SUB1, P_A2_SUB2,
    P_SEQ_OCT, P_QUANT,
    /* the two 4-step sequencers */
    P_S1_1, P_S1_2, P_S1_3, P_S1_4, P_S2_1, P_S2_2, P_S2_3, P_S2_4,
    /* the four rhythm generators: a divider each, and the sequencers they clock */
    P_R1, P_R2, P_R3, P_R4,
    P_R1_S1, P_R1_S2, P_R2_S1, P_R2_S2, P_R3_S1, P_R3_S2, P_R4_S1, P_R4_S2,
    P_TEMPO, P_PLAY, P_EG,
    /* filter, amplifier, their envelopes */
    P_CUTOFF, P_RES, P_VCF_EG, P_VCF_ATK, P_VCF_DEC, P_VCA_ATK, P_VCA_DEC, P_VOLUME,
    /* U-BOOT's own */
    P_CLOCK, P_LOGIC, P_KBD, P_SPACE, P_SPACE_ROOM, P_SPACE_TONE,
    /* the EDIT view's: each step's chance (a step that fails rests: the sequencer moves on, the envelopes stay
       quiet), each rhythm's chance (a pulse that fails is dropped) */
    P_S1_PR1, P_S1_PR2, P_S1_PR3, P_S1_PR4, P_S2_PR1, P_S2_PR2, P_S2_PR3, P_S2_PR4,
    P_R1_PR, P_R2_PR, P_R3_PR, P_R4_PR,
    NPARAM
};

enum Kind : uint8_t { K_KNOB, K_BIPOLAR, K_CHOICE, K_ONOFF, K_NUM, K_PCT };

struct ParamDef {
    const char *id;            /* the host's id (stable: saved projects) */
    const char *name;
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef PARAMS[NPARAM];
extern const char *const WAVE_NAME[NWAVE];
extern const char *const OCT_NAME[NOCT];
extern const char *const QUANT_NAME[NQUANT];
extern const char *const CLOCK_NAME[NCLOCK];

void paramText(int p, int v, char *out, int n);
/* the knobs' laws (x 0..1) */
float vcoHz(float x);
float cutoffHz(float x);
float attackMs(float x);
float decayMs(float x);
float tempoBpm(float x);
std::string tipName(int p);
inline int stepParam(int seq, int step) { return (seq ? P_S2_1 : P_S1_1) + step; }
inline int rhythmRoute(int r, int seq) { return P_R1_S1 + r * 2 + seq; }
inline int stepChance(int seq, int step) { return (seq ? P_S2_PR1 : P_S1_PR1) + step; }

/* the patch bay: 15 outputs, 17 inputs (the panel's grid, left to right, top to bottom, is in the editor) */
enum Out { O_VCA, O_VCO1, O_SUB11, O_SUB12, O_VCA_EG, O_VCO2, O_SUB21, O_SUB22, O_VCF_EG,
           O_SEQ1, O_SEQ1_CLK, O_SEQ2, O_SEQ2_CLK, O_CLOCK, O_TRIGGER, NOUT };
enum In { I_VCO1, I_VCO1_SUB, I_VCO1_PWM, I_VCA, I_VCO2, I_VCO2_SUB, I_VCO2_PWM, I_CUTOFF,
          I_PLAY, I_RESET, I_TRIGGER, I_R1, I_R2, I_R3, I_R4, I_CLOCK, I_MIDI, NIN };
extern const char *const OUT_NAME[NOUT];
extern const char *const IN_NAME[NIN];

constexpr int NCABLE = 32;
constexpr int NAME_LEN = 20;
struct Cable {
    int8_t out = -1, in = -1;       /* -1: no cable */
};
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    Cable cab[NCABLE];
};
void programInit(Program &p);
} // namespace ub
