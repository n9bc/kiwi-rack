// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack tests: a fake KiwiSDR that speaks enough of the protocol for the
// Rack: auth, sample rate, I/Q streaming in real time, and end messages.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QWebSocket>
#include <QWebSocketServer>

#include <complex>
#include <random>

namespace kr::test {

class FakeKiwiServer : public QObject {
    Q_OBJECT
public:
    explicit FakeKiwiServer(QObject *parent = nullptr);
    ~FakeKiwiServer() override;

    quint16 port() const { return server_.serverPort(); }

    // What a connecting client is told.
    void setRefusal(const QString &msg) { refusal_ = msg; }      // e.g. "too_busy=4"
    void setGpsTimestamps(bool on) { gps_ = on; }

    // The signal: a carrier at `toneHz` (antenna frequency) with this amplitude,
    // on a noise floor of `noiseRms` (full scale 32768).
    void setTone(double toneHz, double amplitude) { toneHz_ = toneHz; toneAmp_ = amplitude; }
    void setToneOn(bool on) { toneOn_ = on; }
    void setNoise(double rms) { noiseRms_ = rms; }
    // The I/Q rate: 12000, or 20250 for a Kiwi in its three channel mode.
    void setRate(int rate) { rate_ = rate; }

    // Sends a MSG to the connected client (e.g. "inactivity_timeout=30").
    void sendMsg(const QString &msg);

    QStringList received() const { return received_; }
    double tunedHz() const { return tunedKHz_ * 1000.0; }
    bool clientConnected() const { return client_ != nullptr; }

private:
    void onNewConnection();
    void onText(const QString &text);
    void stream();
    void sendBinary(const QByteArray &b);

    QWebSocketServer server_;
    QWebSocket *client_ = nullptr;
    QTimer timer_;
    QElapsedTimer clock_;
    qint64 samplesSent_ = 0;
    quint32 seq_ = 0;
    QStringList received_;
    QString refusal_;
    bool gps_ = false;
    double tunedKHz_ = 0.0;
    double toneHz_ = 0.0;
    double toneAmp_ = 0.0;
    bool toneOn_ = false;
    double noiseRms_ = 30.0;
    double phase_ = 0.0;
    std::mt19937 rng_{1234};
    int rate_ = 12000;
    static constexpr int kBlock = 512;
};

}  // namespace kr::test
