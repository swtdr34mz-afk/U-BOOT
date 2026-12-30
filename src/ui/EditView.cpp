/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "EditView.h"
#include "../SwtdGesture.h"
#include "EditLook.h"
#include <cmath>
#include <numeric>
#include "../../common/SwtdPicture.h"

using namespace ub;
using namespace editlook;

namespace ubui
{
namespace
{
/* the layout (view units, 2080 x 790) */
constexpr float RF_X = 16.0f, RF_Y = 72.0f, RF_W = 2048.0f, RF_H = 318.0f;    /* RHYTHM */
constexpr float LANE_Y = 96.0f, LANE_H = 46.0f;
constexpr float GRID_X = 440.0f, GRID_R = 2044.0f;
constexpr int CELLS = 32;
constexpr float BF_Y = 408.0f, BF_H = 370.0f;                                  /* SEQ 1, SEQ 2, SUBHARMONICS */
constexpr float SF_X[3] = {16.0f, 708.0f, 1400.0f}, SF_W[3] = {676.0f, 676.0f, 664.0f};
constexpr float COL_W = 159.0f;

const juce::Colour RED(0xffff4636), CORAL(0xffff8f86), SAGE(0xffa8e6c4), TXT(0xffe9eef0), DIM(0xff7d8590);
juce::Colour seqCol(int s) { return s ? SAGE : CORAL; }

const char *const NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
juce::String noteName(float hz)
{
    const int m = (int)std::lround(69.0 + 12.0 * std::log2(hz / 440.0));
    return juce::String(NOTE[((m % 12) + 12) % 12]) + juce::String(m / 12 - 1);
}
juce::String hzText(float hz) { return hz < 100.0f ? juce::String(hz, 2) + " HZ" : juce::String(hz, 1) + " HZ"; }

/* the pulse t fires rhythm r (its divider counting as now: it fires at 0) */
bool fires(int count, int div, long long now, long long t)
{
    long long k = ((long long)count + (t - now)) % div;
    return (k + div) % div == 0;
}
} // namespace

EditView::EditView(UbootProcessor &p) : proc(p)
{
    setOpaque(true);
    for (auto kind : {swtd::drag::Key::WAV, swtd::drag::Key::MIDI}) {
        const bool wav = kind == swtd::drag::Key::WAV;
        auto &k = wav ? dragWav : dragMidi;
        k = std::make_unique<swtd::drag::Key>(kind, "U-BOOT", [this, wav](swtd::drag::Take &t) { return proc.dragTake(t, wav); });
        k->outline = true;
        k->text = TXT;
        k->lit = RED;
        k->textFn = [](juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, juce::Colour c) { dotText(g, t, r, 13.0f, c); };
        addAndMakeVisible(*k);
        k->setBounds(wav ? 1120 : 1226, 16, 96, 40);
    }
}

juce::Rectangle<float> EditView::rect(What w, int a, int b)
{
    const float laneY = LANE_Y + (float)a * LANE_H;
    switch (w) {
    case H_PLAY: return {1360.0f, 16.0f, 96.0f, 40.0f};
    case H_RESET: return {1466.0f, 16.0f, 96.0f, 40.0f};
    case H_LOGIC: return {1590.0f, 16.0f, 96.0f, 40.0f};
    case H_OCT: return {1696.0f, 16.0f, 170.0f, 40.0f};
    case H_QUANT: return {1876.0f, 16.0f, 188.0f, 40.0f};
    case H_RDIV: return {196.0f, laneY + 4.0f, 70.0f, LANE_H - 10.0f};
    case H_RPR: return juce::Rectangle<float>(38.0f, 38.0f).withCentre({296.0f, laneY + (LANE_H - 2.0f) * 0.5f});
    case H_ROUTE: return {328.0f + (float)b * 52.0f, laneY + 4.0f, 46.0f, LANE_H - 10.0f};
    case H_ASSIGN: return {SF_X[a] + 150.0f + (float)b * 104.0f, BF_Y + 22.0f, 96.0f, 32.0f};
    case H_STEP: return {SF_X[a] + 20.0f + (float)b * COL_W + (COL_W - 8.0f) * 0.5f - 24.0f, BF_Y + 124.0f, 48.0f, 150.0f};
    case H_SPR: return juce::Rectangle<float>(46.0f, 46.0f).withCentre({SF_X[a] + 20.0f + (float)b * COL_W + (COL_W - 8.0f) * 0.5f, BF_Y + 310.0f});
    case H_SUBDIV: return {SF_X[2] + 150.0f, BF_Y + 40.0f + (float)a * 166.0f + (float)(b + 1) * 46.0f + 6.0f, 70.0f, 34.0f};
    default: return {};
    }
}

std::vector<std::pair<juce::Rectangle<float>, juce::String>> EditView::layout()
{
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> v;
    for (auto w : {H_PLAY, H_RESET, H_LOGIC, H_OCT, H_QUANT}) v.push_back({rect(w), "top " + juce::String((int)w)});
    for (int r = 0; r < 4; r++) {
        v.push_back({rect(H_RDIV, r), "div " + juce::String(r)});
        v.push_back({rect(H_RPR, r), "chance " + juce::String(r)});
        for (int s = 0; s < 2; s++) v.push_back({rect(H_ROUTE, r, s), "route " + juce::String(r) + juce::String(s)});
    }
    for (int s = 0; s < 2; s++)
        for (int k = 0; k < 4; k++) {
            if (k < 3) v.push_back({rect(H_ASSIGN, s, k), "assign"});
            v.push_back({rect(H_STEP, s, k), "step"});
            v.push_back({rect(H_SPR, s, k), "step chance"});
        }
    for (int o = 0; o < 2; o++)
        for (int k = 0; k < 2; k++) v.push_back({rect(H_SUBDIV, o, k), "subdiv"});
    return v;
}

EditView::Where EditView::at(juce::Point<float> q) const
{
    for (auto w : {H_PLAY, H_RESET, H_LOGIC, H_OCT, H_QUANT})
        if (rect(w).contains(q)) return {w, 0, 0};
    for (int r = 0; r < 4; r++) {
        if (rect(H_RDIV, r).contains(q)) return {H_RDIV, r, 0};
        if (rect(H_RPR, r).expanded(4.0f).contains(q)) return {H_RPR, r, 0};
        for (int s = 0; s < 2; s++)
            if (rect(H_ROUTE, r, s).contains(q)) return {H_ROUTE, r, s};
    }
    for (int s = 0; s < 2; s++)
        for (int k = 0; k < 4; k++) {
            if (k < 3 && rect(H_ASSIGN, s, k).contains(q)) return {H_ASSIGN, s, k};
            if (rect(H_STEP, s, k).expanded(30.0f, 6.0f).contains(q)) return {H_STEP, s, k};
            if (rect(H_SPR, s, k).expanded(6.0f).contains(q)) return {H_SPR, s, k};
        }
    for (int o = 0; o < 2; o++)
        for (int k = 0; k < 2; k++)
            if (rect(H_SUBDIV, o, k).contains(q)) return {H_SUBDIV, o, k};
    return {};
}

int EditView::paramOf(const Where &w) const
{
    static const int ASSIGN[2][3] = {{P_A1_OSC, P_A1_SUB1, P_A1_SUB2}, {P_A2_OSC, P_A2_SUB1, P_A2_SUB2}};
    static const int SUBDIV[2][2] = {{P_SUB11_DIV, P_SUB12_DIV}, {P_SUB21_DIV, P_SUB22_DIV}};
    switch (w.what) {
    case H_RDIV: return P_R1 + w.a;
    case H_RPR: return P_R1_PR + w.a;
    case H_ROUTE: return rhythmRoute(w.a, w.b);
    case H_LOGIC: return P_LOGIC;
    case H_OCT: return P_SEQ_OCT;
    case H_QUANT: return P_QUANT;
    case H_PLAY: return P_PLAY;
    case H_ASSIGN: return ASSIGN[w.a][w.b];
    case H_STEP: return stepParam(w.a, w.b);
    case H_SPR: return stepChance(w.a, w.b);
    case H_SUBDIV: return SUBDIV[w.a][w.b];
    default: return -1;
    }
}

void EditView::nudge(const Where &w, int by)
{
    const int p = paramOf(w);
    if (p < 0) return;
    const auto &d = PARAMS[p];
    int v = proc.value(p) + by;
    if (d.kind == K_CHOICE || d.kind == K_ONOFF) v = d.lo + ((v - d.lo) % (d.hi - d.lo + 1) + (d.hi - d.lo + 1)) % (d.hi - d.lo + 1);
    proc.setValue(p, juce::jlimit(d.lo, d.hi, v));
}

void EditView::mouseDown(const juce::MouseEvent &e)
{
    const auto w = at(e.position);
    drag = {};
    const int p = paramOf(w);
    if (w.what == H_RESET) {
        proc.button(Engine::B_RESET_DOWN);
        proc.button(Engine::B_RESET_UP);
        return;
    }
    if (p < 0) return;
    if (e.mods.isPopupMenu()) {   /* MIDI Learn / Forget MIDI, then the host's menu */
        swtd::MidiLearn::showMenuFor(*this, proc.param(p));
        return;
    }
    const auto &d = PARAMS[p];
    if (d.kind == K_ONOFF || d.kind == K_CHOICE) {
        nudge(w, e.mods.isShiftDown() ? -1 : 1);
        return;
    }
    drag = {w, proc.value(p), e.position.y, true};
    swtd::gestureBegin(proc.param(p));   /* (one gesture for the whole drag, as a knob does) */
    if (w.what == H_STEP) mouseDrag(e);   /* (a click on a bar sets it there) */
}

void EditView::mouseDrag(const juce::MouseEvent &e)
{
    if (!drag.on) return;
    const int p = paramOf(drag.w);
    if (p < 0) return;
    const auto &d = PARAMS[p];
    if (drag.w.what == H_STEP && !e.mods.isShiftDown()) {
        /* the bar follows the mouse: the top +1, the bottom -1 */
        auto r = rect(H_STEP, drag.w.a, drag.w.b);
        float t = 1.0f - (e.position.y - r.getY()) / r.getHeight();
        proc.setValue(p, (int)std::lround(juce::jlimit(0.0f, 1.0f, t) * 1000.0f) - 500);
            return;
    }
    const float dy = drag.y0 - e.position.y;
    const float span = (float)(d.hi - d.lo);
    /* the dividers a step per 14 px, the rest across about 220 px (Shift: a tenth of that) */
    const float per = d.kind == K_NUM ? 1.0f / 14.0f : span / 220.0f * (e.mods.isShiftDown() ? 0.1f : 1.0f);
    dragTo(p, drag.start + (int)std::lround(dy * per));
}

/* during a drag: only a value that changed goes to the host (a mouse sends many moves for the same value) */
void EditView::dragTo(int p, int v)
{
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    if (v == proc.value(p)) return;
    auto *q = proc.param(p);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
}

void EditView::mouseUp(const juce::MouseEvent &)
{
    if (drag.on) {
        const int p = paramOf(drag.w);
        if (p >= 0) swtd::gestureEnd(proc.param(p));
    }
    drag = {};
}

void EditView::mouseDoubleClick(const juce::MouseEvent &e)
{
    const auto w = at(e.position);
    const int p = paramOf(w);
    if (p < 0 || PARAMS[p].kind == K_ONOFF || PARAMS[p].kind == K_CHOICE) return;
    mouseUp(e);   /* (ends the gesture of the second click's drag) */
    proc.setValue(p, PARAMS[p].def);
}

void EditView::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &wd)
{
    const auto w = at(e.position);
    const int p = paramOf(w);
    if (p < 0 || PARAMS[p].kind == K_ONOFF || PARAMS[p].kind == K_CHOICE) return;
    const int dir = swtd::wheelSteps(this, wd);
    const int step = PARAMS[p].kind == K_NUM ? 1 : PARAMS[p].kind == K_PCT ? 5 : 10;
    nudge(w, dir * step);
}

