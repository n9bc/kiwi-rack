// Kiwi-Rack: writes mono 32-bit float WAV files.
#pragma once

#include <QString>

#include <vector>

namespace kr::record {

bool writeWavFloat(const QString &path, const std::vector<float> &samples, int sampleRate,
                   QString *error = nullptr);

}  // namespace kr::record
