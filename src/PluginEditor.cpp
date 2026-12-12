/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "PluginEditor.h"
#include <cstdlib>
#include <map>
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "BinaryData.h"
#include "ui/FlutedKnob.h"
#include "ui/Keys.h"

using namespace rvui;
using namespace ub;
using Panel = UbootPanel;

namespace
{
constexpr float PI = 3.14159265f;
constexpr float LG = 1.0f;                      /* (the legends' print factor: one place for all of them) */
inline float deg(float d) { return d * PI / 180.0f; }
/* the panel as on the instrument (measured from its photo): inner width : height = 2.36 : 1, the walnut cheeks either
 * side; everything placed by its fraction of the panel (u across the inner panel, v down) */
constexpr float CHEEK = 36, IW = 2032, PH = 860;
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
/* the sizes: the big knobs' skirt, the small knobs, the jacks' nuts, the keys, the bit lights */
constexpr float DB = 110, DS = 40;
/* the patch bay's grid as printed: (in: index into In, out: -1 - index into Out) */
const int GRID[8][4] = {
    {I_VCO_VOCT, I_MVCO_SYNC, I_MVCO_VOCT, -1 - O_VCA},
    {I_BLEND, -1 - O_MVCO, -1 - O_NOISE, -1 - O_MIXER},
    {I_VCW_IN, I_FOLD, I_VCW_VCA, -1 - O_EG1},
    {I_VCF_IN, I_CUTOFF, I_VCF_VCA, -1 - O_EG2},
    {I_UMIX1, I_UMIX2, -1 - O_UMIX, I_EG2_TRIG},
    {I_CLOCK1, I_FLIP1, -1 - O_SEQ1CV, -1 - O_SEQ1TRIG},
    {I_CLOCK2, I_FLIP2, -1 - O_SEQ2CV, -1 - O_SEQ2TRIG},
    {I_MIDI, I_TRIGGER, I_RESET, -1 - O_CLOCK},
};
/* every knob: where it stands (measured from the instrument), big or small, its print */
struct KnobAt {
    int p;
    float u, v;
    bool big;
    const char *name, *lo, *hi;
    int style;          /* big: 0 a ring with a few ticks, 1 a crown of fine ticks; small: 0 plain, 1 arrow to the left, 2 at the end of an arrow, 3 its name beside it */
};
const KnobAt KNOBS[] = {
    {P_VCO_FREQ, 0.047f, 0.170f, true, "VCO FREQUENCY", "20Hz", "5kHz", 0},
    {P_VCO_EG1, 0.139f, 0.187f, false, "EG1 AMT", "(-)", "(+)", 1},
    {P_VCO_SEQ1, 0.193f, 0.187f, false, "SEQ1 AMT", "", "QTZ", 2},
    {P_FM, 0.163f, 0.333f, false, "MOD\xe2\x86\x92VCO FM AMT", "", "", 0},
    {P_MOD_FREQ, 0.045f, 0.468f, true, "MOD VCO FREQUENCY", "LO", "1.3kHz", 0},
    {P_MOD_EG1, 0.137f, 0.477f, false, "EG1 AMT", "(-)", "(+)", 1},
    {P_MOD_SEQ2, 0.191f, 0.477f, false, "SEQ2 AMT", "", "QTZ", 2},
    {P_VCO_LVL, 0.252f, 0.146f, false, "VCO LVL", "", "", 0},
    {P_NOISE_LVL, 0.295f, 0.240f, false, "NOISE LVL", "", "", 0},
    {P_RING_LVL, 0.251f, 0.331f, false, "RING MOD LVL", "", "", 0},
    {P_NOISE_TONE, 0.295f, 0.421f, false, "NOISE TONE", "", "", 0},
    {P_MOD_LVL, 0.251f, 0.518f, false, "MOD VCO LVL", "", "", 0},
    {P_FOLD, 0.371f, 0.170f, true, "VCW FOLD", "", "", 1},
    {P_VCW_EG1, 0.451f, 0.182f, false, "EG1 / CV AMT", "(-)", "(+)", 1},
    {P_VCW_SEQ1, 0.507f, 0.182f, false, "SEQ1 AMT", "", "", 2},
    {P_BIAS, 0.589f, 0.170f, true, "VCW BIAS", "(-)", "(+)", 1},
    {P_BLEND, 0.681f, 0.170f, true, "BLEND", "VCW", "VCF", 1},
    {P_VOLUME, 0.770f, 0.170f, true, "VOLUME", "", "", 1},
    {P_CUTOFF, 0.371f, 0.468f, true, "VCF CUTOFF", "20Hz", "20kHz", 1},
    {P_VCF_EG1, 0.451f, 0.474f, false, "EG1 / CV AMT", "(-)", "(+)", 1},
    {P_VCF_SEQ2, 0.507f, 0.474f, false, "SEQ2 AMT", "", "", 2},
    {P_RES, 0.590f, 0.468f, true, "RESONANCE", "", "", 1},
    {P_FMODE, 0.681f, 0.468f, true, "FILTER MODE", "LP", "BP", 1},
    {P_UMIX1, 0.772f, 0.468f, true, "U MIX 1 LVL", "", "", 1},
    {P_TEMPO, 0.116f, 0.775f, true, "TEMPO", "", "", 0},
    {P_CORRUPT1, 0.356f, 0.694f, false, "CORRUPT", "", "", 0},
    {P_CORRUPT2, 0.356f, 0.857f, false, "CORRUPT", "", "", 0},
    {P_RANGE1, 0.588f, 0.690f, false, "SEQ1 CV RANGE", "", "", 0},
    {P_RANGE2, 0.588f, 0.854f, false, "SEQ2 CV RANGE", "", "", 0},
    {P_TRIGMIX, 0.686f, 0.766f, true, "EG TRIG MIX", "SEQ1", "SEQ2", 1},
    {P_EG1_DEC, 0.768f, 0.688f, false, "EG1 DECAY", "", "", 0},
    {P_EG2_DEC, 0.768f, 0.851f, false, "EG2 (VCA) DECAY", "", "", 0},
    {P_SPACE, 0.473f, 0.567f, false, "SPACE", "", "", 3},          /* (U-BOOT's own: the reverb, in the gap over BITS) */
};
constexpr float U_ORDER = 0.480f, V_ORDER = 0.327f;
/* the sequencers' keys: four columns, three rows; the bits; the patch bay */
constexpr float BU[4] = {0.191f, 0.229f, 0.269f, 0.309f}, BV[3] = {0.696f, 0.775f, 0.860f};
constexpr float LEDU0 = 0.402f, LEDDU = 0.0198f, LEDV1 = 0.690f, LEDV2 = 0.854f;
constexpr float PBU[4] = {0.831f, 0.873f, 0.915f, 0.957f};
constexpr float PBV[8] = {0.129f, 0.232f, 0.333f, 0.436f, 0.538f, 0.641f, 0.745f, 0.848f};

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
    juce::Image im(juce::Image::ARGB, juce::jmax(1, (int)std::ceil((float)c.getWidth() * sc)), juce::jmax(1, (int)std::ceil((float)c.getHeight() * sc)), true);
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
        if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *ctx = ed->getHostContext())
                if (auto menu = ctx->getContextMenuForParameter(p))
                    menu->showNativeMenu(ed->getMouseXYRelative());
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
    float angleNow() const
    {
        const int v = panel.proc.value(p);
        if (!angles.empty()) return deg(angles[(size_t)juce::jlimit(0, (int)angles.size() - 1, v - PARAMS[p].lo)]);
        const float t = (float)(v - PARAMS[p].lo) / (float)(PARAMS[p].hi - PARAMS[p].lo);
        return deg(-150.0f + 300.0f * t);
    }
    /* the Labyrinth's knobs: big ones fluted with a spun cap, small ones glossy domes (mknob, src/ui/FlutedKnob.cpp) */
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
        panel.proc.param(p)->beginChangeGesture();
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
                    pp->beginChangeGesture();
                    pp->setValueNotifyingHost(pp->convertTo0to1((float)i));
                    pp->endChangeGesture();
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
        panel.proc.param(p)->endChangeGesture();
        rvart::setFastRender(false);
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int dir = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (!dir) return;
        const int range = PARAMS[p].hi - PARAMS[p].lo;
        auto *q = panel.proc.param(p);
        q->beginChangeGesture();
        set(juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) + dir * (range > 100 ? 10 : 1)));
        q->endChangeGesture();
        panel.touch(p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        auto *q = panel.proc.param(p);
        q->beginChangeGesture();
        q->setValueNotifyingHost(q->getDefaultValue());
        q->endChangeGesture();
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

/* --------------------------------------------------------------------------- a slide switch --- */
/* the chrome lever in its black slot (vertical: positions top to bottom; across: left to right), a value for each */
class Slide : public juce::Component, public Panel::Live
{
public:
    Slide(Panel &pn, int param, bool across, std::vector<int> values) : panel(pn), p(param), horiz(across), vals(std::move(values)) {}
    static constexpr float LEN = 62, WID = 22;
    static juce::Rectangle<float> boundsAt(float x, float y, bool across) { return across ? juce::Rectangle<float>(LEN + 34, WID + 44).withCentre({x, y}) : juce::Rectangle<float>(WID + 44, LEN + 34).withCentre({x, y}); }
    int index() const
    {
        int v = panel.proc.value(p);
        for (size_t i = 0; i < vals.size(); i++) if (vals[i] == v) return (int)i;
        return 0;
    }
    juce::Point<float> posOf(int i) const
    {
        auto c = getLocalBounds().toFloat().getCentre();
        float t = vals.size() < 2 ? 0.0f : ((float)i / (float)(vals.size() - 1) - 0.5f) * (LEN - WID);
        return horiz ? c.translated(t, 0.0f) : c.translated(0.0f, t);
    }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintSlide(gg); }); }
    void paintSlide(juce::Graphics &g)
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        auto slot = horiz ? Rectangle<float>(LEN, WID).withCentre(c) : Rectangle<float>(WID, LEN).withCentre(c);
        /* the slot: a black hole in the steel, its far edge catching a hair of light */
        g.setColour(Colour(0xff050506));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.8f), slot.getX(), slot.getY(), Colours::transparentBlack, slot.getX(), slot.getY() + 6.0f, false));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setColour(Colours::white.withAlpha(0.07f));
        g.drawRoundedRectangle(slot.expanded(0.6f), WID * 0.5f, 0.8f);
        /* the lever: rendered chrome, leaning to its position */
        auto tip = posOf(index());
        float off = horiz ? tip.x - c.x : tip.y - c.y;
        rvart::chromeLever(g, c, horiz, off, LEN, WID);
    }
    void poll() override
    {
        int i = index();
        if (i != shown) { shown = i; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        pick(e.position);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) pick(e.position);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    const int p;

private:
    Panel &panel;
    bool horiz;
    std::vector<int> vals;
    int shown = -1;
    void pick(juce::Point<float> at)
    {
        int best = 0;
        float bd = 1e9f;
        for (size_t i = 0; i < vals.size(); i++) {
            float dd = posOf((int)i).getDistanceFrom(at);
            if (dd < bd) { bd = dd; best = (int)i; }
        }
        if (vals[(size_t)best] != panel.proc.value(p)) {
            panel.proc.setValue(p, vals[(size_t)best]);
            panel.touch(p);
        }
    }
};

