/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "Engine.h"
#include "EnvReach.h"
#include "Finish.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace ub
{
/* the quantizers' notes, in octaves above the root (just intonation from small ratios) */
static float JI12[12], JI8[7];
static struct JiInit {
    JiInit()
    {
        const float r12[12] = {1.0f, 16.0f / 15, 9.0f / 8, 6.0f / 5, 5.0f / 4, 4.0f / 3, 45.0f / 32, 3.0f / 2, 8.0f / 5, 5.0f / 3, 9.0f / 5, 15.0f / 8};
        const float r8[7] = {1.0f, 9.0f / 8, 5.0f / 4, 4.0f / 3, 3.0f / 2, 5.0f / 3, 15.0f / 8};
        for (int i = 0; i < 12; i++) JI12[i] = std::log2(r12[i]);
        for (int i = 0; i < 7; i++) JI8[i] = std::log2(r8[i]);
    }
} jiInit;

/* octaves to the nearest note of the quantizer */
static float quantize(float oct, int q)
{
    switch (q) {
    case Q_12ET: return std::round(oct * 12.0f) / 12.0f;
    case Q_8ET: return std::round(oct * 8.0f) / 8.0f;
    case Q_12JI:
    case Q_8JI: {
        const float *t = q == Q_12JI ? JI12 : JI8;
        const int n = q == Q_12JI ? 12 : 7;
        const float o = std::floor(oct);
        float best = o, bd = 1e9f;
        for (int k = 0; k <= n; k++) {          /* (the octave above counts too) */
            float c = o + (k == n ? 1.0f : t[k]);
            if (std::fabs(c - oct) < bd) { bd = std::fabs(c - oct); best = c; }
        }
        return best;
    }
    default: return oct;
    }
}

/* a knob that glides to its value (no zipper noise) */
struct Smooth {
    float v = 0.0f, t = 0.0f;
    inline float tick(float k) { return v += (t - v) * k; }
};

/* the polyBLEP: a step's corner rounded off (t: the phase, dt: its increment) */
inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
/* one oscillator (a VCO or a subharmonic): saw, square with its width, or both */
struct Vco {
    float ph = 0.0f;
    inline float tick(float inc, int wave, float pw)
    {
        inc = minf(inc, 0.45f);
        ph += inc;
        if (ph >= 1.0f) ph -= 1.0f;
        float saw = 2.0f * ph - 1.0f - blep(ph, inc);
        /* the analogue saw: its ramp is a capacitor charging, a hair curved (2nd harmonic, warmth), the reset
           not quite instant */
        saw += 0.06f * (0.3333f - saw * saw);
        if (wave == W_SAW) return saw;
        float p2 = ph + (1.0f - pw);
        if (p2 >= 1.0f) p2 -= 1.0f;
        float sq = (ph < pw ? 1.0f : -1.0f) + blep(ph, inc) - blep(p2, inc);
        sq += 2.0f * pw - 1.0f;                       /* (no DC whatever the width) */
        return wave == W_SQUARE ? sq : 0.62f * (saw + sq);
    }
};

/* the filter: four transistor-ladder style poles, each a soft one-pole, the resonance fed back from the last; the
   input lifted with the resonance so the lows stay, the loop's swing held */
struct Ladder {
    float y[4] = {}, fb = 0.0f;
    inline float tick(float x, float g, float k)
    {
        x += 0.05f * x * x;                           /* (the input pair a little lopsided: even harmonics) */
        float u = softT(x * (1.0f + 0.45f * k) - k * fb);
        y[0] += g * (u - y[0]);
        y[1] += g * (softT(y[0]) - y[1]);
        y[2] += g * (y[1] - y[2]);
        y[3] += g * (y[2] - y[3]);
        for (float &s : y) s = flushDn(s);
        fb = 0.5f * (fb + y[3]);                      /* (half a sample's delay smoothed: steadier oscillation) */
        return y[3];
    }
};

/* an envelope: attack then decay (AD), or attack, hold while the gate is up, decay (EG hold) */
struct Eg {
    float lvl = 0.0f;
    bool attack = false;
    inline void trig() { attack = true; }          /* (in its attack it runs on: a new trigger does not restart it) */
    inline float tick(float atk, float dec, bool hold)
    {
        if (attack) {
            lvl += (1.25f - lvl) * atk;               /* (aimed past the top: an analog attack's curve, ends on time) */
            if (lvl >= 1.0f) { lvl = 1.0f; attack = false; }
        } else if (!hold)
            lvl = flushDn(lvl * dec);
        return lvl;
    }
};

/* SPACE: one knob for a whole room, in the manner of a modern "space" reverb - an eight-line feedback delay network
 * behind six short diffusers (no predelay: the room starts with the note, the rhythm stays as it is), its lines
 * breathing a little (modulated reads), the highs damped in the loop.
 * The knob moves everything at once: from a short, quiet room near zero, through a wide hall, to a long blooming
 * space at the top - its level kept in taste (the dry sound always stays). Stereo out of the mono voice. */
struct Space {
    static constexpr int NL = 8;
    float sr = 48000.0f;
    std::vector<float> line[NL], ap[6];
    int wp[NL] = {}, apW[6] = {};
    float lp[NL] = {}, lfo = 0.0f;
    float x = 0.0f;                                  /* the knob, smoothed */
    static constexpr float LEN[NL] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.1f, 73.3f};
    static constexpr float APL[6] = {1.9f, 2.9f, 3.7f, 5.3f, 7.1f, 8.9f};
    void prepare(float s)
    {
        sr = s;
        for (int i = 0; i < NL; i++) line[i].assign((size_t)(0.125f * sr) + 8, 0.0f);
        for (int i = 0; i < 6; i++) ap[i].assign((size_t)(APL[i] * 0.001f * sr) + 1, 0.0f);
        clear();
    }
    void clear()
    {
        for (auto &l : line) std::fill(l.begin(), l.end(), 0.0f);
        for (auto &a : ap) std::fill(a.begin(), a.end(), 0.0f);
        for (float &v : lp) v = 0.0f;
    }
    static float rd(const std::vector<float> &b, int w, float d)
    {
        const int n = (int)b.size();
        float p = (float)w - d;
        while (p < 0.0f) p += (float)n;
        int i0 = (int)p;
        float f = p - (float)i0;
        int i1 = i0 + 1 >= n ? 0 : i0 + 1;
        return b[(size_t)i0] + (b[(size_t)i1] - b[(size_t)i0]) * f;
    }
    /* room: 0 a small room, 1 a hall, 2 a huge space; tone: 0 dark, 1 warm, 2 bright (none with a predelay) */
    void process(float *L, float *R, int n, float knob, int room = 1, int tone = 1)
    {
        if (knob <= 0.0005f && x <= 0.0005f) { x = 0.0f; return; }
        const float k = 1.0f - std::exp(-1.0f / (0.08f * sr));
        float mix = 0, size = 1, damp = 0.5f, diff = 0.6f, mod = 0, g[NL] = {};
        for (int i = 0; i < n; i++) {
            x += (knob - x) * k;
            if ((i & 15) == 0) {
                /* what the knob means, all at once (worked out every 16 samples) */
                mix = 0.55f * std::pow(x, 0.75f);
                static constexpr float RS[3] = {0.55f, 1.0f, 1.22f}, RT[3] = {0.32f, 1.0f, 1.6f}, TF[3] = {0.45f, 1.0f, 1.55f};
                const int ro = room < 0 ? 0 : room > 2 ? 2 : room, to = tone < 0 ? 0 : tone > 2 ? 2 : tone;
                size = (0.35f + 0.75f * x) * RS[ro];
                const float t60 = 0.7f * std::pow(20.0f, std::pow(x, 1.2f)) * RT[ro];  /* hall: 0.7 s .. 14 s */
                damp = 1.0f - std::exp(-2.0f * PI * std::min(18000.0f, (11000.0f - 5500.0f * x) * TF[to]) / sr);
                diff = 0.62f + 0.12f * x;
                mod = (0.15f + 1.6f * x) * (ro == 2 ? 1.4f : 1.0f) * 0.001f * sr;
                for (int l = 0; l < NL; l++) g[l] = std::pow(10.0f, -3.0f * LEN[l] * 0.001f * size / t60);
            }
            lfo += 0.31f / sr;
            if (lfo >= 1.0f) lfo -= 1.0f;
            float in = L[i];
            float s = in;                                    /* (no predelay: the room starts with the note) */
            for (int a = 0; a < 6; a++) {                   /* the diffusers: the attack smeared into a cloud */
                auto &b = ap[(size_t)a];
                float d = b[(size_t)apW[a]];
                float v = s + diff * d;
                b[(size_t)apW[a]] = flushDn(v);
                s = d - diff * v;
                if (++apW[a] >= (int)b.size()) apW[a] = 0;
            }
            float o[NL], sum = 0.0f;
            for (int l = 0; l < NL; l++) {
                float m = mod * sinTurn(lfo + 0.125f * (float)l) * ((l & 1) ? 1.0f : -1.0f);
                float d = LEN[l] * 0.001f * sr * size + m;
                float v = rd(line[l], wp[l], juce_clamp(d, 2.0f, (float)line[l].size() - 4.0f));
                lp[l] += (v - lp[l]) * damp;
                o[l] = flushDn(lp[l]);
                sum += o[l];
            }
            const float hh = sum * (2.0f / (float)NL);       /* Householder: every line feeds every line */
            for (int l = 0; l < NL; l++) {
                float w = (s * 0.35f + (o[l] - hh) * g[l]);
                line[l][(size_t)wp[l]] = 1.8f * softT(w * (1.0f / 1.8f));
                if (++wp[l] >= (int)line[l].size()) wp[l] = 0;
            }
            /* the output: the lines, and the diffused sound itself at once, so the room has no gap before it */
            float wl = o[0] - o[2] + o[4] - o[6] + 0.5f * (o[1] - o[7]) + 0.45f * s;
            float wr = o[1] - o[3] + o[5] - o[7] + 0.5f * (o[2] - o[6]) + 0.45f * s;
            const float dry = 1.0f - 0.22f * x;
            L[i] = in * dry + wl * mix;
            R[i] = R[i] * dry + wr * mix;
        }
    }
    static float juce_clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
};


