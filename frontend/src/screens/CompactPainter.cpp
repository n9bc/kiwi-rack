// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The compact face's one screen (HL2-DUO): dark segments on a cyan or amber backlight. A bar S meter
// (power on transmit) with its reading, the focused VFO in kHz, and what the two encoders turn. DISP
// puts the bandscope, its waterfall or both where the meter is. Ported from CompactScreenPainter.swift.
#include "Canvas.h"
#include "MeterScale.h"
#include "Painters.h"
#include "panel/layouts/Layouts.h"

#include <QFontMetricsF>
#include <cmath>
#include <map>

namespace screens {
using panel::ScreenID;
using panel::ScreenView;

namespace {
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

struct Look {
    double bright[3], edge[3];
    QColor ink, ghost, accent;
};
const Look cyanLook{{0.60, 0.88, 0.90}, {0.40, 0.74, 0.78}, rgb(0.03, 0.09, 0.24, 0.93), rgb(0.03, 0.09, 0.24, 0.055),
                    rgb(0.05, 0.16, 0.52)};
const Look amberLook{{1.0, 0.74, 0.46}, {1.0, 0.56, 0.25}, rgb(0.18, 0.04, 0.02, 0.93), rgb(0.3, 0.05, 0.0, 0.06),
                     rgb(0.55, 0.08, 0.01)};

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

class CompactPainter : public ScreenPainter {
public:
    static constexpr double W = panel::Compact::mainW, H = panel::Compact::mainH;
    inline static const QRectF scopeBox{20, 16, 968, 180};
    static constexpr double scaleH = 22;
    static constexpr int wfCols = 968, wfRows = int(180 - scaleH);

    CompactPainter(const SpectrumFeed &feed, double scale) : m_feed(feed), m_ctx(int(W), int(H), scale), m_scale(scale)
    {
        m_wf = QImage(wfCols, wfRows, QImage::Format_ARGB32_Premultiplied);
        m_wf.fill(Qt::transparent);
    }

    QImage paint(ScreenID screen, const ScreenInput &input) override
    {
        if (screen != ScreenID::Main) return {};
        const Snapshot &s = input.snapshot;
        pullWaterfall(s);
        m_look = input.lcdAmber ? amberLook : cyanLook;
        const bool keyed = s.transmit.keyed, on = s.phase != Phase::Disconnected;
        const double target = keyed ? meter::poBar(s.transmit.fwdPowerW, input.fullScaleW)
                            : on    ? meter::sBar(s.focused().signalDbm)
                                    : 0;
        m_bar += (target - m_bar) * (target > m_bar ? 0.6 : 0.15);

        m_ctx.draw(backlight(input.lcdAmber, on), QRectF(0, 0, W, H), true);
        if (showsScope(input.mainView)) paintScope(input);
        // The segments stand off the diffuser, so they throw a soft shadow on it.
        m_ctx.beginShadow(px(6), gray(0, 0.28), 2.5, -3);
        if (!showsScope(input.mainView)) paintMeter(input, keyed);
        paintVFO(input, keyed);
        paintEncoders(input);
        m_ctx.endShadow();
        glass();
        return m_ctx.image();
    }

private:
    static bool showsScope(ScreenView v) { return v != ScreenView::Meters; }
    static QRectF modeBox(ScreenView v)
    {
        return showsScope(v) ? QRectF(880, 202, 112, 34) : QRectF(716, 84, 116, 42);
    }
    static QRectF filterBox(ScreenView v)
    {
        return showsScope(v) ? QRectF(880, 238, 112, 34) : QRectF(840, 84, 130, 42);
    }
    static QRectF flip(const QRectF &r) { return QRectF(r.x(), H - r.bottom(), r.width(), r.height()); }
    static QRectF tabRect(int index) { return QRectF(index == 0 ? 14 : 330, 290, 306, 58); }
    double px(double v) const { return v * m_scale / 2; }