/* ---------------------------------------------------------------------------- a round key --- */
class Cap : public juce::Component, public Panel::Live
{
public:
    Cap(std::function<void(bool)> press, std::function<bool()> lit = {}) : onPress(std::move(press)), isLit(std::move(lit)) {}
    static constexpr float D = 26;
    /* a round plastic key in its dark hole, rendered as BA-55 renders its step buttons (pixel by pixel, lit by the
       desk lamp, the room in its gloss); every key its own wear and sits a hair differently. Pressed it sinks. */
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        const float d = b.getWidth() - 14.0f, margin = 3.0f;
        const float px = jlimit(1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor() * 1.0f);
        const float gloss = big ? 0.85f : 0.55f;
        auto img = keys::key(d, margin, colour, (juce::uint32)seed, gloss, px);
        auto c = b.getCentre();
        Random rr(seed);
        c.x += (rr.nextFloat() - 0.5f) * 0.7f;
        c.y += (rr.nextFloat() - 0.5f) * 0.5f + (down ? 0.8f : 0.0f);
        const float S = d + margin * 2.0f;
        /* the shadow it casts away from the lamp (upper left), soft, inside its own square */
        const auto L = lightAt((float)getX() + c.x, (float)getY() + c.y);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(down ? 0.35f : 0.55f), c.x + 1.6f, c.y + 2.4f, Colours::transparentBlack, c.x + 1.6f + S * 0.62f, c.y + 2.4f, true));
        g.fillEllipse(Rectangle<float>(S * 1.24f, S * 1.24f).withCentre(c.translated(1.6f, 2.4f)));
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.setOpacity(down ? 0.82f : 1.0f);
        g.drawImage(img, Rectangle<float>(S, S).withCentre(c));
        g.setOpacity(1.0f);
        g.setColour(Colours::black.withAlpha(jlimit(0.0f, 0.8f, L.dark)));
        g.fillEllipse(Rectangle<float>(S, S).withCentre(c).reduced(margin - 1.4f));
    }
    bool big = false;
    juce::Colour colour{0xff1d1e20};
    void poll() override {}
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) { if (menu && isShowing()) menu(); return; }
        down = true;
        repaint();
        if (onPress) onPress(true);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!down) return;
        down = false;
        repaint();
        if (onPress && !e.mods.isPopupMenu()) onPress(false);
    }
    juce::String label;
    std::function<void()> menu;      /* (right-click: what the original does with two keys at once) */
    int seed = 3;
    swtd::Found tip() const { swtd::Found f; f.label = label; return f; }

