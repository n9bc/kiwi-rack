// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

#include <QColor>
#include <QString>
#include <QVector2D>

namespace panel {

/// A physically based material, as RealityKit's PhysicallyBasedMaterial and UnlitMaterial describe
/// one. Textures are named; `Textures` makes the picture behind each name.
struct Material {
    QColor base = Qt::white;
    float metallic = 0, roughness = 0.5f, clearcoat = 0, clearcoatRough = 0, specular = 0.5f;
    QColor emissive = Qt::black;
    float emissiveIntensity = 0;
    /// Drawn in its own colour, with no light on it.
    bool unlit = false;
    /// See-through by its texture's alpha, times `opacity`.
    bool blend = false;
    float opacity = 1;
    /// Pixels under `alphaCut` alpha are not drawn (a decal's cut-out).
    float alphaCut = 0;
    QString baseTex, normalTex;
    QVector2D uvScale{1, 1};
    bool castsShadow = true;

    /// Everything that makes two materials draw alike, so parts that share it merge into one mesh.
    QString key() const;

    static Material pbr(const QColor &c, float metallic, float rough, float clearcoat = 0);
    static Material flat(const QColor &c);
};

inline QColor gray(double w) { return QColor::fromRgbF(float(w), float(w), float(w)); }
inline QColor rgbF(double r, double g, double b) { return QColor::fromRgbF(float(r), float(g), float(b)); }
inline QColor hex(quint32 v) { return QColor((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF); }

} // namespace panel