struct Engine::Impl {
    Engine &e;
    explicit Impl(Engine &o) : e(o) {}
    float srOS = 88200.0f;
    HalfBand hb;
    Finish finish;
    Space space;
    uint32_t rng = 0x1234567u;

    /* the patch bay: what feeds each input (-1: nothing), the outputs one sample ago */
    int inSrc[NIN];
    float o[NOUT] = {}, oPrev[NOUT] = {};

    Smooth k[NPARAM];
    float kSm = 0.002f;

    Vco vco[2], sub[2][2];
    /* the analogue drift (as OBERBUERGERMEISTER's): each VCO wanders slowly on its own - the two beat against each
       other, their subharmonics follow (divided from them, so each chord stays coherent) - in octaves */
    float drift[2] = {0.0f, 0.0f}, driftTo[2] = {0.0f, 0.0f};
    int driftLeft[2] = {0, 0};
    uint32_t driftSeed = 0x9e3779b9u;
    Ladder vcf;
    Eg egF, egA;
    float vcaSm = 0.0f;

    /* the sequencers and the rhythms */
    int step[2] = {0, 0};
    bool fresh[2] = {true, true};
    int count[4] = {0, 0, 0, 0};
    long long ticks = 0;                      /* clock pulses since the last reset (the EDIT view's timeline) */
    bool fired = false, stepped = false;      /* (for the pattern as notes: since the sample before) */
    bool rest[2] = {false, false};            /* the step a sequencer stands on failed its chance */
    uint32_t dice = 0x9e3779b9u;
    float rnd100() { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return (float)(dice >> 8) * (100.0f / 16777216.0f); }
    bool chance(int p) { const int c = P(p); return c >= 100 || (c > 0 && rnd100() < (float)c); }
    float rFlash[4] = {};
    float edge[8] = {};                       /* clock, rhythm ins 1..4, trigger in, reset in, (spare) */
    int trigLeft = 0, clkLeft[2] = {0, 0};
    bool resetHeld = false, resetIn = false, heldWas = false;
    float subSaw[2] = {0.0f, 0.0f};          /* (each VCO's SUB 1, its normalled PWM in the middle wave) */
    float period = 22050.0f;                  /* the clock's period in samples (measured) */
    int sinceClock = 0;
    bool playIn = false;