private:
    std::function<void(bool)> onPress;
    std::function<bool()> isLit;
    bool down = false;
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

/* ---------------------------------------------------------------------------- a bit's light --- */
/* a bicolour 3 mm lens: red where a bit is on, green where the play head stands (orange on an on bit), the write head
 * blinking cyan when it runs ahead of the play head; for a moment the scale or a length instead. A click flips the bit. */
class BitLed : public juce::Component, public Panel::Live
{
public:
    BitLed(Panel &pn, int c) : panel(pn), cell(c) {}
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(34, 34).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float r = 6.0f;
        float lr = red, lg = green;
        float v = jmax(lr, lg);
        /* the bits' two lights: cyan where a bit is on, lila where the play head stands (both: a mix of the two) */
        const float cr = 0.10f * lr + 0.72f * lg, cg = 0.88f * lr + 0.28f * lg, cb = 1.0f * lr + 1.0f * lg, m = jmax(0.001f, jmax(cr, jmax(cg, cb)));
        Colour lit = Colour::fromFloatRGBA(cr / m, cg / m, cb / m, 1.0f);
        /* this lens's own life: a 3 mm diffused LED is never a perfect disc - the die sits off-centre, the epoxy
           throws a streak where it is thicker, one shines a touch warmer or cooler, brighter or duller */
        Random rr(cell * 977 + 31);
        const float ox = (rr.nextFloat() - 0.5f) * 1.6f, oy = (rr.nextFloat() - 0.5f) * 1.4f;      /* the die */
        const float strength = 0.75f + 0.45f * rr.nextFloat();
        const float streakA = rr.nextFloat() * 3.1416f, streakL = 9.0f + 6.0f * rr.nextFloat();
        const float tint = (rr.nextFloat() - 0.5f) * 0.18f;
        lit = Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, lit.getFloatRed() + tint), lit.getFloatGreen(), jlimit(0.0f, 1.0f, lit.getFloatBlue() - tint * 0.5f), 1.0f);
        const float vv = v * strength;
        if (v > 0.02f) {
            /* the spill on the panel: an uneven halo (two offset blooms), and the epoxy's streak */
            for (int k = 0; k < 2; k++) {
                float gx = c.x + ox * (1.4f + k) + (rr.nextFloat() - 0.5f) * 2.0f, gy = c.y + oy * (1.4f + k) + (rr.nextFloat() - 0.5f) * 2.0f;
                float gr = (k ? 12.5f : 9.0f) * (0.9f + 0.1f * rr.nextFloat());
                ColourGradient glow(lit.withAlpha((k ? 0.26f : 0.42f) * vv), gx, gy, lit.withAlpha(0.0f), gx + gr, gy, true);
                g.setGradientFill(glow);
                g.fillEllipse(Rectangle<float>(gr * 2.0f, gr * 2.0f * (0.85f + 0.15f * rr.nextFloat())).withCentre({gx, gy}));
            }
            /* the epoxy's thicker side: a soft, stretched bloom one way, its length its own */
            Graphics::ScopedSaveState ss(g);
            g.addTransform(AffineTransform::rotation(streakA, c.x, c.y));
            ColourGradient st(lit.withAlpha(0.16f * vv), c.x, c.y, lit.withAlpha(0.0f), c.x + streakL, c.y, true);
            g.setGradientFill(st);
            g.fillEllipse(Rectangle<float>(streakL * 2.0f, streakL * 0.9f).withCentre(c));
        }
        /* the bezel (a hole in the steel), the lens: frosted epoxy, the die a bright spot off the middle */
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(r * 2.7f, r * 2.7f).withCentre(c.translated(0.6f, 1.0f)));
        g.setColour(Colour(0xff0c0d0c));
        g.fillEllipse(Rectangle<float>(r * 2.45f, r * 2.45f).withCentre(c));
        Colour off = Colour(0xff2a2c32).interpolatedWith(Colour(0xff34302c), rr.nextFloat() * 0.5f);
        Colour rim = off.interpolatedWith(lit.darker(0.55f), vv);
        g.setColour(rim);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        if (vv > 0.02f) {
            Colour hot = lit.interpolatedWith(Colours::white, 0.45f + 0.25f * rr.nextFloat());
            ColourGradient in(hot.withAlpha(jmin(1.0f, vv)), c.x + ox, c.y + oy, lit.withAlpha(0.55f * vv), c.x + ox + r * 1.1f, c.y + oy, true);
            in.addColour(0.35, lit.interpolatedWith(Colours::white, 0.2f).withAlpha(0.9f * jmin(1.0f, vv)));
            g.setGradientFill(in);
            g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
            g.setColour(Colours::white.withAlpha(0.55f * vv));
            g.fillEllipse(Rectangle<float>(r * 0.55f, r * 0.45f).withCentre(c.translated(ox, oy)));
        } else {
            /* unlit: the frosted lens shows the room dimly, the die a faint grey speck */
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), c.x - r * 0.4f, c.y - r * 0.4f, Colours::transparentWhite, c.x + r, c.y + r, true));
            g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
            g.setColour(Colours::white.withAlpha(0.05f));
            g.fillEllipse(Rectangle<float>(1.6f, 1.4f).withCentre(c.translated(ox, oy)));
        }
        /* the lamp's highlight on the dome: its place and size a little different on every lens */
        const float hx = -r * (0.30f + 0.12f * rr.nextFloat()), hy = -r * (0.36f + 0.1f * rr.nextFloat());
        g.setColour(Colours::white.withAlpha((0.22f + 0.22f * rr.nextFloat()) * (1.0f - 0.4f * vv)));
        g.fillEllipse(Rectangle<float>(r * (0.5f + 0.3f * rr.nextFloat()), r * (0.32f + 0.2f * rr.nextFloat())).withCentre(c.translated(hx, hy)));
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c).reduced(0.4f), 0.7f);
    }
    void poll() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const int s = cell / 8, b = cell % 8;
        float r = 0.0f, gg = 0.0f;
        if (panel.overlay != 0 && now < panel.overlayUntil) {
            if (panel.overlay == 1) {            /* the scale: all green, the chosen one red */
                const int q = panel.proc.value(P_QUANT);
                if (q == cell) r = 1.0f; else gg = 0.55f;
            } else if (panel.overlay == 2 || panel.overlay == 3) {
                const int ls = panel.overlay - 2;
                if (s == ls && b < panel.proc.value(ls ? P_LEN2 : P_LEN1)) gg = 1.0f;
            } else if (panel.overlay == 4)
                gg = ((int)(now / 120.0) % 2) ? 1.0f : 0.15f;
        } else {
            auto m = panel.proc.seqShown();
            const bool on = (m.bits[s] >> b) & 1;
            const bool run = panel.proc.led[3].load() > 0.5f;
            int ph[2] = {panel.proc.playHead[0].load(), panel.proc.playHead[1].load()};
            int wh[2] = {panel.proc.writeHead[0].load(), panel.proc.writeHead[1].load()};
            bool play = ph[0] == cell || ph[1] == cell;
            bool write = (wh[0] == cell && wh[0] != ph[0]) || (wh[1] == cell && wh[1] != ph[1]);
            bool inLen = b < panel.proc.value(s ? P_LEN2 : P_LEN1) || panel.proc.value(P_CHAIN);
            if (on) r = inLen ? 0.85f : 0.25f;
            if (play) { gg = 1.0f; if (on) r = 0.25f; }   /* (the play head lila, a touch of cyan on an on bit) */
            (void)run;
            if (write && ((int)(now / 160.0) % 2)) r = 1.0f;
        }
        if (std::abs(r - red) > 0.02f || std::abs(gg - green) > 0.02f) {
            red = r;
            green = gg;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        panel.proc.command(UbootProcessor::C_TOGGLE, cell);
    }
    swtd::Found tip() const { swtd::Found f; f.label = "BIT"; return f; }

