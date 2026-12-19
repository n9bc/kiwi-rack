// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// Where every radio hangs in the rack, in metres from the rack's centre (+x right, +y up). The
// radios stack from the top of one rack; a view too wide and short for that gets racks side by
// side, whichever draws the radios largest. Ported from RackArrangement.swift.

#include <QRectF>
#include <QSizeF>
#include <QString>
#include <vector>

namespace rack {

struct RackUnit {
    QString id;
    float w = 0, h = 0;
};

struct Arrangement {
    struct Slot {
        QString id;
        float x = 0, y = 0, w = 0, h = 0, scale = 1;
        bool operator==(const Slot &) const = default;
    };
    struct Blank {
        float x = 0, y = 0, h = 0;
        bool operator==(const Blank &) const = default;
    };

    std::vector<Slot> placed;
    std::vector<Blank> blanks;
    std::vector<float> bays;
    float opening = 0;

    static constexpr float unitWidth = 0.4826f, post = 0.026f, beam = 0.016f, aisle = 0.012f;
    static constexpr float bayWidth() { return unitWidth + 2 * post; }
    float width() const { return float(bays.size()) * bayWidth() + float(std::max<int>(int(bays.size()) - 1, 0)) * aisle; }
    float height() const { return opening + 2 * beam; }

    Arrangement() = default;
    Arrangement(const std::vector<RackUnit> &units, int racks, float gap);
    static Arrangement best(const std::vector<RackUnit> &units, double viewAspect, float gap);

    /// Points per metre at the radios' faces, with the whole rack in view.
    double pointsPerMetre(QSizeF view) const;
    /// Where a radio is drawn in the view (origin top left).
    QRectF rect(const Slot &s, QSizeF view) const;

    bool operator==(const Arrangement &) const = default;

private:
    double scale(double viewAspect) const;
};

} // namespace rack
