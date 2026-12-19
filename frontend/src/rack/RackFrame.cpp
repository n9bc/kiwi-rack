// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "RackFrame.h"

#include "panel/Mesh.h"
#include "panel/PanelBuilder.h"
#include "panel/PanelStyle.h"

namespace rack {
using namespace panel;

RackFrame::RackFrame(QObject *parent) : QObject(parent), m_textures(new TextureStore(this)) {}

void RackFrame::build(const Arrangement &a)
{
    const PanelStyle &style = PanelStyle::forID("blackTouch");
    std::vector<Part> parts;
    auto slab = [&](const Material &m, float x, float y, float w, float h, float z, float d, float corner) {
        Part p;
        QMatrix4x4 t;
        t.translate(x, y, z - d / 2);
        p.mesh.append(mesh::box(w, h, d, corner), t);
        p.mat = m;
        parts.push_back(std::move(p));
    };
    const Material steel = Material::pbr(QColor::fromRgbF(0.2f, 0.2f, 0.2f), 0.5f, 0.5f);
    Material dark = Material::flat(QColor::fromRgbF(0.004f, 0.004f, 0.004f));
    dark.unlit = true;
    const float inner = Arrangement::unitWidth / 2, post = Arrangement::post;
    for (float x : a.bays) {
        slab(dark, x, 0, Arrangement::unitWidth, a.opening, -0.014f, 0.001f, 0);
        for (float sx : {-1.0f, 1.0f}) {
            const float px = x + sx * (inner + post / 2);
            slab(steel, px, 0, post, a.height(), 0.001f, 0.06f, 0.002f);
            // Holes at the rack pitch: three to a rack unit, 15.9, 15.9 and 12.7 mm apart.
            float y = a.opening / 2 - 0.00635f;
            int n = 0;
            while (y > -a.opening / 2) {
                slab(style.hole, px, y, 0.0075f, 0.0075f, 0.0013f, 0.0006f, 0.0002f);
                y -= n % 3 == 2 ? 0.0127f : 0.015875f;
                ++n;
            }
        }
        for (float sy : {-1.0f, 1.0f})
            slab(steel, x, sy * (a.opening + Arrangement::beam) / 2, Arrangement::unitWidth, Arrangement::beam, 0.001f,
                 0.004f, 0.001f);
    }
    for (const auto &b : a.blanks) {
        slab(style.rackPlate, b.x, b.y, Arrangement::unitWidth, b.h, -0.0005f, 0.003f, 0.001f);
        // Vent slots, in rows down the panel.
        float y = b.h / 2 - 0.016f;
        while (y > -b.h / 2 + 0.015f) {
            for (int i = -3; i <= 3; ++i) slab(style.hole, b.x + i * 0.056f, b.y + y, 0.048f, 0.004f, 0, 0.0004f, 0.0002f);
            y -= 0.011f;
        }
    }
    auto *old = m_model;
    m_model = new PartsModel(PanelBuilder::merged(parts), m_textures, this);
    emit partsChanged();
    if (old) old->deleteLater();
}

} // namespace rack
