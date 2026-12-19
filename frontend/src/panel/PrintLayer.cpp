// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "PrintLayer.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace panel {

QFont PrintLayer::font(BadgeFont f, bool semibold)
{
    QFont font;
    font.setFamilies({"Inter", "SF Pro Text", "Segoe UI", "Noto Sans", "DejaVu Sans", "sans-serif"});
    font.setWeight(semibold ? QFont::DemiBold : QFont::Medium);
    font.setHintingPreference(QFont::PreferNoHinting);
    switch (f) {
    case BadgeFont::WideRounded:
        font.setFamilies({"Nunito", "Varela Round", "Arial Rounded MT Bold", "Inter", "Noto Sans", "DejaVu Sans"});
        font.setWeight(QFont::Black);
        break;
    case BadgeFont::WideSquare:
        font.setWeight(QFont::Bold);
        font.setStretch(QFont::Expanded);
        break;
    case BadgeFont::BoldItalic:
        font.setWeight(QFont::Bold);
        font.setItalic(true);
        break;
    case BadgeFont::Plain:
        break;
    }
    return font;
}

namespace {
/// A label's letters as a path in face metres scaled by ppm, ink-centred on the origin, sized to fit.
QPainterPath letters(const Label &l, float ppm)
{
    QFont f = PrintLayer::font(l.badge ? l.font : BadgeFont::Plain, !l.badge);
    const float px = l.badge ? 200 : l.size * ppm;
    f.setPixelSize(std::max(1, int(std::lround(px))));
    QPainterPath path;
    path.addText(0, 0, f, l.text);
    // addText rounds to whole pixels: scale back to the exact size.
    const float exact = l.badge ? 1 : px / float(f.pixelSize());
    QRectF b = path.boundingRect();
    if (b.width() <= 0) return {};
    float sx = exact, sy = exact;
    if (l.badge) {
        const float w = float(l.box.width()) * ppm, h = float(l.box.height()) * ppm;
        const float k = std::min(w / float(b.width() * l.stretch), h / float(b.height()));
        sx = k * l.stretch;
        sy = k;
    } else {
        const float k = std::min(1.f, l.maxWidth * ppm / float(b.width() * exact));
        sx = sy = exact * k;
    }
    QTransform t;
    t.scale(sx, sy);
    t.translate(-b.center().x(), -b.center().y());
    return t.map(path);
}
} // namespace

PrintLayer::PrintLayer(const std::vector<Label> &labels, Label::Layer layer)
{
    for (const auto &l : labels)
        if (l.layer == layer) m_labels.push_back(l);
    QRectF area;
    for (const auto &l : m_labels) {
        const QRectF b = letters(l, ppm).boundingRect();
        QRectF r(l.at.x() + b.left() / ppm, l.at.y() - b.bottom() / ppm, b.width() / ppm, b.height() / ppm);
        if (l.plate) r = r.united(QRectF(l.at.x() - l.plateSize.width() / 2, l.at.y() - l.plateSize.height() / 2,
                                         l.plateSize.width(), l.plateSize.height()));
        area = area.isNull() ? r : area.united(r);
    }
    m_area = area.adjusted(-0.002, -0.002, 0.002, 0.002);
}

QImage PrintLayer::draw(const std::function<QColor(const Label &)> &ink) const
{
    const int w = std::max(4, int(std::ceil(m_area.width() * ppm))), h = std::max(4, int(std::ceil(m_area.height() * ppm)));
    QImage img(w, h, QImage::Format_RGBA8888);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    for (const auto &l : m_labels) {
        // Face metres (y up) to picture pixels (y down).
        const QPointF c((l.at.x() - m_area.left()) * ppm, (m_area.bottom() - l.at.y()) * ppm);
        if (l.plate) {
            const QSizeF s = l.plateSize * ppm;
            p.setBrush(*l.plate);
            p.drawRoundedRect(QRectF(c.x() - s.width() / 2, c.y() - s.height() / 2, s.width(), s.height()), 0.0002 * ppm,
                              0.0002 * ppm);
        }
        p.setBrush(ink(l));
        p.drawPath(letters(l, ppm).translated(c));
    }
    p.end();
    return img;
}

} // namespace panel
