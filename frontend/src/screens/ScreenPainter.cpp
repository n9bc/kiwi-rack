// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "ScreenPainter.h"

#include <algorithm>
#include <cstring>

namespace screens {

QString bandwidthLabel(int hz)
{
    if (hz < 1000) return QString::number(hz);
    return QString::number(hz / 1000.0, 'f', 1) + "K";
}

void SpectrumFeed::take(const QVector<float> &raw)
{
    if (raw.isEmpty()) return;
    // Stretched to the 4096 bins the painters expect, as KiwiSpectrumSource does.
    m_bins.resize(bins);
    const int m = int(raw.size());
    for (int i = 0; i < bins; ++i) {
        const float x = (float(i) + 0.5f) * float(m) / float(bins) - 0.5f;
        const int a = std::clamp(int(std::floor(x)), 0, m - 1), b = std::min(a + 1, m - 1);
        const float t = std::clamp(x - float(a), 0.0f, 1.0f);
        m_bins[i] = std::max(raw[a] * (1 - t) + raw[b] * t, -198.0f);
    }
    ++m_serial;
}

void SpectrumFeed::clear()
{
    m_bins.clear();
}

float ScreenPainter::noiseFloor(const QVector<float> &v)
{
    std::vector<float> sample;
    sample.reserve(260);
    const int stride = std::max<int>(1, int(v.size()) / 256);
    for (int i = 0; i < v.size(); i += stride)
        if (v[i] > -199) sample.push_back(v[i]);
    if (sample.empty()) return -130;
    std::sort(sample.begin(), sample.end());
    return sample[sample.size() / 5];
}

void ScreenPainter::pushRow(QImage &img, const QVector<float> &row, int from, int to, float lo, float hi,
                            const QVector<QRgb> &lut)
{
    if (to <= from || img.isNull()) return;
    const int w = img.width(), h = img.height();
    const qsizetype rb = img.bytesPerLine();
    uchar *data = img.bits();
    std::memmove(data + rb, data, size_t(rb * (h - 1)));
    auto *px = reinterpret_cast<QRgb *>(data);
    const float span = std::max(hi - lo, 1.0f);
    for (int x = 0; x < w; ++x) {
        const int a = from + (to - from) * x / w, b = std::max(a + 1, from + (to - from) * (x + 1) / w);
        float v = -300;
        for (int j = a; j < std::min<int>(b, int(row.size())); ++j) v = std::max(v, row[j]);
        const float t = std::clamp((v - lo) / span, 0.0f, 1.0f);
        px[x] = lut[int(t * 255)];
    }
}

QVector<QRgb> ScreenPainter::ramp(const QVector<QColor> &s)
{
    QVector<QRgb> lut(256);
    for (int i = 0; i < 256; ++i) {
        const float x = float(i) / 255 * float(s.size() - 1);
        const int j = std::min(int(x), int(s.size()) - 2);
        const float f = x - float(j);
        const QColor &a = s[j], &b = s[j + 1];
        lut[i] = qRgb(int((a.redF() + (b.redF() - a.redF()) * f) * 255), int((a.greenF() + (b.greenF() - a.greenF()) * f) * 255),
                      int((a.blueF() + (b.blueF() - a.blueF()) * f) * 255));
    }
    return lut;
}

QString viewTitle(panel::ScreenView v)
{
    return panel::viewTitle(v);
}

} // namespace screens

#include "Painters.h"

namespace screens {
std::unique_ptr<ScreenPainter> ScreenPainter::make(const QString &styleId, const SpectrumFeed &feed, double scale)
{
    if (styleId == "ts990") return makeTS990(feed, scale);
    if (styleId == "panel9000d") return makeFTDX9000D(feed, scale);
    if (styleId == "walnut5000") return makeWalnut(feed, scale);
    if (styleId == "compactBlue") return makeCompact(feed, scale);
    return makeBlackTouch(styleId, feed, scale);
}
} // namespace screens
