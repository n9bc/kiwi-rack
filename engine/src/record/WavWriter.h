// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: writes mono 32-bit float WAV files.
#pragma once

#include <QString>

#include <vector>

namespace kr::record {

bool writeWavFloat(const QString &path, const std::vector<float> &samples, int sampleRate,
                   QString *error = nullptr);

}  // namespace kr::record
