// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// One radio of the rack in Qt Quick 3D: its face built from its layout and style, the print
// layers that carry its lettering, its live screen pictures, and what lights up. Nice Rack drives
// it from the engine's state for that radio.

#include "panel/PanelBuilder.h"
#include "panel/PrintLayer.h"
#include "panel/QuickBridge.h"

#include <QObject>
#include <QSet>
#include <memory>

namespace rack {

class RadioFace : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString styleId READ styleId CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QObject *parts READ parts CONSTANT)
    /// The size the camera fits, mm (head plus rack ears or plate).
    Q_PROPERTY(QSizeF fitSize READ fitSizeMm CONSTANT)
    Q_PROPERTY(QSizeF headSize READ headSizeMm CONSTANT)

public:
    RadioFace(const QString &styleId, const QString &dialPicture = {}, QObject *parent = nullptr);
    ~RadioFace() override;

    QString styleId() const { return m_entry.id; }
    QString title() const { return m_entry.title; }
    QObject *parts() const { return m_model; }
    QSizeF fitSizeMm() const;
    QSizeF headSizeMm() const { return {m_builder->headW() * 1000, m_builder->headH() * 1000}; }
    const panel::Layout &layout() const { return *m_entry.layout; }
    const panel::StyleEntry &entry() const { return m_entry; }

    Q_INVOKABLE QObject *texture(const QString &name);
    /// The control (or "scr:main", "screen:sub", ...) at a point on the face, mm from its centre, y up.
    Q_INVOKABLE QString hitAt(double xMm, double yMm) const;

    /// Sets what is lit: the ids of controls whose action is on, and those whose held action is.
    void setLit(const QSet<QString> &lit, const QSet<QString> &heldLit);
    /// Power LED, TX/RX LEDs and lamps.
    void setLeds(bool powered, bool rxMain, bool rxSub, bool keyed);
    /// The screens' backlight glow on the face round them, cyan or amber.
    void setGlow(bool cyan, bool amber);
    /// Turns a knob, 0...1 of its travel.
    void setKnob(const QString &controlId, double position);
    /// Spins a free-turning knob (the dial) by an angle, radians.
    void setSpin(const QString &controlId, double radians);
    /// A key pushed in while it is held down.
    void setPressed(const QString &controlId, bool down);
    /// A screen's new picture ("main", "sub" or "meters").
    void setScreen(const QString &screen, const QImage &img);
    /// The texture size, points, a screen is painted at.
    QSize screenSize(const QString &screen) const;

private:
    void repaintPrint();
    QColor ink(const panel::Label &l) const;

    const panel::StyleEntry &m_entry;
    panel::PanelStyle m_style;
    std::unique_ptr<panel::PanelBuilder> m_builder;
    panel::TextureStore *m_textures;
    panel::PartsModel *m_model = nullptr;
    std::unique_ptr<panel::PrintLayer> m_faceLayer, m_capsLayer;
    QSet<QString> m_lit, m_heldLit;
    QHash<QString, const panel::Control *> m_controls;
    QSet<QString> m_tags;
};

} // namespace rack
