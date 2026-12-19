// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// Plays the Solo radio's audio at the volume its own face is set to. The samples wait in a queue
// that fills to `prime` (150 ms) before any are let out, so network jitter isn't heard, and that
// drops back to `prime` when the Kiwi's clock runs ahead of the computer's. The sink runs on its
// own thread so a busy window never makes it stutter. The last 30 seconds heard from each radio
// are kept, so the REPLAY key can play them again; a saved Recording can be played the same way.

#include <QHash>
#include <QIODevice>
#include <QMutex>
#include <QObject>
#include <QThread>
#include <QVector>

class QAudioSink;

namespace rack {

class SoloQueue {
public:
    static constexpr int rate = 48000, prime = 7200, limit = 24000;
    int index() const { return m_index; }
    int waiting() const { return int(m_samples.size()) - m_read; }
    void add(const QVector<float> &more, int from);
    /// The next sample, or false for silence.
    bool next(float &out);

private:
    QVector<float> m_samples;
    int m_read = 0, m_index = -1;
    bool m_primed = false;
};

class SoloAudio : public QIODevice {
    Q_OBJECT
public:
    explicit SoloAudio(QObject *parent = nullptr);
    ~SoloAudio() override;

    void start();
    /// Takes samples from the engine (any thread).
    void add(int index, int rate, const QVector<float> &samples);
    /// 0 is silent; the curve is squared, so a knob's travel sounds even.
    void setVolume(int index, double v);
    /// Silences everything (the top bar's RX switch), without stopping the stream.
    void setMuted(bool on);

    static constexpr int historySeconds = 30;
    /// Plays the last 30 seconds heard from radio `index` instead of the live audio; false when
    /// nothing has been heard from it yet. Live audio comes back when it ends.
    bool replay(int index);
    void stopReplay();
    /// Plays a saved Recording instead of the live audio, at a fixed level (no face's volume
    /// knob applies to a file). `name` says which (see playingFile). Live audio comes back when it ends.
    void playFile(const QString &name, const QVector<float> &samples);
    /// The radio being replayed, or -1 (also while a file plays).
    int replaying() const;
    /// The file playing, or empty.
    QString playingFile() const;
    /// Seconds of audio kept for radio `index`.
    double heldSeconds(int index) const;

protected:
    qint64 readData(char *data, qint64 maxlen) override;
    qint64 writeData(const char *, qint64) override { return -1; }
    qint64 bytesAvailable() const override { return 4096 + QIODevice::bytesAvailable(); }

private:
    mutable QMutex m_lock;
    SoloQueue m_queue;
    /// Per radio: a ring of its last 30 s, and where the next sample goes.
    struct History {
        QVector<float> ring;
        int head = 0;
        bool full = false;
    };
    QHash<int, History> m_history;
    QVector<float> m_replay;
    int m_replayAt = 0, m_replayIndex = -1;
    /// A Recording playing instead of a radio's last 30 s.
    QString m_replayFile;
    static constexpr float fileVolume = 0.5f;
    QHash<int, float> m_volumes;
    bool m_muted = false;
    QThread m_thread;
    QAudioSink *m_sink = nullptr;
};

} // namespace rack
