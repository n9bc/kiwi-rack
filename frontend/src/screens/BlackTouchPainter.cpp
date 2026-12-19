// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The black touch panel's screens (7760, and 7851 with bar meters and stacked panes): two analog
// multi-meters and the VFO readouts over a bandscope and royal-blue waterfall, soft tabs down the
// left and along the bottom; the sub screen shows the passband over a mini waterfall, the audio
// spectrum, or a meter. Ported from BlackTouchScreenPainter.swift.
#include "Canvas.h"
#include "MeterScale.h"
#include "Painters.h"
#include "panel/layouts/Layouts.h"

#include <cmath>

namespace screens {
using panel::ScreenID;
using panel::ScreenView;
using panel::TabEdge;

namespace {
struct Colors {
    QColor background = gray(0), ink = rgb(0.949, 0.949, 0.949), dimInk = gray(0.6), red = rgb(0.898, 0.149, 0.169),
           blue = rgb(0.14, 0.40, 0.96), grayC = rgb(0.541, 0.541, 0.541), badge = rgb(0.42, 0.70, 1.0),
           tabFill = rgb(0.10, 0.11, 0.14), tabLitFill = rgb(0.12, 0.22, 0.42), tabEdge = gray(0.55),
           trace = gray(0.96), grid = gray(0.25), headerFill = rgb(0.08, 0.1, 0.2), passband = rgb(0.4, 0.6, 1, 0.2),
           green = rgb(0.3, 0.9, 0.4);
};

const QColor audioFill = rgb(0.35, 0.70, 1);

class BlackTouchPainter : public ScreenPainter {
public:
    static constexpr int W = panel::BlackTouch::mainW, H = panel::BlackTouch::mainH;
    static constexpr int subW = panel::BlackTouch::subW, subH = panel::BlackTouch::subH;
    static constexpr int tabColW = 92, tabRowTop = 490;
    static constexpr int vfoTop = 152, scopeHdr = 268, specTop = 290, specBot = 400, wfBot = 470, scaleBot = 486;
    static constexpr int subTabTop = 240;
    static constexpr int wfCols = 400, wfRows = wfBot - specTop, subWfRows = 160;
    static constexpr double subWindowHz = 6000;

    BlackTouchPainter(const QString &styleId, const SpectrumFeed &feed, double scale, bool barMeters, bool stacked)
        : m_style(styleId), m_feed(feed), m_main(W, H, scale), m_sub(subW, subH, scale), m_barMeters(barMeters),
          m_stacked(stacked)
    {
        m_lut = ramp({rgb(0.0, 0.03, 0.30), rgb(0.05, 0.18, 0.78), rgb(0.30, 0.55, 1.0), rgb(0.80, 0.90, 1.0), rgb(1, 1, 1)});
        m_wf = QImage(wfCols, wfRows, QImage::Format_RGB32);
        m_wf.fill(rgb(0, 0.03, 0.3));
        m_subWf = QImage(wfCols, subWfRows, QImage::Format_RGB32);
        m_subWf.fill(rgb(0, 0.03, 0.3));
    }

    QImage paint(ScreenID screen, const ScreenInput &input) override
    {
        pullWaterfall(input.snapshot);
        switch (screen) {
        case ScreenID::Main: return paintMain(input);
        case ScreenID::Sub: return paintSub(input);
        default: return {};
        }
    }

private:
    QRectF tab(ScreenID s, TabEdge e, int i, int n) const { return panel::tabRect(m_style, s, e, i, n); }

    static std::pair<int, int> binWindow(double centre, double half, qint64 lo, qint64 hi, int bins)
    {
        if (hi <= lo || bins <= 1) return {0, bins};
        auto bin = [&](double hz) { return std::clamp(int((hz - double(lo)) / double(hi - lo) * bins), 0, bins); };
        const int a = bin(centre - half), b = bin(centre + half);
        return b > a ? std::pair{a, b} : std::pair{0, bins};
    }

    std::pair<float, float> waterfallRange(const Snapshot &s, const QVector<float> &row) const
    {
        const auto &r = s.display.waterfallRange;
        if (!r.autoRange && r.ceiling > r.floor) return {float(r.floor), float(r.ceiling)};
        const float f = noiseFloor(row);
        return {f - 5, f + 55};
    }

