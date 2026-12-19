// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: one connection to one KiwiSDR, receiving uncompressed I/Q with the
// Kiwi's AGC off at a fixed manual gain (ADR 0001).
#pragma once

#include "kiwi/KiwiProtocol.h"

#include <QObject>
#include <QTimer>
#include <QWebSocket>

namespace kr::kiwi {

class KiwiClient : public QObject {
    Q_OBJECT
public:
    enum class State { Idle, Connecting, Receiving, Ended };
    Q_ENUM(State)

    KiwiClient(QString host, int port, QString clientName, QObject *parent = nullptr);
    ~KiwiClient() override;

    void open();
    void close();

    // Tune the Kiwi's I/Q channel, in Hz at the antenna. The Kiwi's own
    // frequency offset (for converters) is removed before sending.
    void tune(double frequencyHz);
    void setManualGain(int manualGain);
    // The Kiwi's own noise blanker on this channel.
    /// The Kiwi's own noise blanker, with its threshold (0-100).
    void setNoiseBlanker(bool on, int threshold = 50);

    State state() const { return state_; }
    double sampleRate() const { return sampleRate_; }
    // Half the usable I/Q width in Hz (the server clamps to rate/2 - 1).
    int halfWidthHz() const;
    // The Kiwi's tuning range in Hz at the antenna.
    double minFrequencyHz() const { return offsetKHz_ * 1000.0; }
    double maxFrequencyHz() const { return (offsetKHz_ + bandwidthKHz_) * 1000.0; }
    double tunedFrequencyHz() const { return tunedHz_; }
    QString host() const { return host_; }
    int port() const { return port_; }

signals:
    void stateChanged(kr::kiwi::KiwiClient::State state);
    void sampleRateKnown(double rate);
    void iqReceived(const kr::kiwi::SndFrame &frame);
    void ended(kr::kiwi::EndReason reason, const QString &detail);
    // How long the Kiwi will keep this channel before its time limit ends it
    // (limitType 1: inactivity, 2: 24 hour per-IP limit); limitType 0: no limit.
    void timeLeft(int seconds, int limitType);

private:
    void onConnected();
    void onBinary(const QByteArray &message);
    void onText(const QString &message);
    void onMsg(const QByteArray &body);
    void onDisconnected();
    void startStreaming();
    void send(const QString &command);
    void setState(State s);
    void end(EndReason reason, const QString &detail);

    QString host_;
    int port_;
    QString clientName_;
    QWebSocket socket_;
    QTimer keepalive_;
    QTimer users_;
    State state_ = State::Idle;
    double sampleRate_ = 0.0;
    double offsetKHz_ = 0.0;
    double bandwidthKHz_ = 30000.0;
    double tunedHz_ = 0.0;
    double pendingHz_ = 0.0;
    int manualGain_ = 50;
    bool noiseBlanker_ = false;
    int nbThreshold_ = 50;
    bool streaming_ = false;
    bool resent_ = false;
};

}  // namespace kr::kiwi
