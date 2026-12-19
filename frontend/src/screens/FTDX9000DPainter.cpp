// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The 9000D style's three windows. Meters: the twin analog meters, black faces with white scales and
// a red needle (S on the left, the sub receiver's S on the right; Po and ALC while keyed). Sub: the
// frequency LCD, VFO A in large slanted segment digits over VFO B. Main: both VFO blocks across the
// top, the bandscope over its waterfall, and the F1-F7 and DISP key labels along the bottom.
// Ported from FTDX9000DScreenPainter.swift.
#include "Canvas.h"
#include "MeterScale.h"
#include "Painters.h"
#include "panel/layouts/Layouts.h"

#include <QFontMetricsF>
#include <cmath>

namespace screens {
using panel::ScreenID;
using panel::ScreenView;
using panel::TabEdge;

namespace {
const QColor black = gray(0), white = gray(0.95), dim = gray(0.55), orange = rgb(1, 0.66, 0.16),
             red = rgb(0.92, 0.16, 0.16), green = rgb(0.25, 0.85, 0.35), amber = rgb(1, 0.72, 0.28),
             lcdInk = rgb(1, 0.74, 0.32), lcdDim = rgb(0.30, 0.18, 0.05), gridC = gray(0.24),
             tabFill = rgb(0.18, 0.19, 0.22), tabLit = rgb(0.16, 0.30, 0.55), passband = rgb(0.45, 0.65, 1, 0.22),
             lcdMain = rgb(1, 0.58, 0.10), lcdSub = rgb(1, 0.70, 0.28), lcdRX = rgb(0.38, 0.78, 0.20),
             lcdTX = rgb(0.90, 0.05, 0.16), meterLilac = rgb(0.70, 0.74, 0.93), needleRed = rgb(0.89, 0.12, 0.30);

constexpr double sweep = 19.1;
double angleOf(double f) { return -sweep + 2 * sweep * std::clamp(f, 0.0, 1.0); }

QString zoomLabel(double z)
{
    return std::round(z) == z ? QString("%1×").arg(int(z)) : QString::asprintf("%.1f×", z);
}
QString kHz(double k)
{
    return k >= 100 || std::round(k) == k ? QString::asprintf("%.0fk", k) : QString::asprintf("%.1fk", k);
}

class FTDX9000DPainter : public ScreenPainter {
public:
    static constexpr int W = panel::FTDX9000D::mainW, H = panel::FTDX9000D::mainH;
    static constexpr int subW = panel::FTDX9000D::subW, subH = panel::FTDX9000D::subH;
    static constexpr int meterW = panel::FTDX9000D::meterW, meterH = panel::FTDX9000D::meterH;
    static constexpr int headBot = 96, specTop = 116, specBot = 236, wfBot = 356, scaleBot = 372,
                         tabTop = panel::FTDX9000D::tabTop;
    static constexpr int wfCols = 360, wfRows = wfBot - specTop;

    FTDX9000DPainter(const SpectrumFeed &feed, double scale)
        : m_feed(feed), m_main(W, H, scale), m_sub(subW, subH, scale), m_meters(meterW, meterH, scale)
    {
        m_lut = ramp({rgb(0, 0.02, 0.18), rgb(0.02, 0.15, 0.6), rgb(0.1, 0.7, 0.95), rgb(1, 0.95, 0.2), rgb(1, 0.25, 0.1)});
        m_wf = QImage(wfCols, wfRows, QImage::Format_RGB32);
        m_wf.fill(rgb(0, 0.02, 0.18));
    }

    QImage paint(ScreenID screen, const ScreenInput &input) override
    {
        switch (screen) {
        case ScreenID::Main:
            pullWaterfall(input.snapshot);
            return paintMain(input);
        case ScreenID::Sub: return paintLCD(input);
        case ScreenID::Meters: return paintMeters(input);
        }
        return {};
    }

private:
    static bool keyedOf(const Snapshot &s) { return s.transmit.keyed; }
    static bool splitOf(const Snapshot &s) { return s.main.splitTx || s.sub.splitTx; }