    std::pair<float, float> spectrumRange(const Snapshot &s) const
    {
        const auto &r = s.display.dbRange;
        if (!r.autoRange && r.ceiling > r.floor) return {float(r.floor), float(r.ceiling)};
        const float f = noiseFloor(m_cols);
        return {f - 10, f + 80};
    }

    void pullWaterfall(const Snapshot &s)
    {
        const auto *row = m_feed.spectrum();
        if (!row || m_feed.serial() == m_lastSerial) return;
        m_lastSerial = m_feed.serial();
        const auto [lo, hi] = waterfallRange(s, *row);
        pushRow(m_wf, *row, 0, int(row->size()), lo, hi, m_lut);
        const auto [b0, b1] = binWindow(double(s.display.mainCarrierHz), subWindowHz, s.display.spanLowHz,
                                        s.display.spanHighHz, int(row->size()));
        pushRow(m_subWf, *row, b0, b1, lo, hi, m_lut);
    }

    void drawTab(Canvas &ctx, const QRectF &r, const TabFace &t)
    {
        ctx.setFill(t.lit ? c.tabLitFill : c.tabFill);
        ctx.fill(r);
        ctx.setStroke(c.tabEdge);
        ctx.setLineWidth(1);
        ctx.stroke(r.adjusted(0.5, 0.5, -0.5, -0.5));
        const double fit = std::min(14.0, 14 * (r.width() - 8) / std::max(1.0, double(t.title.size()) * 8.6));
        if (t.value) {
            ctx.text(t.title, r.center().x(), r.center().y() + 4, fit, c.ink, false, Weight::Semibold, true);
            ctx.text(*t.value, r.center().x(), r.center().y() - 16, std::min(14.0, fit + 1), t.lit ? c.badge : gray(0.8),
                     false, Weight::Semibold, true);
        } else {
            ctx.text(t.title, r.center().x(), r.center().y() - 5, fit, c.ink, false, Weight::Semibold, true);
        }
    }

    void badge(Canvas &ctx, const QString &s, double x, double y, double w, const QColor &fill)
    {
        const QRectF r(x, y, w, 22);
        ctx.setFill(fill);
        ctx.fill(r);
        ctx.text(s, r.center().x(), y + 5, 15, gray(1), false, Weight::Bold, true);
    }

    static QString kHz(double k)
    {
        return k >= 100 || std::round(k) == k ? QString::asprintf("%.0fk", k) : QString::asprintf("%.1fk", k);
    }
    static QString stepText(int hz)
    {
        if (hz >= 1000 && hz % 1000 == 0) return QString::number(hz / 1000) + "k";
        if (hz >= 1000) return QString::asprintf("%.1fk", hz / 1000.0);
        return QString::number(hz);
    }

