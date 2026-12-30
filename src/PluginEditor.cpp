/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include <cstdlib>
#include <map>
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "BinaryData.h"
#include "ui/FlutedKnob.h"
#include "ui/Keys.h"
#include "../common/SwtdToggle.h"
#include "../common/SwtdPicture.h"

using namespace rvui;
using namespace ub;
using Panel = UbootPanel;

namespace
{
constexpr float PI = 3.14159265f;
constexpr float LG = 1.0f;                      /* (the legends' print factor: one place for all of them) */
inline float deg(float d) { return d * PI / 180.0f; }
/* the panel as on the instrument it is modelled on (measured from a top-view photo): inner width : height = 2.33 : 1,
 * the walnut cheeks either side; everything placed by its fraction of the panel (u across the inner panel, v down) */
constexpr float CHEEK = 36, IW = 2008, PH = 860;
inline float X(float u) { return CHEEK + u * IW; }
inline float Y(float v) { return v * PH; }
/* the light at a point of the panel: the room's dimness there (as paintBackground lays it over the panel), the
 * lamp's direction (it hangs up to the left of the instrument) and how far it is */
inline mknob::Light lightAt(float x, float y)
{
    mknob::Light l;
    const float cx = X(0.36f), cy = Y(0.42f), rad = std::hypot(X(1.02f) - cx, Y(1.1f) - cy);
    const float t = std::hypot(x - cx, y - cy) / rad;
    const float v = t < 0.45f ? 0.08f * t / 0.45f : 0.08f + (0.55f - 0.08f) * juce::jmin(1.0f, (t - 0.45f) / 0.55f);
    const float top = y < Y(0.16f) ? 0.22f * (1.0f - y / Y(0.16f)) : 0.0f;
    const float bot = y > Y(0.86f) ? 0.25f * (y - Y(0.86f)) / (PH - Y(0.86f)) : 0.0f;
    l.dark = 1.0f - (1.0f - v) * (1.0f - top) * (1.0f - bot);
    const float lampX = X(-0.15f), lampY = -700.0f, dx = lampX - x, dy = lampY - y;
    l.lamp = std::atan2(dx, -dy);
    l.dist = juce::jlimit(0.6f, 1.6f, std::hypot(dx, dy) / (PH * 1.4f));
    return l;
}
/* the sizes: the big knobs' skirt (the oscillators' FREQ, TEMPO, filter and amplifier), the middle ones (the
 * subharmonics, the levels), the small ones (the steps, the rhythms) */
constexpr float DB = 106, DM = 82, DS = 40;
/* the patch bay's grid as printed: (in: index into In, out: -1 - index into Out) */
const int GRID[8][4] = {
    {I_VCO1, I_VCO1_SUB, I_VCO1_PWM, -1 - O_VCA},
    {-1 - O_VCO1, -1 - O_SUB11, -1 - O_SUB12, I_VCA},
    {I_VCO2, I_VCO2_SUB, I_VCO2_PWM, -1 - O_VCA_EG},
    {-1 - O_VCO2, -1 - O_SUB21, -1 - O_SUB22, I_CUTOFF},
    {I_PLAY, I_RESET, I_TRIGGER, -1 - O_VCF_EG},
    {I_R1, I_R2, I_R3, I_R4},
    {-1 - O_SEQ1, -1 - O_SEQ1_CLK, -1 - O_SEQ2, -1 - O_SEQ2_CLK},
    {I_MIDI, I_CLOCK, -1 - O_CLOCK, -1 - O_TRIGGER},
};
/* every knob: where it stands (measured from the instrument), its size (0 big, 1 middle, 2 small), its print;
 * scale: 0 a ring with a few ticks, 1 a crown of fine ticks, 2 a ring with sixteen, 3 a crown (middle size), 4 short
 * spokes, 5 a dial (a ring of spokes) */
struct KnobAt {
    int p;
    float u, v;
    int size;
    const char *name, *lo, *hi;
    int scale;
};
constexpr float SU[4] = {0.0412f, 0.1029f, 0.1652f, 0.2280f};          /* the steps' and rhythms' columns */
const KnobAt KNOBS[] = {
    {P_S1_1, SU[0], 0.1318f, 2, "STEP 1", "", "", 4}, {P_S1_2, SU[1], 0.1318f, 2, "STEP 2", "", "", 4},
    {P_S1_3, SU[2], 0.1318f, 2, "STEP 3", "", "", 4}, {P_S1_4, SU[3], 0.1318f, 2, "STEP 4", "", "", 4},
    {P_S2_1, SU[0], 0.3227f, 2, "STEP 1", "", "", 4}, {P_S2_2, SU[1], 0.3227f, 2, "STEP 2", "", "", 4},
    {P_S2_3, SU[2], 0.3227f, 2, "STEP 3", "", "", 4}, {P_S2_4, SU[3], 0.3227f, 2, "STEP 4", "", "", 4},
    {P_R1, SU[0], 0.5135f, 2, "RHYTHM 1", "", "", 5}, {P_R2, SU[1], 0.5135f, 2, "RHYTHM 2", "", "", 5},
    {P_R3, SU[2], 0.5135f, 2, "RHYTHM 3", "", "", 5}, {P_R4, SU[3], 0.5135f, 2, "RHYTHM 4", "", "", 5},
    {P_TEMPO, 0.0607f, 0.8461f, 0, "TEMPO", "", "", 0},
    {P_VCO1_FREQ, 0.3509f, 0.1933f, 0, "VCO 1 FREQ", "", "", 0},
    {P_VCO2_FREQ, 0.5330f, 0.1933f, 0, "VCO 2 FREQ", "", "", 0},
    {P_SUB11_DIV, 0.3050f, 0.3966f, 1, "SUB 1 FREQ", "", "", 2}, {P_SUB12_DIV, 0.3968f, 0.3966f, 1, "SUB 2 FREQ", "", "", 2},
    {P_SUB21_DIV, 0.4881f, 0.3966f, 1, "SUB 1 FREQ", "", "", 2}, {P_SUB22_DIV, 0.5794f, 0.3966f, 1, "SUB 2 FREQ", "", "", 2},
    {P_VCO1_LVL, 0.3446f, 0.6675f, 1, "VCO 1 LEVEL", "", "", 3}, {P_VCO2_LVL, 0.5288f, 0.6675f, 1, "VCO 2 LEVEL", "", "", 3},
    {P_SUB11_LVL, 0.2987f, 0.8461f, 1, "SUB 1 LEVEL", "", "", 3}, {P_SUB12_LVL, 0.3916f, 0.8461f, 1, "SUB 2 LEVEL", "", "", 3},
    {P_SUB21_LVL, 0.4839f, 0.8461f, 1, "SUB 1 LEVEL", "", "", 3}, {P_SUB22_LVL, 0.5789f, 0.8461f, 1, "SUB 2 LEVEL", "", "", 3},
    {P_CUTOFF, 0.6718f, 0.1318f, 0, "CUTOFF", "", "", 1}, {P_VOLUME, 0.7704f, 0.1318f, 0, "VOLUME", "", "", 1},
    {P_RES, 0.6718f, 0.3719f, 0, "RESONANCE", "", "", 1}, {P_VCF_EG, 0.7704f, 0.3719f, 0, "VCF EG AMT", "(-)", "(+)", 1},
    {P_VCF_ATK, 0.6718f, 0.6059f, 0, "VCF ATTACK", "", "", 1}, {P_VCF_DEC, 0.7704f, 0.6059f, 0, "VCF DECAY", "", "", 1},
    {P_VCA_ATK, 0.6718f, 0.8399f, 0, "VCA ATTACK", "", "", 1}, {P_VCA_DEC, 0.7704f, 0.8399f, 0, "VCA DECAY", "", "", 1},
    {P_SPACE, 0.3367f, 0.9302f, 2, "SPACE", "", "", 6},           /* (U-BOOT's own: the reverb, in the bottom strip under the SUB LEVELs) */
};
/* the centre column (SEQ OCT, QUANTIZE and their lights), the patch bay */
constexpr float UC = 0.4422f;
constexpr float OCTV[3] = {0.1342f, 0.1724f, 0.2106f}, QV[4] = {0.4791f, 0.5172f, 0.5554f, 0.5936f};
constexpr float PBU[4] = {0.8348f, 0.8792f, 0.9235f, 0.9673f};
constexpr float PBV[8] = {0.1379f, 0.2426f, 0.3473f, 0.4520f, 0.5567f, 0.6613f, 0.7599f, 0.8645f};
/* the keys' colours: a dusty coral and a pale sage (the original's pink and grey-green, a shade warmer) */
constexpr juce::uint32 CORAL = 0xffe58a86, SAGE = 0xffb2c2b8;

/* the cables' colours: as patch cables come, a little faded */
const juce::uint32 CABLE_COL[] = {0xffd2372a, 0xffe7b52c, 0xff2f6fc2, 0xff3c9a4c, 0xffe0762a, 0xffd8d4cc, 0xff8d4fb0, 0xff2a2a2c};

/* NIGHT: the studio dark, one warm desk lamp up to the left of the synth. Its light falls on everything alike - steel,
 * print, knobs, switches, jacks - so they sit in one picture; what glows by itself (the LEDs, the program window) is
 * drawn after it, untouched. lum: how much of the lamp a point of the panel gets (0..1) */
bool nightLook = false;   /* (tried 11.12.2026, not wanted: the calm palette instead) */
inline float lampAt(float x, float y)
{
    const float cx = 600.0f, cy = 330.0f, R = 600.0f;                /* (the pool of light under the shade) */
    const float dx = (x - cx) / R, dy = (y - cy) / (R * 0.82f);
    return juce::jlimit(0.0f, 1.0f, 0.06f + 0.97f * std::exp(-(dx * dx + dy * dy)));
}
/* the bulb's colour (linear), what it does to everything it lights */
constexpr float BULB_R = 1.0f, BULB_G = 0.80f, BULB_B = 0.56f;
/* a part drawn under the bulb: painted, then each pixel multiplied by its warm light */
template <class F> void underBulb(juce::Component &c, juce::Graphics &g, F &&paintIt)
{
    if (!nightLook) { paintIt(g); return; }
    const float sc = juce::jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Image im = swtd::picture(juce::Image::ARGB, juce::jmax(1, (int)std::ceil((float)c.getWidth() * sc)), juce::jmax(1, (int)std::ceil((float)c.getHeight() * sc)), true);
    {
        juce::Graphics ig(im);
        ig.addTransform(juce::AffineTransform::scale(sc));
        paintIt(ig);
    }
    juce::Image::BitmapData bd(im, juce::Image::BitmapData::readWrite);
    const float kr = std::pow(BULB_R, 1.0f / 2.2f), kg = std::pow(BULB_G, 1.0f / 2.2f), kb = std::pow(BULB_B, 1.0f / 2.2f);
    for (int y = 0; y < bd.height; y++)
        for (int x = 0; x < bd.width; x++) {
            auto *p = (juce::PixelARGB *)bd.getPixelPointer(x, y);
            p->setARGB(p->getAlpha(), (juce::uint8)(p->getRed() * kr), (juce::uint8)(p->getGreen() * kg), (juce::uint8)(p->getBlue() * kb));
        }
    g.drawImage(im, c.getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p != nullptr)
        swtd::MidiLearn::showMenuFor(c, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a star knob on a parameter: turned as a whole (the rendered knob at its angle); a switch-knob (angles: its printed
 * positions) clicks from one to the next */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &pn, int param, rvart::Tone t, float capD, std::vector<float> positions = {})
        : panel(pn), p(param), tone(t), d(capD), angles(std::move(positions))
    {
        bipolar = PARAMS[p].lo < 0;
    }
    static juce::Rectangle<float> boundsAt(float x, float y, float capD) { const float s = capD + (capD > 60.0f ? 24.0f : 34.0f); return juce::Rectangle<float>(s, s).withCentre({x, y}); }
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().withSizeKeepingCentre(d, d); }
    /* round, as the knob is: a corner of SPACE's square lay on SUB 1 LEVEL */
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({ (float)x, (float)y }) <= (float)getWidth() * 0.5f; }
    float angleNow() const
    {
        const int v = panel.proc.value(p);
        if (!angles.empty()) return deg(angles[(size_t)juce::jlimit(0, (int)angles.size() - 1, v - PARAMS[p].lo)]);
        const float t = (float)(v - PARAMS[p].lo) / (float)(PARAMS[p].hi - PARAMS[p].lo);
        return deg(-150.0f + 300.0f * t);
    }
    /* the knobs: big and middle ones fluted with a spun cap, small ones knurled black plastic (mknob, src/ui/FlutedKnob.cpp) */
    void paint(juce::Graphics &g) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        const auto at = getBoundsInParent().toFloat().getCentre();          /* (where it stands on the panel) */
        const auto light = lightAt(at.x, at.y);
        if (d > 60.0f) mknob::drawBig(g, c, d, angleNow(), (juce::uint32)seed, light);
        else mknob::drawSmall(g, c, d, angleNow(), (juce::uint32)seed, light);
    }
    void poll() override
    {
        int v = panel.proc.value(p);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (rightClick && p == P_SPACE) { spaceMenu(); return; }
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        startY = e.position.y;
        startV = panel.proc.value(p);
        swtd::gestureBegin(panel.proc.param(p));
        panel.touch(p);
    }
    /* SPACE's own menu: the room's size and its colour (no predelay in any of them), then the host's menu */
    void spaceMenu()
    {
        using namespace juce;
        auto choice = [this](int q, const char *const names[], const char *const notes[]) {
            PopupMenu m;
            for (int i = 0; i < 3; i++)
                m.addItem(String(names[i]) + "   " + notes[i], true, panel.proc.value(q) == i, [this, q, i] {
                    auto *pp = panel.proc.param(q);
                    swtd::gestureBegin(pp);
                    pp->setValueNotifyingHost(pp->convertTo0to1((float)i));
                    swtd::gestureEnd(pp);
                    panel.say(String(PARAMS[q].name) + ": " + PARAMS[q].choice[i]);
                });
            return m;
        };
        static const char *const RN[] = {"ROOM", "HALL", "SPACE"}, *const RD[] = {"(small and close)", "(the default)", "(huge, a long tail)"};
        static const char *const TN[] = {"DARK", "WARM", "BRIGHT"}, *const TD[] = {"(soft highs)", "(the default)", "(more air)"};
        PopupMenu m;
        m.addSectionHeader("SPACE");
        m.addSubMenu("Room: " + String(RN[panel.proc.value(P_SPACE_ROOM)]), choice(P_SPACE_ROOM, RN, RD));
        m.addSubMenu("Colour: " + String(TN[panel.proc.value(P_SPACE_TONE)]), choice(P_SPACE_TONE, TN, TD));
        if (auto *ed = findParentComponentOfClass<AudioProcessorEditor>())
            if (auto *ctx = ed->getHostContext())
                if (auto hm = ctx->getContextMenuForParameter(panel.proc.param(p))) {
                    m.addSeparator();
                    m.addSubMenu("Host (MIDI learn ...)", hm->getEquivalentPopupMenu());
                }
        if (isShowing()) m.showMenuAsync(PopupMenu::Options().withTargetComponent(this));
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        float dy = startY - e.position.y;
        const int lo = PARAMS[p].lo, hi = PARAMS[p].hi, range = hi - lo;
        float px = juce::jlimit(0.22f, 22.0f, 240.0f / (float)juce::jmax(1, range)) * (e.mods.isShiftDown() ? 4.0f : 1.0f);
        rvart::setFastRender(true);
        set(juce::jlimit(lo, hi, startV + (int)std::lround(dy / px)));
        panel.touch(p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) { rightClick = false; return; }
        swtd::gestureEnd(panel.proc.param(p));
        rvart::setFastRender(false);
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int dir = swtd::wheelSteps(this, w);
        if (!dir) return;
        const int range = PARAMS[p].hi - PARAMS[p].lo;
        auto *q = panel.proc.param(p);
        set(juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) + dir * (range > 100 ? 10 : 1)));
        swtd::gestureTouch(this, q);
        panel.touch(p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        auto *q = panel.proc.param(p);
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(q->getDefaultValue());
        swtd::gestureEnd(q);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    bool isBipolar() const { return bipolar; }
    bool isSwitch() const { return !angles.empty(); }
    int seed = 1;
    const int p;

private:
    Panel &panel;
    rvart::Tone tone;
    float d;
    std::vector<float> angles;
    bool bipolar = false, rightClick = false;
    int shown = -99999, startV = 0;
    float startY = 0.0f;
    void set(int v)
    {
        auto *q = panel.proc.param(p);
        q->setValueNotifyingHost(q->convertTo0to1((float)v));
    }
};

