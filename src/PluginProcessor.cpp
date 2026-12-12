/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "PluginProcessor.h"
#include "SwtdPresets.h"
#include <algorithm>
#include <cmath>
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "SwtdFolder.h"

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
    seqSnap = FACTORY[0].seq;
    bufSnap = FACTORY[0].buf;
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

/* the phone remote: the knobs that change a patch the most, TRIGGER, RUN, the programs */
void UbootProcessor::setupRemote()
{
    for (auto id : {"fold", "bias", "cutoff", "res", "fmode", "blend"}) remote.addParam(id, nameOf(id), "VOICE");
    for (auto id : {"tempo", "corrupt1", "corrupt2", "range1", "range2", "eg1_dec", "eg2_dec"}) remote.addParam(id, nameOf(id), "SEQ");
    remote.addAction("trigger", "Trigger", "SEQ", [this] { button(Engine::B_TRIGGER); }, swtd::remote::Kind::pad);
    remote.addAction("run", "Run / Stop", "SEQ", [this] { setValue(P_RUN, value(P_RUN) ? 0 : 1); }, swtd::remote::Kind::pad);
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
    q->beginChangeGesture();
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    q->endChangeGesture();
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
    {
        juce::SpinLock::ScopedLockType lock(seqLock);
        seqSnap = p.seq;
        bufSnap = p.buf;
    }
    pendingSet.store(true);
    if (toHost)
        for (int i = 0; i < NPARAM; i++)
            params[i]->setValueNotifyingHost(params[i]->convertTo0to1((float)p.p[i]));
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
    {
        juce::SpinLock::ScopedLockType lock(seqLock);
        p.seq = seqSnap;
        p.buf = bufSnap;
    }
    return p;
}

ub::SeqMem UbootProcessor::seqShown() const
{
    juce::SpinLock::ScopedLockType lock(seqLock);
    return seqSnap;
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

static juce::String memText(const SeqMem &m)
{
    juce::StringArray s;
    for (int q = 0; q < 2; q++) {
        s.add(juce::String(m.bits[q]));
        s.add(juce::String(m.writeOfs[q]));
        for (int i = 0; i < 8; i++) s.add(juce::String(m.cv[q][i]));
    }
    return s.joinIntoString(" ");
}
static void memFrom(const juce::String &t, SeqMem &m)
{
    auto s = juce::StringArray::fromTokens(t, " ", "");
    if (s.size() < 20) return;
    int k = 0;
    for (int q = 0; q < 2; q++) {
        m.bits[q] = (uint8_t)juce::jlimit(0, 255, s[k++].getIntValue());
        m.writeOfs[q] = (int8_t)juce::jlimit(0, 7, s[k++].getIntValue());
        for (int i = 0; i < 8; i++) m.cv[q][i] = (int16_t)juce::jlimit(-1000, 1000, s[k++].getIntValue());
    }
}

void UbootProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 1);
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, (int)p.p[i]);
    x.setAttribute("seq", memText(p.seq));
    x.setAttribute("buffer", memText(p.buf));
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
    memFrom(x.getStringAttribute("seq"), p.seq);
    p.buf = p.seq;
    memFrom(x.getStringAttribute("buffer"), p.buf);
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
        if (auto &f = e.file; auto xml = juce::XmlDocument::parse(f))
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
        {
            juce::SpinLock::ScopedLockType lock(progLock);
            p = pending;
        }
        engine.setProgram(p);
        for (int i = 0; i < NPARAM; i++)
            sent[i] = p.p[i];
        cablesSet.store(false);
    }
    if (cablesSet.exchange(false)) {
        Cable c[NCABLE];
        {
            juce::SpinLock::ScopedLockType lock(progLock);
            std::copy(pending.cab, pending.cab + NCABLE, c);
        }
        engine.setCables(c);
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
            case C_BUTTON: engine.button((Engine::Button)(c.v >> 1), c.v & 1); break;
            case C_TOGGLE: engine.toggleBit(c.v); break;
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
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying() && wrapperType != wrapperType_Standalone;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    engine.host(playing, ppq, bpm);
    uiMidi.removeNextBlockOfMessages(midi, n);
    keyboardState.processNextMidiBuffer(midi, 0, n, true);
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
        playHead[s].store(engine.playHead(s), std::memory_order_relaxed);
        writeHead[s].store(engine.writeHead(s), std::memory_order_relaxed);
        int lr = engine.lenRequest(s);
        if (lr > 0) lenWant[s].store(lr);
    }
    for (int i = 0; i < 6; i++) led[i].store(engine.led(i), std::memory_order_relaxed);
    for (int i = 0; i < NOUT; i++) jack[i].store(engine.jackLevel(i), std::memory_order_relaxed);
    {
        juce::SpinLock::ScopedTryLockType lock(seqLock);
        if (lock.isLocked()) {
            seqSnap = engine.seqMem();
            bufSnap = engine.bufMem();
        }
    }
    midiLed.store(midiLed.load(std::memory_order_relaxed) * 0.85f, std::memory_order_relaxed);
    meter.store(juce::jmax(buffer.getMagnitude(0, 0, n), meter.load() * 0.8f), std::memory_order_relaxed);
}

/* ------------------------------------------------------------------------------ state --- */
void UbootProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("uiView", uiView.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("UBOOTPROGRAM");
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        std::copy(live.cab, live.cab + NCABLE, cur.cab);
    }
    programToXml(cur, *pg);
    copyXmlToBinary(*xml, destData);
}

void UbootProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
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
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    uiView = (int)state.getProperty("uiView", 0);
    apvts.replaceState(state);
    if (hasProg) {
        for (int i = 0; i < NPARAM; i++)
            p.p[i] = (int16_t)value(i);
        applyProgram(p, false);
    }
}

juce::AudioProcessorEditor *UbootProcessor::createEditor() { return new UbootEditor(*this); }
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new UbootProcessor(); }
