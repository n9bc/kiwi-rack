// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The wood-grain style's one window (HL2 Robyn): a lit edgewise meter at the left (S on receive, TX
// PWR on transmit) and a red LED frequency readout at the right, both cut in a brushed silver plate.
// DISP puts the bandscope, its waterfall or both where the meter is, with an LED bar meter under the
// readout. Ported from WalnutScreenPainter.swift.
#include "Canvas.h"
#include "MeterScale.h"
#include "Painters.h"
#include "panel/layouts/Layouts.h"

#include <cmath>
#include <vector>

namespace screens {
using panel::ScreenID;
using panel::ScreenView;

namespace {
const QColor ledRed = rgb(1, 0.27, 0.33), ledDim = rgb(0.62, 0.06, 0.1), ledGhost = rgb(0.13, 0.015, 0.025),
             scaleGreen = rgb(0.3, 1, 0.6), scaleRed = rgb(1, 0.42, 0.3);

struct SplitMix {
    quint64 state;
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

void clipRect(Canvas &ctx, const QRectF &r)
{
    QPainterPath p;
    p.addRect(r);
    ctx.addPath(p);
    ctx.clip();
}

QString ledFrequency(qint64 hz)
{
    const qint64 v = std::max<qint64>(hz, 0);
    return QString::asprintf("%lld.%03lld.%03lld", v / 1000000, v / 1000 % 1000, v % 1000);
}

/// The digits each character lights: top, upper right, lower right, bottom, lower left, upper left, middle.
QVector<int> litSegments(QChar c)
{
    switch (c.unicode()) {
    case '0': return {0, 1, 2, 3, 4, 5};
    case '1': return {1, 2};
    case '2': return {0, 1, 6, 4, 3};
    case '3': return {0, 1, 6, 2, 3};
    case '4': return {5, 6, 1, 2};
    case '5': return {0, 5, 6, 2, 3};
    case '6': return {0, 5, 6, 4, 3, 2};
    case '7': return {0, 1, 2};
    case '8': return {0, 1, 2, 3, 4, 5, 6};
    case '9': return {0, 1, 2, 3, 5, 6};
    case '-': return {6};
    default: return {};
    }
}

class WalnutPainter : public ScreenPainter {
public:
    static constexpr double W = panel::Walnut::mainW, H = panel::Walnut::mainH;
    // Origin top left, points.
    inline static const QRectF meterBox{40, 18, 440, 180}, scopeBox{14, 12, 530, 192}, ledBox{560, 18, 434, 180},
        modeBox{600, 24, 64, 30}, filterBox{668, 24, 72, 30};
    static constexpr double scaleH = 16;
    static constexpr int wfCols = 530, wfRows = int(192 - scaleH);

    WalnutPainter(const SpectrumFeed &feed, double scale) : m_feed(feed), m_ctx(int(W), int(H), scale), m_scale(scale)
    {
        m_wf = QImage(wfCols, wfRows, QImage::Format_RGB32);
        m_wf.fill(Qt::black);
        m_lut = ramp({rgb(0, 0, 0), rgb(0, 0.2, 0.1), rgb(0.1, 0.65, 0.35), rgb(0.75, 0.95, 0.45), rgb(1, 1, 0.85)});
        m_plate = silverPlate();
    }

    QImage paint(ScreenID screen, const ScreenInput &input) override
    {
        if (screen != ScreenID::Main) return {};
        const Snapshot &s = input.snapshot;
        pullWaterfall(s);
        const bool keyed = s.transmit.keyed;
        const double target = keyed ? meter::poBar(s.transmit.fwdPowerW, input.fullScaleW)
                            : s.phase != Phase::Disconnected ? meter::sBar(s.focused().signalDbm)
                                                             : 0;
        m_needle += (target - m_needle) * (target > m_needle ? 0.6 : 0.15);
        m_ctx.draw(m_plate, QRectF(0, 0, W, H), true);
        if (showsScope(input.mainView)) paintScope(input);
        else paintMeter(input, keyed);
        paintLED(input, keyed);
        return m_ctx.image();
    }

private:
    static bool showsScope(ScreenView v) { return v != ScreenView::Meters; }
    static QRectF flip(const QRectF &r) { return QRectF(r.x(), H - r.bottom(), r.width(), r.height()); }
    /// Shadow sizes are output pixels for a 2x screen.
    double px(double v) const { return v * m_scale / 2; }