    QImage paintMain(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        Canvas &ctx = m_main;
        ctx.clear(c.background);
        auto y = [](int top) { return double(H - top); };
        auto flip = [](const QRectF &r) { return QRectF(r.x(), H - r.bottom(), r.width(), r.height()); };
        const double x0 = tabColW + 4, half = (W - x0) / 2;

        for (int i = 0; i < input.leftTabs.size(); ++i)
            drawTab(ctx, flip(tab(ScreenID::Main, TabEdge::Left, i, int(input.leftTabs.size()))), input.leftTabs[i]);
        for (int i = 0; i < input.bottomTabs.size(); ++i)
            drawTab(ctx, flip(tab(ScreenID::Main, TabEdge::Bottom, i, int(input.bottomTabs.size()))), input.bottomTabs[i]);

        const bool keyed = s.transmit.keyed;
        for (int p = 0; p < 2; ++p) {
            const Receiver &r = p == 0 ? s.main : s.sub;
            const double mx = x0 + p * half;
            const double target = keyed ? (p == 0 ? meter::poAngle(s.transmit.fwdPowerW, input.fullScaleW)
                                                  : meter::swrAngle(s.transmit.swr))
                                        : (r.enabled ? meter::sAngle(r.signalDbm) : meter::s0);
            if (m_barMeters) {
                const double fill = keyed ? (p == 0 ? meter::poBar(s.transmit.fwdPowerW, input.fullScaleW) : 0)
                                          : (r.enabled ? meter::sBar(r.signalDbm) : 0);
                barMeter(ctx, mx + 14, y(40), half - 40, fill, p, keyed, input.fullScaleW);
            } else {
                analogMeter(ctx, p == 0 ? 249 : 705, y(44), 0.262, target, p, keyed ? (p == 0 ? "Po" : "SWR") : "S",
                            p == 0 && keyed ? s.transmit.alcDb : std::nullopt, input.fullScaleW);
            }
            const double ry = y(14);
            ctx.text(r.antenna.isEmpty() ? "ANT" : "ANT " + r.antenna, mx + 8, ry, 11.5, c.ink, false, Weight::Semibold);
            const std::pair<QString, double> pills[] = {{"BW " + bandwidthLabel(r.filterHz), 66},
                                                        {"STEP " + stepText(s.display.wheelStepHz), 74}};
            double px = mx + 58;
            for (const auto &[t, w] : pills) {
                const QRectF pr(px, ry - 3, w, 16);
                ctx.setStroke(c.grayC);
                ctx.setLineWidth(1.3);
                ctx.addRoundedRect(pr, 5);
                ctx.strokePath();
                ctx.text(t, pr.center().x(), ry, 10.5, c.ink, false, Weight::Semibold, true);
                px += w + 8;
            }
            const double vy = y(vfoTop);
            const bool focused = s.focusedSub == r.sub;
            if (p == 0) {
                if (keyed) ctx.text("TX", mx + 10, vy - 18, 14, c.red, false, Weight::Bold);
            } else if (s.sub.enabled) {
                ctx.text("DUAL-W", mx + 10, vy - 18, 14, c.green, false, Weight::Bold);
            }
            if (s.session.vfoLocked && focused) ctx.text("LOCK", mx + 160, vy - 18, 14, c.badge, false, Weight::Bold);
            ctx.text(p == 0 ? "MAIN" : "SUB", mx + 10, vy - 44, 13, focused ? c.ink : c.dimInk, false, Weight::Semibold);
            badge(ctx, r.mode, mx + 52, vy - 48, 58, r.enabled ? c.badge : c.grayC);
            badge(ctx, bandwidthLabel(r.filterHz), mx + 116, vy - 48, 52, gray(0.3));
            ctx.text(frequencyText(r.frequencyHz), mx + 30, vy - 104, 50, r.enabled ? c.ink : c.dimInk, true, Weight::Medium);
            ctx.text(QString("RIT %1 Hz").arg(r.ritOffsetHz >= 0 ? "+" + QString::number(r.ritOffsetHz)
                                                                  : QString::number(r.ritOffsetHz)),
                     mx + 180, vy - 43, 13, r.ritEnabled ? c.badge : c.dimInk, true);
        }

        // Scope header bar.
        const double hy = y(specTop);
        ctx.setFill(c.headerFill);
        ctx.fill(QRectF(x0, hy, W - x0, specTop - scopeHdr));
        const double spanK = double(s.display.spanHighHz - s.display.spanLowHz) / 2000;
        ctx.text(input.mainView == ScreenView::WaterfallOnly ? "WATERFALL" : "SPECTRUM SCOPE", x0 + (W - x0) / 2, hy + 5,
                 13, c.ink, false, Weight::Bold, true);
        ctx.text(QString("M  %1  ±%2  ZOOM x%3").arg(s.session.ctunEnabled ? "FIX" : "CENT", kHz(spanK)).arg(s.display.zoom),
                 x0 + 6, hy + 5, 12, c.badge, false, Weight::Semibold);
        const auto &range = s.display.dbRange;
        ctx.text(range.autoRange ? "AUTO dB" : QString("%1 dB").arg(int(std::round(range.ceiling - range.floor))), W - 8,
                 hy + 5, 12, c.badge, false, Weight::Semibold, false, true);

        const double specShare = input.mainView == ScreenView::ScopeOnly ? 1
                               : input.mainView == ScreenView::WaterfallOnly
                                   ? 0
                                   : double(specBot - specTop) / double(wfBot - specTop);
        const double pxl = x0 + 2, pw = W - x0 - 4;
        const int sTopRow = specTop, sBotRow = specTop + int(std::round((wfBot - specTop) * specShare));
        const qint64 lo = s.display.spanLowHz, hi = s.display.spanHighHz;
        auto xHz = [&](qint64 hz) {
            return hi > lo ? pxl + pw * (double(hz - lo) / double(hi - lo)) : pxl + pw / 2;
        };
        const double sTop = y(sTopRow), sBot = y(sBotRow);
        if (sBotRow > sTopRow) {
            ctx.setStroke(c.grid);
            ctx.setLineWidth(1);
            for (int i = 1; i < 4; ++i) {
                const double yy = sBot + i * (sTop - sBot) / 4;
                ctx.moveTo(pxl, yy);
                ctx.lineTo(pxl + pw, yy);
            }
            for (int i = 1; i < 6; ++i) {
                const double xx = pxl + i * pw / 6;
                ctx.moveTo(xx, sBot);
                ctx.lineTo(xx, sTop);
            }
            ctx.strokePath();
            const double a = std::max(xHz(s.display.mainPassLow), pxl), b = std::min(xHz(s.display.mainPassHigh), pxl + pw);
            if (b > a) {
                ctx.setFill(c.passband);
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
                ctx.moveTo(pxl, sBot);
                for (int x = 0; x < n; ++x) {
                    const double t = std::clamp((m_cols[x] - f) / (cc - f), 0.0f, 1.0f);
                    ctx.lineTo(pxl + x + 0.5, sBot + t * (sTop - sBot));
                }
                ctx.lineTo(pxl + pw, sBot);
                ctx.setFill(c.trace);
                ctx.fillPath();
            }
            const double cx = xHz(s.display.mainCarrierHz);
            if (cx >= pxl && cx <= pxl + pw) {
                ctx.setStroke(c.red);
                ctx.setLineWidth(1.5);
                ctx.moveTo(cx, sBot);
                ctx.lineTo(cx, sTop);
                ctx.strokePath();
            }
        }
        if (wfBot > sBotRow) {
            const int rows = wfBot - sBotRow;
            const QImage crop = m_wf.copy(0, 0, m_wf.width(), std::min(rows, m_wf.height()));
            ctx.draw(crop, QRectF(pxl, y(wfBot), pw, rows));
        }
        // Frequency scale under the pane: each label on the frequency it names.
        for (int i = 0; i <= 2; ++i) {
            const qint64 hz = lo + (hi - lo) * i / 2;
            const double frac = hi > lo ? double(hz - lo) / double(hi - lo) : 0.5;
            ctx.text(QString::number(hz / 1000.0, 'f', 1), pxl + pw * frac, y(scaleBot) + 3, 11, gray(0.85), true,
                     Weight::Regular, frac > 0 && frac < 1, frac >= 1);
        }
        noteOverlay(ctx, input, QRectF(x0 + 40, y(specTop) - 120, W - x0 - 80, 70));
        return ctx.image();
    }

