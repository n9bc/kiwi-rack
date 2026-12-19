// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// One face style's screens, drawn from the radio's snapshot and its spectrum.

#include "Snapshot.h"
#include "panel/PanelSpec.h"

#include <QImage>
#include <QRectF>
#include <QVector>
#include <memory>

namespace screens {

/// A soft tab's name and what it is set to now.
struct TabFace {
    QString title;
    std::optional<QString> value;
    bool lit = false;
};

/// What the key or knob worked last did, for a moment after.
struct Note {
    QString title, value;
};

/// Everything a screen needs for one frame, besides the spectrum.
struct ScreenInput {
    Snapshot snapshot;
    panel::ScreenView mainView = panel::ScreenView::ScopeAndWaterfall;
    panel::ScreenView subView = panel::ScreenView::Passband;
    QVector<TabFace> leftTabs, bottomTabs, subTabs, rightTabs;
    double fullScaleW = 5;
    std::optional<Note> note;
    bool lcdAmber = false;
    /// The compact face's encoder jobs, E1 and E2.
    QString encoderJob[2];
};

/// The latest spectrum as the screens draw it: 4096 bins of dBm across the span, and a serial that
/// moves on with each new one (a waterfall row).
class SpectrumFeed {
public:
    static constexpr int bins = 4096;
    static constexpr float floorDb = -200;

    void take(const QVector<float> &raw);
    void clear();
    const QVector<float> *spectrum() const { return m_bins.isEmpty() ? nullptr : &m_bins; }
    quint64 serial() const { return m_serial; }

private:
    QVector<float> m_bins;
    quint64 m_serial = 0;
};

class ScreenPainter {
public:
    virtual ~ScreenPainter() = default;
    /// A screen's picture, or a null image for none.
    virtual QImage paint(panel::ScreenID screen, const ScreenInput &input) = 0;

    /// The painter for a face style, drawing at `scale` pixels a point.
    static std::unique_ptr<ScreenPainter> make(const QString &styleId, const SpectrumFeed &feed, double scale);

    /// A rough noise floor: the 20th percentile of a sample of the bins.
    static float noiseFloor(const QVector<float> &v);
    /// Writes one waterfall row (newest at the top) into a bitmap from bins [from, to).
    static void pushRow(QImage &img, const QVector<float> &row, int from, int to, float lo, float hi,
                        const QVector<QRgb> &lut);
    /// A colour ramp as 256 entries.
    static QVector<QRgb> ramp(const QVector<QColor> &stops);
};

QString viewTitle(panel::ScreenView v);

} // namespace screens