    /// The brushed silver behind both windows.
    static QImage silverPlate()
    {
        Canvas c(int(W), int(H), 1);
        c.linearGradient(QPointF(0, H), QPointF(0, 0), {{0, gray(0.62)}, {0.45, gray(0.40)}, {1, gray(0.54)}});
        SplitMix rng{0x517};
        for (int y = 0; y < int(H); ++y) {
            const bool light = rng.unit() > 0.5;
            c.setFill(gray(light ? 1 : 0, rng.unit() * 0.09));
            c.fill(QRectF(0, y, W, 1));
        }
        // What the plate mirrors: soft upright shapes, some light and some dark.
        for (int i = 0; i < 9; ++i) {
            const double x = rng.unit() * W;
            const double w = 30 + rng.unit() * 90, l = i % 2 == 0 ? 1 : 0;
            c.linearGradient(QPointF(x - w, 0), QPointF(x + w, 30), {{0, gray(l, 0)}, {0.5, gray(l, 0.28)}, {1, gray(l, 0)}});
        }
        // The frame's shade round the edge.
        c.beginShadow(16, gray(0, 0.9), 0, -5);
        c.setStroke(gray(0));
        c.setLineWidth(6);
        c.stroke(QRectF(-3, -3, W + 6, H + 6));
        c.endShadow();
        return c.image();
    }

    /// A window cut in the plate: a dark edge above, a bright one below.
    void cutWindow(const QRectF &r, const QColor &fill)
    {
        m_ctx.setFill(gray(0.12));
        m_ctx.fill(r.adjusted(-3, -3, 3, 3).translated(0, 1));
        m_ctx.setFill(gray(0.9));
        m_ctx.fill(QRectF(r.left() - 3, r.top() - 4, r.width() + 6, 2));
        m_ctx.setFill(fill);
        m_ctx.fill(r);
    }

    double text(const QString &t, double x, double y, double size, const QColor &color, Weight w = Weight::Semibold,
                bool center = false, bool right = false)
    {
        return m_ctx.text(t, x, y, size, color, false, w, center, right);
    }

    // MARK: Meter