    void noteOverlay(Canvas &ctx, const ScreenInput &input, const QRectF &r)
    {
        if (!input.note) return;
        ctx.setFill(rgb(0.02, 0.05, 0.14, 0.92));
        ctx.addRoundedRect(r, 8);
        ctx.fillPath();
        ctx.setStroke(c.badge);
        ctx.setLineWidth(2);
        ctx.addRoundedRect(r, 8);
        ctx.strokePath();
        ctx.text(input.note->title, r.center().x(), r.center().y() + 6, 18, c.ink, false, Weight::Semibold, true);
        ctx.text(input.note->value, r.center().x(), r.center().y() - 22, 22, c.badge, false, Weight::Bold, true);
    }

    QImage paintSub(const ScreenInput &input)
    {
        const Snapshot &s = input.snapshot;
        const double w = subW, h = subH;
        Canvas &ctx = m_sub;
        ctx.clear(c.background);
        const Receiver &r = s.focused();
        badge(ctx, r.sub ? "SUB" : "MAIN", 6, h - 30, 56, c.red);
        ctx.text("BW " + bandwidthLabel(r.filterHz), 72, h - 25, 15, c.ink, false, Weight::Semibold);
        ctx.text(r.mode, 180, h - 25, 15, c.badge, false, Weight::Semibold);
        const double bot = h - subTabTop, top = h - 40;
        const double carrier = double(s.display.mainCarrierHz);
        const double pbLo = double(s.display.mainPassLow), pbHi = double(s.display.mainPassHigh);

        switch (input.subView) {
        case ScreenView::AudioScope: audioScope(ctx, s, top, bot); break;
        case ScreenView::BarMultiMeter: barMultiMeter(ctx, s, top, bot, input.fullScaleW); break;
        default: {
            auto xHz = [&](double hz) { return w / 2 + (hz - carrier) / subWindowHz * (w / 2 - 10); };
            const double wfTop = top - 30;
            ctx.draw(m_subWf, QRectF(10, bot + 4, w - 20, wfTop - bot - 4));
            const double a = xHz(pbLo), b = xHz(pbHi);
            ctx.moveTo(a - 18, bot + 4);
            ctx.lineTo(a, wfTop);
            ctx.lineTo(b, wfTop);
            ctx.lineTo(b + 18, bot + 4);
            ctx.setStroke(c.ink);
            ctx.setLineWidth(2.5);
            ctx.strokePath();
            ctx.setStroke(c.red);
            ctx.setLineWidth(1.5);
            ctx.moveTo(xHz(carrier), bot + 4);
            ctx.lineTo(xHz(carrier), wfTop);
            ctx.strokePath();
            ctx.text(QString::asprintf("%+.1fk", (pbLo - carrier) / 1000), a, top - 20, 11, c.dimInk, true, Weight::Regular, true);
            ctx.text(QString::asprintf("%+.1fk", (pbHi - carrier) / 1000), b, top - 20, 11, c.dimInk, true, Weight::Regular, true);
        }
        }
        for (int i = 0; i < input.subTabs.size(); ++i) {
            const QRectF tr = tab(ScreenID::Sub, TabEdge::Bottom, i, int(input.subTabs.size()));
            drawTab(ctx, QRectF(tr.x(), h - tr.bottom(), tr.width(), tr.height()), input.subTabs[i]);
        }
        return ctx.image();
    }