    /* the clock */
    float clockPh = 0.0f;
    bool hostPlaying = false, hostWas = false;
    double hostPpq = 0.0, hostBpm = 120.0;
    long long hostStep = -1;

    /* the keyboard, the panel's TRIGGER */
    int held[16] = {}, nHeld = 0;
    uint32_t keyClock = 0, keyAgain[128] = {};   /* the samples played, and when a key that was down came again */
    float kbdOct = 0.0f;
    bool trigHeld = false;
    float cc74 = 0.0f;

    /* the output's guard and the idle check */
    float dcX = 0.0f, dcY = 0.0f, dcXR = 0.0f, dcYR = 0.0f, lim = 1.0f, hfLp = 0.0f, hfLpR = 0.0f, hfEnv = 0.0f, meter = 0.0f;
    int quiet = 0;
    bool wake = true;

    int P(int p) const { return e.prog.p[p]; }
    float kn(int p) const { return P(p) * 0.001f; }
    bool patched(int i) const { return inSrc[i] >= 0; }
    float in(int i, float normal) const { return inSrc[i] >= 0 ? oPrev[inSrc[i]] : normal; }
    bool rising(int idx, float v)
    {
        bool r = v > 1.0f && edge[idx] <= 1.0f;
        edge[idx] = v;
        return r;
    }
    bool running() const
    {
        if (patched(I_PLAY)) return playIn;
        return P(P_CLOCK) == CK_INT ? P(P_PLAY) != 0 : hostPlaying;
    }
    float range() const
    {
        static const float R[NOCT] = {1.0f, 2.0f, 5.0f};
        return R[std::clamp((int)P(P_SEQ_OCT), 0, NOCT - 1)];
    }
    /* a sequencer's step as octaves (through SEQ OCT and the quantizer) */
    float stepOct(int s) const
    {
        float v = P(stepParam(s, step[s])) / 500.0f;
        return quantize(v * range(), P(P_QUANT));
    }
    /* its step as a move of the subharmonic knobs' positions (whole steps; clockwise a smaller divider, higher) */
    int stepDiv(int s) const
    {
        static const float D[NOCT] = {3.0f, 7.0f, 15.0f};
        float v = P(stepParam(s, step[s])) / 500.0f;
        return (int)std::lround(v * D[std::clamp((int)P(P_SEQ_OCT), 0, NOCT - 1)]);
    }
    /* both envelopes start (not while they are in their attack), and the TRIGGER out sends a 1 ms pulse */
    void fire()
    {
        egF.trig();
        egA.trig();
        fired = true;
        trigLeft = std::max(4, (int)(0.001f * srOS));
        wake = true;
    }
    int egMode() const { return std::clamp((int)P(P_EG), 0, NEGMODE - 1); }
    void advance(int s)
    {
        stepped = true;
        if (fresh[s]) fresh[s] = false;
        else step[s] = (step[s] + 1) & 3;
        rest[s] = !chance(stepChance(s, step[s]));
        clkLeft[s] = std::max(8, (int)(0.005f * srOS));
    }
    void reset()
    {
        step[0] = step[1] = 0;
        fresh[0] = fresh[1] = true;
        for (int &c : count) c = 0;
        ticks = 0;
        rest[0] = rest[1] = false;
    }
    /* a clock pulse: the rhythms count (each divider its knob, moved by its RHYTHM in), the sequencers they clock
       move (not while RESET is held), the envelopes fire (EG on) */
    void rhythms()
    {
        int hits[2] = {0, 0};
        for (int r = 0; r < 4; r++) {
            const int pos = (int)P(P_R1 + r) + (int)std::lround(1.5f * in(I_R1 + r, 0.0f));
            const int div = divOf(std::clamp(pos, 1, 16));
            bool f = count[r] % div == 0;
            count[r] = (count[r] + 1) % div;
            if (!f || !chance(P_R1_PR + r)) continue;
            rFlash[r] = 1.0f;
            for (int s = 0; s < 2; s++)
                if (P(rhythmRoute(r, s))) hits[s]++;
        }
        ticks++;
        const bool xr = P(P_LOGIC) == LG_XOR;
        bool any = false;
        for (int s = 0; s < 2; s++)
            if (xr ? (hits[s] & 1) : hits[s] > 0) {
                if (!(resetHeld || resetIn)) advance(s);
                else clkLeft[s] = std::max(8, (int)(0.005f * srOS));
                if (!rest[s]) any = true;   /* (a resting step: the sequencer moves, the envelopes stay quiet) */
            }
        if (any && egMode() == EG_ON) fire();
    }
};