    void paintMeter(const ScreenInput &input, bool keyed)
    {
        Canvas &ctx = m_ctx;
        const QRectF r = flip(meterBox);
        bloom(r.adjusted(-6, -4, 6, 4), rgb(1, 0.93, 0.6), 46);
        cutWindow(r, rgb(0.1, 0.07, 0));
        auto glow = [&](const QRectF &box, const QVector<std::pair<double, QColor>> &stops) {
            ctx.save();
            clipRect(ctx, box);
            ctx.linearGradient(QPointF(0, box.bottom()), QPointF(0, box.top()), stops);
            ctx.restore();
        };
        glow(r, {{0, rgb(1, 1, 0.82)}, {0.18, rgb(1, 0.9, 0.45)}, {0.7, rgb(0.72, 0.56, 0.18)}, {1, rgb(1, 0.92, 0.6)}});
        const QRectF face(r.left() + 24, r.top() + 22, r.width() - 48, r.height() - 58);
        glow(face, {{0, rgb(0.10, 0.22, 0.13)}, {1, rgb(0.01, 0.06, 0.05)}});

        // The scale is lit from behind.
        ctx.beginShadow(px(9), withAlpha(scaleGreen, 0.75));
        const double x0 = face.left() + 58, x1 = face.right() - 24, mid = face.center().y();
        auto x = [&](double f) { return x0 + (x1 - x0) * f; };
        auto row = [&](double y, double red, int steps) {
            for (int i = 0; i < steps; ++i) {
                const double a = double(i) / steps, b = double(i + 1) / steps;
                ctx.setFill(a >= red - 0.001 ? scaleRed : scaleGreen);
                ctx.fill(QRectF(x(a) + 1.5, y, x(b) - x(a) - 3, 7));
            }
        };
        row(mid + 4, 0.8, 10);
        row(mid - 11, 0.5, 12);
        const double pwr = input.fullScaleW;
        for (int i = 1; i <= 5; ++i) {
            const double w = pwr * i / 5;
            text(std::round(w) == w ? QString::number(int(w)) : QString::asprintf("%.1f", w), x(i / 5.0), mid + 19, 19,
                 i == 5 ? scaleRed : scaleGreen, Weight::Semibold, true);
        }
        for (int n : {1, 3, 5, 7, 9}) text(QString::number(n), x(n / 18.0), mid - 33, 19, scaleGreen, Weight::Semibold, true);
        for (int d : {20, 40, 60})
            text(QString("+%1").arg(d), x(0.5 + d / 120.0), mid - 33, 17, scaleRed, Weight::Semibold, true);
        text("PWR", face.left() + 8, mid + 20, 15, keyed ? scaleRed : scaleGreen, Weight::Bold);
        text("SIG", face.left() + 8, mid - 32, 15, scaleGreen, Weight::Bold);
        ctx.endShadow();

        const double nx = x(m_needle);
        ctx.setFill(gray(0, 0.5));
        ctx.fill(QRectF(nx + 1.5, face.top() + 4, 3, face.height() - 8));
        ctx.setFill(rgb(1, 0.97, 0.85));
        ctx.fill(QRectF(nx - 1.5, face.top() + 4, 3, face.height() - 8));
        // The lamp's glare along the top of the scale, then the glass.
        ctx.save();
        clipRect(ctx, r);
        ctx.translate(r.center().x(), r.bottom());
        ctx.scaleBy(r.width() / 2 / 70, 1);
        ctx.radialGradient(QPointF(0, 0), 0, 70, {{0, rgb(1, 1, 0.85, 0.85)}, {1, rgb(1, 0.95, 0.5, 0)}});
        ctx.restore();
        glass(r, 0.07);
    }

    /// Light spilling from a lit window onto the plate round it.
    void bloom(const QRectF &r, const QColor &c, double radius)
    {
        m_ctx.beginShadow(px(radius * 2), withAlpha(c, 0.9));
        m_ctx.setFill(c);
        m_ctx.fill(r);
        m_ctx.endShadow();
    }

    /// The glass over a window: a slanting reflection, and the shade of the frame along its top.
    void glass(const QRectF &r, double strength)
    {
        Canvas &ctx = m_ctx;
        ctx.save();
        clipRect(ctx, r);
        ctx.save();
        ctx.moveTo(r.left() + r.width() * 0.52, r.bottom());
        ctx.lineTo(r.left() + r.width() * 0.8, r.bottom());
        ctx.lineTo(r.left() + r.width() * 0.62, r.top());
        ctx.lineTo(r.left() + r.width() * 0.34, r.top());
        ctx.closeSubpath();
        ctx.clip();
        ctx.linearGradient(QPointF(0, r.bottom()), QPointF(0, r.top()), {{0, gray(1, strength)}, {1, gray(1, strength * 0.25)}});
        ctx.restore();
        ctx.save();
        clipRect(ctx, QRectF(r.left(), r.bottom() - 14, r.width(), 14));
        ctx.linearGradient(QPointF(0, r.bottom()), QPointF(0, r.bottom() - 14), {{0, gray(0, 0.55)}, {1, gray(0, 0)}});
        ctx.restore();
        ctx.save();
        clipRect(ctx, QRectF(r.left(), r.top(), 10, r.height()));
        ctx.linearGradient(QPointF(r.left(), 0), QPointF(r.left() + 10, 0), {{0, gray(0, 0.55)}, {1, gray(0, 0)}});
        ctx.restore();
        ctx.restore();
    }

