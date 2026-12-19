// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The 990 face's screens. Main: a status row, the ivory analog multi-meter (or a vertical bar
// S-meter), clock, the sub receiver's bar S-meter, MAIN and SUB readouts, then the bandscope over
// its waterfall, or five slide-rule dial scales; the side keys' labels down the right edge and
// F1-F7's along the bottom. Sub: the filter scope with the virtual dial, both readouts, large
// digits, or the decode view. Ported from TS990ScreenPainter.swift.
#include "Canvas.h"
#include "MeterScale.h"
#include "Painters.h"
#include "panel/layouts/Layouts.h"

#include <QFontMetricsF>
#include <QLocale>
#include <QRandomGenerator>
#include <QTimeZone>
#include <cmath>

namespace screens {
using panel::ScreenID;
using panel::ScreenView;
using panel::TabEdge;

namespace {
const QColor ivoryTop = rgb(0.97, 0.94, 0.84), ivoryBot = rgb(0.90, 0.86, 0.73), inkC = rgb(0.10, 0.09, 0.08),
             red = rgb(0.90, 0.18, 0.16), needleRed = rgb(0.93, 0.30, 0.30), blue = rgb(0.25, 0.62, 1.0),
             green = rgb(0.20, 0.75, 0.30), yellow = rgb(1, 0.85, 0.1), white = gray(1), grayC = gray(0.45),
             black = gray(0);

enum class Align { Left, Center, Right };

class TS990Painter : public ScreenPainter {
public:
    static constexpr int W = panel::TS990::mainW, H = panel::TS990::mainH;
    static constexpr int subW = panel::TS990::subW, subH = panel::TS990::subH;
    static constexpr int sideW = 116, wfCols = 512, wfRows = 126;

    TS990Painter(const SpectrumFeed &feed, double scale) : m_feed(feed), m_main(W, H, scale), m_sub(subW, subH, scale)
    {
        m_wf = QImage(wfCols, wfRows, QImage::Format_RGB32);
        m_wf.fill(rgb(0, 0, 0.12));
        m_lut = ramp({rgb(0, 0, 0.12), rgb(0.02, 0.15, 0.85), rgb(0.05, 0.75, 0.95), rgb(0.25, 0.95, 0.3), rgb(1, 1, 0.2)});
        // Dark stippled gray, like the ground behind the radio's dial drum. Seeded, so it never shimmers.
        m_stipple = QImage(256, 256, QImage::Format_RGB32);
        QRandomGenerator rng(0x990);
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x) {
                const int v = 18 + int(rng.generateDouble() * 34);
                m_stipple.setPixel(x, y, qRgb(v, v, v));
            }
    }

    QImage paint(ScreenID screen, const ScreenInput &input) override
    {
        pullWaterfall(input.snapshot);
        if (screen == ScreenID::Main) return paintMain(input);
        if (screen == ScreenID::Sub) return paintSub(input);
        return {};
    }

private:
    double text(Canvas &ctx, const QString &s, double x, double y, double size, const QColor &color, bool mono = false,
                Weight w = Weight::Regular, Align a = Align::Left, bool condensed = false)
    {
        QFont f = Canvas::font(size, w, mono);
        if (condensed) f.setStretch(QFont::SemiCondensed);
        const double width = ctx.textWidth(s, f);
        ctx.text(s, x, y, f, color, a == Align::Center, a == Align::Right);
        return width;
    }

    void bigFreq(Canvas &ctx, qint64 hz, double right, double y, double size, bool dim = false)
    {
        const QString s = frequencyText(hz);
        const double lastW = text(ctx, s.right(1), right, y, size, grayC, true, Weight::Medium, Align::Right);
        text(ctx, s.left(s.size() - 1), right - lastW, y, size, dim ? gray(0.6) : white, true, Weight::Medium, Align::Right);
    }

    void tag(Canvas &ctx, const QString &s, double x, double y, double w, double h, std::optional<QColor> fill,
             const QColor &edge, const QColor &ink, double size)
    {
        const QRectF r(x, y, w, h);
        if (fill) {
            ctx.setFill(*fill);
            ctx.fill(r);
        }
        ctx.setStroke(edge);
        ctx.setLineWidth(1.2);
        ctx.stroke(r.adjusted(0.6, 0.6, -0.6, -0.6));
        text(ctx, s, r.center().x(), r.y() + (h - size * 0.72) / 2, size, ink, false, Weight::Semibold, Align::Center);
    }

    void badge(Canvas &ctx, const QString &s, double x, double top, double w, const QColor &fill, const QColor &ink,
               double screenH, bool round = false)
    {
        const QRectF r(x, screenH - top - 15, w, 15);
        ctx.addRoundedRect(r, round ? 5 : 1.5);
        ctx.setFill(fill);
        ctx.fillPath();
        text(ctx, s, r.center().x(), r.y() + 3.5, 11, ink, false, Weight::Bold, Align::Center);
    }

    static double sFraction(std::optional<double> dbm)
    {
        if (!dbm || !std::isfinite(*dbm)) return 0;
        static const double pts[][2] = {{-127, 0}, {-121, 0.06}, {-109, 0.17}, {-97, 0.29}, {-85, 0.42},
                                        {-73, 0.55}, {-53, 0.70}, {-33, 0.85}, {-13, 1.0}};
        if (*dbm <= pts[0][0]) return 0;
        for (int i = 1; i < 9; ++i)
            if (*dbm <= pts[i][0])
                return pts[i - 1][1] + (pts[i][1] - pts[i - 1][1]) * (*dbm - pts[i - 1][0]) / (pts[i][0] - pts[i - 1][0]);
        return 1;
    }