    /// The lit glass: brighter toward the lamps at both ends, shaded under the frame, with the faint
    /// weave of the diffuser behind it.
    const QImage &backlight(bool amber, bool on)
    {
        const int id = (amber ? 2 : 0) + (on ? 1 : 0);
        auto it = m_backs.find(id);
        if (it != m_backs.end()) return it->second;
        const Look &l = amber ? amberLook : cyanLook;
        const double dim = on ? 1 : 0.4;
        Canvas c(int(W), int(H), m_scale);
        auto col = [&](const double *v, double k = 1) { return rgb(std::min(1.0, v[0] * k * dim), std::min(1.0, v[1] * k * dim), std::min(1.0, v[2] * k * dim)); };
        c.linearGradient(QPointF(0, 0), QPointF(W, 0),
                         {{0, col(l.bright, 1.02)}, {0.3, col(l.edge, 1.08)}, {0.7, col(l.edge, 1.04)}, {1, col(l.bright)}});
        c.linearGradient(QPointF(0, H), QPointF(0, 0), {{0, gray(1, 0.14)}, {0.5, gray(1, 0)}, {1, gray(1, 0.08)}});
        SplitMix rng{0x1CD};
        for (int i = 0; i < 2600; ++i) {
            const bool light = rng.unit() > 0.5;
            c.setFill(gray(light ? 1 : 0, rng.unit() * 0.028));
            const double x = rng.unit() * W, y = rng.unit() * H, w = 6 + rng.unit() * 26;
            c.fill(QRectF(x, y, w, 0.7));
        }
        // The frame's shade, deeper from above, then the rounded corners.
        QPainterPath outside;
        outside.addRect(QRectF(-60, -60, W + 120, H + 120));
        outside.addRoundedRect(QRectF(0, 0, W, H), 20, 20);
        const struct { double dy, blur, a; } shades[] = {{-9, 22, 0.65}, {0, 10, 0.6}};
        for (const auto &sh : shades) {
            c.beginShadow(sh.blur * m_scale, gray(0, sh.a), 0, sh.dy / 2);
            c.addPath(outside);
            c.setFill(rgb(0.01, 0.011, 0.013));
            c.fillPath(Qt::OddEvenFill);
            c.endShadow();
        }
        return m_backs.emplace(id, c.image()).first->second;
    }

    /// Text with its cap top at `top` (points down from the top edge); returns its width.
    double text(const QString &t, double x, double top, double size, Weight w = Weight::Medium,
                std::optional<QColor> color = std::nullopt, bool center = false, bool right = false)
    {
        const QFont f = Canvas::font(size, w);
        const double cap = QFontMetricsF(f).capHeight();
        const double tw = m_ctx.textWidth(t, f);
        m_ctx.text(t, x, H - top - cap, f, color.value_or(m_look.ink), center, right);
        return tw;
    }

    void fill(const QRectF &r, const QColor &c)
    {
        m_ctx.setFill(c);
        m_ctx.fill(flip(r));
    }

    // MARK: Meter

    void paintMeter(const ScreenInput &input, bool keyed)
    {
        const Snapshot &s = input.snapshot;
        const double x0 = 74, x1 = 690;
        auto x = [&](double f) { return x0 + (x1 - x0) * f; };
        text(keyed ? "TX" : "RX", 22, 46, 29, keyed ? Weight::Heavy : Weight::Medium);
        const int n = 44;
        const double w = (x1 - x0) / n;
        for (int i = 0; i < n; ++i) {
            const bool lit = i + 0.5 < m_bar * n;
            fill(QRectF(x0 + i * w, 34, w - 4, 42), lit ? m_look.accent : m_look.ghost);
        }
        fill(QRectF(x0, 84, x1 - x0, 3), m_look.ink);
        if (keyed) {
            text("W", 24, 100, 24);
            for (int i = 0; i <= 5; ++i) {
                const double v = input.fullScaleW * i / 5;
                text(std::round(v) == v ? QString::number(int(v)) : QString::asprintf("%.1f", v), x(i / 5.0), 100, 24,
                     Weight::Medium, std::nullopt, true);
            }
            digits(s.transmit.fwdPowerW ? QString::asprintf("%.1f", *s.transmit.fwdPowerW) : "-.-", 880, 24, 48, "88.8");
            text("W", 896, 48, 28);
        } else {
            text("S", 26, 100, 24);
            for (int d : {1, 3, 5, 7, 9}) text(QString::number(d), x(d / 18.0), 100, 24, Weight::Medium, std::nullopt, true);
            for (int d : {20, 40, 60})
                text(QString("+%1").arg(d), x(0.5 + d / 120.0), 100, 24, Weight::Medium, std::nullopt, true);
            const auto dbm = s.focused().signalDbm;
            digits(dbm ? QString::asprintf("%.0f", *dbm) : "---", 880, 24, 48, "888");
            text("dBm", 896, 48, 28);
        }
        const Receiver &r = s.focused();
        const QRectF m = modeBox(input.mainView), f = filterBox(input.mainView);
        text(r.mode, m.center().x(), m.top() + 11, 30, Weight::Semibold, std::nullopt, true);
        if (keyed && s.transmit.swr)
            text(QString::asprintf("SWR %.1f", *s.transmit.swr), f.center().x(), f.top() + 12, 27, Weight::Medium, std::nullopt, true);
        else
            text(bandwidthLabel(r.filterHz), f.center().x(), f.top() + 12, 28, Weight::Medium, std::nullopt, true);
    }