    void pullWaterfall(const Snapshot &s)
    {
        const auto *row = m_feed.spectrum();
        if (!row || m_feed.serial() == m_lastSerial) return;
        m_lastSerial = m_feed.serial();
        const auto &r = s.display.waterfallRange;
        float lo, hi;
        if (!r.autoRange && r.ceiling > r.floor) {
            lo = float(r.floor);
            hi = float(r.ceiling);
        } else {
            const float f = noiseFloor(*row);
            lo = f - 5;
            hi = f + 55;
        }
        pushRow(m_wf, *row, 0, int(row->size()), lo, hi, m_lut);
    }

    std::pair<float, float> spectrumRange(const Snapshot &s) const
    {
        const auto &r = s.display.dbRange;
        if (!r.autoRange && r.ceiling > r.floor) return {float(r.floor), float(r.ceiling)};
        const float f = noiseFloor(m_cols);
        return {f - 10, f + 80};
    }

    // MARK: Main screen (TFT)

    QImage paintMain(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        Canvas &ctx = m_main;
        auto y = [](int top) { return double(H - top); };
        ctx.clear(black);

        const bool keyed = keyedOf(s), split = splitOf(s);
        for (int p = 0; p < 2; ++p) {
            const Receiver &r = p == 0 ? s.main : s.sub;
            const double x = 8 + p * W / 2.0;
            const bool focused = s.focusedSub == r.sub;
            ctx.text(p == 0 ? "VFO-A" : "VFO-B", x, y(18), 15, focused ? white : dim, false, Weight::Heavy);
            if (r.enabled) ctx.text("RX", x + 58, y(18), 11, green, false, Weight::Bold);
            if ((p == 1) == split) ctx.text("TX", x + 78, y(18), 11, keyed ? red : dim, false, Weight::Bold);
            const QRectF modeBox(x - 2, 21, 48, 15);
            ctx.setFill(rgb(0.10, 0.2, 0.42));
            ctx.fill(QRectF(modeBox.x(), H - modeBox.bottom(), modeBox.width(), modeBox.height()));
            ctx.text(r.mode, modeBox.center().x(), y(32), 11, white, false, Weight::Bold, true);
            // A Kiwi's antenna name is longer than the radio's "ANT1", so LOCK follows it.
            const double antW = ctx.text(r.antenna.isEmpty() ? "ANT" : "ANT " + r.antenna, x + 52, y(32), 11, white);
            if (s.session.vfoLocked && focused)
                ctx.text("LOCK", std::max(x + 100, x + 52 + antW + 8), y(32), 11, orange, false, Weight::Bold);
            ctx.text(frequencyText(r.frequencyHz), x, y(68), 32, r.enabled ? orange : dim, true, Weight::Semibold);
            const bool xit = r.xitEnabled && !r.ritEnabled;
            const QString tag = xit ? "XIT" : "CLAR";
            const bool on = xit || r.ritEnabled;
            const int off = xit ? r.xitOffsetHz : r.ritOffsetHz;
            ctx.text(tag + " " + QString::asprintf("%+d Hz", off), x, y(88), 11, on ? amber : dim, true);
            // The passband picture with its width, as the radio's BW box.
            const QRectF fil(x + 262, 24, 70, 46);
            const double bx = fil.x(), bw = fil.width();
            const QRectF box(bx, H - fil.bottom(), bw, fil.height());
            ctx.setFill(rgb(0.05, 0.08, 0.2));
            ctx.fill(box);
            ctx.moveTo(bx + 10, box.top() + 4);
            ctx.lineTo(bx + 22, box.bottom() - 8);
            ctx.lineTo(bx + bw - 22, box.bottom() - 8);
            ctx.lineTo(bx + bw - 10, box.top() + 4);
            ctx.closeSubpath();
            ctx.setFill(amber);
            ctx.fillPath();
            ctx.text("BW " + bandwidthLabel(r.filterHz), box.center().x(), y(84), 11, white, false, Weight::Semibold,
                     true);
        }

        // Scope header.
        ctx.setFill(rgb(0.08, 0.1, 0.22));
        ctx.fill(QRectF(0, y(specTop), W, specTop - headBot - 2));
        const double spanK = double(s.display.spanHighHz - s.display.spanLowHz) / 2000;
        ctx.text(input.mainView == ScreenView::WaterfallOnly ? "WATERFALL" : "SPECTRUM SCOPE", W / 2.0, y(specTop) + 4,
                 12, white, false, Weight::Bold, true);
        ctx.text(QString("%1  ±%2  ZOOM %3")
                     .arg(s.session.ctunEnabled ? "FIX" : "CENTER", kHz(spanK), zoomLabel(s.display.zoom)),
                 6, y(specTop) + 4, 11, amber, false, Weight::Semibold);
        const auto &range = s.display.dbRange;
        ctx.text(range.autoRange ? "AUTO dB" : QString("%1 dB").arg(int(std::round(range.ceiling - range.floor))),
                 W - 6, y(specTop) + 4, 11, amber, false, Weight::Semibold, false, true);

        // One pane: a Kiwi has no sub receiver to share the screen with.
        const double specShare = input.mainView == ScreenView::ScopeOnly ? 1
                               : input.mainView == ScreenView::WaterfallOnly
                                   ? 0
                                   : double(specBot - specTop) / double(wfBot - specTop);
        const int sBotRow = specTop + int(std::round((wfBot - specTop) * specShare));
        const double pxl = 2, pw = W - 4;
        const qint64 lo = s.display.spanLowHz, hi = s.display.spanHighHz;
        auto xHz = [&](qint64 hz) { return hi > lo ? pxl + pw * (double(hz - lo) / double(hi - lo)) : pxl + pw / 2; };
        const double sTop = y(specTop), sBot = y(sBotRow);
        if (sBotRow > specTop) {
            ctx.setStroke(gridC);
            ctx.setLineWidth(1);
            for (int i = 1; i < 4; ++i) {
                const double yy = sBot + i * (sTop - sBot) / 4;
                ctx.moveTo(pxl, yy);
                ctx.lineTo(pxl + pw, yy);
            }
            for (int i = 1; i < 8; ++i) {
                const double xx = pxl + i * pw / 8;
                ctx.moveTo(xx, sBot);
                ctx.lineTo(xx, sTop);
            }
            ctx.strokePath();
            const double a = std::max(xHz(s.display.mainPassLow), pxl), b = std::min(xHz(s.display.mainPassHigh), pxl + pw);
            if (b > a) {
                ctx.setFill(passband);
                ctx.fill(QRectF(a, sBot, b - a, sTop - sBot));
            }
            if (const auto *bins = m_feed.spectrum()) {
                const int n = int(pw);
                m_cols.resize(n);
                for (int x = 0; x < n; ++x) {
                    const int l = int(bins->size()) * x / n, h = std::max(l + 1, int(bins->size()) * (x + 1) / n);
                    float v = -300;
                    for (int j = l; j < std::min<int>(h, int(bins->size())); ++j) v = std::max(v, (*bins)[j]);
                    m_cols[x] = v;
                }
                const auto [f, cc] = spectrumRange(s);
                QPainterPath path;
                path.moveTo(pxl, sBot);
                for (int x = 0; x < n; ++x) {
                    const double t = std::clamp((m_cols[x] - f) / (cc - f), 0.0f, 1.0f);
                    path.lineTo(pxl + x + 0.5, sBot + t * (sTop - sBot));
                }
                path.lineTo(pxl + pw, sBot);
                ctx.addPath(path);
                ctx.setFill(rgb(0.35, 0.75, 1, 0.35));
                ctx.fillPath();
                ctx.addPath(path);
                ctx.setStroke(white);
                ctx.setLineWidth(1);
                ctx.strokePath();
            }
            const double cx = xHz(s.display.mainCarrierHz);
            if (cx >= pxl && cx <= pxl + pw) {
                ctx.setStroke(red);
                ctx.setLineWidth(1.5);
                ctx.moveTo(cx, sBot);
                ctx.lineTo(cx, sTop);
                ctx.strokePath();
            }
        }
        if (wfBot > sBotRow) {
            const int rows = wfBot - sBotRow;
            ctx.draw(m_wf.copy(0, 0, m_wf.width(), std::min(rows, m_wf.height())), QRectF(pxl, y(wfBot), pw, rows));
        }
        for (int i = 0; i <= 2; ++i) {
            const qint64 hz = lo + (hi - lo) * i / 2;
            const double frac = hi > lo ? double(hz - lo) / double(hi - lo) : 0.5;
            ctx.text(QString::number(hz / 1000.0, 'f', 1), pxl + pw * frac, y(scaleBot) + 3, 10, gray(0.8), true,
                     Weight::Regular, frac > 0 && frac < 1, frac >= 1);
        }

        // F1-F7 and DISP labels.
        for (int i = 0; i < input.bottomTabs.size(); ++i) {
            const TabFace &t = input.bottomTabs[i];
            const QRectF r = panel::tabRect("panel9000d", ScreenID::Main, TabEdge::Bottom, i, int(input.bottomTabs.size()));
            const QRectF fr(r.x(), H - r.bottom(), r.width(), r.height());
            ctx.setFill(t.lit ? tabLit : tabFill);
            ctx.fill(fr);
            ctx.setStroke(gray(0.45));
            ctx.setLineWidth(1);
            ctx.stroke(fr.adjusted(0.5, 0.5, -0.5, -0.5));
            const QString title = t.value ? t.title + " " + *t.value : t.title;
            const double size = std::min(12.0, 12 * (fr.width() - 6) / std::max(1.0, title.size() * 7.4));
            ctx.text(title, fr.center().x(), fr.center().y() - size * 0.36, size, white, false, Weight::Semibold, true);
        }

        if (input.note) {
            const QRectF r(200, H / 2.0 - 34, W - 400, 68);
            ctx.setFill(gray(0.03, 0.92));
            ctx.fill(r);
            ctx.setStroke(amber);
            ctx.setLineWidth(1.5);
            ctx.stroke(r);
            ctx.text(input.note->title, r.center().x(), r.bottom() - 24, 14, white, false, Weight::Medium, true);
            ctx.text(input.note->value, r.center().x(), r.top() + 13, 22, amber, false, Weight::Semibold, true);
        }
        return ctx.image();
    }

