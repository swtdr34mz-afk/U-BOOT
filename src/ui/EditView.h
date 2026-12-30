/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* The EDIT view: what the panel only lets you hear, in the open.
 *  - RHYTHM: the four rhythm generators as lanes over 32 clock pulses - where each one fires, and below them where
 *    the two sequencers really step (OR / XOR applied), the step each lands on written in; the pulse now playing is
 *    lit. Per rhythm: its divider (drag), its chance (a pulse that fails is dropped), which sequencers it clocks.
 *  - SEQ 1, SEQ 2: the four steps as bars to drag, each with the note it plays (through SEQ OCT and QUANTIZE) and its
 *    chance (a step that fails rests: the sequencer moves on, the envelopes stay quiet); SEQ ASSIGN on top.
 *  - SUBHARMONICS: each oscillator and its two subharmonics as notes and Hz, live with the step, their dividers to drag.
 * Drag up/down (Shift: fine), the wheel works too, double click: back to the default. */
#pragma once
#include "../PluginProcessor.h"

namespace ubui
{
class EditView : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 2080, H = 790;
    explicit EditView(UbootProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    void visibilityChanged() override
    {
        if (isVisible()) { startTimerHz(30); shownSig = 0; repaint(); }
        else { stopTimer(); img = {}; }
    }

    /* what is where (also for the layout check) */
    enum What { H_NONE, H_RDIV, H_RPR, H_ROUTE, H_LOGIC, H_OCT, H_QUANT, H_PLAY, H_RESET, H_ASSIGN, H_STEP, H_SPR, H_SUBDIV };
    struct Where {
        What what = H_NONE;
        int a = 0, b = 0;
    };
    Where at(juce::Point<float> q) const;
    static juce::Rectangle<float> rect(What w, int a = 0, int b = 0);
    /* every control's box and name (the snapshot tool checks that none overlaps another) */
    static std::vector<std::pair<juce::Rectangle<float>, juce::String>> layout();
    int renders = 0;                         /* (how often the picture was drawn anew: the snapshot tool checks it) */

private:
    /* the view is drawn into a picture and only drawn again when something it shows changed (checked 30 times a
       second): a drag, the hover, a step moving - many mouse moves between two checks cost one picture */
    void timerCallback() override
    {
        if (signature() != shownSig) repaint();
    }
    uint64_t signature() const;
    void render(juce::Graphics &);
    juce::Image img;
    float imgScale = 0.0f;
    uint64_t shownSig = 0;
    int paramOf(const Where &w) const;
    void nudge(const Where &w, int by);
    void dragTo(int p, int v);
    UbootProcessor &proc;
    std::unique_ptr<swtd::drag::Key> dragWav, dragMidi;   /* the pattern dragged out into the DAW */
    struct Drag {
        Where w;
        int start = 0;
        float y0 = 0.0f;
        bool on = false;
    } drag;
};
} // namespace ubui
