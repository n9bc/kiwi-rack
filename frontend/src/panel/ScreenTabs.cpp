// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Where each face's screen draws its soft tabs, in texture points (origin top left): the same
// formulas as the Mac screen painters' tabRect, so the printed tab names land on the drawn boxes.
#include "PanelBuilder.h"
#include "layouts/Layouts.h"

#include <algorithm>

namespace panel {

QRectF tabRect(const QString &styleId, ScreenID screen, TabEdge edge, int i, int count)
{
    const double n = std::max(count, 1);
    if (styleId == "blackTouch" || styleId == "panel7851") {
        constexpr int W = BlackTouch::mainW, H = BlackTouch::mainH, subW = BlackTouch::subW, subH = BlackTouch::subH;
        constexpr int tabColW = 92, tabRowTop = 490, subTabTop = 240;
        if (screen == ScreenID::Main && edge == TabEdge::Left) {
            const double th = (tabRowTop - 4) / n;
            return {1, i * th, tabColW - 2.0, th - 3};
        }
        if (screen == ScreenID::Main && edge == TabEdge::Bottom) {
            const double rowH = H - tabRowTop - 2;
            if (i == 0)
                return {1, tabRowTop + 1.0, tabColW - 2.0, rowH};
            const double x0 = tabColW + 4, bw = (W - x0) / (n - 1);
            return {x0 + (i - 1) * bw + 1, tabRowTop + 1.0, bw - 2, rowH};
        }
        const double tw = subW / n;
        return {i * tw + 2, subTabTop + 2.0, tw - 4, subH - subTabTop - 4.0};
    }
    if (styleId == "ts990") {
        constexpr int W = TS990::mainW, H = TS990::mainH, subW = TS990::subW, subH = TS990::subH, sideW = 116;
        if (screen == ScreenID::Main && edge == TabEdge::Right)
            return {double(W - sideW + 6), 11.0 + i * 60, 104, 50};
        if (screen == ScreenID::Main) {
            const double usable = W - sideW, kw = (usable - 8) / 7;
            return {4 + i * kw + 3, H - 27.0, kw - 6, 26};
        }
        return {0, subH - 24.0, double(subW), 24};
    }
    if (styleId == "panel9000d") {
        constexpr int W = FTDX9000D::mainW, H = FTDX9000D::mainH, subW = FTDX9000D::subW, tabTop = FTDX9000D::tabTop;
        if (screen == ScreenID::Main && edge == TabEdge::Bottom) {
            const double w = W / n;
            return {i * w + 2, double(tabTop), w - 4, H - tabTop - 2.0};
        }
        if (screen == ScreenID::Main)
            return {0, i * 40.0, 60, 36};
        return {0, 0, double(subW), 20};
    }
    if (styleId == "compactBlue") {
        if (screen != ScreenID::Main || edge != TabEdge::Bottom)
            return {};
        return {i == 0 ? 14.0 : 330.0, 290, 306, 58};
    }
    return {}; // walnut5000 has no soft tabs.
}

} // namespace panel