Engine::Engine()
{
    programInit(prog);
    d = new Impl(*this);
    for (int &s : d->inSrc) s = -1;
}
Engine::~Engine() { delete d; }

void Engine::prepare(double s)
{
    sr = (float)s;
    d->srOS = 2.0f * sr;
    d->kSm = 1.0f - std::exp(-1.0f / (0.004f * d->srOS));
    d->period = 0.25f * d->srOS;
    d->finish.prepare(s);
    d->space.prepare(sr);
    for (int p = 0; p < NPARAM; p++) d->k[p].v = d->k[p].t = (float)prog.p[p];
    d->wake = true;
}

void Engine::setProgram(const Program &p)
{
    prog = p;
    for (int i = 0; i < NPARAM; i++) d->k[i].t = (float)prog.p[i];
    setCables(p.cab);
    d->reset();
    d->wake = true;
}

void Engine::setParam(int p, int v)
{
    if (p < 0 || p >= NPARAM) return;
    bool was = d->running();
    prog.p[p] = (int16_t)v;
    d->k[p].t = (float)v;
    if (p == P_PLAY) d->playIn = v != 0;             /* (the key overrides what the PLAY in last said) */
    if (!was && d->running()) { d->fresh[0] = d->fresh[1] = true; d->clockPh = 0.999f; }   /* (a start plays step 1 at once) */
    d->wake = true;
}

void Engine::setCables(const Cable *c)
{
    for (int &s : d->inSrc) s = -1;
    for (int i = 0; i < NCABLE; i++) {
        prog.cab[i] = c[i];
        if (c[i].out >= 0 && c[i].out < NOUT && c[i].in >= 0 && c[i].in < NIN && c[i].in != I_MIDI)
            d->inSrc[c[i].in] = c[i].out;
    }
    d->wake = true;
}

void Engine::noteOn(int note, float)
{
    Impl &D = *d;
    for (int i = 0; i < D.nHeld; i++)
        if (D.held[i] == note) D.keyAgain[note & 127] = D.keyClock;
    if (D.nHeld < 16) D.held[D.nHeld++] = note;
    D.kbdOct = (float)(note - 60) / 12.0f;
    if (!D.running()) D.fire();
    D.wake = true;
}
void Engine::noteOff(int note)
{
    Impl &D = *d;
    /* a DAW's old note-off right behind the new note-on of the same key: the new one stays. Later it is the key itself let
       go, however often it was struck (a note-on sent twice has one note-off: it must not ring on). The others keep
       their order: the newest key held counts */
    int n = 0, times = 0;
    for (int i = 0; i < D.nHeld; i++) times += D.held[i] == note;
    const bool one = times > 1 && D.keyClock - D.keyAgain[note & 127] < 1024u;
    bool gone = false;
    for (int i = 0; i < D.nHeld; i++) {
        if (D.held[i] == note && !(one && gone)) { gone = true; continue; }
        D.held[n++] = D.held[i];
    }
    D.nHeld = n;
    if (D.nHeld > 0) D.kbdOct = (float)(D.held[D.nHeld - 1] - 60) / 12.0f;
}
void Engine::cutoffCC(float v) { d->cc74 = (v - 0.5f) * 4.0f; }
void Engine::allOff() { d->nHeld = 0; d->trigHeld = false; }
void Engine::panic()
{
    Impl &D = *d;
    D.nHeld = 0;
    D.trigHeld = false;
    D.egF = Eg{};
    D.egA = Eg{};
    D.vcf = Ladder{};
    D.hb = HalfBand{};
    for (float &x : D.o) x = 0.0f;
    for (float &x : D.oPrev) x = 0.0f;
    D.dcX = D.dcY = D.dcXR = D.dcYR = D.hfLp = D.hfLpR = D.hfEnv = 0.0f;
    D.lim = 1.0f;
    D.vcaSm = 0.0f;
    D.finish.clear();
    D.space.clear();
}

void Engine::button(Button b)
{
    Impl &D = *d;
    D.wake = true;
    switch (b) {
    /* TRIGGER: with EG on a trigger, with EG off a gate (the envelopes held while it is down), with EG held nothing */
    case B_TRIGGER_DOWN:
        if (D.egMode() == EG_HELD) break;
        D.trigHeld = D.egMode() == EG_OFF;
        D.fire();
        break;
    case B_TRIGGER_UP: D.trigHeld = false; break;
    /* RESET: back to step 1; held, the sequencers stay there (the rhythms still fire the envelopes) */
    case B_RESET_DOWN: D.reset(); D.resetHeld = true; break;
    case B_RESET_UP: D.resetHeld = false; break;
    /* NEXT: one step on by hand; it fires the envelopes only while RESET is held */
    case B_NEXT:
        for (int s = 0; s < 2; s++) {
            D.step[s] = (D.step[s] + 1) & 3;
            D.fresh[s] = false;
            D.clkLeft[s] = std::max(8, (int)(0.005f * D.srOS));
        }
        if (D.resetHeld || D.resetIn) D.fire();
        break;
    }
}