    void audioScope(Canvas &ctx, const Snapshot &s, double top, double bot)
    {
        const double w = subW;
        const Receiver &r = s.focused();
        const double pbLo = double(s.display.mainPassLow), pbHi = double(s.display.mainPassHigh);
        const double carrier = double(s.display.mainCarrierHz);
        const double centre = (pbLo + pbHi) / 2, halfW = std::max(1500.0, (pbHi - pbLo) * 0.8);
        auto xHz = [&](double hz) { return w / 2 + (hz - centre) / halfW * (w / 2 - 10); };
        const qint64 lo = s.display.spanLowHz, hi = s.display.spanHighHz;
        const double scopeTop = top - 30, scopeBot = bot + 4;
        const double sft = (centre - carrier) / 1000;
        double px = 10;
        const std::pair<QString, double> pills[] = {{"BW " + bandwidthLabel(r.filterHz), 84},
                                                    {QString::asprintf("SFT %+.2fk", sft), 96}};
        for (const auto &[t, pw] : pills) {
            const QRectF pr(px, top - 22, pw, 18);
            ctx.setStroke(c.grayC);
            ctx.setLineWidth(1.3);
            ctx.addRoundedRect(pr, 5);
            ctx.strokePath();
            ctx.text(t, pr.center().x(), pr.y() + 4, 11, c.ink, true, Weight::Semibold, true);
            px += pw + 8;
        }
        ctx.setStroke(c.grid);
        ctx.setLineWidth(1);
        for (int i = 1; i < 4; ++i) {
            const double yy = scopeBot + i * (scopeTop - scopeBot) / 4;
            ctx.moveTo(10, yy);
            ctx.lineTo(w - 10, yy);
        }
        ctx.strokePath();
        const auto *bins = m_feed.spectrum();
        const double a = xHz(pbLo), b = xHz(pbHi);
        if (bins && bins->size() > 1 && hi > lo) {
            const int n = int(w - 20);
            QVector<float> vals(n, -140);
            for (int i = 0; i < n; ++i) {
                const double hz0 = centre - halfW + 2 * halfW * i / n, hz1 = centre - halfW + 2 * halfW * (i + 1) / n;
                const int b0 = int((hz0 - lo) / double(hi - lo) * bins->size());
                const int b1 = std::max(b0 + 1, int((hz1 - lo) / double(hi - lo) * bins->size()));
                float v = -140;
                for (int j = std::max(b0, 0); j < std::min<int>(b1, int(bins->size())); ++j) v = std::max(v, (*bins)[j]);
                vals[i] = v;
            }
            const float floor = noiseFloor(*bins);
            QPainterPath path;
            path.moveTo(10, scopeBot);
            for (int i = 0; i < n; ++i) {
                const double t = std::clamp((vals[i] - floor + 6) / 60, 0.0f, 1.0f);
                path.lineTo(10 + i + 0.5, scopeBot + t * (scopeTop - scopeBot));
            }
            path.lineTo(w - 10, scopeBot);
            path.closeSubpath();
            ctx.save();
            ctx.addPath(path);
            ctx.setFill(withAlpha(audioFill, 0.45));
            ctx.fillPath();
            ctx.addPath(path);
            ctx.clip();
            ctx.setFill(audioFill);
            ctx.fill(QRectF(a, scopeBot, std::max(b - a, 0.0), scopeTop - scopeBot));
            ctx.restore();
        }
        ctx.moveTo(a - 18, scopeBot);
        ctx.lineTo(a, scopeTop);
        ctx.lineTo(b, scopeTop);
        ctx.lineTo(b + 18, scopeBot);
        ctx.setStroke(c.ink);
        ctx.setLineWidth(2);
        ctx.strokePath();
        const double cx = xHz(carrier);
        if (cx >= 10 && cx <= w - 10) {
            ctx.setStroke(c.red);
            ctx.setLineWidth(1.5);
            ctx.moveTo(cx, scopeBot);
            ctx.lineTo(cx, scopeTop);
            ctx.strokePath();
        }
        ctx.text(QString::asprintf("%+.1fk", (pbLo - carrier) / 1000), a, scopeBot + 3, 10, c.dimInk, true, Weight::Regular, true);
        ctx.text(QString::asprintf("%+.1fk", (pbHi - carrier) / 1000), b, scopeBot + 3, 10, c.dimInk, true, Weight::Regular, true);
    }