/* ------------------------------------------------------------------------ a wave toggle --- */
/* a real miniature toggle (the chrome nut, the bat lever): three positions, up SQUARE, the middle BOTH, down SAW */
class WaveToggle : public juce::Component, public Panel::Live
{
public:
    WaveToggle(Panel &pn, int param) : panel(pn), p(param) {}
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(90, 110).withCentre({x, y}); }
    /* (the lever's position: 0 up, 1 the middle, 2 down) */
    int pos() const { return 2 - juce::jlimit(0, 2, panel.proc.value(p)); }
    void paint(juce::Graphics &g) override
    {
        const int variant = (int)(((juce::uint32)(getX() * 13) ^ (juce::uint32)(getY() * 7)) % 4u);
        sheet->load(BinaryData::togglechrome_png, BinaryData::togglechrome_pngSize);
        sheet->draw(g, getLocalBounds().toFloat().getCentre(), 1.7f, swtd::ToggleSheet::way(pos(), 3, true), variant);   /* (as big as the instrument's, against its labels) */
    }
    void poll() override
    {
        int v = pos();
        if (v != shown) { shown = v; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(p))) return;
        const float f = e.position.y / (float)juce::jmax(1, getHeight());
        const int ps = f < 0.38f ? 0 : f > 0.62f ? 2 : 1;
        panel.proc.setValue(p, 2 - ps);
        panel.touch(p);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    const int p;

private:
    Panel &panel;
    int shown = -1;
    juce::SharedResourcePointer<swtd::ToggleSheet> sheet;
};

/* --------------------------------------------------------------------------- a silicone pad --- */
/* a rectangular silicone key, rendered pixel by pixel (src/ui/Keys.cpp: the lamp, the room in its satin, its own wear),
 * its name printed on it. Lit, the light comes from inside the silicone and spills a soft glow on the panel round it
 * (inside its own square). Pressed it sinks. A pad either switches a parameter or does something while held. */
class Pad : public juce::Component, public Panel::Live
{
public:
    static constexpr float BM = 12;         /* (the room round the pad for its glow and shadow) */
    Pad(Panel &pn, juce::String t, juce::Colour c, std::function<void(bool)> press, std::function<bool()> lit)
        : panel(pn), text(std::move(t)), colour(c), onPress(std::move(press)), isLit(std::move(lit)) {}
    static juce::Rectangle<float> boundsAt(float x, float y, float w, float h) { return juce::Rectangle<float>(w + 2 * BM, h + 2 * BM).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        const float w = b.getWidth() - 2 * BM, h = b.getHeight() - 2 * BM, margin = 2.0f;
        Random rr(seed);
        auto c = b.getCentre();
        c.x += (rr.nextFloat() - 0.5f) * 0.9f;                 /* (no pad sits exactly like the next) */
        c.y += (rr.nextFloat() - 0.5f) * 0.7f + (down ? 0.9f : 0.0f);
        const float turn = (rr.nextFloat() - 0.5f) * 0.012f;
        const float lv = lit ? 1.0f : 0.0f;
        const auto L = lightAt((float)getX() + c.x, (float)getY() + c.y);
        /* the glow it throws on the panel, under it, fading inside its square */
        if (lv > 0.0f) {
            const Colour gc = colour.interpolatedWith(col::accent, 0.45f);
            ColourGradient gl(gc.withAlpha(0.42f), c.x, c.y, gc.withAlpha(0.0f), c.x + w * 0.5f + BM - 1.0f, c.y, true);
            g.setGradientFill(gl);
            g.fillRoundedRectangle(b.reduced(1.0f), BM);
        }
        /* its shadow away from the lamp */
        g.setColour(Colours::black.withAlpha(down ? 0.35f : 0.55f));
        g.fillRoundedRectangle(Rectangle<float>(w + 3.0f, h + 3.0f).withCentre(c.translated(1.8f, 3.0f)), 6.0f);
        const float px = jlimit(1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        auto img = keys::pad(w, h, 5.0f, margin, colour, (juce::uint32)seed, 0.45f, lv, px);
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(turn, c.x, c.y));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(img, Rectangle<float>(w + 2 * margin, h + 2 * margin).withCentre(c));
        /* the print on it: dark ink, worn a little */
        auto f = font(Face::title, 15.0f * LG).withHorizontalScale(0.82f);
        g.setFont(f);
        g.setColour(Colour(0xff2a1d1c).withAlpha(lit ? 0.78f : 0.86f));
        g.drawFittedText(text, Rectangle<float>(w - 6.0f, h).withCentre(c.translated(0.0f, 0.5f)).toNearestInt(), Justification::centred, 1, 0.8f);
        /* the room's dimness on it (not on its light) */
        g.setColour(Colours::black.withAlpha(jlimit(0.0f, 0.7f, L.dark * (1.0f - 0.8f * lv))));
        g.fillRoundedRectangle(Rectangle<float>(w, h).withCentre(c), 5.0f);
    }
    void poll() override
    {
        bool l = down || (isLit && isLit());
        if (l != lit) { lit = l; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (param >= 0) hostMenu(*this, e, panel.proc.param(param));
            return;
        }
        down = true;
        poll();
        repaint();
        if (onPress) onPress(true);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!down) return;
        down = false;
        poll();
        repaint();
        if (onPress && !e.mods.isPopupMenu()) onPress(false);
    }
    int seed = 3, param = -1;
    juce::String tipLabel;
    swtd::Found tip() const
    {
        swtd::Found f;
        if (param >= 0) f.param = panel.proc.param(param);
        f.label = tipLabel.isNotEmpty() ? tipLabel : text;
        return f;
    }

private:
    Panel &panel;
    juce::String text;
    juce::Colour colour;
    std::function<void(bool)> onPress;
    std::function<bool()> isLit;
    bool down = false, lit = false;
};

