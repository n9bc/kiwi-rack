// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The port of FrontPanelModel.build() and FrontPanelKit (with its PanelChrome and PanelCompact
// extensions): the same parts, sizes, depths and materials, in Qt Quick 3D meshes.
#include "PanelBuilder.h"

#include "Textures.h"

#include <QMap>
#include <cmath>

namespace panel {

namespace {
QMatrix4x4 at(float x, float y, float z)
{
    QMatrix4x4 m;
    m.translate(x, y, z);
    return m;
}
QVector3D v3(QPointF p, float z = 0) { return {float(p.x()), float(p.y()), z}; }
QString ledName(LED l)
{
    switch (l) {
    case LED::TxRxMain: return "txRxMain";
    case LED::TxRxSub: return "txRxSub";
    case LED::Rx: return "rx";
    case LED::Tx: return "tx";
    }
    return {};
}
} // namespace

PanelBuilder::PanelBuilder(const StyleEntry &entry, const PanelStyle &style)
    : m_entry(entry), m_layout(*entry.layout), m_style(style)
{
    m_headW = mm(m_layout.faceWidth + 4);
    m_headH = mm(m_layout.faceHeight + 4);
}

QSizeF PanelBuilder::fitSize(float headW, float headH, std::optional<float> ear)
{
    if (!ear) return {rackWidth, rackHeight};
    return {headW + 2 * *ear, std::max(headH, earHeight)};
}

QSizeF PanelBuilder::fitSize() const
{
    std::optional<float> ear;
    if (m_layout.outboardEarWidth) ear = mm(*m_layout.outboardEarWidth);
    return fitSize(m_headW, m_headH, ear);
}

void PanelBuilder::add(const Mesh &m, const Material &mat, const QMatrix4x4 &t, const QString &tag)
{
    Part p;
    p.mesh.append(m, t);
    p.mat = mat;
    p.tag = tag;
    m_parts.push_back(std::move(p));
}

// MARK: Face, screens, jacks

void PanelBuilder::slab(const Material &m, QPointF c, float w, float h, float z, float d, float corner, const QString &tag)
{
    add(mesh::box(w, h, d, corner), m, at(c.x(), c.y(), z - d / 2), tag);
}

void PanelBuilder::screen(QPointF c, float w, float h, float b, const QString &tex)
{
    slab(m_style.bezel, c, w + 2 * b, h + 2 * b, 0.0022f, 0.004f, 0.002f);
    Material m = Material::flat(Qt::white);
    m.baseTex = tex;
    add(mesh::plane(w, h), m, at(c.x(), c.y(), 0.0023f), "screen:" + tex.section(':', -1));
}

void PanelBuilder::jack(QPointF p, float r, float hole)
{
    if (m_style.turnedKnobs) return turnedJack(p, r, hole);
    const QMatrix4x4 pivot = pivotAt(p.x(), p.y());
    add(mesh::cylinder(0.0025f, r), m_style.jackMetal, pivot * at(0, 0.00125f, 0));
    add(mesh::cylinder(0.0002f, hole), m_style.hole, pivot * at(0, 0.0026f, 0));
}

void PanelBuilder::micConnector(QPointF p, float r)
{
    jack(p, r, r * 0.78f);
    const Material pin = Material::pbr(gray(0.8), 1, 0.3f);
    for (int i = 0; i < 8; ++i) {
        const float a = float(i) / 7 * 1.6f * float(M_PI) + 0.2f * float(M_PI);
        const float rr = i == 7 ? 0 : r * 0.48f;
        add(mesh::sphere(r * 0.07f, 8, 12), pin, at(p.x() + std::cos(a) * rr, p.y() + std::sin(a) * rr, 0.0026f));
    }
}

void PanelBuilder::dialBezel(QPointF p, float r)
{
    add(mesh::cylinder(0.0018f, r * 1.09f, 96), m_style.dialRing.value_or(m_style.chrome),
        pivotAt(p.x(), p.y()) * at(0, 0.0009f, 0));
}

void PanelBuilder::led(QPointF p, LED which)
{
    // Hidden while off, so only its glow ever shows; green and red are two lamps in one place.
    for (auto [colour, name] : {std::pair{m_style.ledGreen, "green"}, std::pair{m_style.ledRed, "red"}}) {
        add(mesh::sphere(0.0011f, 8, 12), Material::flat(colour), at(p.x(), p.y(), 0.0008f),
            QStringLiteral("led:%1:%2").arg(ledName(which), name));
        m_parts.back().visible = false;
    }
}

// MARK: Stickers and chrome

void PanelBuilder::sticker(const QString &tex, QPointF p, float w, float h, float z, float opacity, const QString &tag)
{
    Material m = Material::flat(Qt::white);
    m.baseTex = tex;
    // Opaque pictures stay out of the transparent pass, so print laid over them is not sorted under them.
    m.blend = tex != "plate";
    m.opacity = opacity;
    add(mesh::plane(w, h), m, at(p.x(), p.y(), z), tag);
}

void PanelBuilder::softShadow(QPointF p, float w, float h, float blur, float drop, bool round, float opacity)
{
    sticker(textures::shadow(w, h, blur, round), p - QPointF(0, drop), w + 4 * blur, h + 4 * blur, 0.00008f, opacity);
}

void PanelBuilder::chromeFrame(QPointF p, float w, float h, float t, float z)
{
    Material m = Material::pbr(Qt::white, 0.7f, 0.14f, 1);
    m.baseTex = "room";
    add(mesh::frame(w, h, t, z), m, at(p.x(), p.y(), 0));
}

// MARK: Keys

void PanelBuilder::key(const Control &c, QPointF p, float w, float h, bool round)
{
    const float d = keyDepth;
    const Mesh cap = round ? mesh::box(w, h, d, std::min(w, h) * 0.49f) : mesh::box(w, h, d, std::min({w, h, d}) * 0.46f);
    if (c.finish == KeyFinish::Solid) {
        add(cap, PanelStyle::solidKey(c.finishRgb, false), at(p.x(), p.y(), d / 2), "solid:" + c.id + ":off");
        add(cap, PanelStyle::solidKey(c.finishRgb, true), at(p.x(), p.y(), d / 2), "solid:" + c.id + ":lit");
        m_parts.back().visible = false;
    } else {
        add(cap, m_style.key, at(p.x(), p.y(), d / 2), "cap:" + c.id); // its own part, so it can be pressed
        // A key that keys the radio (ON AIR, TX, TUNE) is a lamp: it glows red while the radio transmits.
        if (c.action.isTransmitLamp()) {
            add(cap, PanelStyle::transmitLamp(), at(p.x(), p.y(), d / 2), "solid:" + c.id + ":lit");
            m_parts.back().visible = false;
        }
    }
    if (m_style.keyWell) {
        const Mesh well = mesh::box(w + 0.0014f, h + 0.0014f, 0.0006f, round ? (std::min(w, h) + 0.0014f) * 0.49f : 0.001f);
        add(well, m_style.hole, at(p.x(), p.y(), 0.0003f));
    }
}

void PanelBuilder::pushKey(const Control &c, QPointF p, float r)
{
    const auto &look = *m_style.pushKeys;
    const float d = keyDepth, e = r * 0.22f;
    softShadow(p, 2 * r, 2 * r, r * 0.4f, r * 0.45f, true);
    Material bushMetal = Material::pbr(gray(0.16), 0.8f, 0.3f);
    bushMetal.specular = 0.4f;
    for (auto [rad, z, m] : {std::tuple{r * 1.17f, 0.0006f, bushMetal}, std::tuple{r * 1.08f, 0.0007f, m_style.hole}})
        add(mesh::cylinder(z, rad), m, pivotAt(p.x(), p.y(), z / 2));
    std::vector<QVector2D> profile = {{r, -d / 2}};
    for (int i = 0; i <= 6; ++i) {
        const float a = float(i) / 6 * float(M_PI) / 2;
        profile.push_back({r - e * (1 - std::cos(a)), d / 2 - e * 0.35f - e * (1 - std::sin(a))});
    }
    for (int i = 1; i <= 4; ++i) {
        const float k = 1 - float(i) / 4;
        profile.push_back({(r - e) * k, d / 2 - e * 0.35f * k * k});
    }
    const Mesh body = mesh::lathe(profile, r, 48);
    add(body, look.cap, pivotAt(p.x(), p.y(), d / 2), "push:" + c.id + ":off");
    // A push key that keys the radio glows red while it transmits, like the plain ON AIR keys.
    add(body, c.action.isTransmitLamp() ? PanelStyle::transmitLamp() : look.lit, pivotAt(p.x(), p.y(), d / 2), "push:" + c.id + ":lit");
    m_parts.back().visible = false;
}

// MARK: Knobs

void PanelBuilder::knob(const QString &id, float r, float h, QPointF p, KnobStyle ks, int ridgeCount, bool dimple)
{
    const QString tag = "spin:" + id;
    const QVector3D pivot = v3(p);
    // Knob space: y out of the panel. Parts that turn go on the spin; `fixed` ones stay put.
    const QMatrix4x4 rx = [] { QMatrix4x4 m; m.rotate(90, 1, 0, 0); return m; }();
    std::vector<std::pair<Mesh, Material>> spin;
    auto part = [&](const Mesh &m, const Material &mat, float y) {
        Mesh t;
        t.append(m, at(0, y, 0));
        spin.push_back({t, mat});
    };
    const float y0 = 0.0005f, top = y0 + h;
    auto index = [&](float radius, float len, float width) {
        Mesh t;
        t.append(mesh::box(width, 0.0005f, len), at(0, top + 0.0012f, -radius));
        spin.push_back({t, Material::flat(Qt::white)});
    };
    auto facedRing = [&](float outer, float inner) {
        if (!m_style.knobRing) return;
        part(mesh::cylinder(0.0006f, outer), Material::flat(*m_style.knobRing), top + 0.0014f);
        part(mesh::cylinder(0.0007f, inner), m_style.smoothKnob, top + 0.0014f + 0.0001f);
    };
    auto ringIndex = [&](float radius, float len, float width) {
        Mesh t;
        t.append(mesh::box(width, 0.0004f, len), at(0, top + 0.0021f, -radius));
        spin.push_back({t, Material::flat(m_style.knobIndex)});
    };

    if (m_style.pointerKnobs) {
        pointerKnob(tag, pivot, r, h);
    } else if (m_style.turnedKnobs) {
        turnedKnob(tag, pivot, r, h, ks == KnobStyle::Vfo);
    } else if (ks == KnobStyle::Vfo && m_style.knobRing) {
        const float f = 0.84f;
        part(mesh::cylinder(h, r * 0.985f, 96), m_style.knurl, y0 + h / 2);
        part(mesh::ridges(140, r * 0.985f, y0 + h * 0.08f, h * 0.72f, r * 0.022f), m_style.knurl, 0);
        part(mesh::cylinder(0.0006f, r * 0.965f, 96), Material::flat(gray(0.23)), top + 0.0003f);
        std::vector<PanelBox> notches;
        for (int i = 0; i < 32; ++i) {
            const float a = float(i) / 32 * 2 * float(M_PI);
            const QVector3D n(std::cos(a), 0, std::sin(a)), t(-std::sin(a), 0, std::cos(a));
            notches.push_back({n * (r * 0.922f) + QVector3D(0, top + 0.0006f, 0), n, {0, 1, 0}, t,
                               {r * 0.016f, 0.0001f, r * 0.018f}});
        }
        part(mesh::boxes(notches), m_style.hole, 0);
        part(mesh::cylinder(0.0012f, r * (f + 0.035f), 96), Material::flat(*m_style.knobRing), top + 0.0006f);
        part(mesh::cylinder(0.0016f, r * f, 96), m_style.spunFace, top + 0.0008f);
        Mesh dimpleMesh;
        dimpleMesh.append(mesh::cylinder(0.0012f, r * 0.14f), at(r * 0.55f, top + 0.0012f, 0));
        spin.push_back({dimpleMesh, m_style.hole});
    } else if (ks == KnobStyle::Vfo) {
        part(mesh::cylinder(h, r * 0.985f, 96), m_style.knurl, y0 + h / 2);
        part(mesh::ridges(140, r * 0.985f, y0 + h * 0.08f, h * 0.72f, r * 0.022f), m_style.knurl, 0);
        part(mesh::cylinder(0.0012f, r * 0.93f, 96), m_style.dialRing.value_or(m_style.chrome), top + 0.0006f);
        part(mesh::cylinder(0.0016f, r * 0.88f, 96), m_style.spunFace, top + 0.0008f);
        Mesh dimpleMesh;
        dimpleMesh.append(mesh::cylinder(0.0012f, r * 0.14f), at(r * 0.55f, top + 0.0012f, 0));
        spin.push_back({dimpleMesh, m_style.hole});
    } else if (ks == KnobStyle::Knurled) {
        part(mesh::cylinder(h, r * 0.97f), m_style.knurl, y0 + h / 2);
        part(mesh::ridges(ridgeCount, r * 0.97f, y0, h * 0.9f, r * 0.04f), m_style.knurl, 0);
        part(mesh::cylinder(0.001f, r * 0.9f), m_style.smoothKnob, top + 0.0005f);
        if (dimple && m_style.knobRing) {
            facedRing(r * 0.86f, r * 0.79f);
            ringIndex(r * 0.64f, r * 0.2f, r * 0.08f);
        } else if (dimple) {
            Mesh d;
            d.append(mesh::cylinder(0.0012f, r * 0.17f), at(r * 0.55f, top + 0.0009f, 0));
            spin.push_back({d, m_style.hole});
            index(r * 0.78f, r * 0.12f, r * 0.06f);
        } else {
            part(mesh::cylinder(0.0006f, r * 0.58f * 1.2f), m_style.hole, top + 0.0011f);
            index(r * 0.8f, r * 0.14f, r * 0.07f);
        }
    } else {
        part(mesh::cylinder(h, r), m_style.smoothKnob, y0 + h / 2);
        if (m_style.knobRing) {
            facedRing(r * 0.97f, r * 0.885f);
            ringIndex(r * 0.7f, r * 0.24f, std::max(r * 0.1f, 0.0007f));
        } else {
            Mesh l;
            l.append(mesh::box(std::max(r * 0.12f, 0.0008f), 0.0006f, r * 0.6f), at(0, top + 0.0003f, -r * 0.5f));
            spin.push_back({l, Material::flat(Qt::white)});
        }
    }
    for (auto &[m, mat] : spin) {
        Part p;
        p.mesh.append(m, rx);
        p.mat = mat;
        p.tag = tag;
        p.pivot = pivot;
        m_parts.push_back(std::move(p));
    }
}

void PanelBuilder::pointerKnob(const QString &spinTag, QVector3D pivotPos, float r, float h)
{
    const QMatrix4x4 pivot = pivotAt(pivotPos.x(), pivotPos.y());
    const float y0 = 0.0005f, skirt = y0 + h * 0.22f, cap = y0 + h * 0.62f, e = r * 0.06f;
    Material metal = Material::pbr(Qt::white, 0.35f, 0.25f, 0.6f);
    metal.baseTex = "turned";
    std::vector<QVector2D> roll;
    for (int i = 0; i <= 6; ++i) {
        const float a = float(i) / 6 * float(M_PI) / 2;
        roll.push_back({r * 0.8f - r * 0.1f * (1 - std::cos(a)), cap - r * 0.1f * (1 - std::sin(a))});
    }
    add(mesh::lathe({{r, 0}, {r, skirt - e}, {r - e * 0.5f, skirt - e * 0.3f}, {r - e * 1.2f, skirt}, {r * 0.87f, skirt},
                     {r * 0.84f, skirt - e}}, r),
        metal, pivot);
    add(mesh::cylinder(0.0002f, r * 0.85f), m_style.hole, pivot * at(0, skirt - e, 0));
    std::vector<QVector2D> capProfile = {{r * 0.8f, skirt - e}};
    capProfile.insert(capProfile.end(), roll.begin(), roll.end());
    capProfile.push_back({0, cap});
    add(mesh::lathe(capProfile, r * 0.8f), metal, pivot);

    Material polished = Material::pbr(Qt::white, 0.4f, 0.16f, 1);
    polished.baseTex = "bar";
    const float top = y0 + h;
    Material ink = Material::pbr(gray(0.008), 0, 0.22f, 1);
    ink.specular = 0.5f;
    const QMatrix4x4 rx = [] { QMatrix4x4 m; m.rotate(90, 1, 0, 0); return m; }();
    auto spinPart = [&](const Mesh &m, const Material &mat, const QMatrix4x4 &t) {
        Part p;
        Mesh local;
        local.append(m, t);
        p.mesh.append(local, rx);
        p.mat = mat;
        p.tag = spinTag;
        p.pivot = pivotPos;
        m_parts.push_back(std::move(p));
    };
    spinPart(mesh::arch(r * 0.66f, r * 0.62f, -r * 1.08f, skirt, top, r * 0.05f), polished, {});
    spinPart(mesh::box(r * 0.52f, r * 0.06f, r * 0.62f, r * 0.02f), ink, at(0, top, -r * 0.7f));
    spinPart(mesh::box(r * 0.09f, 0.0002f, r * 0.2f), Material::flat(m_style.silk), at(0, top + r * 0.03f + 0.0002f, -r * 0.66f));
}

void PanelBuilder::turnedKnob(const QString &spinTag, QVector3D pivotPos, float r, float h, bool big)
{
    const QMatrix4x4 pivot = pivotAt(pivotPos.x(), pivotPos.y());
    const QMatrix4x4 rx = [] { QMatrix4x4 m; m.rotate(90, 1, 0, 0); return m; }();
    auto spinPart = [&](const Mesh &m, const Material &mat, const QMatrix4x4 &t) {
        Part p;
        Mesh local;
        local.append(m, t);
        p.mesh.append(local, rx);
        p.mat = mat;
        p.tag = spinTag;
        p.pivot = pivotPos;
        m_parts.push_back(std::move(p));
    };
    const float top = 0.0005f + h + 0.0015f, lip = r * (big ? 0.035f : 0.06f);
    const Material wall = Material::pbr(gray(0.36), 0.7f, 0.42f);
    Material bright = Material::pbr(gray(0.72), 0.6f, 0.3f);
    bright.emissive = gray(0.8);
    bright.emissiveIntensity = 0.06f;
    Material face = Material::pbr(Qt::white, 0.25f, 0.6f);
    face.specular = 0.3f;
    face.baseTex = "blasted";
    const float inner = big ? r * 0.955f - lip : r - lip;
    if (big) {
        spinPart(mesh::scallop(r, r * 0.02f, 60, 0, top - lip * 0.8f), wall, {});
        spinPart(mesh::scallopLip(r, r * 0.02f, 60, inner, top - lip * 0.8f, top), bright, {});
    } else {
        add(mesh::lathe({{r, 0}, {r, top - lip}}, r), wall, pivot);
        add(mesh::lathe({{r, top - lip}, {r - lip * 0.35f, top - lip * 0.3f}, {inner, top}}, r), bright, pivot);
    }
    add(mesh::lathe({{inner, top}, {0, top}}, inner), face, pivot);
    if (big) {
        Material bowl = face;
        bowl.base = gray(0.62);
        bowl.roughness = 0.45f;
        bowl.metallic = 0.4f;
        spinPart(mesh::bowl(r * 0.2f), bowl, at(r * 0.12f, top + 0.0004f, -r * 0.6f));
    } else {
        spinPart(mesh::box(r * 0.06f, 0.0002f, r * 0.22f, 0.0001f), Material::flat(gray(0.13)), at(0, top + 0.0001f, -r * 0.72f));
    }
}

// MARK: The compact radio's box

void PanelBuilder::cabinet(QPointF p, float w, float h, float lid, float faceH)
{
    const float rTop = 0.013f, rBot = 0.004f, bevel = 0.0009f;
    Material silver = Material::pbr(Qt::white, 0.2f, 0.6f);
    silver.specular = 0.15f;
    silver.baseTex = "compactLid";
    silver.castsShadow = false;
    add(mesh::lid(w, h, rTop, lid), silver, at(p.x(), p.y(), 0));
    Material rim = Material::pbr(rgbF(0.5, 0.52, 0.6), 0.8f, 0.35f);
    rim.castsShadow = false;
    Material black = Material::pbr(Qt::white, 0.5f, 0.45f);
    black.specular = 0.3f;
    black.baseTex = "compactFront";
    black.castsShadow = false;
    Mesh face, rimMesh;
    mesh::plates(w, h, rTop, rBot, bevel, face, rimMesh);
    add(rimMesh, rim, at(p.x(), p.y(), 0));
    add(face, black, at(p.x(), p.y(), 0));

    const Material foot = Material::pbr(gray(0.012), 0, 0.7f);
    const float floor = -faceH / 2 - float(p.y()), under = -h / 2;
    sticker("shelf", QPointF(p.x(), p.y() + (floor + under) / 2), w * 1.02f, under - floor, -0.00025f);
    for (float sx : {-1.f, 1.f}) {
        const float x = float(p.x()) + sx * w * 0.35f;
        slab(foot, {x, p.y() + under - 0.0045f}, 0.036f, 0.011f, -0.0001f, 0.0001f, 0.00004f);
        slab(Material::pbr(gray(0.06), 0, 0.5f), {x, p.y() + under - 0.0095f}, 0.034f, 0.0016f, -0.00005f, 0.0001f,
             0.00004f);
    }
}

void PanelBuilder::turnedJack(QPointF p, float r, float hole)
{
    softShadow(p, 2 * r, 2 * r, r * 0.35f, r * 0.25f, true);
    const QMatrix4x4 pivot = pivotAt(p.x(), p.y());
    Material metal = Material::pbr(rgbF(1, 0.95, 0.87), 0.45f, 0.22f, 1);
    metal.baseTex = "turned";
    const float z = 0.0026f, m = (r + hole) / 2, t = (r - hole) / 2;
    std::vector<QVector2D> profile = {{r, 0}};
    for (int i = 0; i <= 10; ++i) {
        const float a = float(i) / 10 * float(M_PI);
        profile.push_back({m + t * std::cos(a), z - t * 0.8f + t * 0.8f * std::sin(a)});
    }
    add(mesh::lathe(profile, r), metal, pivot);
    add(mesh::cylinder(0.0002f, hole * 1.02f), m_style.hole, pivot * at(0, z - t * 0.9f, 0));
}

// MARK: Rack plate and ears

void PanelBuilder::screwSlot(float slotX, float sy, float slotW, float headX)
{
    add(mesh::box(slotW, 0.0068f, 0.0006f, 0.0034f), m_style.hole, at(slotX, sy, 0.0006f));
    const QMatrix4x4 pivot = pivotAt(headX, sy, 0.0006f);
    add(mesh::cylinder(0.0018f, 0.0033f), m_style.screw, pivot * at(0, 0.0009f, 0));
    add(mesh::box(0.0038f, 0.0004f, 0.0008f), m_style.hole, pivot * at(0, 0.0019f, 0));
}

void PanelBuilder::handle(float hx, float barLen, float standoff, float rr, bool base)
{
    add(mesh::cylinder(barLen, rr), m_style.handle, at(hx, 0, standoff));
    for (float sy : {barLen / 2, -barLen / 2}) {
        add(mesh::cylinder(standoff, rr), m_style.handle, pivotAt(hx, sy, standoff / 2));
        add(mesh::sphere(rr), m_style.handle, at(hx, sy, standoff));
        if (base) add(mesh::cylinder(0.002f, rr * 1.7f), m_style.handle, pivotAt(hx, sy, 0.001f));
    }
}

void PanelBuilder::outboardEars(float headW, float w)
{
    const float h = earHeight, half = headW / 2;
    for (float sx : {-1.f, 1.f}) {
        slab(m_style.rackPlate, {sx * (half + w / 2), 0}, w, h, -0.0005f, 0.004f, 0.0015f);
        const float slotX = sx * (half + w * 0.72f);
        for (float sy : {0.0635f, -0.0635f}) screwSlot(slotX, sy, 0.017f, slotX + sx * 0.0045f);
        handle(sx * (half + w * 0.45f), 0.1f, 0.022f, 0.0042f, false);
    }
}

void PanelBuilder::rackPlate(float headW, float headH)
{
    const float W = rackWidth, H = rackHeight, sideW = (W - headW) / 2;
    for (float sx : {-1.f, 1.f}) slab(m_style.rackPlate, {sx * (headW / 2 + sideW / 2), 0}, sideW, H, -0.0005f, 0.003f, 0.001f);
    const float capH = (H - headH) / 2;
    if (capH > 0.0005f)
        for (float sy : {-1.f, 1.f})
            slab(m_style.rackPlate, {0, sy * (headH / 2 + capH / 2)}, headW, capH, -0.0005f, 0.003f, 0.0003f);
    for (float sx : {-1.f, 1.f}) {
        const float slotX = sx * (W / 2 - 0.0085f);
        for (float sy : {H / 2 - 0.00635f - 0.003f, -(H / 2 - 0.00635f - 0.003f)}) {
            add(mesh::box(0.0105f, 0.0068f, 0.0006f, 0.0034f), m_style.hole, at(slotX, sy, 0.0006f));
            const QMatrix4x4 pivot = pivotAt(slotX - sx * 0.0012f, sy, 0.0006f);
            add(mesh::cylinder(0.0018f, 0.0033f), m_style.screw, pivot * at(0, 0.0008f, 0));
            add(mesh::box(0.0038f, 0.0004f, 0.0008f), m_style.hole, pivot * at(0, 0.0019f, 0));
        }
        handle(sx * (W / 2 - 0.024f), 0.088f, 0.026f, 0.0038f, true);
    }
}

/// The Six Ears logo (antenna ring and name) printed in silver on the right rack ear. A wide rack
/// plate (the 7760) carries it across the top, between the face and the screw and level with the
/// screw, as in Brent's 7760 mockup. A narrow ear has no room across, so there it runs up the ear,
/// reading from the bottom as on the Six Ears rack-ear designs: between the face and the handle,
/// or where that is too tight (the 7851), outside the handle, clear of where the bar can hide it
/// when seen from the side.
void PanelBuilder::earLogo(std::optional<float> outboardEar)
{
    constexpr float aspect = 985.f / 200.f;  // assets/logos/six-ears.png
    const float half = m_headW / 2;
    QMatrix4x4 place;
    float w = 0;
    if (!outboardEar) {
        const float x0 = half + 0.003f, x1 = rackWidth / 2 - 0.0085f - 0.0055f - 0.002f;
        if (x1 - x0 >= 0.03f) {
            w = std::min(x1 - x0, 0.05f);
            place = at(x0 + w / 2, rackHeight / 2 - 0.00635f - 0.003f, -0.0003f);
        }
    }
    if (w == 0) {
        const float handleX = outboardEar ? half + *outboardEar * 0.45f : rackWidth / 2 - 0.024f;
        const float barR = outboardEar ? 0.0042f : 0.0038f, barLen = outboardEar ? 0.1f : 0.088f;
        float x0 = half, gap = handleX - barR - half;
        if (gap < 0.008f) {
            const float outer = outboardEar ? half + *outboardEar : rackWidth / 2;
            x0 = handleX + barR + 0.011f;
            gap = outer - 0.0015f - x0;
        }
        w = std::min(gap * 0.7f * aspect, barLen * 0.8f);
        place = at(x0 + gap / 2, 0, -0.0003f);
        place.rotate(90, 0, 0, 1);
    }
    if (w < 0.012f) return;
    Material m = Material::pbr(Qt::white, 0.1f, 0.55f);
    m.baseTex = "file::/logos/six-ears.png";
    m.alphaCut = 0.4f;
    m.castsShadow = false;
    Part part;
    part.mesh.append(mesh::plane(w, w / aspect), place);
    part.mat = m;
    m_parts.push_back(std::move(part));
}

// MARK: Printing

std::vector<PanelBox> PanelBuilder::ticks(QPointF p, float r) const
{
    std::vector<PanelBox> out;
    for (int i = 0; i <= 10; ++i) {
        const float th = (90 + 140 - float(i) * 28) * float(M_PI) / 180;
        const QVector3D rad(std::cos(th), std::sin(th), 0), tan(-std::sin(th), std::cos(th), 0);
        const QVector3D c = v3(p, 0.0002f) + rad * (r * 1.1f + 0.001f);
        out.push_back({c, rad, tan, {0, 0, 1}, {i % 5 == 0 ? 0.0009f : 0.0006f, 0.0002f, 0.0001f}});
    }
    return out;
}

PanelBox PanelBuilder::groupLine(QPointF a, QPointF b) const
{
    const QVector3D d = v3(b) - v3(a);
    const float len = d.length();
    const QVector3D x = len > 0 ? d / len : QVector3D(1, 0, 0), y(-x.y(), x.x(), 0);
    return {QVector3D(float(a.x() + b.x()) / 2, float(a.y() + b.y()) / 2, 0.0002f), x, y, {0, 0, 1},
            {len / 2, 0.00012f, 0.0001f}};
}

void PanelBuilder::label(const QString &s, QPointF at, float size, float maxWidth, const QString &control,
                         Label::Layer layer, std::optional<QColor> color)
{
    if (s.isEmpty()) return;
    Label l;
    l.text = s;
    l.at = at;
    l.size = size;
    l.maxWidth = maxWidth;
    l.control = control;
    l.layer = layer;
    l.color = color.value_or(m_style.silk);
    m_labels.push_back(l);
}

void PanelBuilder::badge(const QString &s, quint32 rgb, BadgeFont font, QPointF at, float w, float h)
{
    if (s.isEmpty() || w <= 0 || h <= 0) return;
    Label l;
    l.text = s;
    l.at = at;
    l.badge = true;
    l.font = font;
    l.box = {w, h};
    l.stretch = font == BadgeFont::WideRounded ? 1.2f : 1;
    l.color = hex(rgb);
    m_labels.push_back(l);
}

void PanelBuilder::hit(const QString &id, QPointF c, float w, float h, int priority, bool round)
{
    m_hits.push_back({id, QRectF(c.x() - w / 2, c.y() - h / 2, w, h), round, priority});
}

// MARK: Build

void PanelBuilder::build(const QString &dialPicture)
{
    m_dialPicture = dialPicture;
    const auto &L = m_layout;
    slab(m_style.frame, {0, 0}, m_headW, m_headH, -0.0004f, 0.012f, 0.002f);
    const float faceW = mm(L.faceWidth), faceH = mm(L.faceHeight);
    Material face = m_style.face;
    if (m_style.faceGrain) {
        face.baseTex = "grainPaint";
        face.normalTex = "grainNormal";
        face.uvScale = QVector2D(faceW / 0.04f, faceH / 0.04f);
    }
    slab(face, {0, 0}, faceW, faceH, -0.0003f, 0.002f, 0.0012f);
    for (const auto &s : L.sections) slab(m_style.sectionFinish, mm(s.x, s.y), mm(s.w), mm(s.h), 0, 0.0012f, 0.0012f);
    if (L.outboardEarWidth) outboardEars(m_headW, mm(*L.outboardEarWidth));
    else rackPlate(m_headW, m_headH);
    earLogo(L.outboardEarWidth ? std::optional<float>(mm(*L.outboardEarWidth)) : std::nullopt);

    for (const auto &spec : L.screens) {
        const QString name = spec.id == ScreenID::Main ? "main" : spec.id == ScreenID::Sub ? "sub" : "meters";
        screen(mm(spec.rect.x, spec.rect.y), mm(spec.rect.w), mm(spec.rect.h), mm(spec.bezel), "screen:" + name);
        hit("scr:" + name, mm(spec.rect.x, spec.rect.y), mm(spec.rect.w), mm(spec.rect.h), 1);
    }
    // The sub screen's top strip steps it to its next view.
    if (const auto *sub = L.screen(ScreenID::Sub)) {
        const float stripH = mm(sub->rect.h) * 40 / float(sub->pixelHeight);
        hit("screen:sub", mm(sub->rect.x, sub->rect.y) + QPointF(0, mm(sub->rect.h) / 2 - stripH / 2), mm(sub->rect.w),
            stripH, 3);
    }

    std::vector<PanelBox> tickBoxes;
    for (const auto &d : L.decorations) buildDecoration(d, tickBoxes);
    if (!m_hatchRules.empty()) {
        add(mesh::boxes(m_hatchRules), Material::flat(m_style.hatch.value_or(m_style.tick)));
        m_hatchRules.clear();
    }
    for (const auto &c : L.controls) buildControl(c, tickBoxes);
    if (!tickBoxes.empty()) add(mesh::boxes(tickBoxes), Material::flat(m_style.tick));
    tabHits();
}

void PanelBuilder::buildDecoration(const Decoration &d, std::vector<PanelBox> &tickBoxes)
{
    switch (d.kind) {
    case Decoration::Text:
        label(d.text, mm(d.x, d.y), mm(d.size), 0.02f);
        break;
    case Decoration::GroupLine:
        tickBoxes.push_back(groupLine(mm(d.x, d.y), mm(d.x1, d.y1)));
        break;
    case Decoration::Jack:
        jack(mm(d.x, d.y), mm(d.w), mm(d.x1));
        break;
    case Decoration::MicConnector:
        micConnector(mm(d.x, d.y), mm(d.w));
        break;
    case Decoration::Slot:
        slab(m_style.hole, mm(d.x, d.y), mm(d.w), mm(d.h), 0.0003f, 0.0006f, 0.0004f);
        break;
    case Decoration::Led:
        led(mm(d.x, d.y), d.led);
        break;
    case Decoration::Lamp: {
        jack(mm(d.x, d.y), mm(d.w), mm(d.w * 0.8f));
        const QVector3D c = d.led == LED::Tx ? QVector3D(1, 0.12f, 0.08f) : QVector3D(0.35f, 1, 0.12f);
        const float dd = mm(d.w * 1.56f);
        sticker(textures::lens(c), mm(d.x, d.y), dd, dd, 0.0028f);
        sticker(textures::glow(c), mm(d.x, d.y), dd * 4, dd * 4, 0.0029f, 1, "lamp:" + ledName(d.led));
        m_parts.back().visible = false;
        break;
    }
    case Decoration::ChromeFrame:
        if (d.w < m_layout.faceWidth) softShadow(mm(d.x, d.y), mm(d.w), mm(d.h), mm(2.2f), mm(2));
        chromeFrame(mm(d.x, d.y), mm(d.w), mm(d.h), mm(d.x1), mm(d.y1));
        break;
    case Decoration::Badge:
        badge(d.text, d.rgb, d.font, mm(d.x, d.y), mm(d.w), mm(d.h));
        break;
    case Decoration::Cabinet:
        cabinet(mm(d.x, d.y), mm(d.w), mm(d.h), mm(d.x1), mm(m_layout.faceHeight));
        break;
    case Decoration::ScreenGlow: {
        const float spread = mm(14);
        const QVector3D cyan(0.45f, 0.9f, 0.95f), amber(1, 0.55f, 0.2f);
        for (auto [c, name] : {std::pair{cyan, "cyan"}, std::pair{amber, "amber"}}) {
            sticker(textures::screenGlow(c, mm(d.w), mm(d.h), spread), mm(d.x, d.y), mm(d.w) + 2 * spread,
                    mm(d.h) + 2 * spread, 0.00004f, 0.28f, QStringLiteral("glow:") + name);
            m_parts.back().visible = false;
        }
        break;
    }
    case Decoration::Nameplate:
        sticker("plate", mm(d.x, d.y), mm(d.w), mm(d.h), 0.00012f);
        break;
    case Decoration::Print:
        badge(d.text, 0xEEF0F4, BadgeFont::Plain, mm(d.x, d.y), mm(d.w), mm(d.h));
        break;
    case Decoration::Symbol: {
        // SF Symbols are Apple's; the one symbol a face prints (headphones) is a glyph here.
        Label l;
        l.text = d.text == "headphones" ? QStringLiteral("\U0001F3A7") : d.text;
        l.at = mm(d.x, d.y);
        l.badge = true;
        l.font = BadgeFont::Plain;
        l.box = {mm(d.h * 1.2f), mm(d.h)};
        l.color = m_style.silk;
        l.control = "symbol:" + d.text;
        m_labels.push_back(l);
        break;
    }
    case Decoration::Hatched: {
        float o = -d.h;
        while (o < d.w) {
            const QPointF a(d.x - d.w / 2 + std::max(o, 0.f), d.y - d.h / 2 + std::max(-o, 0.f));
            const float len = std::min(d.w - std::max(o, 0.f), d.h - std::max(-o, 0.f));
            PanelBox rule = groupLine(mm(a.x(), a.y()), mm(a.x() + len, a.y() + len));
            rule.c.setZ(0.00005f);
            if (!m_style.hatch) tickBoxes.push_back(rule);
            else m_hatchRules.push_back(rule);
            o += 1.2f;
        }
        break;
    }
    }
}

void PanelBuilder::buildControl(const Control &c, std::vector<PanelBox> &tickBoxes)
{
    const QPointF p = mm(c.x, c.y);
    const QString &id = c.id;
    auto labelHit = [&](size_t before) {
        // A label printed on the panel presses its key or picks its knob too; never a transmit key.
        if (c.action.kind == Act::Transmit || m_labels.size() == before) return;
        const Label &l = m_labels.back();
        const float w = std::min<float>(l.maxWidth, l.size * 0.62f * l.text.size()) + 0.0016f;
        hit(id, l.at, w, l.size * 1.1f + 0.0016f, 2);
    };
    switch (c.kind) {
    case ControlKind::RoundKey:
    case ControlKind::Key: {
        if (c.kind == ControlKind::RoundKey && m_style.pushKeys) {
            const auto &look = *m_style.pushKeys;
            const float r = mm(c.w) / 2;
            pushKey(c, p, r);
            hit(id, p, 2 * r, 2 * r, 5, true);
            const size_t before = m_labels.size();
            label(c.printedLabel, p + QPointF(0, r + look.size * 2.35f), look.size, 0.019f, id);
            labelHit(before);
            if (c.subLegend) {
                label(*c.subLegend, p + QPointF(0, r + look.size * 0.95f), look.size * 0.82f, 0.019f, id, Label::Face,
                      look.holdInk);
                m_labels.back().held = true;
            }
            break;
        }
        const float w = mm(c.w), h = mm(c.h);
        if (m_style.softShadows) {
            softShadow(p, w, h, std::min(h, 0.012f) * 0.2f, std::min(h, 0.012f) * 0.22f);
            if (c.label == LabelPlace::Above) chromeFrame(p, w + 0.0022f, h + 0.0022f, 0.0014f, 0.0009f);
        }
        key(c, p, w, h, c.kind == ControlKind::RoundKey);
        hit(id, p, w, h, 5, c.kind == ControlKind::RoundKey);
        bool banded = false;
        if (c.finish == KeyFinish::TwoTone) {
            banded = true;
            const float by = c.subLegend ? h * 0.24f : -h * 0.28f;
            for (bool lit : {false, true}) {
                add(mesh::box(w * 0.92f, h * 0.3f, 0.0002f, 0.0002f), Material::flat(PanelStyle::bandColor(c.finishRgb, lit)),
                    at(p.x(), p.y() + by, keyDepth + 0.0001f), "band:" + id + (lit ? ":lit" : ":off"));
                m_parts.back().visible = !lit;
            }
        }
        const float size = std::clamp((c.kind == ControlKind::RoundKey ? std::min(w, h) * 0.32f : h) * 0.62f, 0.0019f, 0.0032f);
        const size_t before = m_labels.size();
        switch (c.label) {
        case LabelPlace::Above:
            label(c.printedLabel, p + QPointF(0, h / 2 + size * 0.85f), size, std::max(w * 1.25f, 0.012f), id);
            break;
        case LabelPlace::OnFace: {
            const float lift = c.subLegend ? h * 0.24f : banded ? h * 0.13f : 0;
            const bool solid = c.finish == KeyFinish::Solid;
            label(c.printedLabel, p + QPointF(0, lift), size * 0.8f, w * 0.9f, id, Label::Caps,
                  solid ? std::optional<QColor>(PanelStyle::solidKeyInk()) : std::nullopt);
            if (solid) m_labels.back().control = "fixed:" + id;
            if (banded) m_labels.back().control = "band:" + id;
            if (c.subLegend) {
                label(*c.subLegend, p + QPointF(0, -h * 0.22f), size * 0.62f, w * 0.9f, {}, Label::Caps);
            }
            break;
        }
        case LabelPlace::Plate: {
            label(c.printedLabel, p + QPointF(0, h / 2 + size * 0.9f), size, std::max(w, 0.01f) * 0.9f, id);
            m_labels.back().plate = hex(c.plateRgb);
            m_labels.back().plateSize = QSizeF(std::max(w, 0.01f), size * 1.4f);
            break;
        }
        case LabelPlace::ScreenEdge:
        case LabelPlace::None:
            break;
        }
        if (c.label != LabelPlace::OnFace) labelHit(before);
        if (c.action.kind == Act::Power) {
            add(mesh::box(0.0022f, 0.0011f, 0.0006f, 0.0003f), Material::flat(m_style.ledBlue),
                at(p.x() - w / 2 + 0.003f, p.y(), keyDepth + 0.0003f), "power");
            m_parts.back().visible = false;
        }
        break;
    }
    case ControlKind::Knob: {
        const float r = mm(c.w) / 2;
        if (m_style.softShadows) softShadow(p, 2 * r, 2 * r, r * 0.22f, r * 0.28f, true);
        knob(id, r, 0.014f, p, KnobStyle::Knurled, 60, true);
        hit(id, p, 2 * r, 2 * r, 4, true);
        if (c.action.kind != Act::ModeSwitch && !m_style.turnedKnobs) {
            auto t = ticks(p, r);
            tickBoxes.insert(tickBoxes.end(), t.begin(), t.end());
        }
        const size_t before = m_labels.size();
        label(c.printedLabel,
              p + QPointF(0, r + (m_style.pointerKnobs ? 0.0052f : m_style.turnedKnobs ? 0.0048f : 0.0034f)),
              m_style.turnedKnobs ? 0.0040f : 0.0024f, 0.03f, id);
        labelHit(before);
        break;
    }
    case ControlKind::DualOuter: {
        const float r = mm(c.w) / 2;
        knob(id, r, 0.007f, p, KnobStyle::Knurled, 56, false);
        hit(id, p, 2 * r, 2 * r, 4, true);
        auto t = ticks(p, r);
        tickBoxes.insert(tickBoxes.end(), t.begin(), t.end());
        const size_t before = m_labels.size();
        label(c.printedLabel, p + QPointF(0, r + 0.0034f), 0.0024f, 0.032f, id);
        labelHit(before);
        break;
    }
    case ControlKind::DualInner:
        knob(id, mm(c.w) / 2, 0.017f, p, KnobStyle::Smooth);
        hit(id, p, mm(c.w), mm(c.w), 6, true);
        break;
    case ControlKind::Vfo: {
        const float r = mm(c.w) / 2;
        if (m_style.softShadows) softShadow(p, 2.1f * r, 2.1f * r, r * 0.16f, r * 0.18f, true);
        if (!m_style.pointerKnobs && !m_style.turnedKnobs) dialBezel(p, r);
        knob(id, r, 0.02f, p, KnobStyle::Vfo);
        hit(id, p, 2 * r, 2 * r, 4, true);
        // The dial picture (the Hermanati seal): on the spun face, turning with the dial, 95% of the
        // face across (FrontPanelPrefs.vfoDecalFraction on the Mac). A pointer knob has no flat face
        // to print on, and a turned one keeps its bare metal, as on the Mac.
        if (!m_dialPicture.isEmpty() && !m_style.pointerKnobs && !m_style.turnedKnobs) {
            const float face = m_style.knobRing ? 0.84f : 0.88f, dd = 2 * r * face * 0.95f;
            Material m = Material::pbr(gray(0.68), 0.25f, 0.38f, 0.6f);
            m.clearcoatRough = 0.18f;
            m.baseTex = "file:" + m_dialPicture;
            m.alphaCut = 0.5f;
            m.castsShadow = false;
            Part part;
            part.mesh.append(mesh::plane(dd, dd), at(0, 0, 0.0005f + 0.02f + 0.00166f));
            part.mat = m;
            part.tag = "spin:" + id;
            part.pivot = v3(p);
            m_parts.push_back(std::move(part));
        }
        break;
    }
    case ControlKind::SoftTab:
        break;
    }
}

void PanelBuilder::tabHits()
{
    // Each soft tab drawn on a screen, and each key that labels a screen slot, presses its control
    // where its box is drawn.
    for (const auto &spec : m_layout.screens) {
        for (TabEdge edge : {TabEdge::Left, TabEdge::Bottom, TabEdge::Right}) {
            const auto tabs = m_layout.softTabs(spec.id, edge);
            for (size_t i = 0; i < tabs.size(); ++i) {
                const QRectF r = tabRect(m_entry.id, spec.id, edge, int(i), int(tabs.size()));
                if (r.isEmpty()) continue;
                const float sx = mm(spec.rect.w) / spec.pixelWidth, sy = mm(spec.rect.h) / spec.pixelHeight;
                const float cx = mm(spec.rect.x) - mm(spec.rect.w) / 2 + float(r.center().x()) * sx;
                const float cy = mm(spec.rect.y) + mm(spec.rect.h) / 2 - float(r.center().y()) * sy;
                hit(tabs[i]->id, {cx, cy}, float(r.width()) * sx, float(r.height()) * sy, 7);
            }
        }
    }
}

std::vector<Part> PanelBuilder::merged(const std::vector<Part> &parts)
{
    std::vector<Part> out;
    QMap<QString, size_t> at;
    for (const auto &p : parts) {
        if (!p.tag.isEmpty()) {
            out.push_back(p);
            continue;
        }
        const QString k = p.mat.key();
        auto it = at.find(k);
        if (it == at.end()) {
            at.insert(k, out.size());
            out.push_back(p);
        } else {
            out[*it].mesh.append(p.mesh);
        }
    }
    // Spinning parts of one knob that share a material merge too.
    std::vector<Part> final;
    QMap<QString, size_t> spins;
    for (auto &p : out) {
        if (!p.tag.startsWith("spin:")) {
            final.push_back(std::move(p));
            continue;
        }
        const QString k = p.tag + "|" + p.mat.key();
        auto it = spins.find(k);
        if (it == spins.end()) {
            spins.insert(k, final.size());
            final.push_back(std::move(p));
        } else {
            final[*it].mesh.append(p.mesh);
        }
    }
    return final;
}

} // namespace panel