    // MARK: LED window

    void paintLED(const ScreenInput &input, bool keyed)
    {
        Canvas &ctx = m_ctx;
        const Snapshot &s = input.snapshot;
        const QRectF r = flip(ledBox);
        cutWindow(r, rgb(0.035, 0.004, 0.008));
        const Receiver &now = s.focused();
        const bool onMain = !s.focusedSub;
        const Receiver &other = onMain ? s.sub : s.main;
        const bool split = s.main.splitTx || s.sub.splitTx;

        // The digits' light, scattered in the filter.
        ctx.save();
        clipRect(ctx, r);
        ctx.translate(r.center().x() + 10, r.top() + 84);
        ctx.scaleBy(2.6, 1);
        ctx.radialGradient(QPointF(0, 0), 0, 92, {{0, rgb(0.5, 0.02, 0.07, 0.55)}, {1, rgb(0.4, 0, 0.05, 0)}});
        ctx.restore();

        // Words along the top: which VFO, mode, width, and whatever is switched on.
        const double top = flip(modeBox).top() + 8;
        text(onMain ? "A" : "B", r.left() + 14, top, 19, ledRed, Weight::Bold);
        text(now.mode, flip(modeBox).center().x(), top, 19, ledRed, Weight::Bold, true);
        text(bandwidthLabel(now.filterHz), flip(filterBox).center().x(), top, 19, ledRed, Weight::Semibold, true);
        if (input.note) {
            text(input.note->title.toUpper() + "  " + input.note->value, r.right() - 14, top, 15, ledRed, Weight::Semibold,
                 false, true);
        } else {
            QStringList flags;
            if (now.ritEnabled) flags << QString::asprintf("RIT %+d", now.ritOffsetHz);
            if (now.xitEnabled) flags << QString::asprintf("XIT %+d", now.xitOffsetHz);
            if (split) flags << "SPLIT";
            if (s.session.vfoLocked) flags << "LOCK";
            if (keyed && s.transmit.swr) flags = QStringList{QString::asprintf("SWR %.1f", *s.transmit.swr)};
            text(flags.join("  "), r.right() - 14, top, 15, ledRed, Weight::Semibold, false, true);
        }

        // The lower line: the other VFO while it is in use, or a bar meter while the scope has the meter's place.
        const bool second = s.sub.enabled || split, scope = showsScope(input.mainView);
        const double low = r.top() + 12;
        if (second) {
            text(onMain ? "B" : "A", r.left() + 14, low + 6, 17, ledDim, Weight::Bold);
            segments(ledFrequency(other.frequencyHz), scope ? r.left() + 210 : r.right() - 16, low, scope ? 22 : 30, ledDim);
        }
        if (scope)
            barMeter(QRectF(second ? r.left() + 226 : r.left() + 16, low + 4, second ? r.width() - 242 : r.width() - 32, 16));
        const bool lower = second || scope;
        segments(ledFrequency(now.frequencyHz), r.right() - 14, lower ? r.top() + 58 : r.top() + 38, 60, ledRed);
        glass(r, 0.05);
    }

    /// A row of LED segments lit up to the meter's reading.
    void barMeter(const QRectF &b)
    {
        const int n = 20;
        const double w = b.width() / n;
        for (int i = 0; i < n; ++i) {
            m_ctx.setFill(i + 0.5 < m_needle * n ? ledRed : ledGhost);
            m_ctx.fill(QRectF(b.left() + i * w + 1.5, b.top(), w - 3, b.height()));
        }
    }

