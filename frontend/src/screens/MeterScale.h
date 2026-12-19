// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// Where the analog multi-meter's needle points, in degrees from vertical (+ right), and how full
// the bar meters are. Ported from MeterScale.swift.

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace screens::meter {

constexpr double s0 = -22.7, perSUnit = 2.53, perTenDb = 4.3, sMax = 25.8, s9Dbm = -73;

inline double sAngle(std::optional<double> dbm)
{
    if (!dbm || !std::isfinite(*dbm)) return s0;
    if (*dbm <= s9Dbm) return std::max(s0, s0 + perSUnit * (*dbm - (s9Dbm - 54)) / 6);
    return std::min(sMax, s0 + perSUnit * 9 + perTenDb * (*dbm - s9Dbm) / 10);
}

constexpr double po0 = -19.4, poFull = 16;
inline double poAngle(std::optional<double> w, double fullScaleW)
{
    if (!w || !std::isfinite(*w) || fullScaleW <= 0) return po0;
    return po0 + (poFull - po0) * std::clamp(*w / fullScaleW, 0.0, 1.08);
}

inline const std::vector<std::pair<double, double>> &swrMarks()
{
    static const std::vector<std::pair<double, double>> m = {{1, -16.7}, {1.5, -10.4}, {2, -3.7}, {3, 1.8}, {10, 20}};
    return m;
}

inline double swrAngle(std::optional<double> swr)
{
    const auto &m = swrMarks();
    if (!swr || !std::isfinite(*swr)) return m[0].second;
    const double v = std::clamp(*swr, 1.0, 10.0);
    for (size_t i = 1; i < m.size(); ++i)
        if (v <= m[i].first)
            return m[i - 1].second + (m[i].second - m[i - 1].second) * (v - m[i - 1].first) / (m[i].first - m[i - 1].first);
    return m.back().second;
}

constexpr double alc0 = -14.5, alcFull = 0.6;
inline double alcAngle(std::optional<double> db)
{
    if (!db || !std::isfinite(*db)) return alc0;
    return alc0 + (alcFull - alc0) * std::clamp((*db + 30) / 30, 0.0, 1.0);
}

inline double sBar(std::optional<double> dbm)
{
    if (!dbm) return 0;
    const double over = *dbm - s9Dbm;
    const double f = over <= 0 ? 0.5 * (9 + over / 6) / 9 : 0.5 + 0.5 * over / 60;
    return std::clamp(f, 0.0, 1.0);
}

inline double alcBar(std::optional<double> db) { return db ? std::clamp(std::abs(*db) / 30, 0.0, 1.0) : 0; }

inline double swrBar(std::optional<double> swr)
{
    if (!swr || *swr < 1) return 0;
    const double marks[][2] = {{1, 0}, {1.5, 0.25}, {2, 0.5}, {3, 0.75}, {5, 1}};
    for (int i = 1; i < 5; ++i)
        if (*swr <= marks[i][0])
            return marks[i - 1][1] + (marks[i][1] - marks[i - 1][1]) * (*swr - marks[i - 1][0]) / (marks[i][0] - marks[i - 1][0]);
    return 1;
}

inline double idBar(std::optional<double> a, double fullScaleA = 2)
{
    return a && fullScaleA > 0 ? std::clamp(*a / fullScaleA, 0.0, 1.0) : 0;
}

inline double poBar(std::optional<double> w, double fullScaleW)
{
    return w && fullScaleW > 0 ? std::clamp(*w / fullScaleW, 0.0, 1.0) : 0;
}

} // namespace screens::meter
