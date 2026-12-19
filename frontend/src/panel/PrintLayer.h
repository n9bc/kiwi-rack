// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

#include "PanelBuilder.h"

#include <QImage>
#include <functional>

namespace panel {

/// The labels of one print layer, drawn into a picture that lies flat on the face. RealityKit
/// printed each label as its own text mesh; one picture per layer draws the same letters for a
/// fraction of the cost, and is redrawn only when a label's colour changes.
class PrintLayer {
public:
    /// Pixels per metre the layer is drawn at.
    static constexpr float ppm = 6000;

    PrintLayer(const std::vector<Label> &labels, Label::Layer layer);

    bool empty() const { return m_labels.empty(); }
    /// The area the picture covers, face metres (y up).
    QRectF area() const { return m_area; }
    /// Draws the labels; `ink` gives each its colour now.
    QImage draw(const std::function<QColor(const Label &)> &ink) const;

    static QFont font(BadgeFont f = BadgeFont::Plain, bool semibold = true);

private:
    std::vector<Label> m_labels;
    QRectF m_area;
};

} // namespace panel