    void advanceNeedle(double target)
    {
        m_needle += (target - m_needle) * (target > m_needle ? 0.55 : 0.18);
        if (m_needle >= m_peak) {
            m_peak = m_needle;
            m_peakAge = 0;
        } else if (++m_peakAge > 20) {
            m_peak = std::max(m_needle, m_peak - 0.012);
        }
    }

    void analogMeter(Canvas &ctx, const QRectF &box, double level, double peak, double fullScaleW)
    {
        ctx.save();
        ctx.addRoundedRect(box, 3);
        ctx.clip();
        ctx.linearGradient(QPointF(box.center().x(), box.bottom()), QPointF(box.center().x(), box.top()),
                           {{0, ivoryTop}, {1, ivoryBot}});
        ctx.radialGradient(box.center(), 0, box.width() * 0.62, {{0, gray(0, 0)}, {0.6, gray(0, 0)}, {1, gray(0, 0.16)}});
        ctx.translate(box.center().x(), box.center().y() - 3);
        ctx.scaleBy(0.8, 0.8);
        ctx.translate(-box.center().x(), -box.center().y());
        const QPointF pivot(box.center().x() + 4, box.bottom() - 15 - 250);
        const double span = 0.40;
        auto ang = [&](double f) { return M_PI / 2 + span - 2 * span * f; };
        auto pt = [&](double f, double r) { return QPointF(pivot.x() + std::cos(ang(f)) * r, pivot.y() + std::sin(ang(f)) * r); };
        auto arc = [&](double r, double f0, double f1, const QColor &c, double w) {
            ctx.setStroke(c);
            ctx.setLineWidth(w);
            ctx.setLineCap(Qt::FlatCap);
            ctx.addArc(pivot, r, ang(f0), ang(f1), true);
            ctx.strokePath();
        };
        auto tick = [&](double f, double r, double len, const QColor &c, double w = 1.1) {
            ctx.setStroke(c);
            ctx.setLineWidth(w);
            ctx.moveTo(pt(f, r));
            ctx.lineTo(pt(f, r + len));
            ctx.strokePath();
        };
        auto num = [&](const QString &s, double f, double r, const QColor &c, double size = 11.5) {
            const QPointF p = pt(f, r);
            text(ctx, s, p.x(), p.y() - size * 0.35, size, c, false, Weight::Medium, Align::Center, true);
        };
        const double rS = 250, rP = 235, rW = 221, rI = 208, rC = 196;
        arc(rS, 0.02, 0.55, inkC, 1.6);
        arc(rS + 1.5, 0.55, 1.0, red, 3.2);
        const std::pair<QString, double> sMarks[] = {{"1", 0.06}, {"3", 0.17}, {"5", 0.29}, {"7", 0.42}, {"9", 0.55},
                                                     {"+20", 0.70}, {"+40", 0.85}, {"+60dB", 1.0}};
        for (int i = 0; i <= 20; ++i) {
            const double f = i <= 16 ? i * 0.0306 + 0.06 - 0.0612 : 0.55 + (i - 16) * 0.1125;
            if (f < 0.02 || f > 1.0) continue;
            tick(f, rS, i % 2 == 0 || i > 16 ? 6 : 3.5, f > 0.56 ? red : inkC);
        }
        for (const auto &[s, f] : sMarks) {
            tick(f, rS, 8, f > 0.56 ? red : inkC, 1.6);
            num(s, f + (s == "+60dB" ? -0.03 : 0), rS + 16, f > 0.56 ? red : inkC, s.startsWith('+') ? 11 : 12.5);
        }
        arc(rP, 0.0, 1.0, inkC, 1.3);
        for (int i = 0; i <= 5; ++i) {
            const double f = i / 5.0, w = fullScaleW * i / 5;
            tick(f, rP, 5, inkC, 1.3);
            num(QString::number(w, 'g') + (i == 5 ? "W" : ""), f + (i == 5 ? 0.01 : 0), rP + 8, inkC, 9.5);
        }
        for (int i = 0; i <= 20; ++i) tick(i / 20.0, rP, 2.5, inkC, 0.8);
        arc(rW, 0.04, 0.93, inkC, 1.3);
        const std::pair<QString, double> swr[] = {{"1", 0.04}, {"1.5", 0.22}, {"2", 0.40}, {"3", 0.60}, {"∞", 0.93}};
        for (const auto &[s, f] : swr) {
            tick(f, rW, 5, inkC, 1.3);
            num(s, f, rW + 7.5, inkC, 9.5);
        }
        arc(rI, 0.08, 0.88, inkC, 1.3);
        const std::pair<QString, double> id[] = {{"0", 0.08}, {"1", 0.35}, {"2", 0.62}, {"3A", 0.88}};
        for (const auto &[s, f] : id) {
            tick(f, rI, 5, inkC, 1.3);
            num(s, f, rI + 7.5, inkC, 9.5);
        }
        arc(rC, 0.10, 0.62, inkC, 1.3);
        const std::pair<QString, double> comp[] = {{"0", 0.10}, {"10", 0.36}, {"20", 0.62}};
        for (const auto &[s, f] : comp) {
            tick(f, rC, 5, inkC, 1.3);
            num(s, f, rC + 7.5, inkC, 9.5);
        }
        num("dB", 0.80, rC + 8, inkC, 9.5);
        arc(rC - 6, 0.12, 0.40, red, 3.5);
        num("ALC", 0.27, rC - 15, red, 10);
        arc(rC - 6, 0.55, 0.78, inkC, 1.1);
        const std::pair<QString, double> vd[] = {{"12", 0.57}, {"14V", 0.74}};
        for (const auto &[s, f] : vd) {
            tick(f, rC - 6, -4, inkC);
            num(s, f, rC - 15, inkC, 9.5);
        }
        num("Vd", 0.90, rC - 15, inkC, 9.5);
        const std::tuple<QString, double, double> names[] = {{"S", rS, -2}, {"PO", rP, -4}, {"SWR", rW, -6}, {"Id", rI, -2}, {"COMP", rC, -10}};
        for (const auto &[s, r, dx] : names) {
            const QPointF p = pt(0, r);
            text(ctx, s, p.x() - 6 + dx, p.y() - 4, 11.5, inkC, false, Weight::Medium, Align::Right, true);
        }
        auto needleLine = [&](double v, const QColor &c, double w) {
            const double f = std::clamp(v, 0.0, 1.04);
            ctx.setStroke(c);
            ctx.setLineWidth(w);
            ctx.setLineCap(Qt::RoundCap);
            ctx.moveTo(pt(f, 150));
            ctx.lineTo(pt(f, rS + 10));
            ctx.strokePath();
        };
        needleLine(peak, rgb(0.93, 0.30, 0.30, 0.28), 2.2);
        ctx.save();
        ctx.translate(1.2, -1.2);
        needleLine(level, gray(0, 0.18), 2.4);
        ctx.restore();
        needleLine(level, needleRed, 2.0);
        ctx.setLineCap(Qt::FlatCap);
        ctx.restore();
    }

