// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// Screen texture sizes, in points (drawn at 2x), that a face's layout and its screen painter share.
namespace panel {
namespace BlackTouch { constexpr int mainW = 900, mainH = 528, subW = 400, subH = 286; }
namespace TS990 { constexpr int mainW = 748, mainH = 452, subW = 320, subH = 370; }
namespace Walnut { constexpr int mainW = 1008, mainH = 216; }
namespace FTDX9000D { constexpr int mainW = 720, mainH = 402, subW = 480, subH = 161, meterW = 840, meterH = 166, tabTop = 378; }
namespace Compact { constexpr int mainW = 1008, mainH = 361; }
} // namespace panel