void Engine::host(bool playing, double ppq, double bpm)
{
    Impl &D = *d;
    D.hostPlaying = playing;
    D.hostPpq = ppq;
    D.hostBpm = bpm > 1.0 ? bpm : 120.0;
    if (playing && !D.hostWas && D.P(P_CLOCK) != CK_INT) {
        D.reset();
        D.hostStep = -1;
    }
    D.hostWas = playing;
}

int Engine::seqStep(int s) const { return d->step[s ? 1 : 0]; }
bool Engine::stepRests(int s) const { return d->rest[s ? 1 : 0]; }
long long Engine::ticks() const { return d->ticks; }
int Engine::rhythmCount(int r) const { return d->count[r & 3]; }

/* what the EDIT view shows: a step's pitch as the oscillator plays it (no keyboard, no CV), and a subharmonic's divider */
static float rangeOf(const Program &p)
{
    static const float R[NOCT] = {1.0f, 2.0f, 5.0f};
    return R[std::clamp((int)p.p[P_SEQ_OCT], 0, NOCT - 1)];
}
float Engine::stepHz(const Program &p, int v, int step)
{
    v = v ? 1 : 0;
    const int q = p.p[P_QUANT];
    float oct = std::log2(261.63f) + quantize(4.0f * (float)p.p[v ? P_VCO2_FREQ : P_VCO1_FREQ] * 0.001f, q);
    if (step >= 0 && p.p[v ? P_A2_OSC : P_A1_OSC]) oct += quantize((float)p.p[stepParam(v, step & 3)] / 500.0f * rangeOf(p), q);
    return std::exp2(clampf(oct, 2.0f, 13.29f));
}
int Engine::subDivider(const Program &p, int v, int s, int step)
{
    static const float D[NOCT] = {3.0f, 7.0f, 15.0f};
    v = v ? 1 : 0;
    const int dp = v ? (s ? P_SUB22_DIV : P_SUB21_DIV) : (s ? P_SUB12_DIV : P_SUB11_DIV);
    const int ap = v ? (s ? P_A2_SUB2 : P_A2_SUB1) : (s ? P_A1_SUB2 : P_A1_SUB1);
    int mv = 0;
    if (step >= 0 && p.p[ap])
        mv = (int)std::lround((float)p.p[stepParam(v, step & 3)] / 500.0f * D[std::clamp((int)p.p[P_SEQ_OCT], 0, NOCT - 1)]);
    return divOf(std::clamp((int)p.p[dp] + mv, 1, 16));
}
float Engine::keyOct() const { return d->kbdOct; }

Engine::Pass Engine::passOf(const Program &p, int bar, int most)
{
    Pass out;
    for (const Cable &c : p.cab)             /* (a cable that moves the clock or the dividers: no telling when it comes round) */
        if (c.out >= 0 && (c.in == I_CLOCK || c.in == I_PLAY || c.in == I_RESET || (c.in >= I_R1 && c.in <= I_R4))) {
            out.pulses = std::min(most, 4 * bar);
            return out;
        }
    int count[4] = {}, moved[2] = {};
    bool any = false;
    for (int t = 1; t <= most; t++) {
        int hits[2] = {};
        for (int r = 0; r < 4; r++) {
            const int dv = divOf(std::clamp((int)p.p[P_R1 + r], 1, 16));
            if (!p.p[rhythmRoute(r, 0)] && !p.p[rhythmRoute(r, 1)]) continue;
            for (int s = 0; s < 2 && count[r] == 0; s++) hits[s] += p.p[rhythmRoute(r, s)] != 0;
            count[r] = (count[r] + 1) % dv;
        }
        for (int s = 0; s < 2; s++)
            if (p.p[P_LOGIC] == LG_XOR ? (hits[s] & 1) : hits[s] > 0) moved[s] = (moved[s] + 1) & 3, any = true;
        if (any && !count[0] && !count[1] && !count[2] && !count[3] && !moved[0] && !moved[1]) {
            int whole = t;
            while (whole % bar && whole <= most) whole += t;
            out.pulses = whole <= most ? whole : t;
            out.whole = true;
            return out;
        }
    }
    if (any || p.p[P_EG] == EG_HELD) out.pulses = any ? most : std::min(most, 4 * bar);
    return out;
}

float Engine::seqVolts(int s) const { return d->o[s ? O_SEQ2 : O_SEQ1]; }
bool Engine::running() const { return d->running(); }
float Engine::led(int what) const
{
    switch (what) {
    case 0: return d->o[O_CLOCK] > 1.0f ? 1.0f : 0.0f;
    case 1: return d->egF.lvl;
    case 2: return d->egA.lvl;
    case 3: return d->running() ? 1.0f : 0.0f;
    case 4: case 5: case 6: case 7: return d->rFlash[what - 4];
    default: return 0.0f;
    }
}

