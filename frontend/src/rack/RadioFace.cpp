// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "RadioFace.h"

#include <QtMath>

namespace rack {
using namespace panel;

RadioFace::RadioFace(const QString &styleId, const QString &dialPicture, QObject *parent)
    : QObject(parent), m_entry(catalog::entry(styleId)), m_style(PanelStyle::forID(styleId)),
      m_textures(new TextureStore(this))
{
    m_builder = std::make_unique<PanelBuilder>(m_entry, m_style);
    m_builder->build(dialPicture);
    for (const auto &c : m_entry.layout->controls) m_controls.insert(c.id, &c);

    std::vector<Part> parts = PanelBuilder::merged(m_builder->parts());
    m_faceLayer = std::make_unique<PrintLayer>(m_builder->labels(), Label::Face);
    m_capsLayer = std::make_unique<PrintLayer>(m_builder->labels(), Label::Caps);
    // The print layers: pictures lying flat on the face and on the key tops.
    auto printPlane = [&](const PrintLayer &layer, const QString &name, float z) {
        if (layer.empty()) return;
        const QRectF a = layer.area();
        Material m = Material::flat(Qt::white);
        m.unlit = true;
        m.blend = true;
        m.baseTex = name;
        m.castsShadow = false;
        Part p;
        QMatrix4x4 t;
        t.translate(float(a.center().x()), float(a.center().y()), z);
        p.mesh.append(mesh::plane(float(a.width()), float(a.height())), t);
        p.mat = m;
        p.tag = name;
        parts.push_back(std::move(p));
    };
    printPlane(*m_faceLayer, "print:face", 0.0003f);
    printPlane(*m_capsLayer, "print:caps", PanelBuilder::keyDepth + 0.0002f);
    for (const auto &p : parts)
        if (!p.tag.isEmpty()) m_tags.insert(p.tag);
    m_model = new PartsModel(std::move(parts), m_textures, this);
    repaintPrint();
    setLeds(false, false, false, false);
    m_model->setVisible("glow:amber", false);
    for (const auto &c : m_entry.layout->controls) {
        if (m_tags.contains("band:" + c.id + ":lit")) m_model->setVisible("band:" + c.id + ":lit", false);
        if (m_tags.contains("solid:" + c.id + ":lit")) m_model->setVisible("solid:" + c.id + ":lit", false);
        if (m_tags.contains("push:" + c.id + ":lit")) m_model->setVisible("push:" + c.id + ":lit", false);
        if (c.isKnob() && c.kind != ControlKind::Vfo) setKnob(c.id, 0.5);
    }
}

RadioFace::~RadioFace() = default;

QSizeF RadioFace::fitSizeMm() const
{
    const QSizeF s = m_builder->fitSize();
    return {s.width() * 1000, s.height() * 1000};
}

QObject *RadioFace::texture(const QString &name)
{
    return m_textures->get(name);
}

QString RadioFace::hitAt(double xMm, double yMm) const
{
    const QPointF p(xMm / 1000, yMm / 1000);
    const HitArea *best = nullptr;
    for (const auto &h : m_builder->hits()) {
        bool in = h.rect.contains(p);
        if (in && h.round) {
            const QPointF d = p - h.rect.center();
            const double rx = h.rect.width() / 2, ry = h.rect.height() / 2;
            in = (d.x() * d.x()) / (rx * rx) + (d.y() * d.y()) / (ry * ry) <= 1;
        }
        if (in && (!best || h.priority > best->priority)) best = &h;
    }
    return best ? best->control : QString();
}

QColor RadioFace::ink(const Label &l) const
{
    if (l.badge || l.control.isEmpty() || l.control.startsWith("symbol:")) return l.color;
    if (l.control.startsWith("fixed:")) return PanelStyle::solidKeyInk();
    if (l.control.startsWith("band:")) return m_style.labelInk(m_lit.contains(l.control.mid(5)), true);
    if (l.held) {
        const QColor hold = m_style.pushKeys ? m_style.pushKeys->holdInk : m_style.silk;
        return m_heldLit.contains(l.control) ? m_style.silkLit : hold;
    }
    const bool lit = m_lit.contains(l.control);
    const auto *c = m_controls.value(l.control);
    if (lit && c && c->action.isTransmitLamp()) {
        // Push-key faces print it red; on other faces the key itself glows red, so its label goes white.
        return m_style.pushKeys ? m_style.ledRed : QColor(Qt::white);
    }
    return m_style.labelInk(lit, false);
}

void RadioFace::repaintPrint()
{
    auto inkFn = [this](const Label &l) { return ink(l); };
    if (!m_faceLayer->empty()) m_textures->set("print:face", m_faceLayer->draw(inkFn));
    if (!m_capsLayer->empty()) m_textures->set("print:caps", m_capsLayer->draw(inkFn));
}

void RadioFace::setLit(const QSet<QString> &lit, const QSet<QString> &heldLit)
{
    if (lit == m_lit && heldLit == m_heldLit) return;
    QSet<QString> changed = (lit - m_lit) + (m_lit - lit);
    m_lit = lit;
    m_heldLit = heldLit;
    for (const auto &id : changed) {
        const bool on = lit.contains(id);
        for (const char *kind : {"band:", "solid:", "push:"}) {
            const QString base = kind + id;
            if (!m_tags.contains(base + ":lit")) continue;
            m_model->setVisible(base + ":lit", on);
            m_model->setVisible(base + ":off", !on);
            // A plain key's red lamp cap stands in for its ordinary cap while lit.
            if (!m_tags.contains(base + ":off")) m_model->setVisible("cap:" + id, !on);
        }
    }
    repaintPrint();
}

void RadioFace::setLeds(bool powered, bool rxMain, bool rxSub, bool keyed)
{
    m_model->setVisible("power", powered);
    m_model->setVisible("led:txRxMain:green", powered && rxMain && !keyed);
    m_model->setVisible("led:txRxMain:red", powered && keyed);
    m_model->setVisible("led:txRxSub:green", powered && rxSub && !keyed);
    m_model->setVisible("led:txRxSub:red", false);
    m_model->setVisible("lamp:rx", powered && !keyed);
    m_model->setVisible("lamp:tx", powered && keyed);
}

void RadioFace::setGlow(bool cyan, bool amber)
{
    m_model->setVisible("glow:cyan", cyan);
    m_model->setVisible("glow:amber", amber);
}

void RadioFace::setKnob(const QString &controlId, double position)
{
    m_model->setSpin(controlId, float(std::clamp(position, 0.0, 1.0) * 5 - 2.5));
}

void RadioFace::setPressed(const QString &controlId, bool down)
{
    // Most of the way into its bezel, so a click is plain to see from the front.
    m_model->setPressed(controlId, down ? PanelBuilder::keyDepth * 1000 * 0.6f : 0);
}

void RadioFace::setSpin(const QString &controlId, double radians)
{
    m_model->setSpin(controlId, float(radians));
}

void RadioFace::setScreen(const QString &screen, const QImage &img)
{
    m_textures->set("screen:" + screen, img);
}

QSize RadioFace::screenSize(const QString &screen) const
{
    const ScreenID id = screen == "main" ? ScreenID::Main : screen == "sub" ? ScreenID::Sub : ScreenID::Meters;
    const auto *s = m_entry.layout->screen(id);
    return s ? QSize(s->pixelWidth, s->pixelHeight) : QSize();
}

} // namespace rack