uint64_t EditView::signature() const
{
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](int64_t v) { h = (h ^ (uint64_t)v) * 1099511628211ull; };
    for (int i = 0; i < NPARAM; i++) mix(proc.value(i));
    for (int s = 0; s < 2; s++) { mix(proc.seqStep[s].load()); mix(proc.stepRest[s].load()); }
    for (int r = 0; r < 4; r++) mix(proc.rhythmCount[r].load());
    mix(proc.ticks.load());
    mix(proc.led[3].load() > 0.5f);
    const Where w = isMouseOver(true) ? at(getMouseXYRelative().toFloat()) : Where{};
    mix(w.what * 64 + w.a * 8 + w.b);
    return h | 1;
}

void EditView::paint(juce::Graphics &g)
{
    const float sc = juce::jlimit(0.25f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const uint64_t sig = signature();
    if (!img.isValid() || std::abs(sc - imgScale) > 0.01f || sig != shownSig) {
        const int iw = juce::jmax(1, (int)std::ceil((float)W * sc)), ih = juce::jmax(1, (int)std::ceil((float)H * sc));
        if (!img.isValid() || img.getWidth() != iw || img.getHeight() != ih) img = swtd::picture(juce::Image::RGB, iw, ih, false);
        juce::Graphics ig(img);
        ig.addTransform(juce::AffineTransform::scale(sc));
        render(ig);
        renders++;
        imgScale = sc;
        shownSig = sig;
    }
    g.drawImageTransformed(img, juce::AffineTransform::scale(1.0f / imgScale));
}

void EditView::render(juce::Graphics &g)
{
    glass(g, (float)W, (float)H);
    const Program prog = proc.currentProgram();
    const auto P = [&](int p) { return (int)prog.p[p]; };
    const auto mouse = getMouseXYRelative().toFloat();
    const Where hov = isMouseOver(true) ? at(mouse) : Where{};
    const auto over = [&](What w, int a = 0, int b = 0) { return hov.what == w && hov.a == a && hov.b == b; };
    const bool running = proc.led[3].load() > 0.5f;
    const long long now = proc.ticks.load();
    const int cur[2] = {proc.seqStep[0].load(), proc.seqStep[1].load()};
    const bool rests[2] = {proc.stepRest[0].load(), proc.stepRest[1].load()};

    /* ---- the top line: the name, the cycle, the keys */
    dotText(g, "EDIT", {24.0f, 18.0f, 120.0f, 36.0f}, 26.0f, RED, juce::Justification::centredLeft);
    int div[4], cycle = 1;
    for (int r = 0; r < 4; r++) {
        div[r] = divOf(juce::jlimit(1, 16, P(P_R1 + r)));
        if (P(rhythmRoute(r, 0)) || P(rhythmRoute(r, 1))) cycle = std::lcm(cycle, div[r]);
    }
    dotText(g, "CYCLE " + juce::String(cycle) + (cycle == 1 ? " PULSE" : " PULSES"), {170.0f, 24.0f, 300.0f, 24.0f}, 15.0f, TXT,
            juce::Justification::centredLeft);
    char tb[32];
    paramText(P_CLOCK, P(P_CLOCK), tb, sizeof tb);
    juce::String clockT = P(P_CLOCK) == CK_INT ? [&] { char t2[32]; paramText(P_TEMPO, P(P_TEMPO), t2, sizeof t2); return juce::String(t2); }()
                                              : juce::String(tb);
    dotText(g, "CLOCK " + clockT, {490.0f, 24.0f, 360.0f, 24.0f}, 15.0f, DIM, juce::Justification::centredLeft);
    box(g, rect(H_PLAY), RED, running, over(H_PLAY));
    dotText(g, running ? "STOP" : "PLAY", rect(H_PLAY).reduced(8.0f), 13.0f, RED, juce::Justification::centred, running || over(H_PLAY));
    box(g, rect(H_RESET), RED, false, over(H_RESET));
    dotText(g, "RESET", rect(H_RESET).reduced(8.0f), 13.0f, RED, juce::Justification::centred, over(H_RESET));
    box(g, rect(H_LOGIC), TXT, P(P_LOGIC) == LG_XOR, over(H_LOGIC));
    dotText(g, P(P_LOGIC) == LG_XOR ? "XOR" : "OR", rect(H_LOGIC).reduced(8.0f), 13.0f, TXT);
    box(g, rect(H_OCT), TXT, false, over(H_OCT));
    dotText(g, juce::String("RANGE ") + OCT_NAME[juce::jlimit(0, NOCT - 1, P(P_SEQ_OCT))], rect(H_OCT).reduced(10.0f), 13.0f, TXT);
    box(g, rect(H_QUANT), TXT, false, over(H_QUANT));
    dotText(g, juce::String("QUANT ") + QUANT_NAME[juce::jlimit(0, NQUANT - 1, P(P_QUANT))], rect(H_QUANT).reduced(10.0f), 13.0f, TXT);

    /* ---- RHYTHM: the lanes over 32 pulses */
    frame(g, {RF_X, RF_Y, RF_W, RF_H}, "RHYTHM", RED);
    const long long last = now - 1;                          /* the pulse that played last */
    const long long page = last < 0 ? 0 : last / CELLS * CELLS;
    const float cw = (GRID_R - GRID_X) / (float)CELLS;
    /* the steps the sequencers land on: from the step they stand on now, back and forth through the pulses */
    bool hit[2][CELLS] = {};
    int stepAt[2][CELLS] = {};
    for (int c = 0; c < CELLS; c++) {
        const long long t = page + c;
        for (int s = 0; s < 2; s++) {
            int n = 0;
            for (int r = 0; r < 4; r++)
                if (P(rhythmRoute(r, s)) && fires(proc.rhythmCount[r].load(), div[r], now, t)) n++;
            hit[s][c] = P(P_LOGIC) == LG_XOR ? (n & 1) != 0 : n > 0;
        }
    }
    for (int s = 0; s < 2; s++) {
        const int lc = (int)juce::jlimit(-1LL, (long long)CELLS - 1, last - page);
        int st = cur[s];
        for (int c = juce::jmax(0, lc); c < CELLS; c++) {     /* forward from now */
            if (c > lc && hit[s][c]) st = (st + 1) & 3;
            stepAt[s][c] = st;
        }
        st = cur[s];
        for (int c = lc; c >= 0; c--) {                       /* back from now */
            stepAt[s][c] = st;
            if (hit[s][c]) st = (st + 3) & 3;
        }
    }
    const int lastCell = (int)(last - page);
    for (int lane = 0; lane < 6; lane++) {
        const float y = LANE_Y + (float)lane * LANE_H;
        const bool isSeq = lane >= 4;
        const int s = lane - 4;
        const juce::Colour col = isSeq ? seqCol(s) : RED;
        if (lane == 4) {
            g.setColour(DIM.withAlpha(0.35f));
            g.fillRect(32.0f, y - 3.0f, RF_W - 32.0f, 1.0f);
        }
        dotText(g, isSeq ? "SEQ " + juce::String(s + 1) : "RHYTHM " + juce::String(lane + 1), {36.0f, y + 12.0f, 140.0f, 20.0f}, 14.0f, col,
                juce::Justification::centredLeft);
        if (!isSeq) {
            const int r = lane;
            box(g, rect(H_RDIV, r), RED, false, over(H_RDIV, r));
            dotText(g, "/" + juce::String(div[r]), rect(H_RDIV, r).reduced(6.0f), 15.0f, RED);
            const int pr = P(P_R1_PR + r);
            segKnob(g, rect(H_RPR, r), (float)pr / 100.0f, -2.4f, 2.4f, false, RED);
            for (int q = 0; q < 2; q++) {
                const bool on = P(rhythmRoute(r, q)) != 0;
                box(g, rect(H_ROUTE, r, q), seqCol(q), on, over(H_ROUTE, r, q));
                dotText(g, "S" + juce::String(q + 1), rect(H_ROUTE, r, q).reduced(6.0f), 12.0f, seqCol(q), juce::Justification::centred, on);
            }
        } else {
            dotText(g, P(P_LOGIC) == LG_XOR ? "XOR" : "OR", {196.0f, y + 14.0f, 70.0f, 16.0f}, 11.0f, DIM);
        }
        for (int c = 0; c < CELLS; c++) {
            const juce::Rectangle<float> cell(GRID_X + (float)c * cw + 3.0f, y + 6.0f, cw - 6.0f, LANE_H - 14.0f);
            const bool on = isSeq ? hit[s][c] : fires(proc.rhythmCount[lane].load(), div[lane], now, page + c);
            const bool used = isSeq || P(rhythmRoute(lane, 0)) || P(rhythmRoute(lane, 1));
            const bool playing = running && c == lastCell;
            if (c % 4 == 0) {
                g.setColour(DIM.withAlpha(0.18f));
                g.fillRect(cell.getX() - 3.0f, y + 2.0f, 1.0f, LANE_H - 6.0f);
            }
            if (!on) {
                g.setColour(col.withAlpha(playing ? 0.16f : 0.05f));
                g.fillRoundedRectangle(cell, 3.0f);
                continue;
            }
            const float a = (used ? 0.75f : 0.25f) * (playing ? 1.33f : (c < lastCell && running ? 0.6f : 1.0f));
            lit(g, cell.reduced(isSeq ? 2.0f : 4.0f, 4.0f), col, juce::jmin(1.0f, a));
            if (isSeq)
                dotText(g, juce::String(stepAt[s][c] + 1), cell, 13.0f, juce::Colours::black.withAlpha(0.85f));
        }
    }
    if (running && lastCell >= 0) {
        const float x = GRID_X + ((float)lastCell + 0.5f) * cw;
        g.setColour(TXT.withAlpha(0.5f));
        g.fillRect(x - 1.0f, LANE_Y - 10.0f, 2.0f, 5.0f);
        g.fillRect(x - 1.0f, LANE_Y + 6.0f * LANE_H - 2.0f, 2.0f, 5.0f);
    }

    /* ---- SEQ 1, SEQ 2 */
    static const char *const ASSIGN[3] = {"OSC", "SUB 1", "SUB 2"};
    static const int ASSIGN_P[2][3] = {{P_A1_OSC, P_A1_SUB1, P_A1_SUB2}, {P_A2_OSC, P_A2_SUB1, P_A2_SUB2}};
    for (int s = 0; s < 2; s++) {
        const juce::Colour col = seqCol(s);
        frame(g, {SF_X[s], BF_Y, SF_W[s], BF_H}, "SEQ " + juce::String(s + 1), col);
        dotText(g, "ASSIGN", {SF_X[s] + 24.0f, BF_Y + 30.0f, 110.0f, 16.0f}, 11.0f, DIM, juce::Justification::centredLeft);
        for (int k = 0; k < 3; k++) {
            const bool on = P(ASSIGN_P[s][k]) != 0;
            box(g, rect(H_ASSIGN, s, k), col, on, over(H_ASSIGN, s, k));
            dotText(g, ASSIGN[k], rect(H_ASSIGN, s, k).reduced(8.0f), 12.0f, col, juce::Justification::centred, on);
        }
        for (int k = 0; k < 4; k++) {
            const float cx = SF_X[s] + 20.0f + (float)k * COL_W;
            const juce::Rectangle<float> colR(cx, BF_Y + 66.0f, COL_W - 8.0f, BF_H - 78.0f);
            const bool here = cur[s] == k && (running || now > 0);
            if (here) box(g, colR, col, rests[s] ? false : true, false, 6.0f);
            const int v = P(stepParam(s, k));
            /* the note it plays (the oscillator's, or its subharmonic's when only the subs are assigned) */
            juce::String note, sub;
            if (P(ASSIGN_P[s][0])) note = noteName(Engine::stepHz(prog, s, k));
            else if (P(ASSIGN_P[s][1]) || P(ASSIGN_P[s][2])) {
                const int sb = P(ASSIGN_P[s][1]) ? 0 : 1;
                const int dv = Engine::subDivider(prog, s, sb, k);
                note = noteName(Engine::stepHz(prog, s, -1) / (float)dv);
                sub = "SUB " + juce::String(sb + 1) + " /" + juce::String(dv);
            } else note = "--";
            dotText(g, note, {cx, BF_Y + 72.0f, COL_W - 8.0f, 28.0f}, 22.0f, col);
            char vb[16];
            paramText(stepParam(s, k), v, vb, sizeof vb);
            dotText(g, sub.isNotEmpty() ? sub : juce::String(vb), {cx, BF_Y + 104.0f, COL_W - 8.0f, 14.0f}, 10.0f, DIM);
            /* the bar: from the middle up or down */
            auto br = rect(H_STEP, s, k);
            g.setColour(col.withAlpha(0.06f));
            g.fillRoundedRectangle(br, 3.0f);
            g.setColour(col.withAlpha(over(H_STEP, s, k) ? 0.5f : 0.25f));
            g.drawRoundedRectangle(br, 3.0f, 1.0f);
            const float mid = br.getCentreY(), hh = br.getHeight() * 0.5f * (float)v / 500.0f;
            g.setColour(DIM.withAlpha(0.5f));
            g.fillRect(br.getX() - 6.0f, mid - 0.5f, br.getWidth() + 12.0f, 1.0f);
            if (std::abs(v) > 2) {
                auto fill = juce::Rectangle<float>(br.getX() + 6.0f, juce::jmin(mid, mid - hh), br.getWidth() - 12.0f, std::abs(hh));
                lit(g, fill, col, here && !rests[s] ? 1.0f : 0.7f);
            }
            /* its chance */
            const int pr = P(stepChance(s, k));
            segKnob(g, rect(H_SPR, s, k), (float)pr / 100.0f, -2.4f, 2.4f, false, col, false);
            const bool restNow = here && rests[s];
            dotText(g, restNow ? "REST" : juce::String(pr) + "%", {cx, BF_Y + 338.0f, COL_W - 8.0f, 14.0f}, 11.0f,
                    restNow ? RED : (pr < 100 ? col : DIM), juce::Justification::centred, true);
        }
    }

    /* ---- SUBHARMONICS: each oscillator and its two, live with the step */
    frame(g, {SF_X[2], BF_Y, SF_W[2], BF_H}, "SUBHARMONICS", TXT);
    for (int o = 0; o < 2; o++) {
        const juce::Colour col = seqCol(o);
        const int st = (running || now > 0) ? cur[o] : -1;
        const float vcoHz = Engine::stepHz(prog, o, st);
        for (int row = 0; row < 3; row++) {
            const float y = BF_Y + 40.0f + (float)o * 166.0f + (float)row * 46.0f;
            const int dv = row == 0 ? 1 : Engine::subDivider(prog, o, row - 1, st);
            const float hz = vcoHz / (float)dv;
            const int lvlP = o ? (row == 0 ? P_VCO2_LVL : row == 1 ? P_SUB21_LVL : P_SUB22_LVL)
                               : (row == 0 ? P_VCO1_LVL : row == 1 ? P_SUB11_LVL : P_SUB12_LVL);
            const bool heard = P(lvlP) > 20;
            dotText(g, row == 0 ? "VCO " + juce::String(o + 1) : "SUB " + juce::String(row), {SF_X[2] + (row ? 48.0f : 24.0f), y + 14.0f, 120.0f, 18.0f}, 13.0f,
                    col, juce::Justification::centredLeft, heard);
            if (row > 0) {
                box(g, rect(H_SUBDIV, o, row - 1), col, false, over(H_SUBDIV, o, row - 1));
                dotText(g, "/" + juce::String(dv), rect(H_SUBDIV, o, row - 1).reduced(6.0f), 15.0f, col);
            }
            dotText(g, noteName(hz), {SF_X[2] + 236.0f, y + 10.0f, 76.0f, 26.0f}, 20.0f, col, juce::Justification::centredLeft, heard);
            dotText(g, hzText(hz), {SF_X[2] + 318.0f, y + 15.0f, 140.0f, 16.0f}, 12.0f, DIM, juce::Justification::centredLeft);
            /* a string as long as its wave: the subharmonic's longer */
            const juce::Rectangle<float> bar(SF_X[2] + 466.0f, y + 20.0f, juce::jmax(8.0f, 180.0f * (float)dv / 16.0f), 6.0f);
            g.setColour(col.withAlpha(0.07f));
            g.fillRoundedRectangle(SF_X[2] + 466.0f, y + 20.0f, 180.0f, 6.0f, 3.0f);
            lit(g, bar, col, heard ? 0.85f : 0.3f);
        }
    }
}
} // namespace ubui