void Engine::render(float *L, float *R, int n)
{
    Impl &D = *d;
    D.keyClock += (uint32_t)n;
    const float sro = D.srOS;
    bool anyCable = false;                   /* (a cable may wake the voice by itself: a VCA held open, a clock in) */
    for (int i = 0; i < NIN; i++) anyCable = anyCable || D.patched(i);
    const bool gateNow = D.trigHeld || D.nHeld > 0;
    if (!D.wake && !D.running() && !anyCable && !gateNow && D.egF.lvl < 1e-5f && D.egA.lvl < 1e-5f && D.quiet > (int)sr) {
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        for (float &x : outShow) x = 0.0f;
        meterLvl = D.meter *= 0.5f;
        for (float &f : D.rFlash) f *= 0.5f;
        return;
    }
    D.wake = false;

    const float a5 = 1.0f - std::exp(-2.0f * PI * 5000.0f / sr);
    const bool hostClock = D.P(P_CLOCK) != CK_INT;
    static const double DIV[NCLOCK] = {0.0, 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0};
    const double div = DIV[std::clamp((int)D.P(P_CLOCK), 0, NCLOCK - 1)];
    double ppq = D.hostPpq;
    const double ppqStep = D.hostBpm / 60.0 / sro;
    float show[NOUT] = {};
    /* what changes slowly: once a block (expf, never a fast power-of-two guess: the long times must last) */
    auto atkOf = [&](int p) { return 1.0f - std::exp(-1.0f / (0.001f * attackMs(D.kn(p)) * 0.6f * sro)); };
    auto decOf = [&](int p) { return std::exp(-6.9f / (0.001f * decayMs(D.kn(p)) * sro)); };
    const float aF = atkOf(P_VCF_ATK), dF = decOf(P_VCF_DEC), aA = atkOf(P_VCA_ATK), dA = decOf(P_VCA_DEC);
    const float tempoInc = tempoBpm(D.kn(P_TEMPO)) / 60.0f / sro;
    const float flashK = std::exp(-1.0f / (0.06f * sro));

    /* the drift: a new target every 1.5-4 s, reached over about a second (each VCO +-4 cents) */
    for (int o = 0; o < 2; o++) {
        D.driftLeft[o] -= n;
        if (D.driftLeft[o] <= 0) {
            D.driftSeed = D.driftSeed * 1664525u + 1013904223u;
            float r = (float)(D.driftSeed >> 9) / 8388608.0f * 2.0f - 1.0f;
            D.driftTo[o] = r * 4.0f / 1200.0f;
            D.driftSeed = D.driftSeed * 1664525u + 1013904223u;
            D.driftLeft[o] = (int)((1.5f + 2.5f * (float)(D.driftSeed >> 9) / 8388608.0f) * sro * 0.5f);
        }
        D.drift[o] += (D.driftTo[o] - D.drift[o]) * (1.0f - std::exp(-(float)n * 2.0f / (1.2f * sro)));
    }
    for (int i = 0; i < n; i++) {
        float y2[2];
        for (int h = 0; h < 2; h++) {
            for (int p = 0; p < NPARAM; p++) D.k[p].tick(D.kSm);
            auto K = [&](int p) { return D.k[p].v * 0.001f; };
            std::copy(D.o, D.o + NOUT, D.oPrev);

            /* ---- the clock: TEMPO, the host's, or the CLOCK in */
            float clk;
            if (D.patched(I_CLOCK))
                clk = D.in(I_CLOCK, 0.0f);
            else if (hostClock) {
                clk = 0.0f;
                if (D.hostPlaying) {
                    long long st = (long long)std::floor(ppq / div + 1e-7);
                    double fr = ppq / div - (double)st;
                    clk = fr < 0.5 ? 5.0f : 0.0f;
                    if (st != D.hostStep) { D.hostStep = st; clk = 5.0f; D.edge[0] = 0.0f; }
                    ppq += ppqStep;
                }
            } else {
                D.clockPh += tempoInc;
                if (D.clockPh >= 1.0f) { D.clockPh -= 1.0f; D.edge[0] = 0.0f; }
                clk = D.clockPh < 0.5f ? 5.0f : 0.0f;
            }
            const bool tick = D.rising(0, clk);
            D.sinceClock++;
            if (tick) {
                if (D.sinceClock > 8) D.period = 0.7f * D.period + 0.3f * (float)D.sinceClock;
                D.sinceClock = 0;
            }
            /* PLAY in: a rising edge starts, a falling one stops (the key overrides it); RESET in: an edge resets,
               a held gate holds the sequencers at their step */
            if (D.patched(I_PLAY)) {
                const float pv = D.in(I_PLAY, 0.0f);
                if (pv > 1.0f && D.edge[7] <= 1.0f) { D.playIn = true; D.fresh[0] = D.fresh[1] = true; }
                if (pv <= 1.0f && D.edge[7] > 1.0f) D.playIn = false;
                D.edge[7] = pv;
            }
            if (D.rising(6, D.in(I_RESET, 0.0f))) D.reset();
            D.resetIn = D.in(I_RESET, 0.0f) > 1.0f;
            const bool run = D.running();
            D.o[O_CLOCK] = run ? clk : 0.0f;                 /* (the CLOCK out only while playing) */
            if (run && tick) D.rhythms();
            for (int r = 0; r < 4; r++) D.rFlash[r] *= flashK;
            if (D.rising(5, D.in(I_TRIGGER, 0.0f))) D.fire();
            for (int s = 0; s < 2; s++) {
                D.o[s ? O_SEQ2_CLK : O_SEQ1_CLK] = D.clkLeft[s] > 0 ? 5.0f : 0.0f;
                if (D.clkLeft[s] > 0) D.clkLeft[s]--;
            }

            /* ---- the envelopes: held open with EG held, by a key held while stopped, by TRIGGER with EG off */
            const int egm = D.egMode();
            if (egm == EG_HELD && !D.heldWas) D.fire();
            D.heldWas = egm == EG_HELD;
            const bool hold = egm == EG_HELD || (D.nHeld > 0 && !run) || (D.trigHeld && egm == EG_OFF);
            const float egF = D.egF.tick(aF, dF, hold), egA = D.egA.tick(aA, dA, hold);
            D.o[O_VCF_EG] = egF * 8.0f;
            D.o[O_VCA_EG] = egA * 8.0f;
            D.o[O_TRIGGER] = D.trigLeft > 0 ? 5.0f : 0.0f;
            if (D.trigLeft > 0) D.trigLeft--;

            /* ---- the sequencers' voltages (1 V an octave) */
            float sq[2];
            for (int s = 0; s < 2; s++) {
                sq[s] = D.stepOct(s);
                D.o[s ? O_SEQ2 : O_SEQ1] = sq[s];
            }

            /* ---- the oscillators and their subharmonics */
            const float kb = D.P(P_KBD) ? D.kbdOct : 0.0f;
            float mix = 0.0f;
            for (int v = 0; v < 2; v++) {
                const int base = v ? P_VCO2_FREQ : P_VCO1_FREQ;
                const int wave = std::clamp((int)D.P(v ? P_VCO2_WAVE : P_VCO1_WAVE), 0, NWAVE - 1);
                const int aOsc = v ? P_A2_OSC : P_A1_OSC;
                /* the FREQ knob: four octaves up from middle C, on the scale's steps when QUANTIZE is on; VCO 1's
                   in is normalled to VCO 2's */
                const float vin = v ? D.in(I_VCO2, D.in(I_VCO1, 0.0f)) : D.in(I_VCO1, 0.0f);
                float oct = std::log2(261.63f) + quantize(4.0f * K(base), D.P(P_QUANT)) + vin + kb + (D.P(aOsc) ? sq[v] : 0.0f) + D.drift[v];
                float f = std::exp2(clampf(oct, 2.0f, 13.29f));    /* (up to about 10 kHz) */
                /* the waves: up square, down saw, middle the VCO a pulse with its SUB 1's saw on its width and the
                   subs saws; the PWM in (1 % .. 99 %) overrides that */
                const bool pwmIn = D.patched(v ? I_VCO2_PWM : I_VCO1_PWM);
                const float pwIn = clampf(0.5f + 0.098f * D.in(v ? I_VCO2_PWM : I_VCO1_PWM, 0.0f), 0.01f, 0.99f);
                const float pw = pwmIn ? pwIn : wave == W_BOTH ? clampf(0.5f + 0.42f * D.subSaw[v], 0.06f, 0.94f) : 0.5f;
                const int vw = wave == W_BOTH ? W_SQUARE : wave, sw = wave == W_BOTH ? W_SAW : wave;
                float x = D.vco[v].tick(f / sro, vw, pw);
                const int subCv = (int)std::lround(1.5f * D.in(v ? I_VCO2_SUB : I_VCO1_SUB, 0.0f));
                float lv = K(v ? P_VCO2_LVL : P_VCO1_LVL);
                mix += x * lv * lv;
                D.o[v ? O_VCO2 : O_VCO1] = x * 5.0f;
                for (int s = 0; s < 2; s++) {
                    const int dp = v ? (s ? P_SUB22_DIV : P_SUB21_DIV) : (s ? P_SUB12_DIV : P_SUB11_DIV);
                    const int ap = v ? (s ? P_A2_SUB2 : P_A2_SUB1) : (s ? P_A1_SUB2 : P_A1_SUB1);
                    const int dv = divOf(std::clamp((int)D.P(dp) + subCv + (D.P(ap) ? D.stepDiv(v) : 0), 1, 16));
                    float y = D.sub[v][s].tick(f / (float)dv / sro, sw, pwmIn ? pwIn : 0.5f);
                    if (s == 0) D.subSaw[v] = 2.0f * D.sub[v][0].ph - 1.0f;
                    float sl = K(v ? (s ? P_SUB22_LVL : P_SUB21_LVL) : (s ? P_SUB12_LVL : P_SUB11_LVL));
                    mix += y * sl * sl;
                    D.o[v ? (s ? O_SUB22 : O_SUB21) : (s ? O_SUB12 : O_SUB11)] = y * 5.0f;
                }
            }
            if (hitLog != nullptr) {
                /* a hit: the envelopes fired, or, while they are held open (or the VCA is patched), a step moved */
                const bool open = egm == EG_HELD || (egm == EG_OFF && D.patched(I_VCA));
                if (D.fired || (open && D.stepped)) {
                    Hit hit;
                    hit.at = logAt + i;
                    float loud = 0.0f, lvls[6] = {};
                    static const int LV[6] = {P_VCO1_LVL, P_SUB11_LVL, P_SUB12_LVL, P_VCO2_LVL, P_SUB21_LVL, P_SUB22_LVL};
                    for (int x = 0; x < 6; x++) loud = maxf(loud, lvls[x] = D.kn(LV[x]) * D.kn(LV[x]));
                    /* (a cable from a sequencer moves the pitch as notes do; from anything else it is a sound, not a note) */
                    auto seqIn = [&](int in, float normal) { return D.inSrc[in] == O_SEQ1 ? sq[0] : D.inSrc[in] == O_SEQ2 ? sq[1] : D.patched(in) ? 0.0f : normal; };
                    for (int x = 0; x < 6; x++) {
                        if (loud <= 0.0f || lvls[x] < 0.04f * loud) continue;
                        const int v = x / 3, s = x % 3 - 1;
                        const float vin = v ? seqIn(I_VCO2, seqIn(I_VCO1, 0.0f)) : seqIn(I_VCO1, 0.0f);
                        float oct = std::log2(261.63f) + quantize(4.0f * D.kn(v ? P_VCO2_FREQ : P_VCO1_FREQ), D.P(P_QUANT)) + vin + kb + (D.P(v ? P_A2_OSC : P_A1_OSC) ? sq[v] : 0.0f);
                        if (s >= 0) {
                            const int dp = v ? (s ? P_SUB22_DIV : P_SUB21_DIV) : (s ? P_SUB12_DIV : P_SUB11_DIV);
                            const int ap = v ? (s ? P_A2_SUB2 : P_A2_SUB1) : (s ? P_A1_SUB2 : P_A1_SUB1);
                            const int cv = (int)std::lround(1.5f * seqIn(v ? I_VCO2_SUB : I_VCO1_SUB, 0.0f));
                            oct -= std::log2((float)divOf(std::clamp((int)D.P(dp) + cv + (D.P(ap) ? D.stepDiv(v) : 0), 1, 16)));
                        }
                        const int note = std::clamp((int)std::lround(60.0f + 12.0f * (oct - std::log2(261.63f))), 0, 127);
                        const int vel = std::clamp((int)std::lround(40.0f + 65.0f * lvls[x] / loud), 1, 127);
                        int at = 0;
                        while (at < hit.n && hit.note[at] != note) at++;
                        if (at == hit.n) hit.note[hit.n++] = note;
                        hit.vel[at] = std::max(hit.vel[at], vel);
                    }
                    if (hit.n) hitLog->push_back(hit);
                }
                D.fired = D.stepped = false;
            }
            /* the mixer: six into one, pushed it overdrives the filter's input */
            mix = 1.3f * softT((mix + 0.05f * mix * mix) * 0.62f);   /* (run hot, a little lopsided: rasp and weight) */

            /* ---- the filter */
            float cutOct = std::log2(cutoffHz(K(P_CUTOFF))) + (D.k[P_VCF_EG].v * 0.002f * 7.0f + swtd_reach_more(&ENV_REACH, D.k[P_VCF_EG].v)) * egF + D.in(I_CUTOFF, 0.0f) + D.cc74;
            float fc = std::exp2(clampf(cutOct, 3.5f, 14.6f));
            float g = 1.0f - std::exp(-2.0f * PI * minf(fc, 0.45f * sro) / sro);
            float res = K(P_RES);
            float y = D.vcf.tick(mix * 0.9f, g, 4.3f * res * (0.9f + 0.1f * res));

            /* ---- the amplifier (its envelope plus the VCA in), VOLUME */
            float tv = clampf(egA + D.in(I_VCA, 0.0f) * 0.2f, 0.0f, 1.25f);   /* (the VCA in adds to its envelope) */
            D.vcaSm += (tv - D.vcaSm) * 0.25f;
            float vol = K(P_VOLUME);
            float out = y * D.vcaSm * vol * vol * 1.7f;
            D.o[O_VCA] = clampf(out * 5.0f, -6.0f, 6.0f);
            for (int q = 0; q < NOUT; q++) show[q] = maxf(show[q], std::fabs(D.o[q]));
            y2[h] = std::isfinite(out) ? out : 0.0f;
        }
        float y = D.hb.down(y2[0], y2[1]) * 0.6f;
        L[i] = R[i] = y;
    }
    D.hostPpq = ppq;
    logAt += n;
    D.hb.flush();
    for (int q = 0; q < NOUT; q++) outShow[q] = show[q];

    /* SPACE, then the console's finish, then the guard - in stereo from here */
    D.space.process(L, R, n, prog.p[P_SPACE] * 0.001f, prog.p[P_SPACE_ROOM], prog.p[P_SPACE_TONE]);
    if (finishOn) {
        D.finish.setContext(1, 36);
        D.finish.process(L, R, n);
    }
    /* ---- the output's guard (no NaN, no DC, a limit at -3 dBFS, the shrill highs tamed), both sides linked */
    bool loud = false;
    for (int i = 0; i < n; i++) {
        float x = L[i], xr = R[i];
        if (!std::isfinite(x) || !std::isfinite(xr)) {
            panic();
            x = xr = 0.0f;
        }
        float y = x - D.dcX + 0.9995f * D.dcY;
        D.dcX = x;
        D.dcY = flushDn(y);
        float yr = xr - D.dcXR + 0.9995f * D.dcYR;
        D.dcXR = xr;
        D.dcYR = flushDn(yr);
        D.hfLp += (y - D.hfLp) * a5;
        D.hfLpR += (yr - D.hfLpR) * a5;
        float hi = y - D.hfLp, hiR = yr - D.hfLpR;
        float hiPk = maxf(std::fabs(hi), std::fabs(hiR));
        D.hfEnv = hiPk > D.hfEnv ? D.hfEnv + (hiPk - D.hfEnv) * 0.05f : D.hfEnv * 0.9997f;
        float hiG = D.hfEnv > 0.35f ? 0.35f / D.hfEnv : 1.0f;
        x = D.hfLp + hi * hiG;
        xr = D.hfLpR + hiR * hiG;
        const float ceil = 0.7079f;
        float pk = maxf(std::fabs(x), std::fabs(xr));
        float want = pk * D.lim > ceil ? ceil / pk : 1.0f;
        D.lim = want < D.lim ? want : D.lim + (1.0f - D.lim) * 0.0004f;
        L[i] = clampf(x * D.lim, -ceil, ceil);
        R[i] = clampf(xr * D.lim, -ceil, ceil);
        D.meter = maxf(D.meter * 0.9995f, pk);
        if (pk > 1e-4f) loud = true;
    }
    D.quiet = loud ? 0 : D.quiet + n;
    meterLvl = D.meter;
}
} // namespace ub
