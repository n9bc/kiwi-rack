// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ScreenPainter.h"
#include "panel/PanelBuilder.h"

namespace screens {
std::unique_ptr<ScreenPainter> makeBlackTouch(const QString &styleId, const SpectrumFeed &feed, double scale);
std::unique_ptr<ScreenPainter> makeTS990(const SpectrumFeed &feed, double scale);
std::unique_ptr<ScreenPainter> makeFTDX9000D(const SpectrumFeed &feed, double scale);
std::unique_ptr<ScreenPainter> makeWalnut(const SpectrumFeed &feed, double scale);
std::unique_ptr<ScreenPainter> makeCompact(const SpectrumFeed &feed, double scale);
} // namespace screens
