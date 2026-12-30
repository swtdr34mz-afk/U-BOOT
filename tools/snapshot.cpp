/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing. First it right-clicks (and
 * right-drags) every control: no parameter may change (a right click is the host's menu, never a value). Last it
 * drags every knob up with the left button: each must move its parameter (VOLUME, the one continuous one, too).
 *   UbootShot out.png [scale] [program] [display page] [line] */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdlib>
#include <cstring>
#include "SwtdWelcome.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int prog = argc > 3 ? std::atoi(argv[3]) : 0;
    UbootProcessor proc;
    proc.setCurrentProgram(prog);
    proc.uiScale = 1.0f;
    {
        /* the processor as a host drives it: prepare, blocks with notes, its state out and back in */
        proc.setPlayConfigDetails(2, 2, 48000.0, 512);
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        float peak = 0.0f;
        if (std::getenv("UBOOT_MUTATE")) { proc.setValue(ub::P_PLAY, 1); proc.setValue(ub::P_TEMPO, 900); proc.setCables({ub::Cable{(int8_t)ub::O_SEQ1, (int8_t)ub::I_CUTOFF}, ub::Cable{(int8_t)ub::O_VCF_EG, (int8_t)ub::I_VCO2_PWM}}); }
        for (int b = 0; b < 200; b++) {
            juce::MidiBuffer m;
            if (b == 2)
                for (int n : {48, 55, 60, 64})
                    m.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8)100), 10);
            if (b == 190)
                for (int n : {48, 55, 60, 64})
                    m.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            buf.clear();
            proc.processBlock(buf, m);
            peak = juce::jmax(peak, buf.getMagnitude(0, 512));
        }
        juce::MemoryBlock st;
        proc.getStateInformation(st);
        proc.setStateInformation(st.getData(), (int)st.getSize());
        std::printf("processed: peak %.3f, state %d bytes\n", peak, (int)st.getSize());
        {   /* the saved state keeps the knobs and the cables: write, read back into a fresh instance, compare */
            UbootProcessor q;
            q.setStateInformation(st.getData(), (int)st.getSize());
            auto a = proc.currentProgram(), b = q.currentProgram();
            auto ca = proc.cables(), cb = q.cables();
            bool same = ca.size() == cb.size();
            for (size_t i = 0; i < ca.size(); i++) same = same && ca[i].out == cb[i].out && ca[i].in == cb[i].in;
            for (int i = 0; i < ub::NPARAM; i++) same = same && a.p[i] == b.p[i];
            std::printf("state round trip (knobs, cables): %s\n", same ? "ok" : "FAIL");
            if (!same) return 1;
        }
    }
    welcome::seen("U-BOOT");   /* (the picture: the panel, not the welcome card) */
    if (std::getenv("UBOOT_DRAG")) {             /* UBOOT_DRAG=1: every factory pattern as MIDI and WAV */
        bool ok = true;
        for (int i = 0; i < ub::NFACTORY; i++) {
            UbootProcessor q;
            q.setPlayConfigDetails(0, 2, 48000.0, 512);
            q.prepareToPlay(48000.0, 512);
            q.setCurrentProgram(i);
            juce::AudioBuffer<float> buf(2, 512);
            juce::MidiBuffer none;
            q.processBlock(buf, none);
            swtd::drag::Take m, w;
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            const bool a = q.dragTake(m, false);
            const double t1 = juce::Time::getMillisecondCounterHiRes();
            const bool b = q.dragTake(w, true);
            const double t2 = juce::Time::getMillisecondCounterHiRes();
            bool good = a && b && std::abs(m.beats - w.beats) < 1e-9 && std::abs(w.audio.getNumSamples() - w.beats * 60.0 / w.bpm * 48000.0) <= 1.0;
            for (auto &n : m.notes) good = good && n.beat >= 0.0 && n.len > 0.0 && n.beat + n.len <= m.beats + 1e-6;
            good = good && swtd::drag::writeMidi(juce::File("/tmp/ub-drag.mid"), m) && swtd::drag::writeWav(juce::File("/tmp/ub-drag.wav"), w);
            std::printf("drag %-20s %5.1f beats at %5.1f, %3d notes (%.0f ms), peak %.2f (%.0f ms): %s\n", m.name.toRawUTF8(), m.beats, m.bpm, (int)m.notes.size(), t1 - t0,
                        b ? w.audio.getMagnitude(0, w.audio.getNumSamples()) : 0.0f, t2 - t1, good ? "ok" : "FAIL");
            ok = ok && good;
        }
        if (!ok) return 1;
    }
    if (auto *v = std::getenv("UBOOT_VIEW")) proc.uiView = std::atoi(v);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(UbootPanel::W, UbootPanel::H);
    for (auto *c : ed->getChildren())             /* (the live parts: their state, as the timer would) */
        for (auto *k : c->getChildren())
            if (auto *lv = dynamic_cast<UbootPanel::Live *>(k))
                lv->poll();
    if (std::getenv("UBOOT_NOMENU") == nullptr) {   /* (the right clicks open menus: a display needed) */
        auto values = [&proc] {
            std::vector<float> v;
            for (auto *p : proc.getParameters())
                v.push_back(p->getValue());
            return v;
        };
        auto before = values();
        int n = 0;
        auto right = juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier);
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren()) {
                if (!k->isVisible() || dynamic_cast<UbootPanel::Live *>(k) == nullptr)
                    continue;
                auto mid = k->getLocalBounds().getCentre().toFloat();
                auto t = juce::Time::getCurrentTime();
                juce::MouseEvent down(src, mid, right, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, false);
                juce::MouseEvent drag(src, mid.translated(0.0f, -80.0f), right, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, true);
                k->mouseDown(down);
                k->mouseDrag(drag);
                k->mouseUp(drag);
                n++;
            }
        auto after = values();
        int changed = 0;
        for (size_t i = 0; i < before.size(); i++)
            if (before[i] != after[i]) {
                std::printf("FAIL: a right click changed %s\n", proc.getParameters()[(int)i]->getName(40).toRawUTF8());
                changed++;
            }
        std::printf("right clicks on %d controls: %d parameters changed\n", n, changed);
        if (changed)
            return 1;
    }
    {   /* the EDIT view's controls: none overlaps another, none leaves the view */
        auto lay = ubui::EditView::layout();
        int bad = 0;
        for (size_t i = 0; i < lay.size(); i++) {
            if (!juce::Rectangle<float>(0.0f, 0.0f, (float)ubui::EditView::W, (float)ubui::EditView::H).contains(lay[i].first)) { std::printf("EDIT: %s outside\n", lay[i].second.toRawUTF8()); bad++; }
            for (size_t j = i + 1; j < lay.size(); j++)
                if (lay[i].first.intersects(lay[j].first)) { std::printf("EDIT: %s overlaps %s\n", lay[i].second.toRawUTF8(), lay[j].second.toRawUTF8()); bad++; }
        }
        std::printf("EDIT layout: %d problems\n", bad);
        if (bad) return 1;
    }
    if (proc.uiView.load() == 1) {   /* the EDIT view: drawn anew only when something changed, the panel's parts under it gone */
        UbootPanel *pan = nullptr;
        for (auto *c : ed->getChildren())
            if (auto *pp = dynamic_cast<UbootPanel *>(c)) pan = pp;
        int bad = 0;
        if (pan != nullptr && pan->edit != nullptr) {
            for (auto *c : pan->getChildren())
                if (c != pan->edit.get() && c->isVisible() && c->getY() < ubui::EditView::H) bad++;
            (void)ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
            const int r0 = pan->edit->renders;
            (void)ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
            (void)ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
            if (pan->edit->renders != r0) bad++;
            proc.setValue(ub::P_R1_PR, proc.value(ub::P_R1_PR) == 100 ? 50 : 100);
            (void)ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
            if (pan->edit->renders != r0 + 1) bad++;
            proc.setValue(ub::P_R1_PR, 100);
        } else bad++;
        std::printf("EDIT repaint: %d problems\n", bad);
        if (bad) return 1;
    }
    if (std::getenv("UBOOT_TIME") != nullptr) {   /* how long a full picture takes (the EDIT view repaints live) */
        for (int k = 0; k < 4; k++) {
            if (k == 3) proc.setValue(0, proc.value(0) == 0 ? 1 : 0);   /* (the last one: something changed) */
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            auto im = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
            std::printf("paint %.1f ms\n", juce::Time::getMillisecondCounterHiRes() - t0);
        }
    }
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    if (std::getenv("UBOOT_BENCH")) {   /* (the GUI's cost: a whole frame, a knob turned, at this scale) */
        auto ms = [](auto f, int n) { auto t0 = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < n; i++) f(); return (juce::Time::getMillisecondCounterHiRes() - t0) / n; };
        double whole = ms([&] { ed->createComponentSnapshot(ed->getLocalBounds(), true, scale); }, 10);
        juce::Component *knob = nullptr;
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren())
                if (knob == nullptr && k->isVisible() && k->getWidth() > 40 && dynamic_cast<UbootPanel::Live *>(k) != nullptr)
                    knob = k;
        double one = knob ? ms([&] { ed->createComponentSnapshot(knob->getBoundsInParent(), true, scale); }, 200) : -1.0;
        std::printf("bench: whole frame %.2f ms, one knob %.3f ms (scale %.1f)\n", whole, one, scale);
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    {
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto left = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);
        auto *vol = proc.apvts.getParameter("volume");
        vol->setValueNotifyingHost(0.5f);
        int n = 0;
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren()) {
                if (!k->isVisible() || juce::String(typeid(*k).name()).indexOf("Knob") < 0)
                    continue;
                auto mid = k->getLocalBounds().getCentre().toFloat();
                auto t = juce::Time::getCurrentTime();
                juce::MouseEvent down(src, mid, left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, false);
                juce::MouseEvent drag(src, mid.translated(0.0f, -40.0f), left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, true);
                k->mouseDown(down);
                k->mouseDrag(drag);
                k->mouseUp(drag);
                n++;
            }
        std::printf("left drags on %d knobs: VOLUME %.2f (from 0.50)\n", n, vol->getValue());
        if (vol->getValue() <= 0.5f) {
            std::printf("FAIL: the VOLUME knob does not turn\n");
            return 1;
        }
    }
    {   /* a cable pulled with the mouse from SEQ 1's output to the CUTOFF input, then pulled out of it again */
        UbootPanel *pn = nullptr;
        for (auto *c : ed->getChildren())
            if (auto *p = dynamic_cast<UbootPanel *>(c)) pn = p;
        juce::Component *from = nullptr, *to = nullptr;
        for (auto &j : pn->jacks) {
            if (j.out && j.index == ub::O_SEQ1) from = j.c;
            if (!j.out && j.index == ub::I_CUTOFF) to = j.c;
        }
        auto has = [&proc] {
            for (auto &c : proc.cables())
                if (c.out == ub::O_SEQ1 && c.in == ub::I_CUTOFF) return true;
            return false;
        };
        auto pull = [](juce::Component *a, juce::Point<float> toPanel, juce::Component *panel) {
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            auto left = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);
            auto t = juce::Time::getCurrentTime();
            auto mid = a->getLocalBounds().getCentre().toFloat();
            auto end = a->getLocalPoint(panel, toPanel);
            juce::MouseEvent down(src, mid, left, 0.0f, 0, 0, 0, 0, a, a, t, mid, t, 1, false);
            juce::MouseEvent half(src, (mid + end) * 0.5f, left, 0.0f, 0, 0, 0, 0, a, a, t, mid, t, 1, true);
            juce::MouseEvent drag(src, end, left, 0.0f, 0, 0, 0, 0, a, a, t, mid, t, 1, true);
            a->mouseDown(down);
            a->mouseDrag(half);
            a->mouseDrag(drag);
            a->mouseUp(drag);
        };
        if (from == nullptr || to == nullptr) { std::printf("FAIL: jacks not found\n"); return 1; }
        proc.setCables({});
        pull(from, to->getBounds().getCentre().toFloat(), pn);
        bool in = has();
        pull(to, juce::Point<float>(40.0f, 40.0f), pn);
        bool out = !has();
        std::printf("cable dragged SEQ 1 > CUTOFF: %s, pulled out again: %s\n", in ? "ok" : "FAIL", out ? "ok" : "FAIL");
        if (!in || !out) return 1;
    }
    ed.reset();
    return 0;
}
