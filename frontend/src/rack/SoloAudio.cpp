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
    History &h = m_history[index];
    if (h.ring.isEmpty()) h.ring.resize(SoloQueue::rate * historySeconds);
    for (float x : samples) {
        h.ring[h.head] = x;
        if (++h.head == h.ring.size()) {
            h.head = 0;
            h.full = true;
        }
    }
}

bool SoloAudio::replay(int index)
{
    QMutexLocker l(&m_lock);
    const auto it = m_history.constFind(index);
    if (it == m_history.constEnd() || (!it->full && it->head == 0)) return false;
    // Oldest first.
    m_replay = it->full ? it->ring.mid(it->head) + it->ring.mid(0, it->head) : it->ring.mid(0, it->head);
    m_replayAt = 0;
    m_replayIndex = index;
    m_replayFile.clear();
    return true;
}

void SoloAudio::playFile(const QString &name, const QVector<float> &samples)
{
    QMutexLocker l(&m_lock);
    m_replay = samples;
    m_replayAt = 0;
    m_replayIndex = -1;
    m_replayFile = samples.isEmpty() ? QString() : name;
}

void SoloAudio::stopReplay()
{
    QMutexLocker l(&m_lock);
    m_replay.clear();
    m_replayIndex = -1;
    m_replayFile.clear();
}

QString SoloAudio::playingFile() const
{
    QMutexLocker l(&m_lock);
    return m_replayFile;
}

int SoloAudio::replaying() const
{
    QMutexLocker l(&m_lock);
    return m_replayIndex;
}

double SoloAudio::heldSeconds(int index) const
{
    QMutexLocker l(&m_lock);
    const auto it = m_history.constFind(index);
    if (it == m_history.constEnd()) return 0;
    return double(it->full ? it->ring.size() : it->head) / SoloQueue::rate;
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
    if (m_replayIndex >= 0 || !m_replayFile.isEmpty()) {
        // Replaying: the live audio keeps arriving and is skipped (the queue drops what it can't hold).
        const float v = m_muted ? 0 : m_replayIndex >= 0 ? m_volumes.value(m_replayIndex, 0) : fileVolume;
        float skip = 0;
        for (qint64 i = 0; i < frames; ++i) {
            m_queue.next(skip);
            out[i] = m_replayAt < m_replay.size() ? std::clamp(m_replay[m_replayAt++], -1.0f, 1.0f) * v : 0;
        }
        if (m_replayAt >= m_replay.size()) {
            m_replay.clear();
            m_replayIndex = -1;
            m_replayFile.clear();
        }
        return frames * qint64(sizeof(float));
    }
    const float v = m_muted ? 0 : m_volumes.value(m_queue.index(), 0);
    for (qint64 i = 0; i < frames; ++i) {
        float x = 0;
        if (m_queue.next(x)) x = std::clamp(x, -1.0f, 1.0f) * v;
        out[i] = x;
    }
    return frames * qint64(sizeof(float));
}

} // namespace rack
