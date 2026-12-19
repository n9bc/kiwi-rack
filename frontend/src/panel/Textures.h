// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

#include <QImage>
#include <QString>
#include <QVector3D>

// The pictures the faces are dressed in, made in code and seeded so every launch matches: brushed
// black aluminium, powder-coat grain, spun and turned metal, chrome reflections, walnut, the
// compact radio's front and lid, soft shadows and lamp glows. Ported from PanelFinish, PanelGrain,
// PanelChrome, PanelWalnut, PanelCompact and PanelStyle.spunTexture.
namespace panel::textures {

/// The picture behind a texture name, made on first use and kept. Names with parameters
/// ("shadow:w:h:blur:round", "lens:r:g:b", "glow:r:g:b", "screenGlow:r:g:b:w:h:spread") are
/// made to order.
const QImage &image(const QString &name);

QString lens(QVector3D c);
QString glow(QVector3D c);
QString shadow(float w, float h, float blur, bool round);
QString screenGlow(QVector3D c, float w, float h, float spread);

/// The studio the faces reflect: bright overhead, dark floor, two softboxes (an equirectangular
/// picture).
QImage studio();

/// A tiny seeded generator, the same as the Swift SplitMix.
struct SplitMix {
    quint64 state;
    explicit SplitMix(quint64 seed) : state(seed) {}
    quint64 next()
    {
        state += 0x9E3779B97F4A7C15ull;
        quint64 z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    float unit() { return float(next() >> 40) / float(1 << 24); }
};

float smooth(float a, float b, float x);

} // namespace panel::textures