    // MARK: Frequency LCD

    QImage paintLCD(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        const double w = subW, h = subH;
        Canvas &ctx = m_sub;
        ctx.clear(gray(0.008));
        const bool keyed = keyedOf(s), split = splitOf(s);
        auto tag = [&](const QString &t, double y, bool on, const QColor &color) {
            if (!on) return;
            const QRectF r(32, y, 44, 18);
            ctx.setFill(color);
            ctx.fill(r);
            ctx.text(t.left(1), r.left() + 13, y + 4, 13, black, false, Weight::Bold, true);
            ctx.text(t.mid(1, 1), r.right() - 13, y + 4, 13, black, false, Weight::Bold, true);
        };
        tag("RX", h - 92, s.main.enabled, lcdRX);
        tag("TX", h - 70, keyed && !split, lcdTX);
        ctx.text(s.main.mode, 84, h - 34, 13, lcdInk, false, Weight::Semibold);
        segments(ctx, frequencyText(s.main.frequencyHz), w - 16, 58, 58, s.main.enabled ? lcdMain : lcdDim);
        if (input.subView != ScreenView::MainFrequency) {
            tag("TX", 36, keyed && split, lcdTX);
            tag("RX", 13, s.sub.enabled, lcdRX);
            segments(ctx, frequencyText(s.sub.frequencyHz), w - 136, 12, 36, s.sub.enabled ? lcdSub : lcdDim);
            const QRectF box(w - 124, 10, 110, 40);
            ctx.setStroke(lcdMain);
            ctx.setLineWidth(1.5);
            ctx.stroke(box);
            ctx.text(s.sub.mode, box.right() - 8, box.top() + 12, 20, lcdSub, false, Weight::Medium, false, true);
        }
        const double my = s.focusedSub ? 22 : h - 83;
        ctx.moveTo(10, my - 7);
        ctx.lineTo(22, my);
        ctx.lineTo(10, my + 7);
        ctx.closeSubpath();
        ctx.setFill(orange);
        ctx.fillPath();
        return ctx.image();
    }

