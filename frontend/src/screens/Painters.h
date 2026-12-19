// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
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
