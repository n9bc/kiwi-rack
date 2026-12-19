// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "kiwi/KiwiClient.h"

#include <algorithm>

#include <QDateTime>
#include <QUrl>

namespace kr::kiwi {

KiwiClient::KiwiClient(QString host, int port, QString clientName, QObject *parent)
    : QObject(parent), host_(std::move(host)), port_(port), clientName_(std::move(clientName)) {
    connect(&socket_, &QWebSocket::connected, this, &KiwiClient::onConnected);
    connect(&socket_, &QWebSocket::binaryMessageReceived, this, &KiwiClient::onBinary);
    connect(&socket_, &QWebSocket::textMessageReceived, this, &KiwiClient::onText);
    connect(&socket_, &QWebSocket::disconnected, this, &KiwiClient::onDisconnected);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(&socket_, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
#else
    connect(&socket_, qOverload<QAbstractSocket::SocketError>(&QWebSocket::error), this,
            [this](QAbstractSocket::SocketError) {
#endif
        end(EndReason::Error, socket_.errorString());
    });
    // The Kiwi drops a client that sends nothing for a while (rx_sound.cpp).
    keepalive_.setInterval(1000);
    connect(&keepalive_, &QTimer::timeout, this, [this] { send(keepaliveCommand()); });
    // Time left before the Kiwi's limits end this channel. Asking does not
    // count as activity (rx_cmd.cpp), so it never stretches a limit.
    users_.setInterval(30 * 1000);
    connect(&users_, &QTimer::timeout, this, [this] { send(getUsersCommand()); });
}

KiwiClient::~KiwiClient() {
    keepalive_.stop();
    users_.stop();
    socket_.disconnect(this);
    socket_.abort();
}

void KiwiClient::open() {
    if (state_ == State::Connecting || state_ == State::Receiving) return;
    streaming_ = false;
    sampleRate_ = 0.0;
    setState(State::Connecting);
    // The path's timestamp also lets a waterfall stream share this channel.
    const QString url = QStringLiteral("ws://%1:%2/%3/SND")
                            .arg(host_).arg(port_).arg(QDateTime::currentSecsSinceEpoch());
    socket_.open(QUrl(url));
}

void KiwiClient::close() {
    keepalive_.stop();
    users_.stop();
    if (state_ == State::Ended || state_ == State::Idle) return;
    state_ = State::Ended;    // a deliberate close is not reported as an end
    // A socket that never connected is dropped; close() would try to write.
    if (socket_.state() == QAbstractSocket::ConnectedState) socket_.close();
    else socket_.abort();
    emit stateChanged(state_);
}

int KiwiClient::halfWidthHz() const {
    // ±5 kHz is what kiwiclient asks for in I/Q mode. Some Kiwis (seen on
    // v1.902 in 8 channel mode) ignore a wider request and keep a narrow
    // default passband, which hides most of the I/Q.
    const double rate = sampleRate_ > 0 ? sampleRate_ : 12000.0;
    return std::min(int(rate / 2.0) - 1, 5000);
}

void KiwiClient::tune(double frequencyHz) {
    pendingHz_ = frequencyHz;
    if (!streaming_) return;
    tunedHz_ = frequencyHz;
    const double basebandKHz = frequencyHz / 1000.0 - offsetKHz_;
    send(iqModeCommand(basebandKHz, halfWidthHz()));
}

void KiwiClient::setManualGain(int manualGain) {
    manualGain_ = manualGain;
    if (streaming_) send(manualGainCommand(manualGain_));
}

void KiwiClient::setNoiseBlanker(bool on, int threshold) {
    if (noiseBlanker_ == on && (!on || nbThreshold_ == threshold)) return;
    noiseBlanker_ = on;
    nbThreshold_ = threshold;
    if (streaming_)
        for (const QString &c : noiseBlankerCommands(noiseBlanker_, 100, nbThreshold_)) send(c);
}

void KiwiClient::onConnected() {
    send(authCommand());
    keepalive_.start();
}

void KiwiClient::onBinary(const QByteArray &message) {
    if (message.startsWith("MSG")) {
        onMsg(message.mid(3));
    } else if (message.startsWith("SND")) {
        if (auto frame = parseSndIq(message)) {
            // Ask for the passband once more when the stream starts, in case
            // the first request came before the channel was ready.
            if (!resent_ && tunedHz_ > 0) {
                resent_ = true;
                send(iqModeCommand(tunedHz_ / 1000.0 - offsetKHz_, halfWidthHz()));
            }
            emit iqReceived(*frame);
        }
    }
}

void KiwiClient::onText(const QString &message) { onBinary(message.toUtf8()); }

void KiwiClient::onMsg(const QByteArray &body) {
    for (const MsgParam &p : parseMsgBody(body)) {
        const EndReason reason = endReasonFor(p);
        if (reason != EndReason::None) {
            end(reason, p.value);
            return;
        }
        if (p.name == u"audio_rate") {
            send(audioRateCommand(p.value.toInt(), 48000));
        } else if (p.name == u"sample_rate") {
            sampleRate_ = p.value.toDouble();
            emit sampleRateKnown(sampleRate_);
            startStreaming();
        } else if (p.name == u"freq_offset") {
            offsetKHz_ = p.value.toDouble();
        } else if (p.name == u"bandwidth") {
            bandwidthKHz_ = p.value.toDouble() / 1000.0;
        } else if (p.name == u"user_cb") {
            const auto own = findOwnUser(parseUsers(p.value), clientName_, tunedHz_);
            if (own) emit timeLeft(own->limitType ? own->secondsLeft : 0, own->limitType);
        }
    }
}

void KiwiClient::startStreaming() {
    send(squelchOffCommand());
    send(identCommand(clientName_));
    send(compressionOffCommand());
    send(manualGainCommand(manualGain_));
    if (noiseBlanker_)
        for (const QString &c : noiseBlankerCommands(true, 100, nbThreshold_)) send(c);
    streaming_ = true;
    QTimer::singleShot(3000, this, [this] { if (streaming_) send(getUsersCommand()); });
    users_.start();
    setState(State::Receiving);
    if (pendingHz_ > 0) tune(pendingHz_);
    send(keepaliveCommand());
}

void KiwiClient::onDisconnected() {
    end(EndReason::Closed, socket_.closeReason());
}

void KiwiClient::send(const QString &command) {
    if (socket_.state() == QAbstractSocket::ConnectedState) socket_.sendTextMessage(command);
}

void KiwiClient::setState(State s) {
    if (state_ == s) return;
    state_ = s;
    emit stateChanged(state_);
}

void KiwiClient::end(EndReason reason, const QString &detail) {
    if (state_ == State::Ended || state_ == State::Idle) return;
    keepalive_.stop();
    users_.stop();
    streaming_ = false;
    setState(State::Ended);
    emit ended(reason, detail);
    socket_.abort();
}

}  // namespace kr::kiwi
