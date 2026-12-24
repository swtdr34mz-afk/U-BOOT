/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (U-BOOT) */
#include "Keys.h"
#include <cmath>
#include <map>
#include "../../common/SwtdPicture.h"

namespace keys
{
namespace
{
struct V3 { float x, y, z; };
inline V3 nrm(V3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return l > 0 ? V3{v.x / l, v.y / l, v.z / l} : V3{0, 0, 1}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float sstep(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
inline juce::uint32 hashU(juce::uint32 x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
inline float hashF(juce::uint32 x) { return (float)(hashU(x) & 0xffffff) / 16777216.0f; }
/* a smooth value noise for the wear maps */
float vnoise(float x, float y, juce::uint32 s)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    auto h = [&](int a, int b) { return hashF((juce::uint32)(a * 73856093) ^ (juce::uint32)(b * 19349663) ^ s); };
    float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    return (h(xi, yi) * (1 - u) + h(xi + 1, yi) * u) * (1 - v) + (h(xi, yi + 1) * (1 - u) + h(xi + 1, yi + 1) * u) * v;
}
const V3 LAMP = nrm({-0.62f, -0.5f, 0.75f});            /* the desk lamp: upper left, as on U-BOOT's panel */
const V3 VIEW = nrm({0.0f, 0.35f, 1.0f});                /* the eye: above, a little in front */
/* the studio the gloss mirrors: a window upper left behind the lamp with its cross bar, a soft box overhead, a second
   window right, the dark desk below */
float room(V3 r)
{
    if (r.z < 0.0f) return 0.025f + 0.05f * (1.0f + r.z);
    const float az = std::atan2(r.y, r.x), el = std::asin(juce::jlimit(-1.0f, 1.0f, r.z));
    float v = 0.05f + 0.08f * (1.0f - r.z);
    auto band = [](float x, float lo, float hi, float w) { return sstep(lo - w, lo + w, x) * (1.0f - sstep(hi - w, hi + w, x)); };
    float da = std::remainder(az - (-2.35f), 6.2831853f);
    float win = band(da, -0.6f, 0.6f, 0.012f) * band(el, 0.08f, 1.05f, 0.012f);
    float bar = band(da, -0.03f, 0.03f, 0.006f) + band(el, 0.55f, 0.6f, 0.006f);
    v += 4.5f * win * (1.0f - juce::jmin(1.0f, bar)) * (0.75f + 0.25f * sstep(0.1f, 1.0f, el));
    v += 3.2f * band(r.x, -0.12f, 0.3f, 0.01f) * band(r.y, -0.62f, -0.12f, 0.01f) * sstep(0.6f, 0.62f, r.z);
    float dw = std::remainder(az - 0.24f, 6.2831853f);
    v += 2.2f * band(dw, -0.35f, 0.35f, 0.012f) * band(el, 0.12f, 0.6f, 0.012f);
    v += 7.0f * sstep(0.985f, 0.995f, dot(r, LAMP));
    return v;
}
std::map<juce::String, juce::Image> *cache = nullptr;
} // namespace

void release()
{
    delete cache;
    cache = nullptr;
}

juce::Image key(float d, float margin, juce::Colour base, juce::uint32 variant, float gloss, float px)
{
    if (cache == nullptr) cache = new std::map<juce::String, juce::Image>();
    const juce::String k = juce::String(d, 1) + "/" + juce::String(margin, 1) + "/" + juce::String::toHexString((int)base.getARGB()) + "/" +
                           juce::String((int)variant) + "/" + juce::String(gloss, 2) + "/" + juce::String(px, 2);
    if (auto it = cache->find(k); it != cache->end()) return it->second;
    const float S = d + margin * 2.0f;
    const int N = juce::jmax(8, (int)std::ceil(S * px));
    juce::Image img = swtd::picture(juce::Image::ARGB, N, N, true);
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        const float Rc = d * 0.5f, Rh = Rc + 1.4f, c = (float)N / px * 0.5f, eps = 0.3f / px;
        /* this key's own life */
        const juce::uint32 v = variant * 2654435761u + 17u;
        const float fade = hashF(v + 1) * 0.22f;                    /* sun and years: lighter, greyer */
        const float deep = (hashF(v + 2) - 0.5f) * 0.12f;
        const float polish = 0.3f + 0.7f * hashF(v + 3);            /* the thumb's polish in the middle */
        const float grime = 0.3f + 0.7f * hashF(v + 4);
        const float tiltX = (hashF(v + 5) - 0.5f) * 0.06f, tiltY = (hashF(v + 6) - 0.5f) * 0.06f;   /* not quite level */
        const float pox = (hashF(v + 7) - 0.5f) * Rc * 0.3f, poy = (hashF(v + 8) - 0.5f) * Rc * 0.3f;
        auto height = [&](float x, float y) {
            float r = std::sqrt(x * x + y * y);
            if (r >= Rc) return -1.0f;
            float e = r / Rc;
            float dome = 0.24f * Rc * (1.0f - e * e);
            float shoulder = e > 0.80f ? 0.14f * Rc * (1.0f - std::sqrt(juce::jmax(0.0f, 1.0f - std::pow((e - 0.80f) / 0.20f, 2.0f)))) : 0.0f;
            /* the surface: a fine grain (moulded plastic), its own per key */
            float grain = 0.004f * Rc * (vnoise(x * 3.1f, y * 3.1f, v + 11) - 0.5f);
            return 0.35f * Rc + dome - shoulder + grain + tiltX * x + tiltY * y;
        };
        const float br = base.getFloatRed(), bgc = base.getFloatGreen(), bb = base.getFloatBlue();
        const float grey = (br + bgc + bb) / 3.0f;
        /* the scratches: a few hairlines, each an angle, a place, a length */
        struct Scr { float x0, y0, dx, dy, len; };
        Scr scr[4];
        const int nScr = (int)(hashF(v + 9) * 4.0f);
        for (int i = 0; i < nScr; i++) {
            float a = hashF(v + 20 + (juce::uint32)i) * 6.283f;
            scr[i] = {(hashF(v + 30 + (juce::uint32)i) - 0.5f) * Rc, (hashF(v + 40 + (juce::uint32)i) - 0.5f) * Rc, std::cos(a), std::sin(a), Rc * (0.2f + 0.5f * hashF(v + 50 + (juce::uint32)i))};
        }
        for (int py = 0; py < N; ++py)
            for (int pxl = 0; pxl < N; ++pxl) {
                float cr = 0, cg = 0, cb = 0, cov = 0, hole = 0;
                for (int sy = 0; sy < 2; ++sy)
                    for (int sx = 0; sx < 2; ++sx) {
                        const float x = ((float)pxl + 0.25f + 0.5f * (float)sx) / px - c, y = ((float)py + 0.25f + 0.5f * (float)sy) / px - c;
                        const float r = std::sqrt(x * x + y * y);
                        float z = height(x, y);
                        if (z < 0.0f) {
                            if (r < Rh) hole += 1.0f;
                            continue;
                        }
                        V3 n = nrm({-(height(x + eps, y) - height(x - eps, y)) / (2.0f * eps), -(height(x, y + eps) - height(x, y - eps)) / (2.0f * eps), 1.0f});
                        const float e = r / Rc;
                        /* the wear at this point: polish toward the middle (a thumb is not centred), grime in the
                           shoulder and patchy, a scratch or two */
                        float pd = std::sqrt((x - pox) * (x - pox) + (y - poy) * (y - poy)) / Rc;
                        float pol = polish * (1.0f - sstep(0.15f, 0.75f, pd)) * (0.7f + 0.3f * vnoise(x * 0.9f, y * 0.9f, v + 13));
                        float gr = grime * sstep(0.62f, 0.95f, e) * (0.4f + 0.6f * vnoise(x * 1.3f, y * 1.3f, v + 17));
                        float sc = 0.0f;
                        for (int i = 0; i < nScr; i++) {
                            float qx = x - scr[i].x0, qy = y - scr[i].y0, along = qx * scr[i].dx + qy * scr[i].dy, across = std::abs(-qx * scr[i].dy + qy * scr[i].dx);
                            if (along > 0.0f && along < scr[i].len) sc = juce::jmax(sc, (1.0f - sstep(0.0f, 0.18f, across)) * (1.0f - along / scr[i].len * 0.6f));
                        }
                        /* the plastic: its colour inside, lit; satin gloss mirrors the room (rougher where worn
                           matte, glossier where polished) */
                        float diff = juce::jmax(0.0f, dot(n, LAMP));
                        float nv = juce::jmax(0.0f, dot(n, VIEW));
                        V3 rr{2.0f * nv * n.x - VIEW.x, 2.0f * nv * n.y - VIEW.y, 2.0f * nv * n.z - VIEW.z};
                        float F = 0.04f + 0.96f * std::pow(1.0f - nv, 5.0f);
                        float ao = 0.62f + 0.38f * n.z;
                        float g2 = juce::jlimit(0.0f, 1.0f, gloss * (0.55f + 0.6f * pol) * (1.0f - 0.6f * gr));
                        /* (a rough surface: the room seen blurred - two jittered looks averaged, dimmer) */
                        float j = (1.0f - g2) * 0.25f;
                        V3 r1 = nrm({rr.x + j, rr.y - j * 0.5f, rr.z}), r2 = nrm({rr.x - j * 0.6f, rr.y + j, rr.z});
                        float refl = (0.25f + 0.75f * g2) * (F + 0.06f * g2) * 0.5f * (room(r1) + room(r2)) * (0.45f + 0.75f * g2);
                        float lit = (0.22f + 0.95f * std::pow(diff, 1.3f)) * ao;
                        float kr = br * (1.0f + deep) * (1.0f - fade) + grey * fade, kg = bgc * (1.0f + deep) * (1.0f - fade) + grey * fade, kb = bb * (1.0f + deep) * (1.0f - fade) + grey * fade;
                        /* grime: darker and toward a dirty brown-grey; polish: a hair lighter */
                        auto mixc = [&](float cc, float dirt) { return cc * (1.0f - 0.55f * gr) + dirt * 0.55f * gr * 0.35f; };
                        kr = mixc(kr, 0.30f); kg = mixc(kg, 0.27f); kb = mixc(kb, 0.23f);
                        float subsurface = 0.05f * (1.0f - e) * (br + bgc + bb);        /* light inside the plastic */
                        cr += kr * lit + subsurface * kr + refl + 0.25f * sc * diff;
                        cg += kg * lit + subsurface * kg + refl + 0.25f * sc * diff;
                        cb += kb * lit + subsurface * kb + refl + 0.25f * sc * diff;
                        cov += 1.0f;
                    }
                if (cov > 0.0f) {
                    float a = cov / 4.0f;
                    /* dust: a few bright specks, never many */
                    float dust = hashF((juce::uint32)(pxl * 7919 + py * 104729) ^ v) > 0.9985f ? 0.35f : 0.0f;
                    bd.setPixelColour(pxl, py, juce::Colour::fromFloatRGBA(juce::jlimit(0.0f, 1.0f, cr / cov + dust), juce::jlimit(0.0f, 1.0f, cg / cov + dust),
                                                                           juce::jlimit(0.0f, 1.0f, cb / cov + dust * 0.95f), juce::jmin(1.0f, a + hole / 4.0f)));
                } else if (hole > 0.0f)
                    bd.setPixelColour(pxl, py, juce::Colour::fromFloatRGBA(0.0f, 0.0f, 0.0f, 0.75f * hole / 4.0f));
            }
    }
    (*cache)[k] = img;
    return img;
}

/* the rectangular pad: a soft silicone block with a flat top and a rounded shoulder, a fine matte grain; the colour is
   in the silicone, and when lit the light comes from inside it (the middle brightest, the shoulder deeper) */
juce::Image pad(float w, float h, float rad, float margin, juce::Colour base, juce::uint32 variant, float gloss, float glow, float px)
{
    if (cache == nullptr) cache = new std::map<juce::String, juce::Image>();
    glow = juce::jlimit(0.0f, 1.0f, std::round(glow * 8.0f) / 8.0f);     /* (a few steps: the cache stays small) */
    const juce::String k = "pad/" + juce::String(w, 1) + "/" + juce::String(h, 1) + "/" + juce::String(rad, 1) + "/" + juce::String(margin, 1) + "/" +
                           juce::String::toHexString((int)base.getARGB()) + "/" + juce::String((int)variant) + "/" + juce::String(gloss, 2) + "/" +
                           juce::String(glow, 3) + "/" + juce::String(px, 2);
    if (auto it = cache->find(k); it != cache->end()) return it->second;
    const float SW = w + margin * 2.0f, SH = h + margin * 2.0f;
    const int NW = juce::jmax(8, (int)std::ceil(SW * px)), NH = juce::jmax(8, (int)std::ceil(SH * px));
    juce::Image img = swtd::picture(juce::Image::ARGB, NW, NH, true);
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        const float hw = w * 0.5f, hh = h * 0.5f, cx = (float)NW / px * 0.5f, cy = (float)NH / px * 0.5f, eps = 0.3f / px;
        const float m = juce::jmin(hw, hh), sh = juce::jmax(2.0f, m * 0.42f);      /* the shoulder's width */
        const juce::uint32 v = variant * 2654435761u + 91u;
        const float fade = hashF(v + 1) * 0.2f, deep = (hashF(v + 2) - 0.5f) * 0.12f;
        const float polish = 0.3f + 0.7f * hashF(v + 3), grime = 0.3f + 0.7f * hashF(v + 4);
        const float tiltX = (hashF(v + 5) - 0.5f) * 0.05f, tiltY = (hashF(v + 6) - 0.5f) * 0.05f;
        const float pox = (hashF(v + 7) - 0.5f) * hw * 0.4f, poy = (hashF(v + 8) - 0.5f) * hh * 0.4f;
        /* the distance to the pad's edge (negative inside) */
        auto sdf = [&](float x, float y) {
            float qx = std::abs(x) - (hw - rad), qy = std::abs(y) - (hh - rad);
            float ox = juce::jmax(qx, 0.0f), oy = juce::jmax(qy, 0.0f);
            return std::sqrt(ox * ox + oy * oy) + juce::jmin(juce::jmax(qx, qy), 0.0f) - rad;
        };
        auto height = [&](float x, float y) {
            float dd = sdf(x, y);
            if (dd >= 0.0f) return -1.0f;
            float t = juce::jmin(1.0f, -dd / sh);                         /* 0 at the edge, 1 on the flat top */
            float shoulder = std::sqrt(juce::jmax(0.0f, 1.0f - (1.0f - t) * (1.0f - t)));
            float grain = 0.006f * m * (vnoise(x * 2.7f, y * 2.7f, v + 11) - 0.5f);
            return 0.3f * m * shoulder + 0.03f * m * t * (1.0f - (x * x) / (hw * hw)) + grain + tiltX * x + tiltY * y;
        };
        const float br = base.getFloatRed(), bgc = base.getFloatGreen(), bb = base.getFloatBlue();
        const float grey = (br + bgc + bb) / 3.0f;
        struct Scr { float x0, y0, dx, dy, len; };
        Scr scr[3];
        const int nScr = (int)(hashF(v + 9) * 3.0f);
        for (int i = 0; i < nScr; i++) {
            float a = hashF(v + 20 + (juce::uint32)i) * 6.283f;
            scr[i] = {(hashF(v + 30 + (juce::uint32)i) - 0.5f) * hw, (hashF(v + 40 + (juce::uint32)i) - 0.5f) * hh, std::cos(a), std::sin(a), m * (0.3f + 0.6f * hashF(v + 50 + (juce::uint32)i))};
        }
        for (int py = 0; py < NH; ++py)
            for (int pxl = 0; pxl < NW; ++pxl) {
                float cr = 0, cg = 0, cb = 0, cov = 0, hole = 0;
                for (int sy = 0; sy < 2; ++sy)
                    for (int sx = 0; sx < 2; ++sx) {
                        const float x = ((float)pxl + 0.25f + 0.5f * (float)sx) / px - cx, y = ((float)py + 0.25f + 0.5f * (float)sy) / px - cy;
                        float z = height(x, y);
                        if (z < 0.0f) {
                            if (sdf(x, y) < 1.6f) hole += 1.0f;
                            continue;
                        }
                        V3 n = nrm({-(height(x + eps, y) - height(x - eps, y)) / (2.0f * eps), -(height(x, y + eps) - height(x, y - eps)) / (2.0f * eps), 1.0f});
                        const float inner = juce::jmin(1.0f, -sdf(x, y) / m);       /* 0 edge .. 1 middle */
                        float pd = std::sqrt((x - pox) * (x - pox) / (hw * hw) + (y - poy) * (y - poy) / (hh * hh));
                        float pol = polish * (1.0f - sstep(0.1f, 0.8f, pd)) * (0.7f + 0.3f * vnoise(x * 0.8f, y * 0.8f, v + 13));
                        float gr = grime * (1.0f - sstep(0.05f, 0.45f, inner)) * (0.4f + 0.6f * vnoise(x * 1.2f, y * 1.2f, v + 17));
                        gr += grime * 0.5f * sstep(0.2f, 0.9f, y / hh) * (1.0f - sstep(0.1f, 0.5f, inner));   /* (more dirt at the bottom) */
                        float sc = 0.0f;
                        for (int i = 0; i < nScr; i++) {
                            float qx = x - scr[i].x0, qy = y - scr[i].y0, along = qx * scr[i].dx + qy * scr[i].dy, across = std::abs(-qx * scr[i].dy + qy * scr[i].dx);
                            if (along > 0.0f && along < scr[i].len) sc = juce::jmax(sc, (1.0f - sstep(0.0f, 0.16f, across)) * (1.0f - along / scr[i].len * 0.6f));
                        }
                        float diff = juce::jmax(0.0f, dot(n, LAMP));
                        float nv = juce::jmax(0.0f, dot(n, VIEW));
                        V3 rr{2.0f * nv * n.x - VIEW.x, 2.0f * nv * n.y - VIEW.y, 2.0f * nv * n.z - VIEW.z};
                        float F = 0.04f + 0.96f * std::pow(1.0f - nv, 5.0f);
                        float ao = 0.6f + 0.4f * n.z;
                        float g2 = juce::jlimit(0.0f, 1.0f, gloss * (0.5f + 0.6f * pol) * (1.0f - 0.6f * juce::jmin(1.0f, gr)));
                        float j = (1.0f - g2) * 0.32f;
                        V3 r1 = nrm({rr.x + j, rr.y - j * 0.5f, rr.z}), r2 = nrm({rr.x - j * 0.6f, rr.y + j, rr.z});
                        float refl = (0.2f + 0.8f * g2) * (F + 0.05f * g2) * 0.5f * (room(r1) + room(r2)) * (0.4f + 0.7f * g2);
                        float lit = (0.24f + 0.9f * std::pow(diff, 1.3f)) * ao;
                        float kr = br * (1.0f + deep) * (1.0f - fade) + grey * fade, kg = bgc * (1.0f + deep) * (1.0f - fade) + grey * fade, kb = bb * (1.0f + deep) * (1.0f - fade) + grey * fade;
                        const float gg = juce::jmin(1.0f, gr);
                        auto mixc = [&](float cc, float dirt) { return cc * (1.0f - 0.5f * gg) + dirt * 0.5f * gg * 0.35f; };
                        kr = mixc(kr, 0.30f); kg = mixc(kg, 0.27f); kb = mixc(kb, 0.23f);
                        /* lit from inside: the silicone glows, brightest in the middle, deep and saturated at the edge */
                        float em = glow * (0.35f + 0.9f * std::pow(inner, 0.8f));
                        float er = br * em * 1.25f + em * em * 0.35f, eg = bgc * em * 1.1f + em * em * 0.30f, eb = bb * em * 1.1f + em * em * 0.30f;
                        float subsurface = 0.06f * inner * (br + bgc + bb);
                        cr += kr * lit + subsurface * kr + refl + er + 0.22f * sc * diff;
                        cg += kg * lit + subsurface * kg + refl + eg + 0.22f * sc * diff;
                        cb += kb * lit + subsurface * kb + refl + eb + 0.22f * sc * diff;
                        cov += 1.0f;
                    }
                if (cov > 0.0f) {
                    float a = cov / 4.0f;
                    float dust = hashF((juce::uint32)(pxl * 7919 + py * 104729) ^ v) > 0.9988f ? 0.3f : 0.0f;
                    bd.setPixelColour(pxl, py, juce::Colour::fromFloatRGBA(juce::jlimit(0.0f, 1.0f, cr / cov + dust), juce::jlimit(0.0f, 1.0f, cg / cov + dust),
                                                                           juce::jlimit(0.0f, 1.0f, cb / cov + dust * 0.95f), juce::jmin(1.0f, a + hole / 4.0f)));
                } else if (hole > 0.0f)
                    bd.setPixelColour(pxl, py, juce::Colour::fromFloatRGBA(0.0f, 0.0f, 0.0f, 0.75f * hole / 4.0f));
            }
    }
    (*cache)[k] = img;
    return img;
}
} // namespace keys
