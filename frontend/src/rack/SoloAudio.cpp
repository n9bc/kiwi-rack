// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "SoloAudio.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QMediaDevices>
#include <QMetaObject>
#include <algorithm>
#include <cstring>

namespace rack {

void SoloQueue::add(const QVector<float> &more, int from)
{
    if (from != m_index) {
        *this = SoloQueue();
        m_index = from;
    }
    if (m_read > limit) {
        m_samples.remove(0, m_read);
        m_read = 0;
    }
    m_samples += more;
    if (waiting() > limit) m_read = int(m_samples.size()) - prime;
}

bool SoloQueue::next(float &out)
{
    if (!m_primed) {
        if (waiting() < prime) return false;
        m_primed = true;
    }
    if (m_read >= m_samples.size()) {
        m_primed = false;
        return false;
    }
    out = m_samples[m_read++];
    return true;
}

SoloAudio::SoloAudio(QObject *parent) : QIODevice(parent) {}

SoloAudio::~SoloAudio()
{
    if (m_sink) QMetaObject::invokeMethod(m_sink, [s = m_sink] { s->stop(); delete s; }, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}

void SoloAudio::start()
{
    if (m_sink) return;
    open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    m_thread.setObjectName("Nice Rack audio");
    m_thread.start(QThread::TimeCriticalPriority);
    // Made on the audio thread, so its timers and reads run there.
    auto *helper = new QObject;
    helper->moveToThread(&m_thread);
    QMetaObject::invokeMethod(helper, [this, helper] {
        QAudioFormat f;
        f.setSampleRate(SoloQueue::rate);
        f.setChannelCount(1);
        f.setSampleFormat(QAudioFormat::Float);
        const QAudioDevice dev = QMediaDevices::defaultAudioOutput();
        m_sink = new QAudioSink(dev, f);
        m_sink->setBufferSize(SoloQueue::rate / 10 * 4);
        m_sink->start(this);
        helper->deleteLater();
    });
}

void SoloAudio::add(int index, int rate, const QVector<float> &samples)
{
    if (rate != SoloQueue::rate) return;
    QMutexLocker l(&m_lock);
    m_queue.add(samples, index);
}

void SoloAudio::setVolume(int index, double v)
{
    QMutexLocker l(&m_lock);
    m_volumes[index] = float(v * v);
}

void SoloAudio::setMuted(bool on)
{
    QMutexLocker l(&m_lock);
    m_muted = on;
}

qint64 SoloAudio::readData(char *data, qint64 maxlen)
{
    const qint64 frames = maxlen / qint64(sizeof(float));
    auto *out = reinterpret_cast<float *>(data);
    QMutexLocker l(&m_lock);
    const float v = m_muted ? 0 : m_volumes.value(m_queue.index(), 0);
    for (qint64 i = 0; i < frames; ++i) {
        float x = 0;
        if (m_queue.next(x)) x = std::clamp(x, -1.0f, 1.0f) * v;
        out[i] = x;
    }
    return frames * qint64(sizeof(float));
}

} // namespace rack