    /// Slanted seven-segment digits with their unlit segments showing faintly; `right` is the last digit's right edge.
    void segments(const QString &s, double right, double y, double h, const QColor &color)
    {
        Canvas &ctx = m_ctx;
        const double w = h * 0.56, t = h * 0.13, gap = h * 0.02, pitch = h * 0.74, dot = h * 0.2, slant = 0.1;
        double total = -(pitch - w);
        for (QChar c : s) total += c == '.' ? dot : pitch;
        const double start = right - h * slant - total;
        QPainterPath ghost, lit;
        double x = start;
        for (QChar c : s) {
            const double x0 = x;
            auto pt = [&](double a, double b) { return QPointF(x0 + a + b * slant, y + b); };
            if (c == '.') {
                const QPointF m = pt(dot / 2 - (pitch - w) / 2, t * 0.5);
                lit.addEllipse(QRectF(m.x() - t * 0.6, m.y() - t * 0.6, t * 1.2, t * 1.2));
                x += dot;
                continue;
            }
            const double m = h / 2, k = t / 2, g = gap;
            auto poly = [&](QPainterPath &path, int seg) {
                std::vector<std::pair<double, double>> pts;
                switch (seg) {
                case 0: pts = {{g, h}, {w - g, h}, {w - t - g, h - t}, {t + g, h - t}}; break;
                case 3: pts = {{g, 0}, {w - g, 0}, {w - t - g, t}, {t + g, t}}; break;
                case 6: pts = {{k + g, m}, {t + g, m + k}, {w - t - g, m + k}, {w - k - g, m}, {w - t - g, m - k}, {t + g, m - k}}; break;
                case 5: pts = {{0, h - g}, {t, h - t - g}, {t, m + k + g}, {k, m + g}, {0, m + g}}; break;
                case 4: pts = {{0, g}, {t, t + g}, {t, m - k - g}, {k, m - g}, {0, m - g}}; break;
                case 1: pts = {{w, h - g}, {w - t, h - t - g}, {w - t, m + k + g}, {w - k, m + g}, {w, m + g}}; break;
                default: pts = {{w, g}, {w - t, t + g}, {w - t, m - k - g}, {w - k, m - g}, {w, m - g}}; break;
                }
                bool first = true;
                for (const auto &[a, b] : pts) {
                    if (first) path.moveTo(pt(a, b));
                    else path.lineTo(pt(a, b));
                    first = false;
                }
                path.closeSubpath();
            };
            for (int seg = 0; seg < 7; ++seg) poly(ghost, seg);
            for (int seg : litSegments(c)) poly(lit, seg);
            x += pitch;
        }
        ctx.addPath(ghost);
        ctx.setFill(ledGhost);
        ctx.fillPath();
        ctx.beginShadow(px(22), rgb(1, 0.05, 0.15));
        ctx.addPath(lit);
        ctx.setFill(color);
        ctx.fillPath();
        ctx.endShadow();
    }

    // MARK: Scope

    void pullWaterfall(const Snapshot &s)
    {
        const auto *row = m_feed.spectrum();
        if (!row || row->isEmpty() || m_feed.serial() == m_lastSerial) return;
        m_lastSerial = m_feed.serial();
        const auto &r = s.display.waterfallRange;
        const float f = noiseFloor(*row);
        const bool fixed = !r.autoRange && r.ceiling > r.floor;
        pushRow(m_wf, *row, 0, int(row->size()), fixed ? float(r.floor) : f - 5, fixed ? float(r.ceiling) : f + 55, m_lut);
    }

