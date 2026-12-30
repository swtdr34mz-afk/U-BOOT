/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* The editor: the polyrhythmic subharmonic synth's panel as it stands on a desk - the two oscillators with their
 * subharmonics and wave toggles across the top, the two four-step sequencers below them, the four rhythm
 * generators with their routing pads, filter and envelopes on the right, and the 32-point patch bay at the far right,
 * with cables to pull from any output to any input. Black powder coat between walnut cheeks, coral and sage silicone
 * pads, red lights. Under it: the name, the program window and keys, SETTINGS, PHONE, ?.
 * 2080 x 860, scaled to the window: drag the corner. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "ui/EditView.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, shared by the windows of this plugin */

class UbootPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 2080, H = 860;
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

    /* the EDIT view over the panel (the keys under it stay); EDIT / PANEL switches */
    std::unique_ptr<ubui::EditView> edit;
    void setView(int v);
    std::function<void()> onView;
    std::vector<juce::Component::SafePointer<juce::Component>> hiddenForEdit;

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
    std::unique_ptr<swtd::drag::Key> dragWav, dragMidi;   /* the pattern dragged out into the DAW */
    std::vector<Live *> live;
    juce::Image background;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;   /* (kept while the plugin is loaded) */
    bool keptTried = false;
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
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UbootEditor)
};
