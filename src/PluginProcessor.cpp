/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include <algorithm>
#include <cmath>
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id == "vcf_eg"; }

using namespace ub;

/* ------------------------------------------------------------------------------- parameters --- */
juce::AudioProcessorValueTreeState::ParameterLayout UbootProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; p++) {
        const ParamDef &d = PARAMS[p];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                char t[32];
                paramText(p, v, t, sizeof t);
                return juce::String(t);
            })));
    }
    /* FINISH: the console at the end (on unless switched off) */
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"finish", 1}, "Finish", true));
    return layout;
}

UbootProcessor::UbootProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "U-BOOT", createLayout())
{
    for (int p = 0; p < NPARAM; p++)
        params[p] = apvts.getParameter(PARAMS[p].id);
    welcome::firstRun("U-BOOT", winsize::file("U-BOOT").existsAsFile());
    loadUserPrograms();
    live = FACTORY[0];
    applyProgram(FACTORY[0], true);
    setupRemote();
}

void UbootProcessor::loadSound(const Program &p)
{
    compare = false;
    applyProgram(p, true);
    setProgramName(juce::String(p.name));
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

static juce::String nameOf(const char *id)
{
    for (auto &d : PARAMS)
        if (juce::String(d.id) == id) return d.name;
    return id;
}

/* the phone remote: the knobs that change a patch the most, TRIGGER, PLAY, the programs */
void UbootProcessor::setupRemote()
{
    for (auto id : {"cutoff", "res", "vcf_eg", "vcf_dec", "vca_dec", "vco1_freq", "vco2_freq"}) remote.addParam(id, nameOf(id), "VOICE");
    for (auto id : {"tempo", "s1_1", "s1_2", "s1_3", "s1_4", "s2_1", "s2_2", "s2_3", "s2_4", "r1", "r2", "r3", "r4"}) remote.addParam(id, nameOf(id), "SEQ");
    remote.addAction("trigger", "Trigger", "SEQ", [this] { button(Engine::B_TRIGGER_DOWN); button(Engine::B_TRIGGER_UP); }, swtd::remote::Kind::pad);
    remote.addAction("play", "Play / Stop", "SEQ", [this] { setValue(P_PLAY, value(P_PLAY) ? 0 : 1); }, swtd::remote::Kind::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, getCurrentProgram()) + d + n) % n);
                          },
                          [this] { return programName(); });
    remote.start();
}

int UbootProcessor::value(int p) const { return (int)std::lround(params[p]->convertFrom0to1(params[p]->getValue())); }
void UbootProcessor::setValue(int p, int v)
{
    auto *q = params[p];
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}

void UbootProcessor::command(Cmd c, int v)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, v};
    else if (n2 > 0)
        cmds[(size_t)s2] = {(int)c, v};
    fifo.finishedWrite(n1 + n2);
}

/* ------------------------------------------------------------------------------- programs --- */
void UbootProcessor::applyProgram(const Program &p, bool toHost)
{
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = p;
        live = p;
    }
    if (toHost)
        for (int i = 0; i < NPARAM; i++)
            params[i]->setValueNotifyingHost(params[i]->convertTo0to1((float)p.p[i]));
    /* (the parameters first, the flag last: no block takes the new program with the old values) */
    pendingSet.store(true);
}

const Program &UbootProcessor::storedProgram() const
{
    return program < NFACTORY ? FACTORY[program] : userPrograms[(size_t)(program - NFACTORY)];
}

void UbootProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())
        return;
    program = index;
    compare = false;
    applyProgram(storedProgram(), true);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String UbootProcessor::getProgramName(int index)
{
    if (index >= 0 && index < NFACTORY)
        return juce::String(FACTORY[index].name);
    if (index >= NFACTORY && index < programCount())
        return juce::String(userPrograms[(size_t)(index - NFACTORY)].name);
    return {};
}

juce::String UbootProcessor::programName() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live.name);
}
void UbootProcessor::setProgramName(const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live.name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}

Program UbootProcessor::currentProgram() const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live;
    }
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)value(i);
    return p;
}


std::vector<Cable> UbootProcessor::cables() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return std::vector<Cable>(live.cab, live.cab + NCABLE);
}