    void paintScope(const ScreenInput &input)
    {
        Canvas &ctx = m_ctx;
        const Snapshot &s = input.snapshot;
        const auto &d = s.display;
        const QRectF r = flip(scopeBox);
        cutWindow(r, rgb(0, 0.03, 0.02));
        const QRectF pane(r.left(), r.top() + scaleH, r.width(), r.height() - scaleH);
        const double share = input.mainView == ScreenView::ScopeOnly ? 1 : input.mainView == ScreenView::WaterfallOnly ? 0 : 0.55;
        const double split = pane.bottom() - pane.height() * share;
        auto x = [&](qint64 hz) {
            const double lo = double(d.spanLowHz), hi = double(d.spanHighHz);
            return hi > lo ? pane.left() + pane.width() * ((double(hz) - lo) / (hi - lo)) : pane.center().x();
        };
        ctx.save();
        clipRect(ctx, r);
        if (split > pane.top()) {
            const int rows = std::max(1, std::min(int(split - pane.top()), m_wf.height()));
            ctx.draw(m_wf.copy(0, 0, m_wf.width(), rows), QRectF(pane.left(), pane.top(), pane.width(), split - pane.top()));
        }
        if (share > 0) {
            const double topY = pane.bottom();
            ctx.setStroke(rgb(0.05, 0.22, 0.14));
            ctx.setLineWidth(1);
            for (int i = 1; i < 4; ++i) {
                const double yy = split + (topY - split) * i / 4;
                ctx.moveTo(pane.left(), yy);
                ctx.lineTo(pane.right(), yy);
            }
            for (int i = 1; i < 8; ++i) {
                const double gx = pane.left() + pane.width() * i / 8;
                ctx.moveTo(gx, split);
                ctx.lineTo(gx, topY);
            }
            ctx.strokePath();
            const double a = x(d.mainPassLow), b = x(d.mainPassHigh);
            ctx.setFill(rgb(1, 0.8, 0.3, 0.25));
            ctx.fill(QRectF(a, split, std::max(b - a, 1.0), topY - split));
            if (const auto *bins = m_feed.spectrum()) {
                const int n = int(pane.width());
                m_cols.resize(n);
                for (int i = 0; i < n; ++i) {
                    const int lo = int(bins->size()) * i / n, hi = std::min(std::max(lo + 1, int(bins->size()) * (i + 1) / n), int(bins->size()));
                    float v = -300;
                    for (int j = lo; j < hi; ++j) v = std::max(v, (*bins)[j]);
                    m_cols[i] = v;
                }
                const auto &dr = d.dbRange;
                const float f = noiseFloor(m_cols);
                const bool fixed = !dr.autoRange && dr.ceiling > dr.floor;
                const float lo = fixed ? float(dr.floor) : f - 10, hi = fixed ? float(dr.ceiling) : f + 80;
                QPainterPath line;
                line.moveTo(pane.left(), split);
                for (int i = 0; i < n; ++i) {
                    const double t = std::clamp((m_cols[i] - lo) / (hi - lo), 0.0f, 1.0f);
                    line.lineTo(pane.left() + i + 0.5, split + t * (topY - split));
                }
                line.lineTo(pane.right(), split);
                ctx.addPath(line);
                ctx.setFill(rgb(0.2, 0.9, 0.5, 0.25));
                ctx.fillPath();
                ctx.addPath(line);
                ctx.setStroke(scaleGreen);
                ctx.strokePath();
            }
        }
        const double cx = x(d.mainCarrierHz);
        ctx.setFill(ledRed);
        ctx.fill(QRectF(cx - 0.75, pane.top(), 1.5, pane.height()));
        for (int i = 0; i <= 2; ++i) {
            const qint64 hz = d.spanLowHz + (d.spanHighHz - d.spanLowHz) * i / 2;
            const double frac = d.spanHighHz > d.spanLowHz ? double(hz - d.spanLowHz) / double(d.spanHighHz - d.spanLowHz) : 0.5;
            text(QString::number(hz / 1000.0, 'f', 1), pane.left() + pane.width() * frac, r.top() + 3, 12, scaleGreen,
                 Weight::Semibold, frac > 0 && frac < 1, frac >= 1);
        }
        ctx.restore();
    }

    const SpectrumFeed &m_feed;
    Canvas m_ctx;
    double m_scale;
    QImage m_wf, m_plate;
    QVector<QRgb> m_lut;
    quint64 m_lastSerial = 0;
    QVector<float> m_cols;
    double m_needle = 0;
};
} // namespace

std::unique_ptr<ScreenPainter> makeWalnut(const SpectrumFeed &feed, double scale)
{
    return std::make_unique<WalnutPainter>(feed, scale);
}

} // namespace screens
