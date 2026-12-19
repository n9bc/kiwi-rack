// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

#include "Mesh.h"
#include "PanelSpec.h"
#include "PanelStyle.h"

#include <QFont>
#include <QHash>
#include <QPointF>
#include <QRectF>

namespace panel {

/// One drawable piece of a face. Static parts with the same material are merged into one mesh.
struct Part {
    Mesh mesh;
    Material mat;
    /// Empty for static parts. Otherwise what drives it: "led:txRxMain:green", "power", "spin:<control>",
    /// "band:<control>:lit", "solid:<control>:off", "push:<control>:lit", "glow:cyan", "lamp:rx" ...
    QString tag;
    bool visible = true;
    /// A spinning part's pivot on the face, m; its mesh is in the pivot's frame (axis along +Z).
    QVector3D pivot;
};

/// A silk-screened label, printed in one of the face's print layers rather than as a text mesh.
struct Label {
    enum Layer { Face, Caps };
    QString text;
    /// Centre on the face, m.
    QPointF at;
    /// The font size, m, and the widest it may print before it is shrunk to fit.
    float size = 0.002f, maxWidth = 0.02f;
    Layer layer = Face;
    /// The control whose state lights it; empty: printed in `color` always.
    QString control;
    /// Lit by the control's held action (a push key's second name).
    bool held = false;
    QColor color;
    /// Badges: their own face, fitted into `box` (centre `at`), stretched `stretch` times wider.
    bool badge = false;
    BadgeFont font = BadgeFont::Plain;
    QSizeF box;
    float stretch = 1;
    /// A coloured plate printed behind it, m.
    std::optional<QColor> plate;
    QSizeF plateSize;
};

/// Where a control can be pressed, in face metres.
struct HitArea {
    QString control;
    QRectF rect;
    bool round = false;
    /// Higher wins where areas overlap (keys and knobs over labels; screens under their tabs).
    int priority = 0;
};

/// A face built from its layout and style: the port of FrontPanelModel.build() and FrontPanelKit.
class PanelBuilder {
public:
    PanelBuilder(const StyleEntry &entry, const PanelStyle &style);

    void build(const QString &dialPicture = {});

    const std::vector<Part> &parts() const { return m_parts; }
    const std::vector<Label> &labels() const { return m_labels; }
    const std::vector<HitArea> &hits() const { return m_hits; }
    /// The face's head size and the size the camera must fit, m.
    float headW() const { return m_headW; }
    float headH() const { return m_headH; }
    QSizeF fitSize() const;

    static constexpr float keyDepth = 0.0055f;
    static constexpr float rackWidth = 0.4826f, rackHeight = 0.13335f, earHeight = 0.1778f;
    static QSizeF fitSize(float headW, float headH, std::optional<float> outboardEarWidth);

    /// Merges static parts that share a material.
    static std::vector<Part> merged(const std::vector<Part> &parts);

private:
    enum class KnobStyle { Vfo, Knurled, Smooth };

    void add(const Mesh &m, const Material &mat, const QMatrix4x4 &t = {}, const QString &tag = {});
    void slab(const Material &m, QPointF c, float w, float h, float z, float d, float corner = 0.0015f,
              const QString &tag = {});
    void screen(QPointF c, float w, float h, float bezel, const QString &tex);
    void jack(QPointF p, float r, float hole);
    void turnedJack(QPointF p, float r, float hole);
    void micConnector(QPointF p, float r);
    void dialBezel(QPointF p, float r);
    void led(QPointF p, LED which);
    void key(const Control &c, QPointF p, float w, float h, bool round);
    void pushKey(const Control &c, QPointF p, float r);
    void knob(const QString &id, float r, float h, QPointF p, KnobStyle ks, int ridges = 0, bool dimple = false);
    void pointerKnob(const QString &spinTag, QVector3D pivot, float r, float h);
    void turnedKnob(const QString &spinTag, QVector3D pivot, float r, float h, bool big);
    void chromeFrame(QPointF p, float w, float h, float t, float z);
    void sticker(const QString &tex, QPointF p, float w, float h, float z, float opacity = 1, const QString &tag = {});
    void softShadow(QPointF p, float w, float h, float blur, float drop, bool round = false, float opacity = 0.75f);
    void cabinet(QPointF p, float w, float h, float lid, float faceH);
    void outboardEars(float headW, float earW);
    void rackPlate(float headW, float headH);
    void earLogo(std::optional<float> outboardEar);
    void handle(float x, float barLen, float standoff, float r, bool base);
    void screwSlot(float slotX, float sy, float slotW, float headX);
    std::vector<PanelBox> ticks(QPointF p, float r) const;
    PanelBox groupLine(QPointF a, QPointF b) const;
    void label(const QString &s, QPointF at, float size, float maxWidth, const QString &control = {},
               Label::Layer layer = Label::Face, std::optional<QColor> color = {});
    void badge(const QString &s, quint32 rgb, BadgeFont font, QPointF at, float w, float h);
    void buildDecoration(const Decoration &d, std::vector<PanelBox> &ticks);
    void buildControl(const Control &c, std::vector<PanelBox> &ticks);
    void hit(const QString &id, QPointF c, float w, float h, int priority, bool round = false);
    void tabHits();

    const StyleEntry &m_entry;
    const Layout &m_layout;
    const PanelStyle &m_style;
    std::vector<Part> m_parts;
    std::vector<Label> m_labels;
    std::vector<HitArea> m_hits;
    std::vector<PanelBox> m_hatchRules;
    float m_headW = 0, m_headH = 0;
    QString m_dialPicture;
};

/// The screen painters' soft-tab rectangles, in texture points from the top left. Defined with the
/// painters, so the hit areas always sit on what is drawn.
QRectF tabRect(const QString &styleId, ScreenID screen, TabEdge edge, int index, int count);

inline QPointF mm(float x, float y) { return {x / 1000.0, y / 1000.0}; }
inline float mm(float v) { return v / 1000; }

} // namespace panel