    void barMultiMeter(Canvas &ctx, const Snapshot &s, double top, double bot, double fullScaleW)
    {
        const double w = subW;
        const Receiver &r = s.focused();
        struct Row { QString name; std::optional<double> fill; QString value; };
        const Row rows[] = {
            {"S", meter::sBar(r.signalDbm), r.signalDbm ? QString::number(*r.signalDbm, 'f', 0) : "--"},
            {"ALC", 0.0, "--"},
            {"COMP", std::nullopt, "--"},
            {"SWR", 0.0, "--"},
            {"Id", meter::idBar(s.telemetry.paCurrentA), "--"},
        };
        Q_UNUSED(fullScaleW);
        const double rowH = (top - 8 - bot) / 5;
        const int segs = 30;
        const double x0 = 60, x1 = w - 64, segW = (x1 - x0) / segs;
        for (int i = 0; i < 5; ++i) {
            const Row &row = rows[i];
            const double yy = top - 8 - (i + 1) * rowH + rowH * 0.25;
            ctx.text(row.name, 10, yy + 2, 13, c.ink, false, Weight::Bold);
            const int lit = int(std::round(row.fill.value_or(0) * segs));
            for (int k = 0; k < segs; ++k) {
                const bool on = row.fill && k < lit, hot = k >= segs * 4 / 5;
                ctx.setFill(on ? (hot ? c.red : audioFill) : gray(0.16));
                ctx.fill(QRectF(x0 + k * segW + 1, yy, segW - 2, rowH * 0.5));
            }
            ctx.text(row.value, w - 10, yy + 2, 11.5, c.dimInk, true, Weight::Regular, false, true);
        }
    }

