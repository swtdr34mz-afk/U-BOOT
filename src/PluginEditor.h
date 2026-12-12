/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* The editor: the generative synth's panel as it stands on a desk, laid out as on the instrument it is modelled on -
 * the two oscillators and the mixer top left, the wave folder over the filter, BLEND and VOLUME, the sequencers'
 * transport and their sixteen bits below, the envelopes, and the 32-point patch bay down the right, with cables to
 * pull from any output to any input. Forest-black powder coat between walnut cheeks, ivory and khaki fluted knobs that
 * turn as a whole, red and green bit lights. Under it: the name, the program window and keys, SETTINGS, PHONE, ?.
 * 1900 x 880, scaled to the window: drag the corner. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"

class UbootPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 2104, H = 860;
    explicit UbootPanel(UbootProcessor &);
    ~UbootPanel() override;
    void paint(juce::Graphics &) override;
    void paintOverChildren(juce::Graphics &) override;
    UbootProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();

    int shownParam = -1;                        /* a parameter in hand (-1: none) */
    double shownAt = 0.0;
    juce::String message;
    double messageAt = 0.0;
    void touch(int p);
    void say(const juce::String &m);
    juce::String windowText() const;
    void programMenu(juce::Rectangle<int> screen);
    void settingsMenu(juce::Rectangle<int> screen);
    void writeDialog();
    void stepProgram(int d);
    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    void redrawPanel()
    {
        background = juce::Image();
        repaint();
    }
    juce::Rectangle<float> phoneArea() const { return phoneR; }

    /* what the bits show for a moment instead of the sequences: 1 the scale, 2 / 3 SEQ1 / SEQ2's length, 4 saved */
    int overlay = 0;
    double overlayUntil = 0.0;
    void showOverlay(int what, double ms = 1400.0);

    /* the patch cables: their jacks (out: true for an output), one being pulled */
    struct JackRef {
        juce::Component *c = nullptr;
        bool out = false;
        int index = -1;
    };
    std::vector<JackRef> jacks;
    juce::Point<float> jackCentre(bool out, int index) const;
    int dragOut = -1, dragIn = -1;               /* the cable in hand: from this output (or to this input) */
    juce::Point<float> dragAt;
    void cableDown(bool out, int index);
    void cableDrag(juce::Point<float> panelPos);
    void cableUp(juce::Point<float> panelPos);
    void cableMenu(bool out, int index);
    std::vector<ub::Cable> cablesShown;

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);
    void paintCable(juce::Graphics &, juce::Point<float> a, juce::Point<float> b, juce::Colour c, int seed, bool plugA, bool plugB) const;
    rvui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    swtd::ParamWatch watch;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    juce::Rectangle<float> phoneR;
    std::unique_ptr<juce::Timer> holdTimer;
public:
    template <class T, class... A> T *add(A &&...a);
};

class UbootEditor : public juce::AudioProcessorEditor
{
public:
    explicit UbootEditor(UbootProcessor &);
    ~UbootEditor() override;
    void resized() override;
    void placeHelp();
    bool sized = false;

private:
    UbootProcessor &proc;
    juce::SharedResourcePointer<rvui::UiResources> resources;
    UbootPanel panel;
    szoom::Driver zoom{*this, panel, (float)UbootPanel::W, (float)UbootPanel::H, rvui::col::legend, rvui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "uboot", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"uboot"};
    std::unique_ptr<welcome::Card> welcomeCard;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UbootEditor)
};