private:
    Panel &panel;
    int cell;
    float red = -1.0f, green = -1.0f;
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

/* the SETTINGS menu: what the original keeps in its button combinations and its global settings */
void Panel::settingsMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m, clk, sc, buf;
    for (int i = 0; i < NCLOCK; i++) clk.addItem(100 + i, CLOCK_NAME[i], true, proc.value(P_CLOCK) == i);
    for (int i = 0; i < NSCALE; i++) sc.addItem(200 + i, juce::String(i + 1) + "  " + SCALE_NAME[i], true, proc.value(P_QUANT) == i);
    m.addSectionHeader("SETTINGS");
    m.addSubMenu("Clock: " + juce::String(CLOCK_NAME[proc.value(P_CLOCK)]), clk);
    m.addSubMenu("Quantizer: " + juce::String(SCALE_NAME[proc.value(P_QUANT)]), sc);
    m.addItem(1, "Keyboard plays the VCO's pitch", true, proc.value(P_KBD) != 0);
    m.addItem(2, "RESET in recalls the BUFFER", true, proc.value(P_RESET_RECALL) != 0);
    m.addItem(3, "CV outs unipolar (0..+5 V)", true, proc.value(P_UNIPOLAR) != 0);
    m.addSeparator();
    m.addItem(4, "BUFFER: save the sequences");
    m.addItem(5, "BUFFER: recall them");
    m.addItem(6, "Clear the sequences");
    m.addItem(7, "Pull all cables");
    m.addSeparator();
    m.addItem(8, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        auto &P = self->proc;
        if (r >= 100 && r < 100 + NCLOCK) { P.setValue(P_CLOCK, r - 100); self->touch(P_CLOCK); }
        else if (r >= 200 && r < 200 + NSCALE) { P.setValue(P_QUANT, r - 200); self->touch(P_QUANT); self->showOverlay(1); }
        else if (r == 1) P.setValue(P_KBD, P.value(P_KBD) ? 0 : 1);
        else if (r == 2) P.setValue(P_RESET_RECALL, P.value(P_RESET_RECALL) ? 0 : 1);
        else if (r == 3) P.setValue(P_UNIPOLAR, P.value(P_UNIPOLAR) ? 0 : 1);
        else if (r == 4) { P.button(Engine::B_BUFFER_SAVE); self->showOverlay(4, 700); self->say("BUFFER saved"); }
        else if (r == 5) { P.button(Engine::B_RECALL); self->say("BUFFER recalled"); }
        else if (r == 6) { P.button(Engine::B_CLEAR); self->say("Sequences cleared"); }
        else if (r == 7) { P.setCables({}); self->repaint(); }
        else if (r == 8) {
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
    auto knob = [&](int p, float u, float v, bool big) {
        auto *k = add<Knob>(*this, p, rvart::BLACK, big ? DB : DS);
        k->setBounds(Knob::boundsAt(X(u), Y(v), big ? DB : DS).toNearestInt());
        k->seed = seed++ * 7919 + (int)(u * 1000.0f) * 3 + (int)(v * 1000.0f);
        return k;
    };
    auto led = [&](float x, float y, std::function<float()> f) {
        auto *l = add<Led>(std::move(f));
        l->setBounds(Led::boundsAt(x, y).toNearestInt());
    };
    auto cap = [&](float u, float v, float d, const juce::String &label, juce::uint32 colour, std::function<void(bool)> f) {
        auto *c = add<Cap>(std::move(f));
        c->setBounds(juce::Rectangle<float>(d + 14, d + 14).withCentre({X(u), Y(v)}).toNearestInt());
        c->label = label;
        c->colour = juce::Colour(colour);
        c->seed = 300 + seed++;
        c->big = d > 30.0f;
        return c;
    };
    for (auto &k : KNOBS) knob(k.p, k.u, k.v, k.big);
    {
        auto *s = add<Slide>(*this, P_ORDER, false, std::vector<int>{OR_VCW_VCF, OR_PARALLEL, OR_VCF_VCW});
        s->setBounds(Slide::boundsAt(X(U_ORDER), Y(V_ORDER), false).toNearestInt());
    }
    /* the sequencers' keys */
    cap(0.053f, 0.696f, 46, "TRIGGER", 0xff4e5054, [this](bool down) { if (down) proc.button(Engine::B_TRIGGER); });
    cap(0.053f, 0.860f, 46, "RUN-STOP", 0xffd3302a, [this](bool down) {
        if (!down) return;
        if (proc.value(P_CLOCK) != CK_INT) { say("Host clock: the DAW's transport runs it"); return; }
        proc.setValue(P_RUN, proc.value(P_RUN) ? 0 : 1);
    });
    led(X(0.025f), Y(0.797f), [this] { return proc.led[3].load(); });
    struct Hold : juce::Timer {
        std::function<void()> fire;
        void timerCallback() override { stopTimer(); if (fire) fire(); }
    };
    auto *hold = new Hold();
    holdTimer.reset(hold);
    hold->fire = [this] { proc.button(Engine::B_BUFFER_SAVE); showOverlay(4, 700); say("BUFFER saved"); };
    auto key = [&](int col, int row, const juce::String &l, juce::uint32 colour, std::function<void(bool)> f) {
        return cap(BU[col], BV[row], 18, l, colour, std::move(f));
    };
    const juce::uint32 BLK = 0xff1a1b1d, BLUE = 0xff1f7fc4, RED = 0xffc8352c, TEAL = 0xff137a6a;
    auto *bufKey = key(0, 0, "BUFFER", BLK, [hold](bool down) { if (down) hold->startTimer(1000); else hold->stopTimer(); });
    bufKey->menu = [this] {
        juce::PopupMenu m;
        m.addItem(1, "Save the sequences (hold 1 s)");
        m.addItem(2, "Recall them");
        m.addItem(3, "Clear the sequences (BUFFER + RESET)");
        juce::Component::SafePointer<Panel> self(this);
        m.showMenuAsync(juce::PopupMenu::Options(), [self](int r) {
            if (!self) return;
            if (r == 1) { self->proc.button(Engine::B_BUFFER_SAVE); self->showOverlay(4, 700); self->say("BUFFER saved"); }
            if (r == 2) { self->proc.button(Engine::B_RECALL); self->say("BUFFER recalled"); }
            if (r == 3) { self->proc.button(Engine::B_CLEAR); self->say("Sequences cleared"); }
        });
    };
    for (int s = 0; s < 2; s++) {
        const int row = s ? 2 : 0;
        auto *ln = key(1, row, "LENGTH", BLUE, [this, s](bool down) {
            if (!down) return;
            proc.button(Engine::B_LEN, s);
            showOverlay(2 + s);
        });
        ln->menu = [this, s] {
            juce::PopupMenu m;
            m.addItem(1, "Length back to 8 (LENGTH + RESET)");
            if (s == 0) m.addItem(2, "Quantizer: previous scale (BIT SHIFT 1 + LENGTH 1)");
            else m.addItem(3, "Host clock: shorter division (BIT SHIFT 2 + LENGTH 2)");
            juce::Component::SafePointer<Panel> self(this);
            m.showMenuAsync(juce::PopupMenu::Options(), [self, s](int r) {
                if (!self) return;
                auto &P = self->proc;
                if (r == 1) { P.button(Engine::B_LEN_RESET, s); self->showOverlay(2 + s); }
                if (r == 2) { P.setValue(P_QUANT, (P.value(P_QUANT) + NSCALE - 1) % NSCALE); self->touch(P_QUANT); self->showOverlay(1); }
                if (r == 3) { P.setValue(P_CLOCK, juce::jmax(0, P.value(P_CLOCK) - 1)); self->touch(P_CLOCK); }
            });
        };
        auto *sh = key(2, row, "BIT SHIFT", RED, [this, s](bool down) { if (down) proc.button(Engine::B_SHIFT, s); });
        sh->menu = [this, s] {
            juce::PopupMenu m;
            m.addItem(1, "Rotate back to the start (BIT SHIFT + RESET)");
            m.addItem(2, "Write head one ahead (BIT SHIFT + ADVANCE)");
            m.addItem(3, "Write head back to the play head (+ ADVANCE + RESET)");
            if (s == 0) m.addItem(4, "Quantizer: next scale (BIT SHIFT 1 + BIT FLIP 1)");
            if (s == 1) m.addItem(5, "Chained: SEQ2's play head back to SEQ1's");
            juce::Component::SafePointer<Panel> self(this);
            m.showMenuAsync(juce::PopupMenu::Options(), [self, s](int r) {
                if (!self) return;
                auto &P = self->proc;
                if (r == 1) P.button(Engine::B_ROTATE_RESET, s);
                if (r == 2) P.button(Engine::B_WRITE_SHIFT, s);
                if (r == 3) P.button(Engine::B_WRITE_RESET, s);
                if (r == 4) { P.setValue(P_QUANT, (P.value(P_QUANT) + 1) % NSCALE); self->touch(P_QUANT); self->showOverlay(1); }
                if (r == 5) P.button(Engine::B_CHAIN_OFS_RESET, s);
            });
        };
        key(3, row, "BIT FLIP", TEAL, [this, s](bool down) { if (down) proc.button(Engine::B_FLIP, s); });
    }
    key(0, 1, "RESET", BLK, [this](bool down) { if (down) proc.button(Engine::B_RESET); });
    key(1, 1, "CHAIN SEQ", BLK, [this](bool down) { if (down) { proc.setValue(P_CHAIN, proc.value(P_CHAIN) ? 0 : 1); touch(P_CHAIN); } });
    led(X(BU[2]), Y(BV[1]), [this] { return proc.value(P_CHAIN) ? 1.0f : 0.0f; });
    key(0, 2, "ADVANCE", BLK, [this](bool down) { if (down) proc.button(Engine::B_ADVANCE); });
    led(X(0.141f), Y(0.655f), [this] { return proc.led[0].load(); });     /* (the clock, by TEMPO) */
    for (int c = 0; c < 16; c++) {
        auto *b = add<BitLed>(*this, c);
        b->setBounds(BitLed::boundsAt(X(LEDU0 + LEDDU * (float)(c % 8)), Y(c < 8 ? LEDV1 : LEDV2)).toNearestInt());
    }
    led(X(0.809f), Y(0.804f), [this] { return proc.midiLed.load(); });  /* (MIDI) */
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
    const float by = Y(0.955f);
    auto *win = add<Window>(*this);
    win->setBounds((int)X(0.405f), (int)by - 25, 380, 50);
    auto *pv = add<TextKey>(juce::String::fromUTF8("\xe2\x97\x80"), [this] { stepProgram(-1); });
    pv->setBounds((int)X(0.405f) - 44, (int)by - 20, 40, 40);
    pv->tipLabel = "PROGRAM DOWN";
    float kx = X(0.405f) + 384.0f;
    auto *nx = add<TextKey>(juce::String::fromUTF8("\xe2\x96\xb6"), [this] { stepProgram(1); });
    nx->setBounds((int)kx, (int)by - 20, 40, 40);
    nx->tipLabel = "PROGRAM UP";
    auto *sv = add<TextKey>("SAVE", [this] { writeDialog(); });
    sv->setBounds((int)kx + 48, (int)by - 20, 66, 40);
    auto *st = add<TextKey>("SETTINGS", [] {});
    st->setBounds((int)kx + 122, (int)by - 20, 100, 40);
    st->onClick = [this, st] { settingsMenu(localAreaToGlobal(st->getBounds())); };
    auto *ph = add<TextKey>("PHONE", [] {});
    ph->setBounds((int)kx + 230, (int)by - 20, 80, 40);
    ph->onClick = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
    phoneR = ph->getBounds().toFloat();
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
/* a big knob's scale: a thin ring with a few ticks out of it (the oscillators, TEMPO), or a crown of fine ticks with
 * longer ones (the rest), over 300 degrees */
void bigScale(juce::Graphics &g, float x, float y, int style)
{
    const float r = DB * 0.5f;
    g.setColour(col::legend.withAlpha(0.9f));
    if (style == 0) {
        const float rr = r + 18.0f;
        juce::Path arc;
        arc.addCentredArc(x, y, rr, rr, 0.0f, deg(-150.0f), deg(150.0f), true);
        g.strokePath(arc, juce::PathStrokeType(1.6f));
        for (int i = 0; i < 9; i++) {
            float a = deg(-150.0f + 300.0f * (float)i / 8.0f);
            g.drawLine(x + rr * std::sin(a), y - rr * std::cos(a), x + (rr + 8.0f) * std::sin(a), y - (rr + 8.0f) * std::cos(a), 1.6f);
        }
        if (lay::rec) lay::rec->rings.push_back({{x, y}, rr + 8.6f, 150.0f});
    } else {
        const int n = 41;
        for (int i = 0; i < n; i++) {
            float a = deg(-150.0f + 300.0f * (float)i / (float)(n - 1));
            bool lng = i % 5 == 0;
            float r0 = r + 9.0f, r1 = r + (lng ? 22.0f : 15.0f);
            g.drawLine(x + r0 * std::sin(a), y - r0 * std::cos(a), x + r1 * std::sin(a), y - r1 * std::cos(a), lng ? 1.7f : 1.1f);
        }
        if (lay::rec) lay::rec->rings.push_back({{x, y}, r + 22.6f, 150.0f});
    }
}
/* an arrow: the small knob's line to the big knob it changes, and on to the next small knob */
void arrow(juce::Graphics &g, float x0, float x1, float y)
{
    g.setColour(col::legend.withAlpha(0.85f));
    g.drawLine(x0, y, x1, y, 1.5f);
    juce::Path h;
    h.addTriangle(x1, y, x1 + 9.0f, y - 4.0f, x1 + 9.0f, y + 4.0f);
    g.fillPath(h);
}
/* a patch point's name: inputs printed light on the coat, outputs dark in a light box (as on the instrument) */
void jackName(juce::Graphics &g, const juce::String &t, float cx, float y, bool out)
{
    auto f = cfont(14.0f * LG);
    const float w = 84.0f;
    if (out) {
        float tw = juce::jmin(w, textWidth(f, t) + 6.0f);
        auto b = juce::Rectangle<float>(tw, 17.0f).withCentre({cx, y + 9.0f});
        g.setColour(col::legend.withAlpha(0.92f));
        g.fillRect(b);
        g.setColour(col::chassis);
        g.setFont(f);
        g.drawFittedText(t, b.toNearestInt(), juce::Justification::centred, 1, 0.8f);
        if (lay::rec) lay::rec->boxes.push_back({b, t, false});
    } else
        legend(g, t, cx, y - 1.0f, 14.0f, w);
}
} // namespace

void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    auto face = Rectangle<float>(CHEEK, 0, IW, (float)H);
    drawPanelFace(g, face, sc);
    g.setColour(juce::Colours::black.withAlpha(0.42f));   /* (the instrument's deep black anodising, in a dim room) */
    g.fillRect(face);
    lay::Rec rec;
    static const bool check = std::getenv("UBOOT_LAYCHECK") != nullptr;
    if (check) lay::rec = &rec;
    /* the knobs' print: their names, scales, ends, arrows */
    std::map<int, Point<float>> at;
    for (auto &k : KNOBS) at[k.p] = {X(k.u), Y(k.v)};
    Rectangle<float> tabOsc, tabVcw, tabVcf, tabSeq, tabEg;
    for (auto &k : KNOBS) {
        const float x = X(k.u), y = Y(k.v);
        if (k.big) {
            bigScale(g, x, y, k.style);
            const float ty = y - Y(0.103f) - (k.style == 0 ? 26.0f : 22.0f);
            String nm = String::fromUTF8(k.name);
            const bool wave = k.p == P_VCO_FREQ || k.p == P_MOD_FREQ;
            const float nx = wave ? x + 32.0f : x;
            legend(g, nm, nx, ty, 22.0f, 260.0f);
            if (wave) {     /* the oscillator's wave beside its name */
                float tw = textWidth(cfont(22.0f), nm);
                Path w;
                const float gx = nx + tw * 0.5f + 10.0f, gy = ty + 15.0f;
                if (k.p == P_VCO_FREQ)
                    for (int i = 0; i <= 16; i++) {
                        Point<float> q(gx + 18.0f * (float)i / 16.0f, gy - 6.0f * std::sin((float)i / 16.0f * 2.0f * juce::MathConstants<float>::pi));
                        if (i == 0) w.startNewSubPath(q); else w.lineTo(q);
                    }
                else { w.startNewSubPath(gx, gy + 7.0f); w.lineTo(gx + 9.0f, gy - 7.0f); w.lineTo(gx + 18.0f, gy + 7.0f); }
                g.setColour(col::legend);
                g.strokePath(w, PathStrokeType(2.0f));
            }
            auto tr = Rectangle<float>(textWidth(cfont(22.0f), nm), 24.0f).withCentre({nx, ty + 15.0f});
            if (k.p == P_VCO_FREQ) tabOsc = tr;
            if (k.p == P_FOLD) tabVcw = tr;
            if (k.p == P_CUTOFF) tabVcf = tr;
            if (k.p == P_TEMPO) tabSeq = tr;
            if (k.p == P_TRIGMIX) tabEg = tr;
            const float ex = DB * 0.5f + 4.0f, ey = DB * 0.5f + 34.0f;
            if (*k.lo) legend(g, k.lo, x - ex, y + ey, 15.0f, 60);
            if (*k.hi) legend(g, k.hi, x + ex, y + ey, 15.0f, 60);
        } else {
            if (k.style == 3) legend(g, String::fromUTF8(k.name), x + 52.0f, y - 14.0f, 18.0f, 70.0f);
            else legend(g, String::fromUTF8(k.name), x, y - Y(0.062f) - 10.0f, 18.0f, 150.0f);
            if (*k.lo) legend(g, k.lo, x - 34.0f, y + 20.0f, 14.0f, 30);
            if (*k.hi) legend(g, k.hi, x + 34.0f, y + 20.0f, 14.0f, 34);
            if (k.style == 1) {
                /* the tick at noon above it; its arrow to the big knob on its left, its line to the next one */
                g.setColour(col::legend.withAlpha(0.85f));
                g.drawLine(x, y - DS * 0.5f - 10.0f, x, y - DS * 0.5f - 3.0f, 1.5f);
                const int big = k.p == P_VCO_EG1 ? P_VCO_FREQ : k.p == P_MOD_EG1 ? P_MOD_FREQ : k.p == P_VCW_EG1 ? P_FOLD : P_CUTOFF;
                const int next = k.p == P_VCO_EG1 ? P_VCO_SEQ1 : k.p == P_MOD_EG1 ? P_MOD_SEQ2 : k.p == P_VCW_EG1 ? P_VCW_SEQ1 : P_VCF_SEQ2;
                const float bx = at[big].x + DB * 0.5f + (big == P_VCO_FREQ || big == P_MOD_FREQ ? 30.0f : 26.0f);
                arrow(g, x - DS * 0.5f - 6.0f, bx, y);
                g.drawLine(x + DS * 0.5f + 6.0f, y, at[next].x - DS * 0.5f - 6.0f, y, 1.5f);
            }
        }
    }
    /* ORDER: the toggle, its three positions and their brackets */
    {
        const float x = X(U_ORDER), y = Y(V_ORDER);
        legend(g, "ORDER", x, y - 66.0f, 18.0f, 80);
        legend(g, String::fromUTF8("VCW\xe2\x86\x92VCF"), x, y - 46.0f, 14.0f, 90);
        legend(g, String::fromUTF8("VCF\xe2\x86\x92VCW"), x, y + 32.0f, 14.0f, 90);
        legend(g, "PARALLEL", x + 58.0f, y - 8.0f, 14.0f, 70);
        g.setColour(col::legend.withAlpha(0.8f));
        g.drawLine(x + 34.0f, y - 30.0f, x + 54.0f, y - 30.0f, 1.2f);
        g.drawLine(x + 54.0f, y - 30.0f, x + 54.0f, y - 12.0f, 1.2f);
        g.drawLine(x + 34.0f, y + 30.0f, x + 54.0f, y + 30.0f, 1.2f);
        g.drawLine(x + 54.0f, y + 30.0f, x + 54.0f, y + 12.0f, 1.2f);
    }
    /* the sequencers' keys and the bits */
    legend(g, "TRIGGER", X(0.053f), Y(0.696f) - 46.0f, 16.0f, 90);
    legend(g, "RUN / STOP", X(0.053f) + 6.0f, Y(0.797f) - 9.0f, 16.0f, 90);
    legend(g, "(HOLD TO SAVE)", X(BU[0]), Y(0.625f), 12.0f, 90);
    legend(g, String::fromUTF8("\xe2\x86\x90\xe2\x80\x94 (QTZ SCALE) \xe2\x80\x94\xe2\x86\x92"), X((BU[1] + BU[3]) * 0.5f), Y(0.625f), 12.0f, 200);
    const char *k1[4] = {"BUFFER", "LENGTH", "BIT SHIFT", "BIT FLIP"}, *k3[4] = {"ADVANCE", "LENGTH", "BIT SHIFT", "BIT FLIP"};
    for (int i = 0; i < 4; i++) {
        legend(g, k1[i], X(BU[i]), Y(BV[0]) - 38.0f, 15.0f, 80);
        legend(g, k3[i], X(BU[i]), Y(BV[2]) - 38.0f, 15.0f, 80);
    }
    legend(g, "RESET", X(BU[0]), Y(BV[1]) - 38.0f, 15.0f, 80);
    legend(g, "CHAIN SEQ", X(BU[1]), Y(BV[1]) - 38.0f, 15.0f, 80);
    legend(g, "BITS", X(LEDU0 + LEDDU * 3.5f), Y(0.632f) - 6.0f, 19.0f, 80);
    legend(g, "SEQ1", X(0.384f), Y(LEDV1) - 10.0f, 14.0f, 40);
    legend(g, "SEQ2", X(0.384f), Y(LEDV2) - 10.0f, 14.0f, 40);
    for (int i = 0; i < 8; i++) legend(g, String(i + 1), X(LEDU0 + LEDDU * (float)i), Y(0.772f) - 9.0f, 14.0f, 24);
    /* the patch bay */
    {
        auto f = cfont(20.0f);
        g.setFont(f);
        g.setColour(col::legend);
        float cx = X(0.890f), w1 = textWidth(f, "IN / "), w2 = textWidth(f, "OUT") + 6.0f;
        float x = cx - (w1 + w2) * 0.5f, y = Y(0.040f) - 11.0f;
        g.drawText("IN / ", Rectangle<float>(x, y, w1, 22), Justification::centredLeft);
        g.fillRect(Rectangle<float>(x + w1, y + 1.0f, w2, 20));
        g.setColour(col::chassis);
        g.drawText("OUT", Rectangle<float>(x + w1, y + 1.0f, w2, 20), Justification::centred);
        szoom::record(Rectangle<float>(X(0.80f), 0, X(1.0f) - X(0.80f), (float)H), Rectangle<float>(x, y, w1 + w2, 22));
    }
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 4; c++) {
            const int gi = GRID[r][c];
            const bool out = gi < 0;
            jackName(g, out ? OUT_NAME[-1 - gi] : IN_NAME[gi], X(PBU[c]), Y(PBV[r]) - 46.0f, out);
        }
    g.setColour(col::legend.withAlpha(0.8f));
    g.drawLine(X(0.809f) + 9.0f, Y(0.804f), X(0.809f) + 16.0f, Y(0.804f), 1.5f);   /* (MIDI's light: "-") */
    /* the sections, for the zoom (no frames on this panel: a click on a name) */
    szoom::record(Rectangle<float>(X(0.0f), 0, X(0.335f) - X(0.0f), Y(0.6f)), tabOsc);
    szoom::record(Rectangle<float>(X(0.325f), 0, X(0.80f) - X(0.325f), Y(0.31f)), tabVcw);
    szoom::record(Rectangle<float>(X(0.325f), Y(0.30f), X(0.80f) - X(0.325f), Y(0.62f) - Y(0.30f)), tabVcf);
    szoom::record(Rectangle<float>(X(0.0f), Y(0.6f), X(0.63f) - X(0.0f), Y(0.92f) - Y(0.6f)), tabSeq);
    szoom::record(Rectangle<float>(X(0.63f), Y(0.6f), X(0.80f) - X(0.63f), Y(0.92f) - Y(0.6f)), tabEg);
    /* the name, bottom left, as the instrument has its own */
    {
        auto f = cfont(46.0f);
        g.setFont(f);
        g.setColour(col::legend);
        const float x = X(0.08f), y = Y(0.955f) - 24.0f;
        g.drawText("U-BOOT", Rectangle<float>(x, y, 300, 48), Justification::centredLeft);
        float w = textWidth(f, "U-BOOT");
        g.fillRect(Rectangle<float>(x + w + 12.0f, y + 9.0f, 2.0f, 30.0f));
        g.setFont(cfont(19.0f));
        g.drawText("PARALLEL GENERATIVE", Rectangle<float>(x + w + 24.0f, y + 5.0f, 300, 20), Justification::centredLeft);
        g.drawText("SYNTHESIZER", Rectangle<float>(x + w + 24.0f, y + 24.0f, 300, 20), Justification::centredLeft);
    }
    /* the maker's tag: a worn sticker under the patch bay */
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-0.014f, X(0.89f), Y(0.955f)));
        drawTag(g, Rectangle<float>(160, 36).withCentre({X(0.89f), Y(0.955f)}), col::legend.withAlpha(0.9f), RectanglePlacement::centred);
    }
    for (float u : {0.012f, 0.334f, 0.650f, 0.985f}) drawScrew(g, {X(u), Y(0.022f)}, 7.0f);
    for (float u : {0.012f, 0.334f, 0.790f, 0.985f}) drawScrew(g, {X(u), Y(0.975f)}, 7.0f);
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
    rvart::wear(g, face, 1.0f / sc, {at[P_CUTOFF], at[P_TEMPO], at[P_FOLD], at[P_BLEND], at[P_VCO_FREQ]}, keepOut, knobs);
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
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = juce::Image(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::paintOverChildren(juce::Graphics &g)
{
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
    for (int s = 0; s < 2; s++) {
        int w = proc.lenWant[s].exchange(-1);
        if (w > 0) {
            proc.setValue(s ? P_LEN2 : P_LEN1, w);
            showOverlay(2 + s);
        }
    }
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
    zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>());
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
    help.onChange = [this] { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); };
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Slide *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Cap *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Window *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<TextKey *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<BitLed *>(&c)) return k->tip();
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
    help.placeBesidePhone(panel.phoneArea(), (float)UbootPanel::W, (float)UbootPanel::H);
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
