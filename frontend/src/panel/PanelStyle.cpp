// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "PanelStyle.h"

namespace panel {

namespace {
QColor srgb(double r, double g, double b) { return rgbF(r, g, b); }

Material brushedMaterial()
{
    Material m = Material::pbr(Qt::white, 0.55f, 0.42f);
    m.baseTex = "brushed";
    m.specular = 0.35f;
    return m;
}

PanelStyle makeBlackTouch()
{
    Material face = Material::pbr(gray(0.006), 0, 0.3f, 0.2f);
    face.specular = 0.14f;
    face.clearcoatRough = 0.22f;
    Material spun = Material::pbr(gray(0.32), 1.0f, 0.3f);
    spun.baseTex = "spun";
    Material chrome = Material::pbr(gray(0.95), 1, 0.22f);
    chrome.emissive = gray(0.55);
    chrome.emissiveIntensity = 0.35f;
    PanelStyle s;
    s.face = face;
    s.sectionFinish = face;
    s.frame = Material::pbr(gray(0.05), 0.7f, 0.32f);
    s.handle = Material::pbr(gray(0.015), 0.5f, 0.4f);
    s.screw = Material::pbr(gray(0.9), 1, 0.15f);
    s.jackMetal = Material::pbr(gray(0.75), 1, 0.25f);
    s.knurl = Material::pbr(gray(0.045), 0.2f, 0.7f);
    s.smoothKnob = Material::pbr(gray(0.03), 0.3f, 0.16f, 1);
    s.spunFace = spun;
    s.chrome = chrome;
    s.hole = Material::pbr(gray(0), 0, 1);
    s.key = Material::pbr(gray(0.07), 0.05f, 0.58f);
    s.bezel = Material::pbr(gray(0.025), 0.5f, 0.3f);
    s.rackPlate = Material::pbr(gray(0.03), 0.6f, 0.35f);
    s.silk = gray(0.82);
    s.silkLit = srgb(0.45, 0.78, 1);
    s.tick = gray(0.8);
    s.ledGreen = srgb(0.3, 1, 0.4);
    s.ledRed = srgb(1, 0.2, 0.15);
    s.ledBlue = srgb(0.3, 0.6, 1);
    s.keyWell = false;
    // Both Icom faces: the active knob glows teal (#20C0C0, Brent 2026-12-10).
    s.activeRing = hex(0x20C0C0);
    return s;
}

PanelStyle makeTs990()
{
    PanelStyle s = makeBlackTouch();
    Material face = Material::pbr(gray(0.017), 0, 0.34f, 0.15f);
    face.specular = 0.12f;
    s.face = face;
    s.sectionFinish = face;
    s.faceGrain = true;
    s.knurl = Material::pbr(gray(0.01), 0, 0.55f);
    s.knurl.specular = 0.22f;
    s.smoothKnob = Material::pbr(gray(0.008), 0, 0.45f);
    s.smoothKnob.specular = 0.2f;
    s.key = Material::pbr(gray(0.055), 0.05f, 0.5f);
    s.keyWell = false;
    s.silk = gray(0.86);
    s.silkLit = Qt::white;
    s.tick = gray(0.62);
    s.activeRing = srgb(0.3, 0.47, 0.75);
    s.dialRing = Material::pbr(gray(0.025), 0.5f, 0.45f);
    return s;
}

PanelStyle makeFtdx9000d()
{
    PanelStyle s = makeTs990();
    s.faceGrain = false;
    s.key = Material::pbr(gray(0.075), 0.05f, 0.7f);
    s.key.specular = 0.22f;
    s.activeRing = srgb(0.90, 0.48, 0.13);
    s.knobRing = gray(0.74);
    s.knobIndex = srgb(0.95, 0.42, 0.25);
    return s;
}

PanelStyle makeWalnut()
{
    PanelStyle s = makeBlackTouch();
    Material chrome = Material::pbr(Qt::white, 0.55f, 0.18f, 1);
    chrome.baseTex = "walnutChrome";
    s.chrome = chrome; s.face = chrome; s.frame = chrome; s.bezel = chrome; s.jackMetal = chrome;
    Material wood = Material::pbr(Qt::white, 0, 0.5f, 0.25f);
    wood.specular = 0.25f;
    wood.clearcoatRough = 0.3f;
    wood.baseTex = "walnut";
    s.sectionFinish = wood;
    s.key = Material::pbr(Qt::white, 0, 0.35f, 0.4f);
    s.key.baseTex = "keyFace";
    s.rackPlate = brushedMaterial();
    s.pointerKnobs = true;
    s.softShadows = true;
    s.smoothKnob = Material::pbr(gray(0.01), 0, 0.4f);
    s.silk = srgb(0.96, 0.92, 0.82);
    s.silkLit = srgb(0.45, 1, 0.4);
    s.tick = s.silk;
    s.activeRing = srgb(1, 0.72, 0.3);
    s.ledGreen = srgb(0.45, 1, 0.2);
    s.ledBlue = s.ledGreen;
    return s;
}

PanelStyle makeCompact()
{
    PanelStyle s = makeBlackTouch();
    s.face = Material::pbr(gray(0.006), 0, 0.95f);
    s.face.specular = 0.02f;
    s.rackPlate = brushedMaterial();
    s.bezel = Material::pbr(gray(0.004), 0, 0.6f);
    s.softShadows = true;
    s.turnedKnobs = true;
    Material cap = Material::pbr(Qt::white, 0, 0.34f, 0.5f);
    cap.baseTex = "compactKeyTop";
    cap.specular = 0.4f;
    cap.emissive = srgb(0.05, 0.3, 0.85);
    cap.emissiveIntensity = 0.12f;
    Material lit = cap;
    lit.emissive = srgb(0.12, 0.45, 1);
    lit.emissiveIntensity = 0.6f;
    s.pushKeys = PushKeys{cap, lit, srgb(0.25, 0.6, 1), 0.0040f};
    s.silk = srgb(0.93, 0.94, 0.96);
    s.silkLit = srgb(0.45, 0.95, 1);
    s.tick = s.silk;
    s.activeRing = srgb(0.3, 0.75, 1);
    return s;
}
} // namespace

PanelStyle PanelStyle::withFinish(FaceFinish f) const
{
    PanelStyle s = *this;
    s.faceFinish = f;
    if (f == FaceFinish::BrushedBlack) {
        const Material m = brushedMaterial();
        s.face = m; s.sectionFinish = m; s.rackPlate = m;
        s.silk = hex(0x9A9CA0);
    }
    return s;
}

const PanelStyle &PanelStyle::forID(const QString &id)
{
    static const PanelStyle ts990 = makeTs990();
    static const PanelStyle ftdx = [] {
        PanelStyle s = makeFtdx9000d().withFinish(FaceFinish::BrushedBlack);
        s.silk = srgb(0.79, 0.8, 0.82);
        return s;
    }();
    static const PanelStyle walnut = makeWalnut();
    static const PanelStyle compact = makeCompact();
    static const PanelStyle icom = makeBlackTouch().withFinish(FaceFinish::BrushedBlack);
    if (id == "ts990") return ts990;
    if (id == "panel9000d") return ftdx;
    if (id == "walnut5000") return walnut;
    if (id == "compactBlue") return compact;
    return icom;
}

QColor PanelStyle::bandColor(quint32 rgb, bool lit)
{
    const float k = lit ? 0.35f : 0;
    auto ch = [&](quint32 v) { const float c = float(v & 0xFF) / 255; return c + (1 - c) * k; };
    return rgbF(ch(rgb >> 16), ch(rgb >> 8), ch(rgb));
}

Material PanelStyle::solidKey(quint32 rgb, bool lit)
{
    const QColor c = bandColor(rgb, false);
    Material m = Material::pbr(c, 0, 0.55f);
    m.specular = 0.3f;
    m.emissive = c;
    m.emissiveIntensity = lit ? 0.5f : 0.1f;
    return m;
}

Material PanelStyle::transmitLamp()
{
    const QColor c(235, 45, 35);
    Material m = Material::pbr(c, 0, 0.5f);
    m.specular = 0.3f;
    m.emissive = c;
    m.emissiveIntensity = 0.7f;
    return m;
}

QColor PanelStyle::labelInk(bool lit, bool onBand) const
{
    if (onBand) return lit ? QColor(Qt::white) : silk;
    return lit ? silkLit : silk;
}

} // namespace panel
