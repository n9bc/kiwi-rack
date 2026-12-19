// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// A drawing surface with Core Graphics' conventions (origin bottom left, y up, text placed by its
// baseline), so the Mac screen painters port line for line onto QPainter.

#include <QColor>
#include <QFont>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QRectF>
#include <QString>
#include <QVector>
#include <cmath>
#include <utility>

namespace screens {

enum class Weight { Regular, Medium, Semibold, Bold, Heavy };

inline QColor gray(double g, double a = 1) { return QColor::fromRgbF(float(g), float(g), float(g), float(a)); }
inline QColor rgb(double r, double g, double b, double a = 1)
{
    return QColor::fromRgbF(float(r), float(g), float(b), float(a));
}
inline QColor withAlpha(QColor c, double a)
{
    c.setAlphaF(float(a));
    return c;
}

class Canvas {
public:
    /// A W x H point surface drawn at `scale` pixels a point.
    Canvas(int w, int h, double scale);

    int width() const { return m_w; }
    int height() const { return m_h; }
    QPainter &painter() { return *m_cur; }
    /// The finished picture (the painter stays open for the next frame).
    QImage image() const { return m_img.copy(); }

    void setFill(const QColor &c) { m_fill = c; }
    void setStroke(const QColor &c) { m_stroke = c; }
    void setLineWidth(double w) { m_lineWidth = w; }
    void setLineCap(Qt::PenCapStyle c) { m_cap = c; }
    void setLineDash(const QVector<qreal> &d) { m_dash = d; }

    void fill(const QRectF &r);
    void stroke(const QRectF &r);
    void clear(const QColor &c);

    // The current path, as CGContext keeps one.
    void moveTo(double x, double y) { m_path.moveTo(x, y); }
    void lineTo(double x, double y) { m_path.lineTo(x, y); }
    void moveTo(QPointF p) { m_path.moveTo(p); }
    void lineTo(QPointF p) { m_path.lineTo(p); }
    void closeSubpath() { m_path.closeSubpath(); }
    /// An arc, angles in radians counter-clockwise from +x; `clockwise` sweeps the other way.
    void addArc(QPointF c, double r, double start, double end, bool clockwise);
    void addPath(const QPainterPath &p) { m_path.addPath(p); }
    void addRoundedRect(const QRectF &r, double radius) { m_path.addRoundedRect(r, radius, radius); }
    void addEllipse(const QRectF &r) { m_path.addEllipse(r); }
    void strokePath();
    void fillPath(Qt::FillRule rule = Qt::WindingFill);
    /// Clips to the current path and clears it.
    void clip();
    void save() { m_cur->save(); }
    void restore() { m_cur->restore(); }

    void translate(double x, double y) { m_cur->translate(x, y); }
    void rotate(double radians) { m_cur->rotate(radians * 180 / M_PI); }
    void scaleBy(double x, double y) { m_cur->scale(x, y); }
    /// Gradients across the whole clip (set one first), as CGContext draws them.
    void linearGradient(QPointF a, QPointF b, const QVector<std::pair<double, QColor>> &stops);
    void radialGradient(QPointF c, double r0, double r1, const QVector<std::pair<double, QColor>> &stops);

    /// Everything drawn until endShadow casts a soft shadow (or glow) of `color`, blurred by `blurPx`
    /// output pixels and moved by (dx, dy) points, as CGContext.setShadow does for a group.
    void beginShadow(double blurPx, const QColor &color, double dx = 0, double dy = 0);
    void endShadow();
    double scale() const { return m_scale; }

    /// An image upright in a rect (the image's first row at the rect's top).
    void draw(const QImage &img, const QRectF &r, bool smooth = false);

    static QFont font(double size, Weight w = Weight::Regular, bool mono = false, bool rounded = false);
    /// Text with its baseline at y; `center` and `right` align it on x.
    double text(const QString &s, double x, double y, double size, const QColor &color, bool mono = false,
                Weight w = Weight::Regular, bool center = false, bool right = false);
    void text(const QString &s, double x, double y, const QFont &f, const QColor &color, bool center = false,
              bool right = false);
    double textWidth(const QString &s, double size, Weight w = Weight::Regular, bool mono = false) const;
    double textWidth(const QString &s, const QFont &f) const;
    /// Text centred on a point and turned by theta degrees (clockwise), as a meter scale prints.
    void arcText(const QString &s, QPointF at, double theta, double size, const QColor &color, Weight w = Weight::Bold);

private:
    QPen pen() const;

    int m_w, m_h;
    QImage m_img;
    QPainter m_p;
    QPainter *m_cur = &m_p;
    QImage m_layer;
    QPainter m_layerP;
    double m_scale = 1, m_shadowBlur = 0, m_shadowDx = 0, m_shadowDy = 0;
    QColor m_shadowColor;
    QPainterPath m_path;
    QColor m_fill = Qt::black, m_stroke = Qt::white;
    double m_lineWidth = 1;
    Qt::PenCapStyle m_cap = Qt::FlatCap;
    QVector<qreal> m_dash;
};

/// "7.151.000"
QString frequencyText(qint64 hz);

} // namespace screens