void UbootProcessor::setCables(const std::vector<Cable> &c)
{
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        for (int i = 0; i < NCABLE; i++) live.cab[i] = i < (int)c.size() ? c[(size_t)i] : Cable{};
        pending.cab[0] = live.cab[0];
        std::copy(live.cab, live.cab + NCABLE, pending.cab);
    }
    cablesSet.store(true);
}

bool UbootProcessor::edited() const
{
    if (program < 0 || program >= programCount())
        return false;
    const Program &s = storedProgram();
    for (int i = 0; i < NPARAM; i++)
        if (value(i) != s.p[i])
            return true;
    return false;
}

void UbootProcessor::setCompare(bool on)
{
    if (on == compare)
        return;
    if (on) {
        editKept = currentProgram();
        compare = true;
        applyProgram(storedProgram(), true);
    } else {
        compare = false;
        applyProgram(editKept, true);
    }
}

juce::File UbootProcessor::programFolder() { return swtd::folder::of("U-BOOT").getChildFile("Programs"); }

void UbootProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 1);
    swtd::reach::mark(x);
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, (int)p.p[i]);
    juce::StringArray c;
    for (auto &k : p.cab)
        if (k.out >= 0 && k.in >= 0) c.add(juce::String(OUT_NAME[k.out]) + ">" + IN_NAME[k.in]);
    x.setAttribute("cables", c.joinIntoString("|"));
}

bool UbootProcessor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, x.getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    int n = 0;
    for (auto &c : juce::StringArray::fromTokens(x.getStringAttribute("cables"), "|", "")) {
        int o = -1, i = -1;
        for (int k = 0; k < NOUT; k++) if (c.upToFirstOccurrenceOf(">", false, false) == OUT_NAME[k]) o = k;
        for (int k = 0; k < NIN; k++) if (c.fromFirstOccurrenceOf(">", false, false) == IN_NAME[k]) i = k;
        if (o >= 0 && i >= 0 && n < NCABLE) p.cab[n++] = Cable{(int8_t)o, (int8_t)i};
    }
    return true;
}

void UbootProcessor::loadUserPrograms()
{
    userPrograms.clear();
    userFiles.clear();
    userCategories.clear();
    for (auto &e : swtd::presets::scan(programFolder(), "*.uboot"))
        if (auto &f = e.file; auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount))
            if (xml->hasTagName("UBOOTPROGRAM")) {
                Program p;
                if (programFromXml(*xml, p)) {
                    userPrograms.push_back(p);
                    userFiles.push_back(f);
                    userCategories.push_back(e.category);
                }
            }
}

int UbootProcessor::writeProgram(const juce::String &name)
{
    auto clean = name.trim().substring(0, NAME_LEN - 1);
    if (clean.isEmpty())
        return -1;
    Program p = currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", clean.toRawUTF8());
    juce::XmlElement xml("UBOOTPROGRAM");
    programToXml(p, xml);
    auto folder = programFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".uboot")))
        return -1;
    setProgramName(clean);
    loadUserPrograms();
    for (size_t i = 0; i < userPrograms.size(); i++)
        if (juce::String(userPrograms[i].name) == clean) {
            program = NFACTORY + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ------------------------------------------------------------------------------- the block --- */
bool UbootProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void UbootProcessor::prepareToPlay(double sampleRate, int)
{
    uiMidi.reset(sampleRate);
    engine.prepare(sampleRate);
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        cur.cab[0] = live.cab[0];
        std::copy(live.cab, live.cab + NCABLE, cur.cab);
        pending = cur;
    }
    pendingSet.store(true);
}

void UbootProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, false))
        return;
    if (m.isNoteOn()) {
        engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
        midiLed.store(1.0f, std::memory_order_relaxed);
    }
    else if (m.isNoteOff())
        engine.noteOff(m.getNoteNumber());
    else if (m.isController()) {
        const int cc = m.getControllerNumber();
        const float v = (float)m.getControllerValue() / 127.0f;
        switch (cc) {
        case 74: engine.cutoffCC(v); break;   /* (the cutoff moved round its knob, never held) */
        case 120: engine.panic(); break;
        case 121: engine.cutoffCC(0.5f); break;
        case 123: engine.allOff(); break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allOff();
}

void UbootProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    float *L = buffer.getWritePointer(0), *R = buffer.getWritePointer(buffer.getNumChannels() > 1 ? 1 : 0);

    if (pendingSet.exchange(false)) {
        Program p;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                p = pending;
                got = true;
            }
        }
        if (!got)
            pendingSet.store(true);                              /* busy: the next block */
        else {
            engine.setProgram(p);
            for (int i = 0; i < NPARAM; i++)
                sent[i] = p.p[i];
            cablesSet.store(false);
        }
    }
    if (cablesSet.exchange(false)) {
        Cable c[NCABLE];
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                std::copy(pending.cab, pending.cab + NCABLE, c);
                got = true;
            }
        }
        if (got)
            engine.setCables(c);
        else
            cablesSet.store(true);                              /* busy: the next block */
    }
    for (int i = 0; i < NPARAM; i++) {
        int v = (int)std::lround(params[i]->convertFrom0to1(params[i]->getValue()));
        if (v != sent[i]) {
            engine.setParam(i, v);
            sent[i] = (int16_t)v;
        }
    }
    engine.setFinish(apvts.getRawParameterValue("finish")->load() > 0.5f);
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            switch (c.c) {
            case C_BUTTON: engine.button((Engine::Button)c.v); break;
            case C_PANIC: engine.panic(); break;
            default: break;
            }
        };
        for (int i = 0; i < n1; i++) run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++) run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm.store((float)bpm, std::memory_order_relaxed); }
            playing = pos->getIsPlaying() && wrapperType != wrapperType_Standalone;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    engine.host(playing, ppq, bpm);
    uiMidi.removeNextBlockOfMessages(midi, n);
    int done = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            engine.render(L + done, R + done, at - done);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        engine.render(L + done, R + done, n - done);
    if (buffer.getNumChannels() > 1 && R == L)
        buffer.copyFrom(1, 0, L, n);

    for (int s = 0; s < 2; s++) {
        seqStep[s].store(engine.seqStep(s), std::memory_order_relaxed);
        stepRest[s].store(engine.stepRests(s), std::memory_order_relaxed);
    }
    ticks.store(engine.ticks(), std::memory_order_relaxed);
    keyOct.store(engine.keyOct(), std::memory_order_relaxed);
    for (int r = 0; r < 4; r++) rhythmCount[r].store(engine.rhythmCount(r), std::memory_order_relaxed);
    for (int i = 0; i < 8; i++) led[i].store(engine.led(i), std::memory_order_relaxed);
    for (int i = 0; i < NOUT; i++) jack[i].store(engine.jackLevel(i), std::memory_order_relaxed);
    midiLed.store(midiLed.load(std::memory_order_relaxed) * 0.85f, std::memory_order_relaxed);
    meter.store(juce::jmax(buffer.getMagnitude(0, 0, n), meter.load() * 0.8f), std::memory_order_relaxed);
}