    static QVector<int> litSegments(QChar c)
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

    /// A readout in slanted seven-segment digits; `right` is the last digit's right edge.
    void segments(Canvas &ctx, const QString &s, double right, double y, double h, const QColor &color)
    {
        const double w = h * 0.62, t = h * 0.145, gap = h * 0.026, digit = h * 0.81, point = h * 0.05, slant = 0.13;
        double total = -(digit - w);
        for (QChar c : s) total += c == '.' ? point : digit;
        double x = right - h * slant - total;
        QPainterPath path;
        for (QChar c : s) {
            const double x0 = x;
            auto pt = [&](double px, double py) { return QPointF(x0 + px + py * slant, y + py); };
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
                const double r = t * 0.5;
                const QPointF m = pt(-(digit - w) * 0.5, r);
                path.addEllipse(QRectF(m.x() - r, m.y() - r, 2 * r, 2 * r));
                x += point;
                continue;
            }
            const double m = h / 2, g = gap, k = t / 2;
            for (int seg : litSegments(c)) {
                switch (seg) {
                case 0: poly({{g, h}, {w - g, h}, {w - t - g, h - t}, {t + g, h - t}}); break;
                case 3: poly({{g, 0}, {w - g, 0}, {w - t - g, t}, {t + g, t}}); break;
                case 6:
                    poly({{k + g, m}, {t + g, m + k}, {w - t - g, m + k}, {w - k - g, m}, {w - t - g, m - k}, {t + g, m - k}});
                    break;
                case 5: poly({{0, h - g}, {t, h - t - g}, {t, m + k + g}, {k, m + g}, {0, m + k * 0.6 + g}}); break;
                case 4: poly({{0, g}, {t, t + g}, {t, m - k - g}, {k, m - g}, {0, m - k * 0.6 - g}}); break;
                case 1: poly({{w, h - g}, {w - t, h - t - g}, {w - t, m + k + g}, {w - k, m + g}, {w, m + k * 0.6 + g}}); break;
                default: poly({{w, g}, {w - t, t + g}, {w - t, m - k - g}, {w - k, m - g}, {w, m - k * 0.6 - g}}); break;
                }
            }
            x += digit;
        }
        ctx.addPath(path);
        ctx.setFill(color);
        ctx.fillPath();
    }