/* ------------------------------------------------------------------------------- an LED --- */
/* a round 3 mm lens: dark amber when off, lit from inside with its glow on the steel (inside its own square) */
class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<float()> lv) : level(std::move(lv)) { setInterceptsMouseClicks(false, false); }
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(30, 30).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float r = 4.2f, v = nightLook ? 0.0f : jlimit(0.0f, 1.0f, shown);
        const Colour a = col::accent;
        if (v > 0.02f) {
            ColourGradient glow(a.withAlpha(0.42f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 14.0f, c.y, true);
            g.setGradientFill(glow);
            g.fillEllipse(Rectangle<float>(28.0f, 28.0f).withCentre(c));
        }
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(r * 2.6f, r * 2.6f).withCentre(c.translated(0.5f, 0.8f)));
        Colour off = col::accentOff.brighter(0.25f), on = a.interpolatedWith(Colours::white, 0.55f);
        ColourGradient lens(off.interpolatedWith(on, v), c.x - r * 0.3f, c.y - r * 0.3f, off.interpolatedWith(col::accentDeep, v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.55f + 0.3f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }
    void poll() override
    {
        float v = level ? level() : 0.0f;
        if (std::abs(v - shown) > 0.03f) { shown = v; repaint(); }
    }
    /* its light, over the lamp's (the panel calls it at night) */
    void paintGlow(juce::Graphics &g, juce::Point<float> c) const
    {
        using namespace juce;
        const float r = 4.2f, v = jlimit(0.0f, 1.0f, shown);
        if (v < 0.02f) return;
        const Colour a = col::accent;
        ColourGradient glow(a.withAlpha(0.55f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 15.0f, c.y, true);
        g.setGradientFill(glow);
        g.fillEllipse(Rectangle<float>(30.0f, 30.0f).withCentre(c));
        ColourGradient lens(a.interpolatedWith(Colours::white, 0.6f).withAlpha(v), c.x - r * 0.3f, c.y - r * 0.3f, col::accentDeep.withAlpha(v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.6f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }

private:
    std::function<float()> level;
    float shown = -1.0f;
};

/* ------------------------------------------------------------------------- a patch point --- */
/* a 3.5 mm socket: its knurled chrome nut on the coat, the dark hole. Pull a cable from it: from an output to an
 * input or back; a click on a patched input takes its cable up again (let it go anywhere else: it is gone).
 * Right-click: the cables at this point. */
class PatchJack : public juce::Component
{
public:
    PatchJack(Panel &pn, bool isOut, int idx) : panel(pn), out(isOut), index(idx) {}
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(66, 66).withCentre({x, y}); }
    /* a 3.5 mm jack as on the instrument's photo: a satin-chrome hex nut with softened corners, each turned a little
     * its own way; inside it the big polished bushing - a bright rim, a step down, the wide black hole */
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float R = 27.0f;
        Random rr(index * 31 + (out ? 7 : 3));
        const float turn = deg(rr.nextFloat() * 60.0f);               /* (no nut sits like the next) */
        const float tone = 0.92f + 0.12f * rr.nextFloat();
        /* how much this one has been used: the plugs' wear, its own share of the lamp */
        const float wear = std::pow(rr.nextFloat(), 0.7f), shine = 0.75f + 0.5f * rr.nextFloat(), jit = deg((rr.nextFloat() - 0.5f) * 40.0f);
        auto sh = [tone](int v) { return (uint8)jlimit(0, 255, (int)std::lround((float)v * tone)); };
        auto grey = [&](int v, int warm = 0) { return Colour(sh(v + warm), sh(v), sh(v - warm)); };
        Path hex;
        for (int k = 0; k < 6; k++) {
            float a = turn + deg(60.0f * (float)k);
            Point<float> q(c.x + R * std::sin(a), c.y - R * std::cos(a));
            if (k == 0) hex.startNewSubPath(q); else hex.lineTo(q);
        }
        hex.closeSubPath();
        hex = hex.createPathWithRoundedCorners(4.5f);
        const auto L = lightAt((float)getX() + c.x, (float)getY() + c.y);
        const float lx = std::sin(L.lamp), ly = -std::cos(L.lamp), k = 3.0f + 3.0f * L.dist;
        DropShadow(Colour(0xc8000000), 9, {(int)std::lround(-lx * k), (int)std::lround(-ly * k)}).drawForPath(g, hex);
        DropShadow(Colour(0xe0000000), 2, {0, 1}).drawForPath(g, hex);
        /* the nut: satin chrome, a broad reflection of the room top left, darker toward the bottom right */
        g.setGradientFill(ColourGradient(grey(168, 4), c.x - R * 0.7f, c.y - R * 0.8f, grey(70, 2), c.x + R * 0.8f, c.y + R * 0.8f, false));
        g.fillPath(hex);
        {
            Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(hex);
            /* its faces: each tilted a hair, a band of its own light */
            for (int k = 0; k < 6; k++) {
                float am = turn + deg(30.0f + 60.0f * (float)k);
                float lit = std::cos(am - (L.lamp + jit)) * shine;
                Point<float> q(c.x + R * 0.78f * std::sin(am), c.y - R * 0.78f * std::cos(am));
                Colour fc = lit > 0 ? Colours::white.withAlpha(0.20f * lit) : Colours::black.withAlpha(-0.22f * lit);
                g.setGradientFill(ColourGradient(fc, q.x, q.y, fc.withAlpha(0.0f), c.x, c.y, true));
                g.fillEllipse(Rectangle<float>(R * 1.1f, R * 1.1f).withCentre(q));
            }
            /* fine machining lines across the top, a fingerprint's dull patch now and then */
            g.setColour(Colours::white.withAlpha(0.035f));
            for (int i = -6; i <= 6; i++) {
                float o = (float)i * 4.0f;
                g.drawLine(c.x - R + o, c.y - R - o * 0.2f, c.x + R + o, c.y + R - o * 0.2f, 0.5f);
            }
            if (rr.nextFloat() < 0.45f) {                   /* a fingerprint's dull patch, or a little tarnish */
                Point<float> q = c.translated((rr.nextFloat() - 0.5f) * R, (rr.nextFloat() - 0.5f) * R);
                Colour tc = rr.nextFloat() < 0.5f ? Colour(0x2a101010) : Colour(0x24302418);
                g.setGradientFill(ColourGradient(tc, q.x, q.y, tc.withAlpha((uint8)0), q.x + R * (0.35f + 0.3f * rr.nextFloat()), q.y, true));
                g.fillEllipse(Rectangle<float>(R * (0.6f + 0.6f * rr.nextFloat()), R * 0.8f).withCentre(q));
            }
            /* wrench marks on a corner or two of the nut */
            for (int i = 0, n = (int)(wear * 3.0f); i < n; i++) {
                float a = turn + deg(60.0f * (float)rr.nextInt(6)) + deg((rr.nextFloat() - 0.5f) * 10.0f);
                Point<float> q(c.x + R * 0.88f * std::sin(a), c.y - R * 0.88f * std::cos(a));
                g.setColour(Colours::white.withAlpha(0.10f + 0.12f * rr.nextFloat()));
                g.drawLine(q.x, q.y, q.x - 4.0f * std::cos(a), q.y - 4.0f * std::sin(a), 0.6f);
            }
        }
        /* the edges: the rounded corners and the lower right catching a hard line of light */
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.55f), c.x - R, c.y - R, Colours::white.withAlpha(0.05f), c.x, c.y, false));
        g.strokePath(hex, PathStrokeType(1.0f));
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.0f), c.x, c.y, Colours::white.withAlpha(0.45f), c.x + R * 0.8f, c.y + R * 0.8f, false));
        g.strokePath(hex, PathStrokeType(0.8f));
        /* the bushing: polished, rising out of the nut - a bright rim lit top left, its shadow on the nut */
        const float rb = 21.0f;
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillEllipse(Rectangle<float>(2 * rb + 2.0f, 2 * rb + 2.0f).withCentre(c.translated(1.2f, 2.0f)));
        {   /* the lamp's reflection on it: from the lamp's side, its strength and place its own */
            const float la = L.lamp + jit, hx = std::sin(la), hy = -std::cos(la);
            const int top = jlimit(150, 250, (int)(205.0f + 40.0f * (shine - 1.0f) * 2.0f));
            g.setGradientFill(ColourGradient(grey(top, 3), c.x + hx * rb * 0.75f, c.y + hy * rb * 0.75f, grey(58, 2), c.x - hx * rb * 0.75f, c.y - hy * rb * 0.75f, false));
            g.fillEllipse(Rectangle<float>(2 * rb, 2 * rb).withCentre(c));
            g.setColour(Colours::white.withAlpha(0.22f + 0.2f * shine * (1.0f - L.dark)));
            g.drawEllipse(Rectangle<float>(2 * rb - 1.6f, 2 * rb - 1.6f).withCentre(c), 0.7f);
            /* a sharp glint of the lamp on the rim, a short arc */
            Path arc;
            const float a0 = la - deg(18.0f + 14.0f * rr.nextFloat()), a1 = la + deg(10.0f + 16.0f * rr.nextFloat());
            arc.addCentredArc(c.x, c.y, rb - 1.2f, rb - 1.2f, 0.0f, a0, a1, true);
            g.setColour(Colours::white.withAlpha((0.25f + 0.35f * shine) * (1.0f - L.dark)));
            g.strokePath(arc, PathStrokeType(1.1f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        /* the step down inside it: lit the other way (it is a hollow) */
        const float rs = rb * 0.87f;
        g.setGradientFill(ColourGradient(grey(40, 1), c.x - rs * 0.7f, c.y - rs * 0.7f, grey(205, 3), c.x + rs * 0.7f, c.y + rs * 0.8f, false));
        g.fillEllipse(Rectangle<float>(2 * rs, 2 * rs).withCentre(c));
        const float rl = rs * 0.93f;
        g.setGradientFill(ColourGradient(grey(150, 2), c.x - rl * 0.6f, c.y - rl * 0.7f, grey(52, 1), c.x + rl * 0.6f, c.y + rl * 0.7f, false));
        g.fillEllipse(Rectangle<float>(2 * rl, 2 * rl).withCentre(c));
        /* the hole: wide and deep, the sleeve's edge a faint ring inside */
        const float rh = rb * 0.70f;
        g.setGradientFill(ColourGradient(Colour(0xff000000), c.x + 1.0f, c.y + 1.5f, Colour(0xff151515), c.x + rh, c.y + rh, true));
        g.fillEllipse(Rectangle<float>(2 * rh, 2 * rh).withCentre(c));
        g.setColour(Colour(0xff2c2c2c));
        g.drawEllipse(Rectangle<float>(rh * 1.1f, rh * 1.1f).withCentre(c.translated(0.8f, 1.6f)), 0.9f);
        /* where the plugs go in and out: the hole's lip rubbed bright, little arcs of scratches round it, a dark
           smudge of the plugs' grime - more on the much-used ones */
        g.setColour(Colours::white.withAlpha(0.10f + 0.22f * wear));
        g.drawEllipse(Rectangle<float>(2 * rh + 1.4f, 2 * rh + 1.4f).withCentre(c), 0.8f + 0.6f * wear);
        for (int i = 0, n = 2 + (int)(wear * 9.0f); i < n; i++) {
            Path s;
            const float rad = rh + 1.2f + (rl - rh - 1.6f) * rr.nextFloat(), a0 = rr.nextFloat() * 6.283f, len = deg(8.0f + 40.0f * rr.nextFloat());
            s.addCentredArc(c.x, c.y, rad, rad, 0.0f, a0, a0 + len, true);
            g.setColour((rr.nextFloat() < 0.7f ? Colours::white : Colours::black).withAlpha(0.08f + 0.16f * rr.nextFloat()));
            g.strokePath(s, PathStrokeType(0.45f));
        }
        if (wear > 0.5f) {
            const float a = rr.nextFloat() * 6.283f, q = (rh + rl) * 0.5f;
            Point<float> m(c.x + q * std::sin(a), c.y - q * std::cos(a));
            g.setGradientFill(ColourGradient(Colour(0x30100c08), m.x, m.y, Colour(0x00100c08), m.x + 5.0f, m.y, true));
            g.fillEllipse(Rectangle<float>(10.0f, 8.0f).withCentre(m));
        }
        /* the room's dimness where it sits, as on the panel round it */
        g.setColour(Colours::black.withAlpha(jlimit(0.0f, 0.8f, L.dark)));
        g.fillPath(hex);
        /* dust settled at the nut's foot */
        for (int i = 0, n = 1 + rr.nextInt(3); i < n; i++) {
            float a = rr.nextFloat() * 6.28f, q = R * (0.75f + 0.2f * rr.nextFloat());
            g.setColour(Colour(0xffa8a196).withAlpha(0.25f + 0.2f * rr.nextFloat()));
            g.fillEllipse(Rectangle<float>(0.9f, 0.9f).withCentre(c.translated(q * std::sin(a), -q * std::cos(a))));
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) { panel.cableMenu(out, index); return; }
        if (!out && index == I_MIDI) { panel.say("MIDI comes from the host"); return; }
        panel.cableDown(out, index);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) panel.cableDrag(e.getEventRelativeTo(&panel).position);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) panel.cableUp(e.getEventRelativeTo(&panel).position);
    }
    swtd::Found tip() const
    {
        swtd::Found f;
        f.label = out ? juce::String(OUT_NAME[index]) + " OUT" : juce::String(IN_NAME[index]) + " IN";
        return f;
    }
    const bool out;
    const int index;