    // MARK: Frequency

    static QString kilohertz(qint64 hz)
    {
        const qint64 v = std::max<qint64>(hz, 0);
        return QString::asprintf("%lld.%03lld", v / 1000, v % 1000);
    }

    void paintVFO(const ScreenInput &input, bool keyed)
    {
        const Snapshot &s = input.snapshot;
        const Receiver &now = s.focused();
        const bool onMain = !s.focusedSub, scope = showsScope(input.mainView);
        const double top = scope ? 206 : 144, h = scope ? 68 : 118;
        digits(kilohertz(now.frequencyHz), scope ? 770 : 868, top, h, "88888.888");
        text("kHz", scope ? 784 : 884, top + h - (scope ? 25 : 36) * 0.72, scope ? 32 : 44);
        const double a = scope ? 210 : 150;
        const double w = text("VFO", 22, a, 27);
        text(onMain ? "A" : "B", 22 + w + 14, a, 27, Weight::Bold);
        QStringList flags;
        if (s.main.splitTx || s.sub.splitTx) flags << "SPLIT";
        if (s.session.vfoLocked) flags << "LOCK";
        if (now.ritEnabled) flags << QString::asprintf("RIT %+d", now.ritOffsetHz);
        if (now.xitEnabled) flags << QString::asprintf("XIT %+d", now.xitOffsetHz);
        if (scope) {
            // The meter gives up its place, so its reading goes here.
            flags.prepend(keyed ? QString::asprintf("TX %.1f W", s.transmit.fwdPowerW.value_or(0))
                          : now.signalDbm ? QString::asprintf("%.0f dBm", *now.signalDbm)
                                          : QString("RX"));
            const QRectF m = modeBox(input.mainView), b = filterBox(input.mainView);
            text(now.mode, m.right() - 4, m.top() + 6, 29, Weight::Semibold, std::nullopt, false, true);
            text(bandwidthLabel(now.filterHz), b.right() - 4, b.top() + 6, 27, Weight::Medium, std::nullopt, false, true);
        }
        const int room = scope ? 1 : 3;
        for (int i = 0; i < std::min(room, int(flags.size())); ++i) text(flags[i], 22, a + 38 + i * 34, 24, Weight::Semibold);
        if (scope && flags.size() > 1) text(flags[1], 150, a, 22, Weight::Semibold);
    }

    // MARK: Encoders

    void paintEncoders(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        for (int i = 0; i < std::min(2, int(input.bottomTabs.size())); ++i) {
            const TabFace &t = input.bottomTabs[i];
            const QRectF r = tabRect(i), box(r.left() + 8, r.top() + 10, 54, 38);
            m_ctx.setStroke(m_look.ink);
            m_ctx.setLineWidth(2.6);
            m_ctx.stroke(flip(box));
            text(QString("E%1").arg(i + 1), box.center().x(), box.top() + 10, 25, Weight::Medium, std::nullopt, true);
            const double w = text(t.title, box.right() + 14, box.top() + 10, 26);
            if (t.value) text(*t.value, box.right() + 28 + w, box.top() + 10, 26, Weight::Semibold);
        }
        // The right end: what was just worked, else the other VFO while it is in use.
        const bool onMain = !s.focusedSub;
        if (input.note) {
            text((input.note->title == "VFO lock" ? QString("Lock") : input.note->title) + "  " + input.note->value, W - 22,
                 311, 22, Weight::Medium, std::nullopt, false, true);
        } else if (s.sub.enabled || s.main.splitTx || s.sub.splitTx) {
            digits(kilohertz((onMain ? s.sub : s.main).frequencyHz), W - 24, 300, 38, std::nullopt);
            text(onMain ? "B" : "A", 716, 309, 25, Weight::Bold);
        } else {
            text(s.phase == Phase::Streaming ? "AGC " + s.main.agc.toUpper() : QString(), W - 22, 311, 24, Weight::Medium,
                 std::nullopt, false, true);
        }
    }