    // MARK: Twin analog meters

    static double sFraction(std::optional<double> dbm) { return meter::sBar(dbm); }
    static double poFraction(std::optional<double> w, double full) { return 0.1 + 0.8 * meter::poBar(w, full); }
    static double alcFraction(std::optional<double> db)
    {
        if (!db || !std::isfinite(*db)) return 0.1;
        return 0.1 + 0.45 * std::clamp((*db + 30) / 30, 0.0, 1.0);
    }

    QImage paintMeters(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        const double w = meterW, h = meterH;
        Canvas &ctx = m_meters;
        ctx.clear(gray(0.02));
        const double gap = 22, faceW = (w - gap) / 2;
        const bool keyed = keyedOf(s);
        const double left = keyed ? poFraction(s.transmit.fwdPowerW, input.fullScaleW)
                                  : (s.main.enabled ? sFraction(s.main.signalDbm) : 0);
        const double right = keyed ? alcFraction(s.transmit.alcDb) : (s.sub.enabled ? sFraction(s.sub.signalDbm) : 0);
        const double targets[2] = {left, right};
        for (int i = 0; i < 2; ++i) {
            const double cur = m_needle[i], target = targets[i];
            m_needle[i] = cur + (target - cur) * (target > cur ? 0.6 : 0.15);
            const QRectF frame(i * (faceW + gap), 0, faceW, h);
            const QRectF glass = frame.adjusted(10, 8, -10, -8);
            ctx.save();
            ctx.addRoundedRect(frame, 12);
            ctx.clip();
            ctx.linearGradient(QPointF(0, 0), QPointF(0, h),
                               {{0, rgb(0.50, 0.49, 0.56)}, {0.12, rgb(0.30, 0.29, 0.34)}, {1, rgb(0.20, 0.20, 0.23)}});
            ctx.restore();
            ctx.save();
            ctx.addRoundedRect(glass, 9);
            ctx.clip();
            meterFace(ctx, glass, i == 1, m_needle[i], keyed, input.fullScaleW);
            ctx.restore();
            ctx.addRoundedRect(glass, 9);
            ctx.setStroke(gray(0.02));
            ctx.setLineWidth(2);
            ctx.strokePath();
        }
        return ctx.image();
    }