/* --------------------------------------------------------------- the pattern into the DAW --- */
bool UbootProcessor::dragTake(swtd::drag::Take &t, bool audio)
{
    Program p = currentProgram();
    static const double DIV[NCLOCK] = {0.0, 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0};
    double bpm = hostBpm.load();
    if (bpm < 20.0 || bpm > 999.0) bpm = 120.0;
    if (p.p[P_CLOCK] == CK_INT) {
        /* its own TEMPO: a pulse a quarter, a fast one an eighth or a sixteenth, so the notes lie on the DAW's grid */
        bpm = tempoBpm(p.p[P_TEMPO] * 0.001f);
        const int k = bpm <= 200.0 ? 0 : bpm <= 400.0 ? 1 : 2;
        bpm /= (double)(1 << k);
        p.p[P_CLOCK] = (int16_t)(CK_HOST_4 + k);
    }
    const double pulse = DIV[juce::jlimit(1, NCLOCK - 1, (int)p.p[P_CLOCK])];
    const auto pass = Engine::passOf(p, (int)std::lround(4.0 / pulse), (int)std::lround(64.0 / pulse));
    if (pass.pulses <= 0) return false;

    t.sampleRate = getSampleRate() > 8000.0 ? getSampleRate() : 48000.0;
    t.bpm = bpm;
    t.beats = pass.pulses * pulse;
    t.name = programName();
    t.channel = 1;
    auto e = std::make_unique<Engine>();
    /* (only the notes: the engine at a low rate, it is there at once) */
    const double rate = audio ? t.sampleRate : 12000.0;
    e->prepare(rate);
    e->setProgram(p);
    e->setFinish(apvts.getRawParameterValue("finish")->load() > 0.5f);
    e->host(true, 0.0, bpm);
    {   /* the keyboard where it stands now (while it runs a key only transposes) */
        const int key = 60 + (int)std::lround(12.0f * keyOct.load());
        e->noteOn(key, 0.8f);
        e->noteOff(key);
    }
    std::vector<Engine::Hit> hits;
    e->logHits(&hits);
    const long long len = std::max(1LL, (long long)std::llround(t.beats * 60.0 / bpm * rate));
    /* a pattern that comes round is taken the second time: the tails of its end ring on into its start */
    const long long from = pass.whole ? len : 0;
    std::vector<float> l(512), r(512);
    if (audio) t.audio.setSize(2, (int)len);
    for (long long at = 0; at < from + len;) {
        const int n = (int)std::min(512LL, (at < from ? from : from + len) - at);
        const bool keep = audio && at >= from;
        e->host(true, (double)at * bpm / 60.0 / rate, bpm);
        e->render(keep ? t.audio.getWritePointer(0, (int)(at - from)) : l.data(), keep ? t.audio.getWritePointer(1, (int)(at - from)) : r.data(), n);
        at += n;
    }
    if (audio) return t.audio.getMagnitude(0, (int)len) > 1.0e-4f;

    /* the notes: as long as the envelope is heard, at most to the next hit */
    const bool held = p.p[P_EG] != EG_ON;
    const double ring = std::max(0.06, 0.001 * (attackMs(p.p[P_VCA_ATK] * 0.001f) + decayMs(p.p[P_VCA_DEC] * 0.001f) / 3.0)) * bpm / 60.0;
    const double spb = bpm / 60.0 / rate;
    std::vector<std::pair<double, const Engine::Hit *>> in;
    for (auto &h : hits)
        if (h.at >= from - 8 && h.at < from + len - 8) {
            double b = std::max(0.0, (double)(h.at - from) * spb);
            const double grid = std::round(b / pulse) * pulse;
            in.push_back({std::abs(b - grid) * 60.0 / bpm < 0.002 ? grid : b, &h});
        }
    for (size_t i = 0; i < in.size(); i++) {
        const double gap = (i + 1 < in.size() ? in[i + 1].first : t.beats) - in[i].first;
        for (int k = 0; k < in[i].second->n; k++)
            t.notes.push_back({in[i].first, in[i].second->note[k], in[i].second->vel[k], held ? gap : std::min(gap, ring), 0});
    }
    return !t.notes.empty();
}

/* ------------------------------------------------------------------------------ state --- */
void UbootProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("uiView", uiView.load(), nullptr);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("UBOOTPROGRAM");
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        std::copy(live.cab, live.cab + NCABLE, cur.cab);
    }
    programToXml(cur, *pg);
    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, destData);
}

void UbootProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, sizeInBytes), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Program p;
    bool hasProg = false;
    if (auto *pg = xml->getChildByName("UBOOTPROGRAM")) {
        hasProg = programFromXml(*pg, p);
        xml->removeChildElement(pg, true);
    }
    auto state = juce::ValueTree::fromXml(*xml);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
    if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
        const auto want = state.getProperty("programName").toString();
        if (getProgramName(program) != want)
            for (int i = 0; i < programCount(); i++)
                if (getProgramName(i) == want) {
                    program = i;
                    break;
                }
    }
    state.removeProperty("programName", nullptr);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    uiView = (int)state.getProperty("uiView", 0);
    midiLearn.load(state, *this);
    apvts.replaceState(state);
    if (hasProg) {
        for (int i = 0; i < NPARAM; i++)
            p.p[i] = (int16_t)value(i);
        applyProgram(p, false);
    }
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<swtdkeep::Face> r0;
    juce::SharedResourcePointer<rvui::UiResources> r1;
};

} // namespace

juce::AudioProcessorEditor *UbootProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new UbootEditor(*this); }
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new UbootProcessor(); }