    // MARK: Segments

    /// Thin slanted segment digits, `right` the last one's right edge, over faint unlit `ghost` ones.
    void digits(const QString &s, double right, double top, double h, std::optional<QString> ghost)
    {
        if (ghost) segments(*ghost, right, top, h, m_look.ghost);
        segments(s, right, top, h, m_look.ink);
    }

    void segments(const QString &s, double right, double top, double h, const QColor &color)
    {
        const double w = h * 0.52, t = h * 0.095, g = h * 0.018, pitch = h * 0.72, dot = h * 0.17, slant = 0.09,
                     y = H - top - h;
        double total = -(pitch - w);
        for (QChar c : s) total += c == '.' ? dot : pitch;
        double x = right - h * slant - total;
        QPainterPath path;
        for (QChar c : s) {
            const double x0 = x;
            auto pt = [&](double a, double b) { return QPointF(x0 + a + b * slant, y + b); };
            auto poly = [&](std::initializer_list<std::pair<double, double>> pts) {
                bool first = true;
                for (const auto &[a, b] : pts) {
                    if (first) path.moveTo(pt(a, b));
                    else path.lineTo(pt(a, b));
                    first = false;
                }
                path.closeSubpath();
            };
            if (c == '.') {
                const QPointF m = pt(dot / 2 - (pitch - w) / 2, t * 0.6);
                path.addRect(QRectF(m.x() - t * 0.6, m.y() - t * 0.6, t * 1.2, t * 1.2));
                x += dot;
                continue;
            }
            const double m = h / 2, k = t / 2;
            for (int seg : litSegments(c)) {
                switch (seg) {
                case 0: poly({{g, h}, {w - g, h}, {w - t - g, h - t}, {t + g, h - t}}); break;
                case 3: poly({{g, 0}, {t + g, t}, {w - t - g, t}, {w - g, 0}}); break;
                case 6: poly({{k + g, m}, {t + g, m + k}, {w - t - g, m + k}, {w - k - g, m}, {w - t - g, m - k}, {t + g, m - k}}); break;
                case 5: poly({{0, h - g}, {t, h - t - g}, {t, m + k + g}, {k, m + g}, {0, m + g}}); break;
                case 4: poly({{0, g}, {t, t + g}, {t, m - k - g}, {k, m - g}, {0, m - g}}); break;
                case 1: poly({{w, h - g}, {w - t, h - t - g}, {w - t, m + k + g}, {w - k, m + g}, {w, m + g}}); break;
                default: poly({{w, g}, {w - t, t + g}, {w - t, m - k - g}, {w - k, m - g}, {w, m - g}}); break;
                }
            }
            x += pitch;
        }
        m_ctx.addPath(path);
        m_ctx.setFill(color);
        m_ctx.fillPath();
    }

    /// The cover glass: one faint slanting reflection.
    void glass()
    {
        Canvas &ctx = m_ctx;
        ctx.save();
        ctx.addRoundedRect(QRectF(2, 2, W - 4, H - 4), 20);
        ctx.clip();
        ctx.moveTo(W * 0.60, H);
        ctx.lineTo(W * 0.90, H);
        ctx.lineTo(W * 0.74, 0);
        ctx.lineTo(W * 0.44, 0);
        ctx.closeSubpath();
        ctx.clip();
        ctx.linearGradient(QPointF(0, H), QPointF(0, 0), {{0, gray(1, 0.13)}, {1, gray(1, 0.02)}});
        ctx.restore();
    }

    // MARK: Scope