    /// The meter legends: the S scale in a heavy italic, the rest in an upright bold.
    void meterText(Canvas &ctx, const QString &t, QPointF p, double size, const QColor &color, bool italic)
    {
        QFont f = Canvas::font(size, italic ? Weight::Heavy : Weight::Bold);
        if (italic) f.setStretch(QFont::Expanded);
        const QFontMetricsF fm(f);
        const double cap = fm.capHeight(), tw = fm.horizontalAdvance(t);
        const double skew = italic ? 0.24 : 0;
        ctx.save();
        ctx.translate(p.x(), p.y() - cap / 2);
        ctx.painter().setTransform(QTransform(1, 0, skew, 1, 0, 0), true);
        ctx.text(t, -tw / 2 - skew * cap / 2, 0, f, color);
        ctx.restore();
    }

    /// One face, in units of a 666 x 280 drawing of the radio's meter (origin top left).
    void meterFace(Canvas &ctx, const QRectF &glass, bool right, double f, bool alongPo, double fullScaleW)
    {
        ctx.setFill(gray(0.008));
        ctx.fill(glass);
        const double k = glass.width() / 666;
        auto P = [&](double x, double y) { return QPointF(glass.left() + x * k, glass.bottom() - y * k); };
        const double cx = 338, cy = 885;
        auto at = [&](double deg, double R) {
            const double a = deg * M_PI / 180;
            return P(cx + std::sin(a) * R, cy - std::cos(a) * R);
        };
        auto arc = [&](double R, double f0, double f1, const QColor &c, double lw) {
            ctx.setStroke(c);
            ctx.setLineWidth(lw * k);
            ctx.setLineCap(Qt::FlatCap);
            ctx.addArc(P(cx, cy), R * k, M_PI / 2 - angleOf(f0) * M_PI / 180, M_PI / 2 - angleOf(f1) * M_PI / 180, true);
            ctx.strokePath();
        };
        auto tick = [&](double fr, double R, double len, const QColor &c = white, double lw = 4) {
            ctx.setStroke(c);
            ctx.setLineWidth(lw * k);
            ctx.setLineCap(Qt::FlatCap);
            ctx.moveTo(at(angleOf(fr), R));
            ctx.lineTo(at(angleOf(fr), R + len));
            ctx.strokePath();
        };
        auto label = [&](const QString &t, double fr, double R, double size, const QColor &c = white, bool italic = false) {
            meterText(ctx, t, at(angleOf(fr), R), size * k, c, italic);
        };
        auto word = [&](const QString &t, double x, double y, double size, const QColor &c = white, bool italic = false) {
            meterText(ctx, t, P(x, y), size * k, c, italic);
        };

        // S: white up to S9, then a fat lilac band to +60 dB.
        const double RS = 800;
        arc(RS, 0, 0.5, white, 6);
        arc(RS + 1, 0.5, 1, meterLilac, 9);
        for (int n = 1; n <= 9; ++n) tick(n / 18.0, RS, n % 2 == 1 ? 18 : 11);
        for (int d = 1; d <= 6; ++d) tick(0.5 + d / 12.0, RS + 4, d % 2 == 0 ? 15 : 9, meterLilac);
        for (int n : {1, 3, 5, 7, 9}) label(QString::number(n), n / 18.0 - 0.012, RS + 33, n == 1 ? 27 : 30, white, true);
        const char *plus[] = {"+20", "+40", "+60"};
        for (int i = 0; i < 3; ++i) label(plus[i], 0.5 + (i + 1) / 6.0 - (i == 2 ? 0.0 : 0.005), RS + 31, 26, meterLilac, true);
        word("S", 55, 70, 38, white, true);
        word("dB", 606, 62, 25, meterLilac, true);

        const double RP = 782;
        arc(RP, 0.01, 0.99, white, 4);
        if (!right) {
            for (int i = 0; i <= 20; ++i)
                tick(0.1 + 0.8 * i / 20.0, RP, i % 4 == 0 ? -13 : -7, white, i % 4 == 0 ? 4 : 3);
            for (int i = 0; i <= 5; ++i) {
                const double wv = fullScaleW * i / 5;
                label(std::round(wv) == wv ? QString::asprintf("%.0f", wv) : QString::asprintf("%.1f", wv),
                      0.1 + 0.8 * i / 5.0, RP - 28, 25);
            }
            word("PO", 62, 158, 25);
            word("W", 606, 158, 25);
            const double RC = 722;
            arc(RC, 0.11, 0.87, white, 4);
            const std::pair<const char *, double> comp[] = {{"0", 0.18}, {"5", 0.34}, {"10", 0.5}, {"15", 0.66}, {"20", 0.82}};
            for (const auto &[t, fr] : comp) {
                tick(fr, RC, 10);
                label(t, fr, RC + 23, 22);
            }
            word("dB", 572, 193, 22);
            word("COMP", 88, 193, 25);
            for (int i = 0; i <= 16; ++i) tick(0.17 + 0.62 * i / 16.0, RC, i % 4 == 0 ? -11 : -6, white, 3);
            const std::pair<const char *, double> id[] = {{"0", 0.17}, {"0.5", 0.325}, {"1", 0.48}, {"1.5", 0.635}, {"2", 0.79}};
            for (const auto &[t, fr] : id) label(t, fr, RC - 24, 22);
            word("A", 541, 217, 22);
            word("ID", 130, 217, 25);
            const double RW = 676;
            arc(RW, 0.17, 0.83, white, 4);
            const std::pair<QString, double> swr[] = {{"1", 0.22}, {"1.5", 0.34}, {"2", 0.42}, {"3", 0.49}, {"5", 0.56}, {"∞", 0.77}};
            for (const auto &[t, fr] : swr) {
                tick(fr, RW, -10);
                label(t, fr, RW - 24, 22);
            }
            for (double fr : {0.25, 0.28, 0.31, 0.36, 0.38, 0.4, 0.44, 0.46}) tick(fr, RW, -6, white, 3);
            word("SWR", 170, 246, 25);
        } else {
            const double RA = 738;
            arc(RA, 0.55, 0.9, white, 4);
            arc(RA, 0.1, 0.55, meterLilac, 12);
            word("ALC", 88, 190, 25);
            const double RV = 696;
            arc(RV, 0.1, 0.9, white, 4);
            for (int i = 0; i <= 16; ++i)
                tick(0.18 + 0.64 * i / 16.0, RV, i % 4 == 0 ? -13 : -7, white, i % 4 == 0 ? 4 : 3);
            const char *vdd[] = {"0", "5", "10", "15", "20"};
            for (int i = 0; i < 5; ++i) label(vdd[i], 0.18 + 0.16 * i, RV - 30, 24);
            word("VDD", 130, 237, 25);
            word("V", 560, 228, 25);
        }

        // The needle turns about a hub just under the window, aimed to cross the scale in use at its reading.
        const QPointF hub(cx, 400);
        const double R = !alongPo ? RS : right ? 738 : RP;
        const double a = angleOf(f) * M_PI / 180;
        const QPointF aim(cx + std::sin(a) * R, cy - std::cos(a) * R);
        const double dx = aim.x() - hub.x(), dy = aim.y() - hub.y(), len = std::max(std::hypot(dx, dy), 1.0);
        const QPointF tip(hub.x() + dx / len * (len + 62), hub.y() + dy / len * (len + 62));
        ctx.setLineCap(Qt::RoundCap);
        ctx.setStroke(gray(0, 0.6));
        ctx.setLineWidth(7 * k);
        ctx.moveTo(P(hub.x() + 6, hub.y() + 6));
        ctx.lineTo(P(tip.x() + 6, tip.y() + 6));
        ctx.strokePath();
        ctx.setStroke(needleRed);
        ctx.setLineWidth(4.5 * k);
        ctx.moveTo(P(hub.x(), hub.y()));
        ctx.lineTo(P(tip.x(), tip.y()));
        ctx.strokePath();
        ctx.setLineCap(Qt::FlatCap);
        const QRectF hubRect(P(hub.x() - 62, 0).x(), P(0, 392).y(), 124 * k, 124 * k);
        ctx.setFill(gray(0.03));
        ctx.setStroke(gray(0.3));
        ctx.setLineWidth(2 * k);
        ctx.addEllipse(hubRect);
        ctx.fillPath();
        ctx.addEllipse(hubRect);
        ctx.strokePath();
    }

    const SpectrumFeed &m_feed;
    Canvas m_main, m_sub, m_meters;
    QVector<QRgb> m_lut;
    QImage m_wf;
    quint64 m_lastSerial = 0;
    QVector<float> m_cols;
    double m_needle[2] = {0, 0};
};
} // namespace

std::unique_ptr<ScreenPainter> makeFTDX9000D(const SpectrumFeed &feed, double scale)
{
    return std::make_unique<FTDX9000DPainter>(feed, scale);
}

} // namespace screens