    void barSMeter(Canvas &ctx, const QRectF &r, double level, double peak)
    {
        const int segs = 30;
        const double gap = 1.2, sh = (r.height() - 14) / segs, colX = r.x() + 4, colW = 20;
        const int lit = int(segs * level);
        for (int i = 0; i < segs; ++i) {
            ctx.setFill(i < lit ? gray(0.96) : gray(0.16));
            ctx.fill(QRectF(colX, r.y() + i * sh, colW, sh - gap));
        }
        const int pk = int(segs * peak);
        ctx.setFill(red);
        ctx.fill(QRectF(colX - 2, r.y() + std::max(pk - 1, 0) * sh, colW + 4, sh - gap));
        text(ctx, "S", colX + colW + 4, r.bottom() - 10, 10, white, false, Weight::Bold);
        text(ctx, "dB", colX + colW + 14, r.bottom() - 10, 9, white, false, Weight::Bold);
        const std::pair<QString, double> marks[] = {{"0", 0.0}, {"3", 0.17}, {"5", 0.29}, {"7", 0.42}, {"9", 0.55}, {"+20", 0.70}, {"+40", 0.85}};
        for (const auto &[s, f] : marks) {
            const double yy = r.y() + f * (r.height() - 14);
            ctx.setStroke(white);
            ctx.setLineWidth(1);
            ctx.moveTo(colX + colW + 1, yy + 1);
            ctx.lineTo(colX + colW + 5, yy + 1);
            ctx.strokePath();
            text(ctx, s, colX + colW + 7, yy - 2, 10, f > 0.56 ? red : white, false, Weight::Semibold, Align::Left, true);
        }
    }

    void hBarMeter(Canvas &ctx, double bx, double bw, double top, double level)
    {
        text(ctx, "S", bx - 4, top, 11, white, false, Weight::Bold);
        const std::pair<QString, double> marks[] = {{"1", 0.06}, {"3", 0.17}, {"5", 0.29}, {"7", 0.42}, {"9", 0.55}, {"+20", 0.70}, {"+40", 0.85}, {"+60dB", 0.98}};
        for (const auto &[s, f] : marks)
            text(ctx, s, bx + 8 + f * (bw - 16), top, 9.5, f > 0.56 ? red : white, false, Weight::Medium, Align::Center, true);
        const int segs = 30, lit = int(segs * level);
        for (int i = 0; i < segs; ++i) {
            const double x = bx + 8 + i * (bw - 16) / segs;
            ctx.setFill(i < lit ? rgb(0.35, 0.85, 1) : gray(0.18));
            ctx.fill(QRectF(x, top - 12, (bw - 16) / segs - 1.5, 6));
        }
    }

