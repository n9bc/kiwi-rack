// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "Arrangement.h"

#include <algorithm>

namespace rack {

Arrangement::Arrangement(const std::vector<RackUnit> &units, int racks, float gap)
{
    if (units.empty()) return;
    const int per = (int(units.size()) + racks - 1) / std::max(racks, 1);
    std::vector<std::vector<RackUnit>> stacks;
    for (int i = 0; i < int(units.size()); i += per)
        stacks.emplace_back(units.begin() + i, units.begin() + std::min(i + per, int(units.size())));
    for (const auto &s : stacks) {
        float h = float(s.size() + 1) * gap;
        for (const auto &u : s) h += u.h * unitWidth / u.w;
        opening = std::max(opening, h);
    }
    const float pitch = bayWidth() + aisle;
    for (int i = 0; i < int(stacks.size()); ++i) {
        const float x = (float(i) - float(stacks.size() - 1) / 2) * pitch;
        bays.push_back(x);
        float top = opening / 2 - gap;
        for (const auto &u : stacks[i]) {
            const float k = unitWidth / u.w, h = u.h * k;
            placed.push_back({u.id, x, top - h / 2, unitWidth, h, k});
            top -= h + gap;
        }
        const float left = top - (-opening / 2 + gap);
        if (left > 0.015f) blanks.push_back({x, top - left / 2, left});
    }
}

double Arrangement::scale(double viewAspect) const
{
    return std::min(viewAspect / double(width()), 1 / double(height()));
}

Arrangement Arrangement::best(const std::vector<RackUnit> &units, double viewAspect, float gap)
{
    Arrangement best(units, 1, gap);
    double bestScale = best.scale(viewAspect);
    for (int n = 2; n <= int(units.size()); ++n) {
        Arrangement a(units, n, gap);
        const double s = a.scale(viewAspect);
        if (s > bestScale) {
            best = a;
            bestScale = s;
        }
    }
    return best;
}

double Arrangement::pointsPerMetre(QSizeF view) const
{
    if (width() <= 0 || height() <= 0) return 1;
    return std::min(view.width() / width(), view.height() / height()) * 0.985;
}

QRectF Arrangement::rect(const Slot &s, QSizeF view) const
{
    const double k = pointsPerMetre(view), w = s.w * k, h = s.h * k;
    return {view.width() / 2 + s.x * k - w / 2, view.height() / 2 - s.y * k - h / 2, w, h};
}

} // namespace rack