    void barMeter(Canvas &ctx, double x, double top, double width, double target, int index, bool keyed, double fullScaleW)
    {
        m_barFill[index] += (target - m_barFill[index]) * (target > m_barFill[index] ? 0.6 : 0.25);
        const double barH = 12, by = top - 34;
        const std::pair<QString, double> sMarks[] = {{"1", 0.5 / 9}, {"3", 1.5 / 9}, {"5", 2.5 / 9}, {"7", 3.5 / 9},
                                                     {"9", 0.5}, {"+20", 0.5 + 1.0 / 6}, {"+40", 0.5 + 2.0 / 6}, {"+60dB", 1}};
        ctx.text("S", x - 10, by + barH + 6, 12, c.ink, false, Weight::Bold);
        for (const auto &[t, f] : sMarks) {
            const double xx = x + width * f;
            ctx.text(t, xx, by + barH + 6, 11, f > 0.5 ? c.red : c.ink, false, Weight::Semibold, t != "+60dB", t == "+60dB");
            ctx.setStroke(f > 0.5 ? c.red : c.ink);
            ctx.setLineWidth(1.5);
            ctx.moveTo(xx, by + barH);
            ctx.lineTo(xx, by + barH + 4);
            ctx.strokePath();
        }
        ctx.setFill(gray(0.18));
        ctx.fill(QRectF(x, by, width, barH));
        ctx.setFill(keyed ? c.red : c.ink);
        ctx.fill(QRectF(x, by, width * std::clamp(m_barFill[index], 0.0, 1.0), barH));
        ctx.text("Po", x - 14, by - 16, 11, c.dimInk, false, Weight::Semibold);
        for (int i = 0; i <= 5; ++i) {
            const double f = i / 5.0, xx = x + width * f, wv = fullScaleW * f;
            ctx.text(wv == std::round(wv) ? QString::number(int(wv)) : QString::number(wv, 'f', 1), xx, by - 16, 10.5,
                     c.dimInk, false, Weight::Regular, i < 5, i == 5);
        }
    }

