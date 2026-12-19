// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "record/WavWriter.h"

#include <QFile>
#include <QtEndian>

namespace kr::record {

namespace {
void put32(QByteArray &b, quint32 v) {
    char d[4];
    qToLittleEndian(v, d);
    b.append(d, 4);
}
void put16(QByteArray &b, quint16 v) {
    char d[2];
    qToLittleEndian(v, d);
    b.append(d, 2);
}
}  // namespace

bool writeWavFloat(const QString &path, const std::vector<float> &samples, int sampleRate,
                   QString *error) {
    const quint32 dataBytes = quint32(samples.size() * sizeof(float));
    QByteArray h;
    h.append("RIFF");
    put32(h, 4 + 26 + 12 + 8 + dataBytes);
    h.append("WAVE");
    h.append("fmt ");
    put32(h, 18);
    put16(h, 3);                       // IEEE float
    put16(h, 1);                       // mono
    put32(h, quint32(sampleRate));
    put32(h, quint32(sampleRate) * 4); // bytes per second
    put16(h, 4);                       // block align
    put16(h, 32);                      // bits per sample
    put16(h, 0);                       // extension size
    h.append("fact");
    put32(h, 4);
    put32(h, quint32(samples.size()));
    h.append("data");
    put32(h, dataBytes);

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(h);
    QByteArray data(qsizetype(dataBytes), Qt::Uninitialized);
    for (size_t i = 0; i < samples.size(); ++i)
        qToLittleEndian(samples[i], data.data() + i * sizeof(float));
    f.write(data);
    return f.error() == QFileDevice::NoError;
}

}  // namespace kr::record