private:
    Panel &panel;
};

/* ------------------------------------------------------------------------ the program window --- */
class Window : public juce::Component, public Panel::Live
{
public:
    explicit Window(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.fillRoundedRectangle(r.translated(1.0f, 2.0f), 5.0f);
        g.setColour(Colour(0xff070605));
        g.fillRoundedRectangle(r, 5.0f);
        if (!nightLook) paintText(g, r);
        drawGlass(g, r, 5.0f);
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawRoundedRectangle(r.expanded(1.0f), 6.0f, 1.0f);
    }
    /* the letters and their glow (at night drawn by the panel, after the lamp's light) */
    void paintText(juce::Graphics &g, juce::Rectangle<float> r) const
    {
        using namespace juce;
        auto t = panel.windowText();
        g.setFont(font(Face::mono, 22.0f));
        auto tr = r.reduced(14.0f, 4.0f);
        g.setColour(col::accent.withAlpha(0.18f));
        for (auto o : {Point<float>(-0.8f, 0.0f), Point<float>(0.8f, 0.0f), Point<float>(0.0f, -0.8f), Point<float>(0.0f, 0.8f)})
            g.drawFittedText(t, tr.translated(o.x, o.y).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        g.setColour(col::accent.interpolatedWith(Colours::white, 0.12f));
        g.drawFittedText(t, tr.toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }
    void poll() override
    {
        auto t = panel.windowText();
        if (t != shown) { shown = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu()) panel.programMenu(getScreenBounds()); }
    swtd::Found tip() const { swtd::Found f; f.label = "PROGRAM"; return f; }

private:
    Panel &panel;
    juce::String shown;
};

/* ------------------------------------------------------------------------- small printed keys --- */
class TextKey : public juce::Component
{
public:
    TextKey(juce::String t, std::function<void()> f) : text(std::move(t)), onClick(std::move(f)) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintKey(gg); }); }
    void paintKey(juce::Graphics &g)
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(3.0f);
        g.setColour(Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(r.translated(0.8f, 1.5f), 4.0f);
        g.setGradientFill(ColourGradient(Colour(0xff2c2c30), r.getX(), r.getY(), Colour(0xff151517), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(col::line.withAlpha(isMouseOver() ? 0.9f : 0.5f));
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
        g.setColour(col::legend);
        g.setFont(font(Face::label, 13.0f * LG));
        g.drawText(text, r, Justification::centred);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onClick) onClick();
    }
    juce::String text, tipLabel;
    std::function<void()> onClick;
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : text; return f; }
};
} // namespace


/* ================================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}

Panel::UbootPanel(UbootProcessor &p) : proc(p)
{
    setOpaque(true);
    rvart::setHQ(winsize::setting("U-BOOT", "hq", 1.0) > 0.5);
    rvui::setTheme(7);
    rvart::setTint(1.0f, 1.0f, 1.0f);
    setLookAndFeel(&look);
    build();
    startTimerHz(30);
}
Panel::~UbootPanel()
{
    stopTimer();
    if (dialog)
        dialog->exitModalState(0);
    delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

void Panel::touch(int p)
{
    shownParam = p;
    shownAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::say(const juce::String &m)
{
    message = m;
    messageAt = juce::Time::getMillisecondCounterHiRes();
}

juce::String Panel::windowText() const
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (message.isNotEmpty() && now - messageAt < 2500.0)
        return message;
    if (shownParam >= 0 && now - shownAt < 2500.0) {
        char t[40];
        paramText(shownParam, proc.value(shownParam), t, sizeof t);
        return juce::String(PARAMS[shownParam].name).toUpperCase() + "  " + juce::String(t);
    }
    int pr = proc.getCurrentProgram();
    juce::String num = pr < NFACTORY ? juce::String(pr + 1).paddedLeft('0', 2) : "U" + juce::String(pr - NFACTORY + 1);
    return num + "  " + proc.programName() + (proc.edited() ? "  *" : "");
}

void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n <= 0) return;
    proc.setCurrentProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
    shownParam = -1;
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("U-BOOT");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        int i = NFACTORY + u;
        t.addItem(i + 1, "U" + juce::String(u + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(SAVE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(-2, "Save the sound...");
    m.addItem(-3, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        if (r > 0) { self->proc.setCurrentProgram(r - 1); self->shownParam = -1; }
        else if (r == -2) self->writeDialog();
        else if (r == -3) {
            rvart::setHQ(!rvart::isHQ());
            winsize::remember("U-BOOT", {{"hq", rvart::isHQ() ? 1.0 : 0.0}});
            rvart::releaseRendered();
            for (auto *c : self->getChildren()) c->repaint();
            self->redrawPanel();
        }
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, UbootProcessor::programFolder(), ".uboot", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1)
                               if (pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                                   self->say("Saved");
                       }),
                       true);
}

void Panel::showOverlay(int what, double ms)
{
    overlay = what;
    overlayUntil = juce::Time::getMillisecondCounterHiRes() + ms;
}

/* the SETTINGS menu: what the original keeps in its global settings, and U-BOOT's own */
void Panel::settingsMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m, clk;
    for (int i = 0; i < NCLOCK; i++) clk.addItem(100 + i, CLOCK_NAME[i], true, proc.value(P_CLOCK) == i);
    m.addSectionHeader("SETTINGS");
    m.addSubMenu("Clock: " + juce::String(CLOCK_NAME[proc.value(P_CLOCK)]), clk);
    m.addItem(1, "Rhythms meet in XOR (off: OR)", true, proc.value(P_LOGIC) == LG_XOR);
    m.addItem(2, "Keys play both oscillators' pitch", true, proc.value(P_KBD) != 0);
    m.addSeparator();
    m.addItem(3, "Pull all cables");
    m.addSeparator();
    m.addItem(4, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        auto &P = self->proc;
        if (r >= 100 && r < 100 + NCLOCK) { P.setValue(P_CLOCK, r - 100); self->touch(P_CLOCK); }
        else if (r == 1) { P.setValue(P_LOGIC, P.value(P_LOGIC) == LG_XOR ? LG_OR : LG_XOR); self->touch(P_LOGIC); }
        else if (r == 2) { P.setValue(P_KBD, P.value(P_KBD) ? 0 : 1); self->touch(P_KBD); }
        else if (r == 3) { P.setCables({}); self->repaint(); }
        else if (r == 4) {
            rvart::setHQ(!rvart::isHQ());
            winsize::remember("U-BOOT", {{"hq", rvart::isHQ() ? 1.0 : 0.0}});
            rvart::releaseRendered();
            for (auto *c : self->getChildren()) c->repaint();
            self->redrawPanel();
        }
    });
}

/* ---------------------------------------------------------------------------- the cables --- */
juce::Point<float> Panel::jackCentre(bool out, int index) const
{
    for (auto &j : jacks)
        if (j.out == out && j.index == index) return j.c->getBounds().toFloat().getCentre();
    return {};
}

void Panel::cableDown(bool out, int index)
{
    auto cab = proc.cables();
    dragOut = dragIn = -1;
    if (!out) {
        /* a patched input: its cable comes up again, held at its output */
        for (auto &c : cab)
            if (c.in == index) {
                dragOut = c.out;
                c = Cable{};
                proc.setCables(cab);
                break;
            }
        if (dragOut < 0) dragIn = index;
    } else
        dragOut = index;
    dragAt = jackCentre(out, index);
    repaint();
}

void Panel::cableDrag(juce::Point<float> p)
{
    if (dragOut < 0 && dragIn < 0) return;
    /* only where the cable in hand was and is now (the whole panel each mouse move would cost the GUI dearly) */
    auto area = [this](juce::Point<float> at) {
        auto a = dragOut >= 0 ? jackCentre(true, dragOut) : jackCentre(false, dragIn);
        const float sag = 50.0f + 0.28f * a.getDistanceFrom(at);
        return juce::Rectangle<float>(a, at).withBottom(juce::jmax(a.y, at.y) + sag).expanded(30.0f);
    };
    auto r = area(dragAt).getUnion(area(p));
    dragAt = p;
    repaint(r.toNearestInt());
}

void Panel::cableUp(juce::Point<float> p)
{
    if (dragOut < 0 && dragIn < 0) return;
    const JackRef *hit = nullptr;
    for (auto &j : jacks)
        if (j.c->getBounds().toFloat().expanded(6.0f).contains(p)) hit = &j;
    auto cab = proc.cables();
    int o = dragOut, i = dragIn;
    if (hit != nullptr) {
        if (dragOut >= 0 && !hit->out) i = hit->index;
        if (dragIn >= 0 && hit->out) o = hit->index;
    }
    if (o >= 0 && i >= 0 && i != I_MIDI) {
        for (auto &c : cab)
            if (c.in == i) c = Cable{};          /* (an input takes one cable: the new one) */
        for (auto &c : cab)
            if (c.out < 0) {
                c = Cable{(int8_t)o, (int8_t)i};
                break;
            }
        proc.setCables(cab);
        say(juce::String(OUT_NAME[o]) + " > " + IN_NAME[i]);
    } else if (i == I_MIDI)
        say("MIDI comes from the host");
    dragOut = dragIn = -1;
    repaint();
}

void Panel::cableMenu(bool out, int index)
{
    auto cab = proc.cables();
    juce::PopupMenu m;
    m.addSectionHeader(out ? OUT_NAME[index] : IN_NAME[index]);
    int n = 0;
    for (int k = 0; k < (int)cab.size(); k++)
        if ((out && cab[(size_t)k].out == index) || (!out && cab[(size_t)k].in == index)) {
            m.addItem(k + 1, "Pull " + juce::String(OUT_NAME[cab[(size_t)k].out]) + " > " + IN_NAME[cab[(size_t)k].in]);
            n++;
        }
    if (n == 0) m.addItem(-1, "(no cable here)", false, false);
    if (n > 1) m.addItem(1000, "Pull them all");
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self, out, index](int r) {
        if (!self || r <= 0) return;
        auto c = self->proc.cables();
        for (int k = 0; k < (int)c.size(); k++)
            if (r == k + 1 || (r == 1000 && ((out && c[(size_t)k].out == index) || (!out && c[(size_t)k].in == index))))
                c[(size_t)k] = Cable{};
        self->proc.setCables(c);
        self->repaint();
    });
}