    void analogMeter(Canvas &ctx, double centerX, double top, double k, double target, int index, const QString &pill,
                     std::optional<double> alc, double fullScaleW)
    {
        const QPointF pivot(centerX, top - 1051 * k);
        const QColor white = c.ink, red = c.red, blue = c.blue, grayC = c.grayC;
        auto pt = [&](double th, double R) {
            const double a = th * M_PI / 180;
            return QPointF(pivot.x() + std::sin(a) * R * k, pivot.y() + std::cos(a) * R * k);
        };
        auto arc = [&](double R, double th0, double th1, const QColor &col, double w) {
            ctx.setStroke(col);
            ctx.setLineWidth(w * k);
            ctx.setLineCap(Qt::FlatCap);
            ctx.addArc(pivot, R * k, M_PI / 2 - th0 * M_PI / 180, M_PI / 2 - th1 * M_PI / 180, true);
            ctx.strokePath();
        };
        auto tick = [&](double th, double R, double len, const QColor &col, double w = 5) {
            ctx.setStroke(col);
            ctx.setLineWidth(w * k);
            ctx.moveTo(pt(th, R));
            ctx.lineTo(pt(th, R + len));
            ctx.strokePath();
        };
        auto label = [&](const QString &s, double th, double R, const QColor &col, double size = 36) {
            ctx.arcText(s, pt(th, R), th, size * k, col);
        };

        const QRectF pillRect(centerX - 530 * k, top - 50 * k, 305 * k, 50 * k);
        ctx.setStroke(grayC);
        ctx.setLineWidth(5 * k);
        ctx.addRoundedRect(pillRect, 10 * k);
        ctx.strokePath();
        ctx.setFill(grayC);
        ctx.fill(QRectF(pillRect.x(), pillRect.y(), 125 * k, pillRect.height()));
        ctx.arcText("MET", QPointF(pillRect.x() + 62 * k, pillRect.center().y()), 0, 40 * k, white);
        ctx.arcText(pill, QPointF(pillRect.x() + 210 * k, pillRect.center().y()), 0, 40 * k, white);

        const double RS = 961;
        arc(RS, -29, 0, white, 11);
        arc(RS, 0, 27, red, 11);
        for (int n = 0; n <= 9; ++n) {
            const double th = meter::s0 + meter::perSUnit * n;
            const bool big = n == 1 || n == 5 || n == 9;
            tick(th, RS + 5, big ? 34 : (n % 2 == 1 ? 24 : 16), white, big ? 7 : 5);
        }
        arc(RS + 12, -24.4, meter::s0 + meter::perSUnit, white, 18);
        for (int d = 1; d <= 6; ++d) tick(meter::perTenDb * d, RS + 5, d % 2 == 0 ? 30 : 18, red, d % 2 == 0 ? 7 : 5);
        label("S", -30, RS + 30, white, 46);
        for (int n : {1, 5, 9}) label(QString::number(n), meter::s0 + meter::perSUnit * n, RS + 58, white, 48);
        const QString plus[] = {"+20", "+40", "+60dB"};
        for (int i = 0; i < 3; ++i) label(plus[i], 8.6 * (i + 1) + (i == 2 ? 1.2 : 0), RS + 52, red, 40);

        const double RI = 941;
        arc(RI, -29, 28, white, 6);
        for (int i = 0; i <= 15; ++i) tick(-20 + 3.1 * i, RI - 3, i % 5 == 0 ? -20 : -12, white, 4);
        for (int i : {0, 5, 10, 15}) label(QString::number(i), -20 + 3.1 * i, RI - 40, white, 34);
        label("Id", -27.3, RI - 38, white, 32);

        const double RP = 876;
        arc(RP, -26.7, 27, white, 6);
        for (int i = 0; i <= 5; ++i) {
            const double wv = fullScaleW * i / 5, th = meter::poAngle(wv, fullScaleW);
            tick(th, RP - 3, -20, white, 5);
            label(std::round(wv) == wv ? QString::number(wv, 'f', 0) : QString::number(wv, 'f', 1), th, RP - 34, white, 34);
        }
        for (int i = 0; i <= 25; ++i) tick(meter::poAngle(fullScaleW * i / 25, fullScaleW), RP - 3, -11, white, 3);
        label("W", 21.5, RP - 34, white, 34);
        label("Po", -25.2, RP - 22, white, 32);

        const double RW = 816;
        arc(RW, -24.5, 25, white, 6);
        const QString swr[] = {"1", "1.5", "2", "3", "∞"};
        for (int i = 0; i < 5; ++i) {
            const double th = meter::swrMarks()[i].second;
            tick(th, RW - 3, -20, white, 5);
            label(swr[i], th, RW - 36, white, i == 4 ? 40 : 34);
        }
        for (double th = -16.7; th <= 1.8; th += 1.55) tick(th, RW - 3, -11, white, 3);
        label("SWR", -22.3, RW - 36, white, 30);

        const double RC = 708;
        arc(RC, -19, 24, blue, 10);
        const std::pair<QString, double> comp[] = {{"0", -15.2}, {"10", -6.2}, {"20", 7.9}};
        for (const auto &[sv, th] : comp) {
            tick(th, RC + 5, 16, blue, 5);
            label(sv, th, RC + 50, blue, 34);
        }
        label("dB", 21, RC + 40, blue, 32);
        label("COMP", -23.2, RC + 30, blue, 30);
        arc(RC - 26, meter::alc0, meter::alcFull, rgb(0.45, 0.08, 0.09), 10);
        if (alc) arc(RC - 26, meter::alc0, meter::alcAngle(alc), red, 10);
        label("ALC", -6.9, RC - 58, red, 32);
        arc(RC - 26, 3, 12, white, 4);
        for (double th : {3.0, 7.5, 12.0}) tick(th, RC - 26, -10, white, 4);
        const std::pair<QString, double> vd[] = {{"10", 4.3}, {"14V", 10.3}, {"Vd", 18.5}};
        for (const auto &[sv, th] : vd) label(sv, th, RC - 56, white, 32);

        const double cur = m_needle[index];
        m_needle[index] = cur + (target - cur) * (target > cur ? 0.6 : 0.15);
        const double th = m_needle[index];
        const QPointF a = pt(th, 655), b = pt(th, RS + 50);
        ctx.setLineCap(Qt::FlatCap);
        ctx.setStroke(gray(0, 0.6));
        ctx.setLineWidth(15 * k);
        ctx.moveTo(a + QPointF(4 * k, -4 * k));
        ctx.lineTo(b + QPointF(4 * k, -4 * k));
        ctx.strokePath();
        ctx.setStroke(white);
        ctx.setLineWidth(8 * k);
        ctx.moveTo(a);
        ctx.lineTo(b);
        ctx.strokePath();
    }

    QString m_style;
    const SpectrumFeed &m_feed;
    Colors c;
    Canvas m_main, m_sub;
    bool m_barMeters, m_stacked;
    QVector<QRgb> m_lut;
    QImage m_wf, m_subWf;
    quint64 m_lastSerial = 0;
    QVector<float> m_cols;
    double m_needle[2] = {meter::s0, meter::s0};
    double m_barFill[2] = {0, 0};
};
} // namespace

std::unique_ptr<ScreenPainter> makeBlackTouch(const QString &styleId, const SpectrumFeed &feed, double scale)
{
    const bool bars = styleId == "panel7851";
    return std::make_unique<BlackTouchPainter>(styleId, feed, scale, bars, bars);
}

} // namespace screens
