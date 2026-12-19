// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "Canvas.h"

#include <QFontDatabase>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QFontMetricsF>
#include <cmath>

namespace screens {

Canvas::Canvas(int w, int h, double scale)
    : m_w(w), m_h(h), m_img(int(std::lround(w * scale)), int(std::lround(h * scale)), QImage::Format_RGBA8888_Premultiplied)
{
    // 72 dpi, so a font's point size is one point of the surface.
    m_img.setDotsPerMeterX(2835);
    m_img.setDotsPerMeterY(2835);
    m_img.fill(Qt::black);
    m_scale = scale;
    m_p.begin(&m_img);
    m_p.setRenderHint(QPainter::Antialiasing);
    m_p.setRenderHint(QPainter::TextAntialiasing);
    m_p.scale(scale, scale);
    m_p.translate(0, h);
    m_p.scale(1, -1);
}

QPen Canvas::pen() const
{
    QPen p(m_stroke, m_lineWidth);
    p.setCapStyle(m_cap);
    p.setJoinStyle(Qt::MiterJoin);
    if (!m_dash.isEmpty() && m_lineWidth > 0) {
        QVector<qreal> d;
        for (auto x : m_dash) d << x / m_lineWidth;
        p.setDashPattern(d);
    }
    return p;
}

void Canvas::fill(const QRectF &r) { m_cur->fillRect(r, m_fill); }

void Canvas::clear(const QColor &c)
{
    m_cur->save();
    m_cur->setCompositionMode(QPainter::CompositionMode_Source);
    m_cur->fillRect(QRectF(0, 0, m_w, m_h), c);
    m_cur->restore();
}

void Canvas::stroke(const QRectF &r)
{
    m_cur->strokePath([&] { QPainterPath p; p.addRect(r); return p; }(), pen());
}

void Canvas::addArc(QPointF c, double r, double start, double end, bool clockwise)
{
    double sweep = end - start;
    if (clockwise) { while (sweep > 0) sweep -= 2 * M_PI; }
    else { while (sweep < 0) sweep += 2 * M_PI; }
    const int n = std::max(2, int(std::ceil(std::abs(sweep) / (M_PI / 180))));
    for (int i = 0; i <= n; ++i) {
        const double a = start + sweep * i / n;
        const QPointF p(c.x() + r * std::cos(a), c.y() + r * std::sin(a));
        if (i == 0 && m_path.elementCount() == 0) m_path.moveTo(p);
        else if (i == 0) m_path.moveTo(p);
        else m_path.lineTo(p);
    }
}

void Canvas::strokePath()
{
    m_cur->strokePath(m_path, pen());
    m_path = QPainterPath();
}

void Canvas::fillPath(Qt::FillRule rule)
{
    m_path.setFillRule(rule);
    m_cur->fillPath(m_path, m_fill);
    m_path = QPainterPath();
}

void Canvas::clip()
{
    m_cur->setClipPath(m_path, Qt::IntersectClip);
    m_path = QPainterPath();
}

void Canvas::linearGradient(QPointF a, QPointF b, const QVector<std::pair<double, QColor>> &stops)
{
    QLinearGradient g(a, b);
    for (const auto &[at, c] : stops) g.setColorAt(at, c);
    m_cur->fillRect(QRectF(-4.0 * m_w, -4.0 * m_h, 9.0 * m_w, 9.0 * m_h), g);
}

void Canvas::radialGradient(QPointF c, double r0, double r1, const QVector<std::pair<double, QColor>> &stops)
{
    if (r1 <= 0) return;
    QRadialGradient g(c, r1);
    const double f = r0 / r1;
    g.setColorAt(0, stops.first().second);
    for (const auto &[at, col] : stops) g.setColorAt(f + at * (1 - f), col);
    m_cur->fillRect(QRectF(-4.0 * m_w, -4.0 * m_h, 9.0 * m_w, 9.0 * m_h), g);
}

void Canvas::draw(const QImage &img, const QRectF &r, bool smooth)
{
    m_cur->save();
    m_cur->setRenderHint(QPainter::SmoothPixmapTransform, smooth);
    m_cur->translate(r.x(), r.y() + r.height());
    m_cur->scale(1, -1);
    m_cur->drawImage(QRectF(0, 0, r.width(), r.height()), img);
    m_cur->restore();
}

QFont Canvas::font(double size, Weight w, bool mono, bool rounded)
{
    static const QString sans = [] {
        for (const QString f : {"Inter", "Noto Sans", "Cantarell", "DejaVu Sans", "Segoe UI"})
            if (QFontDatabase::hasFamily(f)) return f;
        return QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
    }();
    static const QString monoFamily = [] {
        for (const QString f : {"JetBrains Mono", "Noto Sans Mono", "DejaVu Sans Mono", "Cascadia Mono", "Consolas"})
            if (QFontDatabase::hasFamily(f)) return f;
        return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    }();
    static const QString roundFamily = [] {
        for (const QString f : {"Nunito", "Varela Round", "Comfortaa"})
            if (QFontDatabase::hasFamily(f)) return f;
        return QString();
    }();
    QFont f(mono ? monoFamily : rounded && !roundFamily.isEmpty() ? roundFamily : sans);
    f.setPointSizeF(std::max(size, 0.5));
    switch (w) {
    case Weight::Regular: f.setWeight(QFont::Normal); break;
    case Weight::Medium: f.setWeight(QFont::Medium); break;
    case Weight::Semibold: f.setWeight(QFont::DemiBold); break;
    case Weight::Bold: f.setWeight(QFont::Bold); break;
    case Weight::Heavy: f.setWeight(QFont::Black); break;
    }
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

double Canvas::textWidth(const QString &s, double size, Weight w, bool mono) const
{
    return QFontMetricsF(font(size, w, mono), const_cast<QImage *>(&m_img)).horizontalAdvance(s);
}

double Canvas::textWidth(const QString &s, const QFont &f) const
{
    return QFontMetricsF(f, const_cast<QImage *>(&m_img)).horizontalAdvance(s);
}

double Canvas::text(const QString &s, double x, double y, double size, const QColor &color, bool mono, Weight w,
                    bool center, bool right)
{
    const QFont f = font(size, w, mono);
    text(s, x, y, f, color, center, right);
    return QFontMetricsF(f, &m_img).horizontalAdvance(s);
}

void Canvas::text(const QString &s, double x, double y, const QFont &f, const QColor &color, bool center, bool right)
{
    const double w = QFontMetricsF(f, &m_img).horizontalAdvance(s);
    m_cur->save();
    m_cur->translate(x, y);
    m_cur->scale(1, -1);
    m_cur->setFont(f);
    m_cur->setPen(color);
    m_cur->drawText(QPointF(center ? -w / 2 : right ? -w : 0, 0), s);
    m_cur->restore();
}

void Canvas::arcText(const QString &s, QPointF at, double theta, double size, const QColor &color, Weight w)
{
    const QFont f = font(size, w, false, true);
    const double tw = QFontMetricsF(f, &m_img).horizontalAdvance(s);
    m_cur->save();
    m_cur->translate(at);
    m_cur->rotate(-theta);
    m_cur->scale(1, -1);
    m_cur->setFont(f);
    m_cur->setPen(color);
    m_cur->drawText(QPointF(-tw / 2, size * 0.36), s);
    m_cur->restore();
}

QString frequencyText(qint64 hz)
{
    const qint64 v = std::max<qint64>(hz, 0);
    return QString::asprintf("%lld.%03lld.%03lld", v / 1000000, (v / 1000) % 1000, v % 1000);
}


namespace {
/// Three passes of a box blur on a premultiplied ARGB image, about a Gaussian of `sigma` pixels.
void boxBlur(QImage &img, double sigma)
{
    if (sigma < 0.5) return;
    const int r = std::max(1, int(std::round((std::sqrt(4 * sigma * sigma + 1) - 1) / 2)));
    const int w = img.width(), h = img.height();
    QVector<quint32> tmp(std::max(w, h));
    auto pass = [&](quint32 *line, int n, int stride) {
        int acc[4] = {0, 0, 0, 0};
        auto at = [&](int i) { return line[std::clamp(i, 0, n - 1) * stride]; };
        for (int i = -r; i <= r; ++i) {
            const quint32 p = at(i);
            for (int k = 0; k < 4; ++k) acc[k] += (p >> (8 * k)) & 0xff;
        }
        const int d = 2 * r + 1;
        for (int i = 0; i < n; ++i) {
            quint32 v = 0;
            for (int k = 0; k < 4; ++k) v |= quint32(acc[k] / d) << (8 * k);
            tmp[i] = v;
            const quint32 out = at(i - r), in = at(i + r + 1);
            for (int k = 0; k < 4; ++k) acc[k] += int((in >> (8 * k)) & 0xff) - int((out >> (8 * k)) & 0xff);
        }
        for (int i = 0; i < n; ++i) line[i * stride] = tmp[i];
    };
    auto *bits = reinterpret_cast<quint32 *>(img.bits());
    const int stride = img.bytesPerLine() / 4;
    for (int it = 0; it < 3; ++it) {
        for (int y = 0; y < h; ++y) pass(bits + y * stride, w, 1);
        for (int x = 0; x < w; ++x) pass(bits + x, h, stride);
    }
}
} // namespace

void Canvas::beginShadow(double blurPx, const QColor &color, double dx, double dy)
{
    if (m_cur != &m_p) return;
    if (m_layer.size() != m_img.size()) {
        m_layer = QImage(m_img.size(), QImage::Format_ARGB32_Premultiplied);
        m_layer.setDotsPerMeterX(2835);
        m_layer.setDotsPerMeterY(2835);
    }
    m_layer.fill(Qt::transparent);
    m_layerP.begin(&m_layer);
    m_layerP.setRenderHints(m_p.renderHints());
    m_layerP.setTransform(m_p.transform());
    if (m_p.hasClipping()) m_layerP.setClipPath(m_p.clipPath());
    m_shadowBlur = blurPx;
    m_shadowColor = color;
    m_shadowDx = dx;
    m_shadowDy = dy;
    m_cur = &m_layerP;
}

void Canvas::endShadow()
{
    if (m_cur == &m_p) return;
    m_layerP.end();
    m_cur = &m_p;
    // CG's blur is about twice the Gaussian's sigma; blur a quarter-size copy for speed.
    const double sigma = m_shadowBlur / 2;
    const int down = std::clamp(int(sigma / 3), 1, 8);
    QImage sh = m_layer.scaled(m_layer.width() / down, m_layer.height() / down, Qt::IgnoreAspectRatio,
                               Qt::SmoothTransformation);
    {
        QPainter tp(&sh);
        tp.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tp.fillRect(sh.rect(), m_shadowColor);
    }
    boxBlur(sh, sigma / down);
    m_p.save();
    m_p.resetTransform();
    m_p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    m_p.drawImage(QRectF(m_shadowDx * m_scale, -m_shadowDy * m_scale, m_img.width(), m_img.height()), sh);
    m_p.drawImage(0, 0, m_layer);
    m_p.restore();
}

} // namespace screens