/* a cable hanging between two points: it sags under its weight, throws a soft shadow on the panel; its plugs sit in the
 * jacks (a coloured boot, a black grip) */
void Panel::paintCable(juce::Graphics &g, juce::Point<float> a, juce::Point<float> b, juce::Colour c, int seed, bool plugA, bool plugB) const
{
    using namespace juce;
    const float dist = a.getDistanceFrom(b);
    const float sag = 34.0f + 0.28f * dist + 6.0f * (float)(seed % 3);
    auto mid = (a + b) * 0.5f;
    Point<float> ctl(mid.x + 0.08f * (b.y - a.y), mid.y + sag);
    Path p;
    p.startNewSubPath(a);
    p.quadraticTo(ctl, b);
    {
        Graphics::ScopedSaveState ss(g);
        g.setColour(Colours::black.withAlpha(0.32f));
        g.strokePath(p, PathStrokeType(9.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(5.0f, 11.0f));
        g.setColour(Colours::black.withAlpha(0.18f));
        g.strokePath(p, PathStrokeType(14.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(7.0f, 15.0f));
    }
    g.setColour(c.darker(0.55f));
    g.strokePath(p, PathStrokeType(8.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(c);
    g.strokePath(p, PathStrokeType(6.2f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(c.interpolatedWith(Colours::white, 0.55f).withAlpha(0.55f));
    g.strokePath(p, PathStrokeType(1.6f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(-1.2f, -1.6f));
    auto plug = [&](Point<float> q) {
        g.setColour(Colours::black.withAlpha(0.4f));
        g.fillEllipse(Rectangle<float>(26.0f, 26.0f).withCentre(q.translated(2.0f, 3.5f)));
        g.setGradientFill(ColourGradient(c.brighter(0.25f), q.x - 6.0f, q.y - 8.0f, c.darker(0.7f), q.x + 8.0f, q.y + 9.0f, false));
        g.fillEllipse(Rectangle<float>(24.0f, 24.0f).withCentre(q));
        g.setGradientFill(ColourGradient(Colour(0xff3a3a3c), q.x - 4.0f, q.y - 5.0f, Colour(0xff080808), q.x + 5.0f, q.y + 6.0f, false));
        g.fillEllipse(Rectangle<float>(15.0f, 15.0f).withCentre(q));
        g.setColour(Colours::white.withAlpha(0.22f));
        g.drawEllipse(Rectangle<float>(21.0f, 21.0f).withCentre(q.translated(-0.6f, -0.8f)), 1.0f);
    };
    if (plugA) plug(a);
    if (plugB) plug(b);
}

void Panel::build()
{
    int seed = 1;
    auto knob = [&](const KnobAt &k) {
        const float d = k.size == 0 ? DB : k.size == 1 ? DM : DS;
        auto *kn = add<Knob>(*this, k.p, rvart::BLACK, d);
        kn->setBounds(Knob::boundsAt(X(k.u), Y(k.v), d).toNearestInt());
        kn->seed = seed++ * 7919 + (int)(k.u * 1000.0f) * 3 + (int)(k.v * 1000.0f);
        return kn;
    };
    auto led = [&](float x, float y, std::function<float()> f) {
        auto *l = add<Led>(std::move(f));
        l->setBounds(Led::boundsAt(x, y).toNearestInt());
    };
    auto pad = [&](float u, float v, float w, float h, const juce::String &t, juce::uint32 colour, std::function<void(bool)> press, std::function<bool()> lit) {
        auto *p = add<Pad>(*this, t, juce::Colour(colour), std::move(press), std::move(lit));
        p->setBounds(Pad::boundsAt(X(u), Y(v), w, h).toNearestInt());
        p->seed = 300 + seed++ * 13;
        return p;
    };
    /* a pad that switches a parameter on and off */
    auto onOff = [&](float u, float v, float w, float h, const juce::String &t, juce::uint32 colour, int p) {
        auto *pd = pad(u, v, w, h, t, colour, [this, p](bool dn) { if (dn) { proc.setValue(p, proc.value(p) ? 0 : 1); touch(p); } },
                       [this, p] { return proc.value(p) != 0; });
        pd->param = p;
        pd->tipLabel = juce::String(tipName(p));
        return pd;
    };
    for (auto &k : KNOBS) knob(k);
    /* the oscillators' wave toggles */
    {
        auto *t1 = add<WaveToggle>(*this, P_VCO1_WAVE);
        t1->setBounds(WaveToggle::boundsAt(X(0.2850f), Y(0.2057f)).toNearestInt());
        auto *t2 = add<WaveToggle>(*this, P_VCO2_WAVE);
        t2->setBounds(WaveToggle::boundsAt(X(0.5937f), Y(0.2057f)).toNearestInt());
    }
    /* the sequencers' step lights */
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 4; i++)
            led(X(SU[i]), Y(s ? 0.4002f : 0.2094f), [this, s, i] { return proc.seqStep[s].load() == i ? 1.0f : 0.0f; });
    /* the rhythms' keys: which sequencer each one clocks */
    for (int r = 0; r < 4; r++)
        for (int s = 0; s < 2; s++) {
            auto *p = onOff(SU[r], s ? 0.6823f : 0.6121f, 56, 34, s ? "SEQ 2" : "SEQ 1", CORAL, rhythmRoute(r, s));
            p->tipLabel = "RHYTHM " + juce::String(r + 1) + " > SEQ " + juce::String(s + 1);
        }
    /* SEQ ASSIGN: what each sequencer moves */
    {
        const float au[2][3] = {{0.3077f, 0.3499f, 0.3921f}, {0.4897f, 0.5330f, 0.5752f}};
        const int ap[2][3] = {{P_A1_OSC, P_A1_SUB1, P_A1_SUB2}, {P_A2_OSC, P_A2_SUB1, P_A2_SUB2}};
        for (int s = 0; s < 2; s++)
            for (int i = 0; i < 3; i++)
                onOff(au[s][i], 0.5382f, 50, 34, i == 0 ? (s ? "OSC 2" : "OSC 1") : i == 1 ? "SUB 1" : "SUB 2", i == 0 ? CORAL : SAGE, ap[s][i]);
    }
    /* SEQ OCT and QUANTIZE: each press the next, their lights */
    {
        auto *so = pad(UC, 0.2796f, 62, 32, "SEQ OCT", SAGE, [this](bool dn) { if (dn) { proc.setValue(P_SEQ_OCT, (proc.value(P_SEQ_OCT) + NOCT - 1) % NOCT); touch(P_SEQ_OCT); } }, {});
        so->param = P_SEQ_OCT;
        auto *qz = pad(UC, 0.6638f, 70, 32, "QUANTIZE", SAGE, [this](bool dn) { if (dn) { proc.setValue(P_QUANT, (proc.value(P_QUANT) + 1) % NQUANT); touch(P_QUANT); } }, {});
        qz->param = P_QUANT;
        for (int i = 0; i < 3; i++)                      /* (top to bottom: +-5, +-2, +-1) */
            led(X(UC), Y(OCTV[i]), [this, i] { return proc.value(P_SEQ_OCT) == 2 - i ? 1.0f : 0.0f; });
        for (int i = 0; i < 4; i++)
            led(X(UC), Y(QV[i]), [this, i] { return proc.value(P_QUANT) == i + 1 ? 1.0f : 0.0f; });
    }
    /* the transport */
    pad(0.1451f, 0.7520f, 50, 36, "RESET", SAGE, [this](bool dn) { proc.button(dn ? Engine::B_RESET_DOWN : Engine::B_RESET_UP); }, {});
    {   /* EG: a press switches on / off; held for a moment, HELD (the pad blinks); a press from HELD back to on */
        auto downAt = std::make_shared<double>(0.0);
        auto *eg = pad(0.1884f, 0.7520f, 50, 36, "EG", CORAL, [this, downAt](bool dn) {
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (dn) { *downAt = now; return; }
            const int m = proc.value(P_EG);
            proc.setValue(P_EG, m == EG_HELD ? EG_ON : now - *downAt > 600.0 ? EG_HELD : m == EG_ON ? EG_OFF : EG_ON);
            touch(P_EG);
        }, [this] {
            const int m = proc.value(P_EG);
            return m == EG_ON || (m == EG_HELD && std::fmod(juce::Time::getMillisecondCounterHiRes(), 700.0) < 350.0);
        });
        eg->param = P_EG;
        eg->tipLabel = "EG";
    }
    pad(0.2306f, 0.7520f, 50, 36, "NEXT", SAGE, [this](bool dn) { if (dn) proc.button(Engine::B_NEXT); }, {});
    {
        auto *pl = pad(0.1557f, 0.8220f, 74, 40, "PLAY", SAGE, [this](bool dn) {
            if (!dn) return;
            if (proc.value(P_CLOCK) != CK_INT) { say("Host clock: the DAW's transport runs it"); return; }
            proc.setValue(P_PLAY, proc.value(P_PLAY) ? 0 : 1);
        }, [this] { return proc.led[3].load() > 0.5f; });
        pl->param = P_PLAY;
    }
    pad(0.2201f, 0.8220f, 74, 40, "TRIGGER", SAGE, [this](bool dn) { proc.button(dn ? Engine::B_TRIGGER_DOWN : Engine::B_TRIGGER_UP); }, {});
    /* WAV / MIDI: pressed they make the file, dragged it goes into the DAW (common/SwtdDrag.h) */
    for (auto kind : {swtd::drag::Key::WAV, swtd::drag::Key::MIDI}) {
        const bool wav = kind == swtd::drag::Key::WAV;
        auto &k = wav ? dragWav : dragMidi;
        k = std::make_unique<swtd::drag::Key>(kind, "U-BOOT", [this, wav](swtd::drag::Take &t) { return proc.dragTake(t, wav); });
        k->body = juce::Colour(0xff222225);
        k->text = col::legend;
        k->lit = col::accent;
        k->fontFn = [](float h) { return font(Face::label, h); };
        addAndMakeVisible(*k);
        k->setBounds(juce::Rectangle<float>(74.0f, 28.0f).withCentre({X(wav ? 0.1557f : 0.2201f), Y(0.8880f)}).toNearestInt());
    }
    led(X(0.0607f) + 62.0f, Y(0.8461f) - 56.0f, [this] { return proc.led[0].load(); });      /* (the clock, by TEMPO) */
    led(X(0.8127f), Y(0.8067f), [this] { return proc.midiLed.load(); });                      /* (MIDI) */
    /* the patch bay */
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 4; c++) {
            const int g = GRID[r][c];
            const bool out = g < 0;
            const int idx = out ? -1 - g : g;
            auto *j = add<PatchJack>(*this, out, idx);
            j->setBounds(PatchJack::boundsAt(X(PBU[c]), Y(PBV[r])).toNearestInt());
            jacks.push_back({j, out, idx});
        }
    /* at the bottom, where the maker's logo is: the program's window and keys, SETTINGS, PHONE */
    const float by = Y(0.963f), wx = 840.0f;
    auto *win = add<Window>(*this);
    win->setBounds((int)wx, (int)by - 23, 300, 46);
    auto *pv = add<TextKey>(juce::String::fromUTF8("\xe2\x97\x80"), [this] { stepProgram(-1); });
    pv->setBounds((int)wx - 44, (int)by - 19, 40, 38);
    pv->tipLabel = "PROGRAM DOWN";
    float kx = wx + 304.0f;
    auto *nx = add<TextKey>(juce::String::fromUTF8("\xe2\x96\xb6"), [this] { stepProgram(1); });
    nx->setBounds((int)kx, (int)by - 19, 40, 38);
    nx->tipLabel = "PROGRAM UP";
    auto *sv = add<TextKey>("SAVE", [this] { writeDialog(); });
    sv->setBounds((int)kx + 48, (int)by - 19, 66, 38);
    auto *ek = add<TextKey>("EDIT", [] {});
    ek->setBounds((int)kx + 122, (int)by - 19, 66, 38);
    kx += 74.0f;
    auto *st = add<TextKey>("SETTINGS", [] {});
    st->setBounds((int)kx + 122, (int)by - 19, 100, 38);
    st->onClick = [this, st] { settingsMenu(localAreaToGlobal(st->getBounds())); };
    auto *ph = add<TextKey>("PHONE", [] {});
    ph->setBounds((int)kx + 230, (int)by - 19, 80, 38);
    ph->onClick = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
    phoneR = ph->getBounds().toFloat();
    /* EDIT: left of the program's keys */
    ek->onClick = [this, ek] {
        setView(proc.uiView.load() == 1 ? 0 : 1);
        ek->text = proc.uiView.load() == 1 ? "PANEL" : "EDIT";
        ek->repaint();
    };
    edit = std::make_unique<ubui::EditView>(proc);
    addChildComponent(*edit);
    edit->setBounds(0, 0, ubui::EditView::W, ubui::EditView::H);
    if (proc.uiView.load() == 1) {
        setView(1);
        ek->text = "PANEL";
    }
}

void Panel::setView(int v)
{
    proc.uiView = v;
    /* the panel's parts under the EDIT view go away while it shows: their lights and meters would repaint it all the time */
    if (v == 1)
        for (auto *c : getChildren())
            if (c != edit.get() && c->isVisible() && c->getY() < ubui::EditView::H) {
                c->setVisible(false);
                hiddenForEdit.push_back(c);
            }
    edit->setVisible(v == 1);
    if (v != 1) {
        for (auto &c : hiddenForEdit)
            if (c != nullptr) c->setVisible(true);
        hiddenForEdit.clear();
    }
    if (onView) onView();
}

/* ----------------------------------------------------------------------------- the picture --- */
namespace
{
/* the layout's own check (UBOOT_LAYCHECK): every scale ring, legend, tab and line of the panel noted as it is
 * drawn, then measured against each other, so that nothing touches (a tick on a line, a tab on a scale) */
namespace lay {
struct Ring { juce::Point<float> c; float r, span; };
struct Box { juce::Rectangle<float> r; juce::String name; bool tab; };
struct Rec { std::vector<Ring> rings; std::vector<Box> boxes; std::vector<juce::Line<float>> lines; };
Rec *rec = nullptr;
void line(juce::Graphics &g, float x1, float y1, float x2, float y2, float lw)
{
    g.drawLine(x1, y1, x2, y2, lw);
    if (rec) rec->lines.push_back({x1, y1, x2, y2});
}
float distTo(juce::Rectangle<float> r, juce::Point<float> p, juce::Point<float> *near = nullptr)
{
    juce::Point<float> q(juce::jlimit(r.getX(), r.getRight(), p.x), juce::jlimit(r.getY(), r.getBottom(), p.y));
    if (near) *near = q;
    return p.getDistanceFrom(q);
}
bool hits(juce::Line<float> l, juce::Rectangle<float> r)
{
    for (int i = 0; i <= 40; i++)
        if (r.contains(l.getPointAlongLineProportionally((float)i / 40.0f))) return true;
    return false;
}
int report(const Rec &R)
{
    int bad = 0;
    auto say = [&](const juce::String &m) { std::fprintf(stderr, "LAYOUT: %s\n", m.toRawUTF8()); bad++; };
    auto where = [](juce::Point<float> c) { return "(" + juce::String((int)c.x) + "," + juce::String((int)c.y) + ")"; };
    for (auto &k : R.rings) {
        for (auto &l : R.lines) {
            juce::Point<float> q;
            float d = l.getDistanceFromPoint(k.c, q);
            if (d < k.r + 1.0f + 8.0f) say("scale " + where(k.c) + " r" + juce::String(k.r, 0) + " is " + juce::String(d - k.r - 1.0f, 1) + " from a line");
        }
        for (auto &b : R.boxes) {
            juce::Point<float> q;
            float d = distTo(b.r, k.c, &q);
            float ang = std::atan2(q.x - k.c.x, -(q.y - k.c.y)) * 180.0f / 3.14159f;
            if (std::fabs(ang) > k.span + 8.0f && !b.tab) continue;    /* (in the scale's open bottom: its own name) */
            if (d < k.r + (b.tab ? 8.0f : 3.0f)) say("scale " + where(k.c) + " touches '" + b.name + "' (" + juce::String(d - k.r, 1) + ")");
        }
        for (auto &o : R.rings)
            if (&o < &k && o.r > 4.0f && k.r > 4.0f && o.c.getDistanceFrom(k.c) < o.r + k.r + 6.0f)
                say("scales " + where(k.c) + " and " + where(o.c) + " too close");
    }
    for (auto &b : R.boxes) {
        if (!b.tab)
            for (auto &l : R.lines)
                if (hits(l, b.r.expanded(4.0f))) say("'" + b.name + "' " + where(b.r.getCentre()) + " on a line");
        for (auto &o : R.boxes)
            if (&o < &b && o.r.expanded(1.0f).intersects(b.r)) say("'" + b.name + "' and '" + o.name + "' overlap");
    }
    return bad;
}
} // namespace lay
/* the print: a narrow bold face, as on the instrument */
inline juce::Font cfont(float size) { return font(Face::title, size).withHorizontalScale(0.80f); }
void legend(juce::Graphics &g, const juce::String &t, float cx, float y, float size = 13.0f, float w = 120.0f,
            juce::Justification j = juce::Justification::centred)
{
    g.setColour(col::legend);
    g.setFont(cfont(size * LG));
    g.drawFittedText(t, juce::Rectangle<float>(cx - w * 0.5f, y, w, size * 1.4f).toNearestInt(), j, 1, 0.82f);
    if (lay::rec) {
        float tw = juce::jmin(w, textWidth(cfont(size * LG), t)), x = cx - w * 0.5f;
        if (j.testFlags(juce::Justification::horizontallyCentred)) x = cx - tw * 0.5f;
        else if (j.testFlags(juce::Justification::right)) x = cx + w * 0.5f - tw;
        lay::rec->boxes.push_back({{x, y + size * 0.2f, tw, size * 1.0f}, t, false});
    }
}
/* the scale round a knob: fine ticks over its sweep, a dot at its start (at the top for the ones with a middle) */
void scale(juce::Graphics &g, float x, float y, float capD, bool bipolar, float span = 150.0f, int n = 31)
{
    const float r0 = capD * 0.5f + 3.0f, r1 = capD * 0.5f + 9.0f;
    g.setColour(col::legend.withAlpha(0.86f));
    for (int i = 0; i < n; i++) {
        float a = deg(-span + 2.0f * span * (float)i / (float)(n - 1));
        bool lng = i == 0 || i == n - 1 || (bipolar && i == n / 2);
        float rr = lng ? r1 + 3.0f : r1;
        g.drawLine(x + r0 * std::sin(a), y - r0 * std::cos(a), x + rr * std::sin(a), y - rr * std::cos(a), 1.15f);
    }
    if (lay::rec && n > 2) lay::rec->rings.push_back({{x, y}, r1 + 3.6f, span});
}
/* two small names by a scale's open ends (left and right, outside the ticks) */
void endNames(juce::Graphics &g, float x, float y, float capD, const juce::String &l, const juce::String &r, float size)
{
    const float rr = capD * 0.5f + 12.6f + 15.0f, cx = 0.707f * rr, cy = 0.707f * rr;
    legend(g, l, x - cx, y + cy - 0.7f * size, size, 34);
    legend(g, r, x + cx, y + cy - 0.7f * size, size, 34);
}
/* the small waveform pictures */
void glyph(juce::Graphics &g, int kind, juce::Point<float> c, float s)
{
    juce::Path p;
    const float w = s, h = s * 0.62f, x0 = c.x - w * 0.5f, y0 = c.y - h * 0.5f;
    if (lay::rec) lay::rec->boxes.push_back({{x0, y0, w, h}, "glyph " + juce::String(kind), false});
    switch (kind) {
    case 0:   /* sine */
        for (int i = 0; i <= 20; i++) {
            float t = (float)i / 20.0f;
            juce::Point<float> q(x0 + w * t, c.y - h * 0.5f * std::sin(t * 2.0f * PI));
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        break;
    case 1: p.startNewSubPath(x0, y0 + h); p.lineTo(c.x, y0); p.lineTo(x0 + w, y0 + h); break;   /* triangle */
    case 2: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w * 0.2f, y0 + h); p.lineTo(x0 + w * 0.2f, y0); p.lineTo(x0 + w * 0.6f, y0);
            p.lineTo(x0 + w * 0.6f, y0 + h); p.lineTo(x0 + w, y0 + h); p.lineTo(x0 + w, y0); break;    /* square */
    case 3: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;     /* saw */
    case 4: {   /* noise */
        juce::Random r(5);
        for (int i = 0; i < 9; i++) {
            float hh = h * (0.3f + 0.7f * r.nextFloat());
            p.startNewSubPath(x0 + w * (float)i / 8.0f, c.y - hh * 0.5f);
            p.lineTo(x0 + w * (float)i / 8.0f, c.y + hh * 0.5f);
        }
        break;
    }
    case 5: p.startNewSubPath(x0, y0); p.lineTo(x0 + w * 0.5f, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;   /* saw down */
    default: break;
    }
    g.setColour(col::legend);
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}
/* a section's tab on a frame line: a pale pill with the name in dark italic */
void tab(juce::Graphics &g, const juce::String &t, float cx, float y, float w = 50.0f)
{
    auto r = juce::Rectangle<float>(w, 20.0f).withCentre({cx, y});
    g.setColour(col::line);
    g.fillRoundedRectangle(r, 6.0f);
    if (lay::rec) lay::rec->boxes.push_back({r, "tab " + t, true});
    g.setColour(col::ink);
    g.setFont(font(Face::label, 14.0f * LG).italicised());
    g.drawText(t, r, juce::Justification::centred);
}
void pill(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r)
{
    g.setColour(col::line);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    if (lay::rec) lay::rec->boxes.push_back({r, "pill " + t, false});
    g.setColour(col::ink);
    g.setFont(font(Face::label, 12.5f * LG));
    g.drawText(t, r, juce::Justification::centred);
}
} // namespace

namespace
{
/* a knob's printed scale, as on the instrument: 0 a thin ring with nine ticks out of it (the oscillators, TEMPO),
 * 1 a crown of fine ticks with longer ones (the filter and amplifier), 2 a ring cut by sixteen (the subharmonics'
 * dividers), 3 a crown for the middle knobs (the levels), 4 eleven short spokes (the steps), 5 a dial: a ring of
 * sixteen spokes (the rhythms), 6 a few small ticks (SPACE). Over 300 degrees, open at the bottom. */
void ringScale(juce::Graphics &g, float x, float y, float d, int style)
{
    const float r = d * 0.5f;
    g.setColour(col::legend.withAlpha(0.9f));
    auto tick = [&](float a, float r0, float r1, float w) { g.drawLine(x + r0 * std::sin(a), y - r0 * std::cos(a), x + r1 * std::sin(a), y - r1 * std::cos(a), w); };
    float outer = r;
    switch (style) {
    case 0: {
        const float rr = r + 16.0f;
        juce::Path arc;
        arc.addCentredArc(x, y, rr, rr, 0.0f, deg(-150.0f), deg(150.0f), true);
        g.strokePath(arc, juce::PathStrokeType(1.6f));
        for (int i = 0; i < 9; i++) tick(deg(-150.0f + 300.0f * (float)i / 8.0f), rr, rr + 8.0f, 1.6f);
        outer = rr + 8.6f;
        break;
    }
    case 1:
    case 3: {
        const int n = style == 1 ? 41 : 31;
        const float gap = style == 1 ? 8.0f : 6.0f, ln = style == 1 ? 20.0f : 15.0f, sh = style == 1 ? 13.0f : 9.0f;
        for (int i = 0; i < n; i++) {
            const bool lng = i % 5 == 0;
            tick(deg(-150.0f + 300.0f * (float)i / (float)(n - 1)), r + gap, r + (lng ? ln : sh), lng ? 1.6f : 1.05f);
        }
        outer = r + ln + 0.6f;
        break;
    }
    case 2: {
        const float rr = r + 14.0f;
        juce::Path arc;
        arc.addCentredArc(x, y, rr, rr, 0.0f, deg(-150.0f), deg(150.0f), true);
        g.strokePath(arc, juce::PathStrokeType(1.4f));
        for (int i = 0; i < 16; i++) tick(deg(-150.0f + 300.0f * (float)i / 15.0f), r + 5.0f, rr, 1.3f);
        outer = rr + 0.8f;
        break;
    }
    case 4:
        for (int i = 0; i < 11; i++) tick(deg(-150.0f + 300.0f * (float)i / 10.0f), r + 5.0f, r + 12.0f, 1.4f);
        outer = r + 12.6f;
        break;
    case 5: {
        const float r0 = r + 4.0f, r1 = r + 15.0f;
        g.drawEllipse(juce::Rectangle<float>(2 * r1, 2 * r1).withCentre({x, y}), 1.4f);
        for (int i = 0; i < 16; i++) tick(deg(-150.0f + 300.0f * (float)i / 15.0f), r0, r1, 1.2f);
        outer = r1 + 0.8f;
        break;
    }
    default:
        for (int i = 0; i < 7; i++) tick(deg(-150.0f + 300.0f * (float)i / 6.0f), r + 4.0f, r + 10.0f, 1.2f);
        outer = r + 10.6f;
        break;
    }
    if (lay::rec) lay::rec->rings.push_back({{x, y}, outer, style == 5 ? 180.0f : 150.0f});
}
/* a patch point's name: inputs printed light on the coat, outputs dark in a light box (as on the instrument) */
void jackName(juce::Graphics &g, const juce::String &t, float cx, float y, bool out)
{
    auto f = cfont(14.5f * LG);
    const float w = 86.0f;
    if (out) {
        float tw = juce::jmin(w, textWidth(f, t) + 7.0f);
        auto b = juce::Rectangle<float>(tw, 17.0f).withCentre({cx, y + 9.0f});
        g.setColour(col::legend.withAlpha(0.92f));
        g.fillRect(b);
        g.setColour(col::chassis);
        g.setFont(f);
        g.drawFittedText(t, b.toNearestInt(), juce::Justification::centred, 1, 0.8f);
        if (lay::rec) lay::rec->boxes.push_back({b, t, false});
    } else
        legend(g, t, cx, y - 1.0f, 14.5f, w);
}
/* a small square glyph for the waves: kind 0 saw, 1 square, 2 both */
void waveGlyph(juce::Graphics &g, int kind, juce::Point<float> c, float s)
{
    juce::Path p;
    const float w = s, h = s * 0.6f, x0 = c.x - w * 0.5f, y0 = c.y - h * 0.5f;
    if (kind == 0) { p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); }
    else if (kind == 1) { p.startNewSubPath(x0, y0 + h); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y0 + h); p.lineTo(x0 + w, y0 + h); p.lineTo(x0 + w, y0); }
    else {
        p.startNewSubPath(x0, y0 + h); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.3f, y0); p.lineTo(x0 + w * 0.3f, y0 + h);
        p.lineTo(x0 + w * 0.42f, y0 + h);
        p.startNewSubPath(x0 + w * 0.58f, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h);
    }
    g.setColour(col::legend);
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    if (lay::rec) lay::rec->boxes.push_back({{x0, y0, w, h}, "wave " + juce::String(kind), false});
}
} // namespace

void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    auto face = Rectangle<float>(CHEEK, 0, IW, (float)H);
    drawPanelFace(g, face, sc);
    g.setColour(juce::Colours::black.withAlpha(0.42f));   /* (deep black anodising, in a dim room) */
    g.fillRect(face);
    lay::Rec rec;
    static const bool check = std::getenv("UBOOT_LAYCHECK") != nullptr;
    if (check) lay::rec = &rec;
    std::map<int, Point<float>> at;
    for (auto &k : KNOBS) at[k.p] = {X(k.u), Y(k.v)};
    Rectangle<float> tSeq1, tSeq2, tPoly, tTempo, tOsc, tVcf, tVca;
    /* the knobs' print: their scales and names (above them, as on the instrument) */
    for (auto &k : KNOBS) {
        const float x = X(k.u), y = Y(k.v), d = k.size == 0 ? DB : k.size == 1 ? DM : DS;
        ringScale(g, x, y, d, k.scale);
        const String nm = String::fromUTF8(k.name);
        if (k.p == P_SPACE) { legend(g, nm, x + 58.0f, y - 11.0f, 16.0f, 64.0f); continue; }
        const float size = k.size == 0 ? 22.0f : k.size == 1 ? 18.0f : 15.0f;
        const float ty = y - d * 0.5f - (k.size == 0 ? 60.0f : k.size == 1 ? 50.0f : (k.scale == 5 ? 40.0f : 36.0f));
        legend(g, nm, x, ty, size, k.size == 2 ? 104.0f : 200.0f);
        auto tr = Rectangle<float>(textWidth(cfont(size), nm), size * 1.3f).withCentre({x, ty + size * 0.7f});
        if (k.p == P_TEMPO) tTempo = tr;
        if (k.p == P_CUTOFF) tVcf = tr;
        if (k.p == P_VCA_ATK) tVca = tr;
        if (*k.lo) legend(g, k.lo, x - d * 0.5f - 8.0f, y + d * 0.5f + 12.0f, 15.0f, 40);
        if (*k.hi) legend(g, k.hi, x + d * 0.5f + 8.0f, y + d * 0.5f + 12.0f, 15.0f, 40);
    }
    /* the sequencers' and the rhythms' titles */
    const float cxSeq = (X(SU[0]) + X(SU[3])) * 0.5f;
    auto title = [&](const String &t, float cx, float y, float size) {
        legend(g, t, cx, y, size, 260.0f);
        return Rectangle<float>(textWidth(cfont(size), t), size * 1.3f).withCentre({cx, y + size * 0.7f});
    };
    tSeq1 = title("SEQUENCER 1", cxSeq, Y(0.0517f) - 13.0f, 20.0f);
    tSeq2 = title("SEQUENCER 2", cxSeq, Y(0.2438f) - 13.0f, 20.0f);
    tPoly = title("POLYRHYTHM", cxSeq, Y(0.4335f) - 22.0f, 20.0f);
    /* the rhythms' lines: from the dial down to its two keys (not noted for the check: they start at the dial) */
    g.setColour(col::legend.withAlpha(0.8f));
    for (int r = 0; r < 4; r++) {
        const float x = X(SU[r]);
        g.drawLine(x, Y(0.5135f) + DS * 0.5f + 16.0f, x, Y(0.6121f) - 17.0f - 2.0f, 1.4f);
        g.drawLine(x, Y(0.6121f) + 17.0f + 2.0f, x, Y(0.6823f) - 17.0f - 2.0f, 1.4f);
    }
    /* OSCILLATORS: the line over both, its name in the middle, the boxed 1 and 2 at its ends, the middle line down */
    {
        const float y = Y(0.0296f) + 2.0f, x0 = X(0.2691f), x1 = X(0.6164f), cx = X(UC);
        const float tw = textWidth(cfont(22.0f), "OSCILLATORS");
        tOsc = title("OSCILLATORS", cx, y - 15.0f, 22.0f);
        g.setColour(col::legend.withAlpha(0.85f));
        lay::line(g, x0, y, cx - tw * 0.5f - 12.0f, y, 1.6f);
        lay::line(g, cx + tw * 0.5f + 12.0f, y, x1, y, 1.6f);
        g.drawLine(x0, y, x0, y + 14.0f, 1.6f);
        g.drawLine(x1, y, x1, y + 14.0f, 1.6f);
        for (int i = 0; i < 2; i++) {
            auto b = Rectangle<float>(26.0f, 26.0f).withCentre({i ? x1 - 22.0f : x0 + 22.0f, y + 21.0f});
            g.drawRect(b, 1.5f);
            g.setFont(cfont(18.0f));
            g.drawText(i ? "2" : "1", b, Justification::centred);
            if (lay::rec) lay::rec->boxes.push_back({b, i ? "box 2" : "box 1", true});
        }
        /* the middle line, broken where the lights and keys of SEQ OCT and QUANTIZE sit */
        lay::line(g, cx, y + 18.0f, cx, Y(OCTV[0]) - 16.0f, 1.4f);
        lay::line(g, cx, Y(0.2796f) + 30.0f, cx, Y(QV[0]) - 16.0f, 1.4f);
        lay::line(g, cx, Y(0.6638f) + 30.0f, cx, Y(0.925f), 1.4f);
        /* the lights' names */
        const char *oct[3] = {"\xc2\xb1" "5", "\xc2\xb1" "2", "\xc2\xb1" "1"};
        for (int i = 0; i < 3; i++) legend(g, String::fromUTF8(oct[i]), cx + 32.0f, Y(OCTV[i]) - 10.0f, 15.0f, 34.0f);
        const char *qn[4] = {"12-ET", "8-ET", "12-JI", "8-JI"};
        for (int i = 0; i < 4; i++) legend(g, qn[i], cx + 40.0f, Y(QV[i]) - 10.0f, 14.5f, 46.0f);
    }
    /* SEQ ASSIGN: a bracket round each oscillator's three keys, its name in the top line */
    for (int s = 0; s < 2; s++) {
        const float xa = X(s ? 0.4897f : 0.3077f) - 42.0f, xb = X(s ? 0.5752f : 0.3921f) + 42.0f, yt = Y(0.5382f) - 34.0f, yb = Y(0.5382f) + 4.0f;
        const String t = s ? "SEQ 2 ASSIGN" : "SEQ 1 ASSIGN";
        const float cx = (xa + xb) * 0.5f, tw = textWidth(cfont(14.5f), t);
        legend(g, t, cx, yt - 10.0f, 14.5f, 140.0f);
        g.setColour(col::legend.withAlpha(0.8f));
        lay::line(g, xa, yt, cx - tw * 0.5f - 8.0f, yt, 1.3f);
        lay::line(g, cx + tw * 0.5f + 8.0f, yt, xb, yt, 1.3f);
        g.drawLine(xa, yt, xa, yb, 1.3f);
        g.drawLine(xb, yt, xb, yb, 1.3f);
    }
    /* the wave toggles' names and pictures: up the square, the middle both, down the saw */
    for (int v = 0; v < 2; v++) {
        const float x = X(v ? 0.5937f : 0.2850f), y = Y(0.2057f);
        legend(g, v ? "VCO 2 WAVE" : "VCO 1 WAVE", x, y - 78.0f, 16.0f, 110.0f);
        waveGlyph(g, 1, {x, y - 50.0f}, 14.0f);
        waveGlyph(g, 2, {v ? x + 36.0f : x - 36.0f, y}, 20.0f);
        waveGlyph(g, 0, {x, y + 50.0f}, 14.0f);
    }
    /* by TEMPO: the clock's light; the sections' click targets (no frames on this panel: a click on a name zooms) */
    szoom::record(Rectangle<float>(X(0.0f), 0, X(0.262f) - X(0.0f), Y(0.235f)), tSeq1);
    szoom::record(Rectangle<float>(X(0.0f), Y(0.19f), X(0.262f) - X(0.0f), Y(0.43f) - Y(0.19f)), tSeq2);
    szoom::record(Rectangle<float>(X(0.0f), Y(0.40f), X(0.262f) - X(0.0f), Y(0.72f) - Y(0.40f)), tPoly);
    szoom::record(Rectangle<float>(X(0.0f), Y(0.70f), X(0.262f) - X(0.0f), Y(0.94f) - Y(0.70f)), tTempo);
    szoom::record(Rectangle<float>(X(0.262f), 0, X(0.625f) - X(0.262f), Y(0.94f)), tOsc);
    szoom::record(Rectangle<float>(X(0.615f), 0, X(0.81f) - X(0.615f), Y(0.49f)), tVcf);
    szoom::record(Rectangle<float>(X(0.615f), Y(0.47f), X(0.81f) - X(0.615f), Y(0.94f) - Y(0.47f)), tVca);
    /* the patch bay */
    {
        auto f = cfont(20.0f);
        g.setFont(f);
        g.setColour(col::legend);
        float cx = X(0.9034f), w1 = textWidth(f, "IN / "), w2 = textWidth(f, "OUT") + 6.0f;
        float x = cx - (w1 + w2) * 0.5f, y = Y(0.0394f) - 11.0f;
        g.drawText("IN / ", Rectangle<float>(x, y, w1, 22), Justification::centredLeft);
        g.fillRect(Rectangle<float>(x + w1, y + 1.0f, w2, 20));
        g.setColour(col::chassis);
        g.drawText("OUT", Rectangle<float>(x + w1, y + 1.0f, w2, 20), Justification::centred);
        szoom::record(Rectangle<float>(X(0.81f), 0, X(1.0f) - X(0.81f), Y(0.94f)), Rectangle<float>(x, y, w1 + w2, 22));
    }
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 4; c++) {
            const int gi = GRID[r][c];
            const bool out = gi < 0;
            jackName(g, out ? OUT_NAME[-1 - gi] : IN_NAME[gi], X(PBU[c]) + (gi == I_MIDI ? 6.0f : 0.0f), Y(PBV[r]) - 47.0f, out);
        }
    g.setColour(col::legend.withAlpha(0.8f));
    g.drawLine(X(0.8127f) + 9.0f, Y(0.8067f), X(0.8127f) + 15.0f, Y(0.8067f), 1.5f);   /* (MIDI's light: "-") */
    /* the name, bottom left, as the instrument has its own */
    {
        auto f = cfont(44.0f);
        g.setFont(f);
        g.setColour(col::legend);
        const float x = X(0.112f), y = Y(0.963f) - 24.0f;
        g.drawText("U-BOOT", Rectangle<float>(x, y, 260, 48), Justification::centredLeft);
        float w = textWidth(f, "U-BOOT");
        g.fillRect(Rectangle<float>(x + w + 12.0f, y + 10.0f, 2.0f, 28.0f));
        g.setFont(cfont(18.0f));
        g.drawText("POLYRHYTHMIC", Rectangle<float>(x + w + 24.0f, y + 6.0f, 260, 20), Justification::centredLeft);
        g.drawText("SUBHARMONIC SYNTHESIZER", Rectangle<float>(x + w + 24.0f, y + 24.0f, 260, 20), Justification::centredLeft);
        if (lay::rec) lay::rec->boxes.push_back({Rectangle<float>(x, y + 6.0f, w + 24.0f + textWidth(cfont(18.0f), "SUBHARMONIC SYNTHESIZER"), 38.0f), "name", false});
    }
    /* the maker's tag: a worn sticker bottom right */
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-0.014f, X(0.912f), Y(0.963f)));
        drawTag(g, Rectangle<float>(150, 34).withCentre({X(0.912f), Y(0.963f)}), col::legend.withAlpha(0.9f), RectanglePlacement::centred);
    }
    for (float u : {0.027f, 0.2427f, 0.7230f, 0.9604f}) drawScrew(g, {X(u), Y(0.027f)}, 7.0f);
    for (float u : {0.0253f, 0.3905f, 0.7760f, 0.9604f}) drawScrew(g, {X(u), Y(0.963f)}, 7.0f);
    drawPanelEdge(g, face);
    /* a few years of use: dust and smudges between the controls, never on them */
    std::vector<Rectangle<float>> keepOut, knobs;
    for (auto *c : getChildren())
        if (c->isVisible()) {
            if (auto *k = dynamic_cast<Knob *>(c)) knobs.push_back(k->cap() + k->getPosition().toFloat());
            else keepOut.push_back(c->getBounds().toFloat());
        }
    if (check) {
        lay::rec = nullptr;
        std::fprintf(stderr, "LAYOUT: %d problems\n", lay::report(rec));
    }
    rvart::wear(g, face, 1.0f / sc, {at[P_CUTOFF], at[P_TEMPO], at[P_VCO1_FREQ], at[P_S1_2], at[P_R2]}, keepOut, knobs);
    /* the mood of a dim studio: the lamp's soft pool on the left half, the far right and the corners falling into the dark */
    {
        ColourGradient v(Colours::transparentBlack, X(0.36f), Y(0.42f), Colours::black.withAlpha(0.55f), X(1.02f), Y(1.1f), true);
        v.addColour(0.45, Colours::black.withAlpha(0.08f));
        g.setGradientFill(v);
        g.fillRect(face);
        ColourGradient top(Colours::black.withAlpha(0.22f), 0, 0, Colours::transparentBlack, 0, Y(0.16f), false);
        g.setGradientFill(top);
        g.fillRect(face.withHeight(Y(0.16f)));
        ColourGradient bot(Colours::transparentBlack, 0, Y(0.86f), Colours::black.withAlpha(0.25f), 0, (float)H, false);
        g.setGradientFill(bot);
        g.fillRect(face.withTop(Y(0.86f)));
    }
    /* the walnut cheeks */
    drawWood(g, Rectangle<float>(0, 0, CHEEK, (float)H), 11);
    drawWood(g, Rectangle<float>((float)W - CHEEK, 0, CHEEK, (float)H), 23);
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (!keptTried) {   /* (a window opened again: the picture the last one drew, if it fits) */
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) { background = keptFace->img; backgroundScale = full; }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background; keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::paintOverChildren(juce::Graphics &g)
{
    if (edit != nullptr && edit->isVisible()) return;   /* (no cables over the EDIT view) */
    auto cab = proc.cables();
    int n = 0;
    for (auto &c : cab)
        if (c.out >= 0 && c.in >= 0) {
            auto a = jackCentre(true, c.out), b = jackCentre(false, c.in);
            paintCable(g, a, b, juce::Colour(CABLE_COL[(c.out * 3 + c.in) % 8]), c.in, true, true);
            n++;
        }
    if (dragOut >= 0)
        paintCable(g, jackCentre(true, dragOut), dragAt, juce::Colour(CABLE_COL[(dragOut * 5) % 8]), 1, true, true);
    else if (dragIn >= 0)
        paintCable(g, dragAt, jackCentre(false, dragIn), juce::Colour(CABLE_COL[(dragIn * 5) % 8]), 1, true, true);
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    auto cab = proc.cables();
    bool same = cab.size() == cablesShown.size();
    for (size_t i = 0; same && i < cab.size(); i++) same = cab[i].out == cablesShown[i].out && cab[i].in == cablesShown[i].in;
    if (!same) {
        cablesShown = cab;
        repaint();
    }
    if (int i = watch.poll(proc); i >= 0 && isShowing()) {
        auto *moved = proc.getParameters()[i];
        for (int p = 0; p < NPARAM; p++)
            if (proc.param(p) == moved) { touch(p); break; }
    }
}