    void dialScales(Canvas &ctx, const QRectF &r, qint64 mainHz)
    {
        struct Band { QString name; double lo, hi; QVector<double> marks; };
        const Band bands[] = {
            {"30 - 60 MEGACYCLES", 30, 60, {30, 34, 38, 42, 46, 50, 54, 60}},
            {"15 - 30 MEGACYCLES", 15, 30, {15, 16, 18, 20, 22, 24, 26, 28, 30}},
            {"4.8 - 15 MEGACYCLES", 4.8, 15, {4.8, 5.0, 5.5, 6.0, 7.0, 8.0, 9.0, 10, 11, 12, 13, 14, 15}},
            {"1.6 - 4.8 MEGACYCLES", 1.6, 4.8, {1.6, 1.8, 2.0, 2.4, 2.8, 3.2, 3.6, 4.0, 4.4, 4.8}},
            {".03 - 1.6 MEGACYCLES", 0.03, 1.6, {0.1, 0.2, 0.4, 0.6, 0.8, 1.0, 1.2, 1.4, 1.6}},
        };
        const double rowH = r.height() / 5, x0 = r.x() + 8, x1 = r.right() - 10;
        for (int i = 0; i < 5; ++i) {
            const Band &b = bands[i];
            const double base = r.bottom() - (i + 1) * rowH + rowH * 0.32;
            text(ctx, b.name, x0, base + rowH * 0.42, 9.5, white, false, Weight::Semibold);
            ctx.setStroke(gray(0.95));
            ctx.setLineWidth(1.2);
            ctx.moveTo(x0, base);
            ctx.lineTo(x1, base);
            ctx.strokePath();
            auto xf = [&](double mhz) {
                return x0 + (std::log(std::max(mhz, b.lo)) - std::log(b.lo)) / (std::log(b.hi) - std::log(b.lo)) * (x1 - x0);
            };
            for (int k = 0; k <= 40; ++k) {
                const double mhz = std::exp(std::log(b.lo) + (std::log(b.hi) - std::log(b.lo)) * k / 40);
                ctx.setLineWidth(0.8);
                ctx.moveTo(xf(mhz), base);
                ctx.lineTo(xf(mhz), base + (k % 5 == 0 ? 6 : 3.5));
                ctx.strokePath();
            }
            for (double m : b.marks) {
                ctx.setLineWidth(1.3);
                ctx.moveTo(xf(m), base);
                ctx.lineTo(xf(m), base + 9);
                ctx.strokePath();
                text(ctx, QString::number(m, 'f', m < 1 ? 2 : 1), xf(m), base - 11, 9, white, false, Weight::Medium,
                     Align::Center, true);
            }
            const double mhz = mainHz / 1e6;
            if (mhz >= b.lo && mhz <= b.hi) {
                ctx.setStroke(yellow);
                ctx.setLineWidth(2);
                ctx.moveTo(xf(mhz), base - 1);
                ctx.lineTo(xf(mhz), base + 13);
                ctx.strokePath();
            }
            ctx.setStroke(gray(0.95));
        }
    }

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
            hi = f + 50;
        }
        pushRow(m_wf, *row, 0, int(row->size()), lo, hi, m_lut);
    }

    static QString kHzText(double hz)
    {
        if (hz >= 1000) return std::fmod(hz, 1000) == 0 ? QString("%1kHz").arg(int(hz / 1000)) : QString::asprintf("%.1fkHz", hz / 1000);
        return QString("%1Hz").arg(int(hz));
    }
    static QString agcText(const QString &a)
    {
        if (a == "Off") return "AGC OFF";
        if (a == "Fast") return "AGC-F";
        if (a == "Slow") return "AGC-S";
        return "AGC-M";
    }
    static QString offsetText(const Receiver &r)
    {
        const int hz = r.xitEnabled && !r.ritEnabled ? r.xitOffsetHz : r.ritOffsetHz;
        return hz == 0 ? "0.000" : QString::asprintf("%+.3f", hz / 1000.0);
    }
    static QString bandName(qint64 hz)
    {
        const double m = hz / 1e6;
        const std::pair<double, const char *> bands[] = {{2.0, "1.8"}, {4.0, "3.5"}, {5.5, "5"}, {7.3, "7"}, {10.2, "10"},
                                                        {14.4, "14"}, {18.2, "18"}, {21.5, "21"}, {25.0, "24"}, {30, "28"}};
        for (const auto &[top, name] : bands)
            if (m <= top) return name;
        return "50";
    }

    void rxTx(Canvas &ctx, const Receiver &r, const Snapshot &s, double x, double yRx, double xTx, double yTx)
    {
        const bool rxOn = r.enabled && !s.audio.muted && s.phase != Phase::Disconnected;
        tag(ctx, "RX", x, yRx, 24, 14, rxOn ? std::optional(green) : std::nullopt, rxOn ? green : grayC, rxOn ? black : grayC, 10.5);
        tag(ctx, "TX", xTx, yTx, 24, 14, gray(0.45), gray(0.45), gray(0.1), 10.5);
    }

    QImage paintMain(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        Canvas &ctx = m_main;
        auto y = [](double top) { return H - top; };
        ctx.clear(black);
        const double usable = W - sideW, half = usable / 2;
        const bool bar = input.mainView == ScreenView::BarMeterScope;
        advanceNeedle(sFraction(s.main.enabled ? s.main.signalDbm : std::nullopt));

        double areaTop = 178;
        if (bar) {
            areaTop = 156;
            for (int p = 0; p < 2; ++p) {
                const Receiver &r = p == 0 ? s.main : s.sub;
                const double x = p * half + (p == 0 ? 6 : 4);
                badge(ctx, p == 0 ? "MAIN" : "SUB", x, 4, p == 0 ? 40 : 34, p == 0 ? red : yellow, p == 0 ? white : black, H);
                badge(ctx, bandName(r.frequencyHz), x + 44, 4, 34, grayC, white, H);
                text(ctx, r.mode, x + 84, y(19), 16, r.enabled ? white : grayC, false, Weight::Medium);
                text(ctx, "VFO", x + 132, y(18), 11, white);
                badge(ctx, p == 0 ? "A" : "B", (p == 0 ? half : usable) - 26, 4, 16, green, black, H, true);
            }
            barSMeter(ctx, QRectF(4, y(150), 60, 126), m_needle, m_peak);
            const double fx = 74, colW = (usable - fx) / 2;
            for (int i = 0; i < 2; ++i) {
                const Receiver &r = i == 0 ? s.main : s.sub;
                const double left = fx + i * colW, right = left + colW - 8;
                bigFreq(ctx, r.frequencyHz, right, y(70), 34, !r.enabled);
                rxTx(ctx, r, s, left, y(96), left + 30, y(96));
                text(ctx, agcText(r.agc), left + 62, y(93), 11, white, false, Weight::Medium);
                text(ctx, offsetText(r), right, y(93), 13, gray(0.85), true, Weight::Regular, Align::Right);
            }
            eqRow(ctx, s, y(124), {74, 160, 246});
        } else {
            auto statusRow = [&](double x) {
                text(ctx, "▼", x, y(13), 10, white, false, Weight::Bold);
                tag(ctx, "1", x + 11, y(14), 10, 11, std::nullopt, white, white, 8.5);
                text(ctx, "P.AMP", x + 28, y(13), 10.5, s.frontEnd.lnaDb > 0 ? white : grayC, false, Weight::Semibold);
                text(ctx, "NR", x + 68, y(13), 10.5, grayC, false, Weight::Semibold);
                tag(ctx, "1", x + 86, y(14), 10, 11, std::nullopt, grayC, grayC, 8.5);
            };
            statusRow(8);
            text(ctx, QString("%1%").arg(s.transmit.drivePct), half, y(14), 12, white, false, Weight::Semibold, Align::Center);
            analogMeter(ctx, QRectF(6, y(126), 236, 108), m_needle, m_peak, input.fullScaleW);
            const QDateTime now = QDateTime::currentDateTime();
            text(ctx, QLocale::c().toString(now, "MMM/dd/''yy").toUpper(), 252, y(36), 12, blue, false, Weight::Medium);
            text(ctx, now.toString("HH:mm") + " " + now.toUTC().toString("HH:mm") + "U", 252, y(52), 12, blue, false, Weight::Medium);
            text(ctx, offsetText(s.focused()), 356, y(84), 26, gray(0.6), true, Weight::Regular, Align::Right);
            const double bx = 386;
            statusRow(bx - 4);
            hBarMeter(ctx, bx, usable - bx - 8, y(34), s.sub.enabled ? sFraction(s.sub.signalDbm) : 0);
            tag(ctx, "D.VOX", 250, y(112), 42, 15, std::nullopt, white, white, 10);
            text(ctx, "▶OFF", 296, y(109), 10.5, white, false, Weight::Semibold);
            tag(ctx, "RXEQ", bx, y(112), 38, 15, std::nullopt, white, white, 10);
            text(ctx, "▶OFF", bx + 42, y(109), 10.5, white, false, Weight::Semibold);
            tag(ctx, "TXEQ", bx + 96, y(112), 38, 15, std::nullopt, white, white, 10);
            text(ctx, "▶OFF", bx + 138, y(109), 10.5, white, false, Weight::Semibold);
            for (int p = 0; p < 2; ++p) {
                const Receiver &r = p == 0 ? s.main : s.sub;
                const double x = p == 0 ? 8 : 318, right = p == 0 ? 300 : usable - 6;
                text(ctx, r.mode, x, y(140), 15, r.enabled ? white : grayC, false, Weight::Medium);
                tag(ctx, p == 0 ? "A" : "B", x + 38, y(141), 16, 12, green, green, black, 9.5);
                text(ctx, agcText(r.agc), x + 58, y(139), 11, white, false, Weight::Medium);
                rxTx(ctx, r, s, x, y(156), x, y(171));
                text(ctx, "VFO", x + 32, y(154), 12, white);
                bigFreq(ctx, r.frequencyHz, right, y(163), 28, !r.enabled);
                text(ctx, bandName(r.frequencyHz), right, y(176), 8.5, white, false, Weight::Medium, Align::Right);
            }
        }

        if (input.mainView == ScreenView::DialScale)
            dialScales(ctx, QRectF(4, y(424), usable - 8, 424 - areaTop), s.main.frequencyHz);
        else
            scope(ctx, s, areaTop, usable, bar);

        const QColor keyFill = gray(0.13), keyLitFill = gray(0.24), keyEdge = gray(0.36);
        auto flip = [](const QRectF &r) { return QRectF(r.x(), H - r.bottom(), r.width(), r.height()); };
        for (int i = 0; i < input.rightTabs.size(); ++i) {
            const TabFace &t = input.rightTabs[i];
            const QRectF r = flip(panel::tabRect("ts990", ScreenID::Main, TabEdge::Right, i, int(input.rightTabs.size())));
            ctx.setFill(t.lit ? keyLitFill : keyFill);
            ctx.fill(r);
            ctx.setStroke(keyEdge);
            ctx.setLineWidth(1);
            ctx.stroke(r.adjusted(0.5, 0.5, -0.5, -0.5));
            text(ctx, t.title, r.x() + 8, r.center().y() + 4, 15, white, false, Weight::Bold);
            text(ctx, t.value.value_or(t.lit ? "ON" : "OFF"), r.x() + 8, r.center().y() - 17, 15, white, false, Weight::Bold);
        }
        for (int i = 0; i < input.bottomTabs.size(); ++i) {
            const TabFace &t = input.bottomTabs[i];
            const QRectF r = flip(panel::tabRect("ts990", ScreenID::Main, TabEdge::Bottom, i, int(input.bottomTabs.size())));
            ctx.setFill(t.lit ? keyLitFill : keyFill);
            ctx.fill(r);
            ctx.setStroke(keyEdge);
            ctx.setLineWidth(1);
            ctx.stroke(r.adjusted(0.5, 0.5, -0.5, -0.5));
            text(ctx, t.title, r.center().x(), r.y() + 14, 10.5, white, false, Weight::Bold, Align::Center);
            text(ctx, t.value.value_or(t.lit ? "ON" : "OFF"), r.center().x(), r.y() + 3, 10.5, yellow, false, Weight::Bold,
                 Align::Center);
        }
        if (input.note) {
            const QRectF r(usable / 2 - 130, y(275), 260, 54);
            ctx.setFill(gray(0.05, 0.92));
            ctx.fill(r);
            ctx.setStroke(keyEdge);
            ctx.setLineWidth(1);
            ctx.stroke(r);
            text(ctx, input.note->title, r.center().x(), r.bottom() - 20, 13, white, false, Weight::Medium, Align::Center);
            text(ctx, input.note->value, r.center().x(), r.y() + 10, 20, yellow, false, Weight::Semibold, Align::Center);
        }
        return ctx.image();
    }

    void eqRow(Canvas &ctx, const Snapshot &, double y, std::initializer_list<double> xs)
    {
        const QString names[] = {"D.VOX", "RXEQ", "TXEQ"};
        int i = 0;
        for (double x : xs) {
            tag(ctx, names[i++], x, y, 40, 15, std::nullopt, gray(0.9), white, 10);
            text(ctx, "▸OFF", x + 44, y + 3, 10.5, white, false, Weight::Semibold);
        }
    }

    void scope(Canvas &ctx, const Snapshot &s, double hTop, double usable, bool royal)
    {
        auto y = [](double t) { return H - t; };
        const double hy = y(hTop + 13);
        ctx.setFill(gray(0.22));
        ctx.fill(QRectF(4, hy, usable - 8, 13));
        auto box = [&](const QString &t, double x, double w, std::optional<QColor> fill, const QColor &ink) {
            const QRectF r(x, hy + 1, w, 11);
            if (fill) {
                ctx.setFill(*fill);
                ctx.fill(r);
            }
            ctx.setStroke(gray(0.85));
            ctx.setLineWidth(0.8);
            ctx.stroke(r.adjusted(0.4, 0.4, -0.4, -0.4));
            text(ctx, t, r.center().x(), r.y() + 2.2, 9.5, ink, false, Weight::Bold, Align::Center);
        };
        box("MAIN", 6, 34, std::nullopt, white);
        box(s.session.ctunEnabled ? "FIXED MODE" : "CENTER MODE", 44, 74, std::nullopt, white);
        const std::pair<QString, QColor> marks[] = {{"M", white}, {"T", red}, {"S", yellow}};
        for (int i = 0; i < 3; ++i) {
            const double x = 126 + i * 19;
            ctx.setFill(marks[i].second);
            ctx.moveTo(x, hy + 10);
            ctx.lineTo(x + 7, hy + 10);
            ctx.lineTo(x + 3.5, hy + 3.5);
            ctx.fillPath();
            text(ctx, marks[i].first, x + 8, hy + 3.5, 7.5, marks[i].second, false, Weight::Bold);
        }
        const int step = s.display.wheelStepHz;
        text(ctx, QString("Bandscope   STEP %1").arg(step >= 1000 ? QString("%1k").arg(step / 1000.0) : QString::number(step)),
             usable / 2 + 10, hy + 2.6, 10.5, rgb(1, 0.85, 0.3), false, Weight::Semibold, Align::Center);
        const double spanHz = double(s.display.spanHighHz - s.display.spanLowHz);
        text(ctx, "SPAN " + kHzText(spanHz), usable - 76, hy + 2.6, 10.5, white, false, Weight::Semibold, Align::Right);
        const int lna = s.frontEnd.lnaDb;
        box(QString("LNA: %1%2dB").arg(lna > 0 ? "+" : "").arg(lna), usable - 70, 62, gray(0.82), black);
        text(ctx, frequencyText(s.display.spanLowHz), 6, y(hTop + 24), 11, white, false, Weight::Medium);
        text(ctx, frequencyText(s.display.spanHighHz), usable - 6, y(hTop + 24), 11, white, false, Weight::Medium, Align::Right);

        const double sTop = y(hTop + 27), sBot = y(296), pxl = 4, pw = usable - 8;
        ctx.setStroke(gray(0.40));
        ctx.setLineWidth(0.6);
        for (int i = 0; i <= 6; ++i) {
            const double yy = sBot + i * (sTop - sBot) / 6;
            ctx.moveTo(pxl, yy);
            ctx.lineTo(pxl + pw, yy);
        }
        for (int i = 0; i <= 10; ++i) {
            const double xx = pxl + i * pw / 10;
            ctx.moveTo(xx, sBot);
            ctx.lineTo(xx, sTop);
        }
        ctx.strokePath();
        const double lo = double(s.display.spanLowHz), hi = double(s.display.spanHighHz);
        auto xHz = [&](qint64 hz) { return hi > lo ? pxl + pw * ((double(hz) - lo) / (hi - lo)) : pxl + pw / 2; };
        const double a = std::max(xHz(s.display.mainPassLow), pxl), b = std::min(xHz(s.display.mainPassHigh), pxl + pw);
        if (b > a) {
            ctx.setFill(rgb(0.5, 0.55, 0.9, 0.22));
            ctx.fill(QRectF(a, sBot, b - a, sTop - sBot));
        }
        if (const auto *bins = m_feed.spectrum()) {
            const int n = int(pw);
            QVector<float> c(n);
            for (int x = 0; x < n; ++x) {
                const int l = int(bins->size()) * x / n, h = std::max(l + 1, int(bins->size()) * (x + 1) / n);
                float v = -300;
                for (int j = l; j < std::min<int>(h, int(bins->size())); ++j) v = std::max(v, (*bins)[j]);
                c[x] = v;
            }
            float f, t;
            const auto &r = s.display.dbRange;
            if (!r.autoRange && r.ceiling > r.floor) {
                f = float(r.floor);
                t = float(r.ceiling);
            } else {
                const float nf = noiseFloor(c);
                f = nf - 10;
                t = nf + 70;
            }
            text(ctx, QString("Grid/div %1,%2dB").arg(kHzText(spanHz / 10)).arg(int(std::round((t - f) / 6))), usable - 8,
                 sTop - 24, 10.5, white, false, Weight::Regular, Align::Right);
            QPainterPath path, trace;
            path.moveTo(pxl, sBot);
            for (int x = 0; x < n; ++x) {
                const double v = std::clamp((c[x] - f) / (t - f), 0.0f, 1.0f);
                const QPointF p(pxl + x + 0.5, sBot + v * (sTop - sBot));
                path.lineTo(p);
                if (x == 0) trace.moveTo(p);
                else trace.lineTo(p);
            }
            path.lineTo(pxl + pw, sBot);
            if (royal) {
                ctx.addPath(path);
                ctx.setFill(rgb(0.12, 0.22, 0.85));
                ctx.fillPath();
            } else {
                ctx.save();
                ctx.addPath(path);
                ctx.clip();
                ctx.linearGradient(QPointF(0, sBot), QPointF(0, sTop),
                                   {{0, rgb(0.05, 0.08, 0.32)}, {0.35, rgb(0.55, 0.58, 0.70)}, {1, gray(0.93)}});
                ctx.restore();
            }
            ctx.addPath(trace);
            ctx.setStroke(white);
            ctx.setLineWidth(1);
            ctx.strokePath();
        }
        const double cx = xHz(s.display.mainCarrierHz);
        if (cx >= pxl && cx <= pxl + pw) {
            ctx.setStroke(white);
            ctx.setLineWidth(1);
            ctx.moveTo(cx, sBot);
            ctx.lineTo(cx, sTop);
            ctx.strokePath();
            ctx.setFill(white);
            ctx.moveTo(cx - 6, sTop + 1);
            ctx.lineTo(cx + 6, sTop + 1);
            ctx.lineTo(cx, sTop - 8);
            ctx.fillPath();
            text(ctx, "M", cx, sTop - 6, 6.5, black, false, Weight::Bold, Align::Center);
        }
        ctx.draw(m_wf, QRectF(pxl, y(424), pw, 424 - 298));
        ctx.setFill(gray(0, 0.55));
        ctx.fill(QRectF(pxl, y(424), pw, 14));
        for (int i = 0; i <= 10; ++i) {
            const qint64 hz = s.display.spanLowHz + (s.display.spanHighHz - s.display.spanLowHz) * i / 10;
            const double off = double(hz - s.display.mainCarrierHz) / 1000, xx = pxl + i * pw / 10;
            const Align al = i == 0 ? Align::Left : i == 10 ? Align::Right : Align::Center;
            text(ctx, std::abs(off) < 0.05 ? "0" : QString::asprintf("%+.0f", off), i == 0 ? pxl + 2 : i == 10 ? pxl + pw - 2 : xx,
                 y(424) + 2, 10.5, white, false, Weight::Medium, al);
        }
    }

    QImage paintSub(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        const double w = subW, h = subH;
        Canvas &ctx = m_sub;
        auto y = [&](double top) { return h - top; };
        ctx.clear(black);
        const Receiver &r = s.focused();
        const int lc = s.filter.rxLowHz, bw = r.filterHz, hc = lc + bw;

        auto filterScope = [&](double top, double height) {
            const QRectF fs(8, y(top + height), w - 16, height - 26);
            text(ctx, QString("LC: %1").arg(lc), 12, y(top + 16), 13, white, false, Weight::Medium);
            text(ctx, QString("BW:%1").arg(bw), w / 2, y(top + 16), 13, white, false, Weight::Medium, Align::Center);
            text(ctx, QString("HC:%1").arg(hc), w - 12, y(top + 16), 13, white, false, Weight::Medium, Align::Right);
            ctx.setStroke(gray(0.6));
            ctx.setLineWidth(1);
            ctx.stroke(fs);
            const double bl = fs.y() + 4, tp = fs.bottom() - 8, l0 = fs.x() + 22, l1 = fs.x() + 40, r1 = fs.right() - 40,
                         r0 = fs.right() - 22;
            if (const auto *bins = m_feed.spectrum()) {
                const double lo = double(s.display.spanLowHz), hi = double(s.display.spanHighHz);
                const float floor = noiseFloor(*bins);
                QPainterPath sp;
                sp.moveTo(l0, bl);
                const int n = 120;
                for (int i = 0; i <= n; ++i) {
                    const double xx = l0 + i * (r0 - l0) / n;
                    const double edge = std::clamp(std::min((xx - l0) / (l1 - l0), (r0 - xx) / (r0 - r1)), 0.0, 1.0);
                    const double hz = double(s.display.mainPassLow) + double(s.display.mainPassHigh - s.display.mainPassLow) * i / n;
                    const int bin = hi > lo ? int((hz - lo) / (hi - lo) * bins->size()) : 0;
                    const double v = bin >= 0 && bin < bins->size() ? std::clamp(((*bins)[bin] - floor + 6) / 50.0, 0.05, 1.0) : 0.05;
                    sp.lineTo(xx, bl + v * edge * (tp - bl));
                }
                sp.lineTo(r0, bl);
                sp.closeSubpath();
                ctx.save();
                ctx.addPath(sp);
                ctx.clip();
                ctx.linearGradient(QPointF(0, bl), QPointF(0, tp),
                                   {{0, rgb(0.10, 0.22, 0.85)}, {0.55, rgb(0.45, 0.65, 1)}, {1, rgb(0.92, 0.96, 1)}});
                ctx.restore();
            }
            ctx.setStroke(gray(0.95));
            ctx.setLineWidth(1.3);
            ctx.moveTo(fs.x() + 4, bl);
            ctx.lineTo(l0, bl);
            ctx.lineTo(l1, tp);
            ctx.lineTo(r1, tp);
            ctx.lineTo(r0, bl);
            ctx.lineTo(fs.right() - 4, bl);
            ctx.strokePath();
            ctx.setStroke(gray(0.85));
            ctx.setLineWidth(0.8);
            ctx.moveTo(fs.center().x(), bl);
            ctx.lineTo(fs.center().x(), tp);
            ctx.strokePath();
            text(ctx, QString::number((lc + hc) / 2), fs.center().x(), fs.y() - 12, 10.5, white, false, Weight::Medium, Align::Center);
        };
        auto readout = [&](const Receiver &rx, double top, double size) {
            const bool isMain = !rx.sub;
            badge(ctx, isMain ? "MAIN" : "SUB", 10, top, 46, isMain ? gray(0.86) : yellow, black, h);
            text(ctx, rx.mode, 64, y(top + 16), 18, rx.enabled ? white : grayC);
            if (isMain)
                text(ctx, offsetText(rx), w - 12, y(top + 16), 17, gray(0.85), true, Weight::Regular, Align::Right);
            else
                text(ctx, QString::asprintf("ΔF %.3f", (rx.frequencyHz - s.main.frequencyHz) / 1000.0), w - 12,
                     y(top + 16), 17, yellow, true, Weight::Regular, Align::Right);
            text(ctx, "VFO", 22, y(top + 36), 13, white);
            bigFreq(ctx, rx.frequencyHz, w - 10, y(top + 42 + size * 0.72), size, !rx.enabled);
        };

        switch (input.subView) {
        case ScreenView::DualFrequency:
            filterScope(4, 110);
            readout(s.main, 120, 38);
            readout(s.sub, 240, 38);
            break;
        case ScreenView::Magnified:
            readout(s.main, 24, 48);
            readout(s.sub, 200, 48);
            break;
        case ScreenView::Decode: {
            badge(ctx, "DECODE", 10, 10, 64, green, black, h);
            badge(ctx, "MAIN", 80, 10, 46, gray(0.86), black, h);
            badge(ctx, "A", 132, 10, 18, green, black, h, true);
            text(ctx, QString("WIDTH: %1").arg(bw), w - 12, y(24), 14, red, false, Weight::Semibold, Align::Right);
            const QRectF bz(40, y(300), w - 80, 250);
            ctx.setFill(gray(0.35));
            ctx.fill(bz);
            const QRectF sc = bz.adjusted(10, 10, -10, -10);
            ctx.setFill(black);
            ctx.fill(sc);
            ctx.setStroke(rgb(0.1, 0.4, 0.15));
            ctx.setLineWidth(0.6);
            ctx.moveTo(sc.center().x(), sc.y());
            ctx.lineTo(sc.center().x(), sc.bottom());
            ctx.moveTo(sc.x(), sc.center().y());
            ctx.lineTo(sc.right(), sc.center().y());
            ctx.strokePath();
            const double k = 0.25 + 0.75 * std::min(sFraction(r.signalDbm) / 0.55, 1.0);
            ctx.setStroke(rgb(0.25, 1, 0.35));
            ctx.setLineWidth(1.6);
            for (double a : {M_PI / 4, -M_PI / 4}) {
                ctx.save();
                ctx.translate(sc.center().x(), sc.center().y());
                ctx.rotate(a);
                ctx.addEllipse(QRectF(-sc.width() * 0.42 * k, -sc.width() * 0.09, sc.width() * 0.84 * k, sc.width() * 0.18));
                ctx.strokePath();
                ctx.restore();
            }
            text(ctx, r.mode, 12, y(330), 13, white, false, Weight::Semibold);
            text(ctx, "Kiwis decode nothing here", 12, y(352), 12, rgb(0.3, 1, 0.4));
            break;
        }
        default:
            filterScope(4, 122);
            readout(r, 132, 42);
            virtualDial(ctx, r.frequencyHz, w, h);
        }
        return ctx.image();
    }

    void virtualDial(Canvas &ctx, qint64 hz, double w, double h)
    {
        ctx.draw(m_stipple, QRectF(0, 0, w, h - 226));
        const QPointF c(w / 2, h - 370 - 210);
        const double R0 = 255, R1 = 330;
        ctx.save();
        ctx.addArc(c, R1, M_PI * 0.25, M_PI * 0.75, false);
        ctx.addArc(c, R0, M_PI * 0.75, M_PI * 0.25, true);
        ctx.closeSubpath();
        ctx.clip();
        ctx.radialGradient(c, R0, R1, {{0, gray(0.30)}, {0.45, gray(0.62)}, {0.8, gray(0.80)}, {1, gray(0.55)}});
        ctx.linearGradient(QPointF(0, 0), QPointF(w, 0), {{0, gray(0, 0.75)}, {0.3, gray(0, 0)}, {0.7, gray(0, 0)}, {1, gray(0, 0.75)}});
        const double khz = hz / 1000.0, degPerKHz = 0.9 * M_PI / 180;
        for (int k = int(khz) - 40; k <= int(khz) + 40; ++k) {
            const double a = M_PI / 2 - (k - khz) * degPerKHz;
            const bool major = k % 10 == 0, mid = k % 5 == 0;
            const double len = major ? 16 : mid ? 11 : 7;
            ctx.setStroke(gray(0.08));
            ctx.setLineWidth(major ? 1.6 : 1);
            ctx.moveTo(c.x() + std::cos(a) * (R1 - 2), c.y() + std::sin(a) * (R1 - 2));
            ctx.lineTo(c.x() + std::cos(a) * (R1 - 2 - len), c.y() + std::sin(a) * (R1 - 2 - len));
            ctx.strokePath();
            if (major) {
                const QPointF p(c.x() + std::cos(a) * (R1 - 34), c.y() + std::sin(a) * (R1 - 34));
                ctx.save();
                ctx.translate(p.x(), p.y());
                ctx.rotate(a - M_PI / 2);
                text(ctx, QString::number(k % 1000), 0, -5, 13, gray(0.12), false, Weight::Medium, Align::Center);
                ctx.restore();
            }
        }
        ctx.restore();
        ctx.setFill(white);
        const double py = c.y() + R1 + 2;
        ctx.moveTo(w / 2 - 5, py + 9);
        ctx.lineTo(w / 2 + 5, py + 9);
        ctx.lineTo(w / 2, py);
        ctx.fillPath();
    }

    const SpectrumFeed &m_feed;
    Canvas m_main, m_sub;
    QImage m_wf, m_stipple;
    QVector<QRgb> m_lut;
    quint64 m_lastSerial = 0;
    double m_needle = 0, m_peak = 0;
    int m_peakAge = 0;
};
} // namespace

std::unique_ptr<ScreenPainter> makeTS990(const SpectrumFeed &feed, double scale)
{
    return std::make_unique<TS990Painter>(feed, scale);
}

} // namespace screens
