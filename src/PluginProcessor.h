/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
/* U-BOOT as a plugin (VST3, AU on the Mac, LV2 and CLAP) and a standalone app: the engine (dsp/Engine.h), its
 * parameters for the host (automation, saved with the project), the factory programs and the player's own as the host's
 * programs, MIDI in (notes play both oscillators, transposing the sequences; CC 74), the host's tempo and transport
 * (the HOST clock). A program also keeps the patch cables. The panel's keys come through a small queue. */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Engine.h"
#include "SwtdMidiLearn.h"
#include "Presets.h"
#include "SwtdRemote.h"
#include "../common/SwtdDrag.h"

class UbootProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    UbootProcessor();
    ~UbootProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "U-BOOT"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return ub::NFACTORY + (int)userPrograms.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[p]; }
    int value(int p) const;
    void setValue(int p, int v);

    enum Cmd { C_BUTTON, C_PANIC };
    void command(Cmd c, int v = 0);
    void button(ub::Engine::Button b) { command(C_BUTTON, (int)b); }

    /* the pattern to drag into the DAW, one pass of it (common/SwtdDrag.h): its hits as notes, and the audio when asked
     * for. An engine of its own plays it. On the message thread */
    bool dragTake(swtd::drag::Take &t, bool audio);

    /* the patch cables (message thread) */
    std::vector<ub::Cable> cables() const;
    void setCables(const std::vector<ub::Cable> &c);

    /* what the engine shows (the panel's lights) */
    std::atomic<int> seqStep[2] = {};
    std::atomic<bool> stepRest[2] = {};
    std::atomic<long long> ticks{0};
    std::atomic<int> rhythmCount[4] = {};
    std::atomic<float> led[8] = {};
    std::atomic<float> jack[ub::NOUT] = {};
    std::atomic<float> meter{0.0f}, midiLed{0.0f};
    std::atomic<float> hostBpm{0.0f}, keyOct{0.0f};   /* (the host's tempo, 0: none; where the keyboard stands) */
    juce::MidiKeyboardState keyboardState;
    juce::MidiMessageCollector uiMidi;
    std::atomic<float> uiScale{0.9f};
    std::atomic<int> uiView{0};
    std::atomic<bool> uiScaleSet{false};

    juce::String programName() const;
    void setProgramName(const juce::String &);

    std::vector<ub::Program> userPrograms;
    std::vector<juce::String> userCategories;
    std::vector<juce::File> userFiles;
    static juce::File programFolder();
    void loadUserPrograms();
    void rescanUser()
    {
        auto cur = getProgramName(program);
        loadUserPrograms();
        if (getProgramName(program) != cur)
            for (int i = programCount(); --i >= 0;)
                if (getProgramName(i) == cur) {
                    program = i;
                    break;
                }
        updateHostDisplay(ChangeDetails().withProgramChanged(true));
    }
    int writeProgram(const juce::String &name);
    ub::Program currentProgram() const;
    bool compare = false;
    void setCompare(bool on);
    bool edited() const;
    void loadSound(const ub::Program &p);
    static void programToXml(const ub::Program &p, juce::XmlElement &x);
    static bool programFromXml(const juce::XmlElement &x, ub::Program &p);

private:
    ub::Engine engine;
    juce::RangedAudioParameter *params[ub::NPARAM] = {};
    int16_t sent[ub::NPARAM] = {};
    int program = 0;

    mutable juce::SpinLock progLock;
    ub::Program pending, live;
    std::atomic<bool> pendingSet{false}, cablesSet{false};
    ub::Program editKept;

    struct Command {
        int c, v;
    };
    juce::AbstractFifo fifo{256};
    std::array<Command, 256> cmds;

    void handleMidi(const juce::MidiMessage &m);
    void applyProgram(const ub::Program &p, bool toHost);
    const ub::Program &storedProgram() const;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

public:
    swtd::remote::Remote remote{"U-BOOT", juce::Colour(0xffd8cfbd), this};

private:
    void setupRemote();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UbootProcessor)
};