std::vector<szoom::Section> Panel::zoomSections()
{
    auto v = szoom::collect([this](juce::Graphics &g) { paintBackground(g, 1.0f); });
    return v;
}

/* ============================================================================== the editor === */
UbootEditor::UbootEditor(UbootProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, UbootPanel::W, UbootPanel::H);
    auto sections = [this] {
        zoom.setSections(swtd::HelpSettings::zoom() && proc.uiView.load() != 1 ? panel.zoomSections() : std::vector<szoom::Section>());
    };
    sections();
    panel.onView = sections;
    const double W = UbootPanel::W, H = UbootPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.3, 1.6, fit);
    /* the first time: at most 100 % and about 70 % of the screen (a host's own frame round it); after that as it was
       left, never larger than the screen */
    double first = juce::jmin(1.0, 0.70 * area.getWidth() / W, 0.70 * area.getHeight() / H);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.3), (int)(H * 0.3), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("U-BOOT", first);
    s = juce::jlimit(0.3, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, juce::String::fromUTF8("U-BOOT"));
    help.withZoom();
    help.onChange = sections;
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<WaveToggle *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Pad *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Window *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<TextKey *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<swtd::drag::Key *>(&c)) {
            swtd::Found f;
            f.label = k->what() == swtd::drag::Key::WAV ? "DRAG WAV" : "DRAG MIDI";
            return f;
        }
        if (auto *k = dynamic_cast<PatchJack *>(&c)) return k->tip();
        return {};
    });
    if (welcome::pending("U-BOOT")) {
        welcome::Card::Info wi;
        wi.plugin = "U-BOOT";
        wi.title = "U-BOOT";
        wi.glow = rvui::col::accent;
        for (int i = 1; i < ub::NFACTORY && i <= 3; i++) {
            juce::String n(ub::FACTORY[i].name);
            wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n);
        }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<UbootEditor>(this)] {
            if (sp != nullptr) sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

UbootEditor::~UbootEditor()
{
    mknob::release();
    if (sized && getWidth() > 0) {
        double s = (double)getWidth() / (double)UbootPanel::W;
        proc.uiScale = (float)s;
        proc.uiScaleSet = true;
        winsize::remember("U-BOOT", s);
    }
}

void UbootEditor::placeHelp()
{
    /* (under the panel, right of PHONE) */
    {   /* ? + Ko-fi centred between the screw beside PHONE and the logo, level with PHONE */
        auto ph = panel.phoneArea();
        help.place(0.8017f, ph.getCentreY() / (float)UbootPanel::H, ph.getHeight() / (float)UbootPanel::W);
    }
}

void UbootEditor::resized()
{
    const float s = (float)getWidth() / (float)UbootPanel::W;
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("U-BOOT", (double)s);
}