    /// The waterfall in black of varying strength, so it suits either backlight.
    void pullWaterfall(const Snapshot &s)
    {
        const auto *row = m_feed.spectrum();
        if (!row || row->isEmpty() || m_feed.serial() == m_lastSerial) return;
        m_lastSerial = m_feed.serial();
        const auto &r = s.display.waterfallRange;
        const float f = noiseFloor(*row);
        const bool fixed = !r.autoRange && r.ceiling > r.floor;
        const float lo = fixed ? float(r.floor) : f - 5, hi = fixed ? float(r.ceiling) : f + 55;
        const int w = m_wf.width(), bpl = int(m_wf.bytesPerLine());
        uchar *data = m_wf.bits();
        std::memmove(data + bpl, data, size_t(bpl) * (m_wf.height() - 1));
        auto *line = reinterpret_cast<QRgb *>(data);
        const int n = int(row->size());
        for (int x = 0; x < w; ++x) {
            const int a = n * x / w, b = std::min(std::max(a + 1, n * (x + 1) / w), n);
            float v = -300;
            for (int j = a; j < b; ++j) v = std::max(v, (*row)[j]);
            const int alpha = int(std::clamp((v - lo) / std::max(hi - lo, 1.0f), 0.0f, 1.0f) * 215);
            line[x] = qRgba(0, 0, 0, alpha);
        }
    }

    void paintScope(const ScreenInput &input)
    {
        Canvas &ctx = m_ctx;
        const auto &d = input.snapshot.display;
        const QRectF r = flip(scopeBox);
        const QRectF pane(r.left(), r.top() + scaleH, r.width(), r.height() - scaleH);
        const double share = input.mainView == ScreenView::ScopeOnly ? 1 : input.mainView == ScreenView::WaterfallOnly ? 0 : 0.55;
        const double split = pane.bottom() - pane.height() * share;
        auto x = [&](qint64 hz) {
            const double lo = double(d.spanLowHz), hi = double(d.spanHighHz);
            return hi > lo ? pane.left() + pane.width() * ((double(hz) - lo) / (hi - lo)) : pane.center().x();
        };
        ctx.save();
        QPainterPath clip;
        clip.addRect(r);
        ctx.addPath(clip);
        ctx.clip();
        if (split > pane.top()) {
            const int rows = std::max(1, std::min(int(split - pane.top()), m_wf.height()));
            ctx.draw(m_wf.copy(0, 0, m_wf.width(), rows), QRectF(pane.left(), pane.top(), pane.width(), split - pane.top()));
        }
        if (share > 0) {
            const double topY = pane.bottom(), a = x(d.mainPassLow), b = x(d.mainPassHigh);
            ctx.setFill(withAlpha(m_look.accent, 0.18));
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
                ctx.setFill(withAlpha(m_look.ink, 0.22));
                ctx.fillPath();
                ctx.addPath(line);
                ctx.setStroke(m_look.ink);
                ctx.setLineWidth(1.6);
                ctx.strokePath();
            }
        }
        ctx.setFill(m_look.accent);
        ctx.fill(QRectF(x(d.mainCarrierHz) - 1, pane.top(), 2, pane.height()));
        ctx.setFill(m_look.ink);
        ctx.fill(QRectF(pane.left(), pane.top() - 2, pane.width(), 2));
        for (int i = 0; i <= 2; ++i) {
            const qint64 hz = d.spanLowHz + (d.spanHighHz - d.spanLowHz) * i / 2;
            const double frac = d.spanHighHz > d.spanLowHz ? double(hz - d.spanLowHz) / double(d.spanHighHz - d.spanLowHz) : 0.5;
            text(QString::number(hz / 1000.0, 'f', 1), pane.left() + pane.width() * frac, scopeBox.bottom() - 15, 17,
                 Weight::Medium, std::nullopt, frac > 0 && frac < 1, frac >= 1);
        }
        ctx.restore();
    }

    const SpectrumFeed &m_feed;
    Canvas m_ctx;
    double m_scale;
    QImage m_wf;
    std::map<int, QImage> m_backs;
    Look m_look = cyanLook;
    quint64 m_lastSerial = 0;
    QVector<float> m_cols;
    double m_bar = 0;
};
} // namespace

std::unique_ptr<ScreenPainter> makeCompact(const SpectrumFeed &feed, double scale)
{
    return std::make_unique<CompactPainter>(feed, scale);
}

} // namespace screens
