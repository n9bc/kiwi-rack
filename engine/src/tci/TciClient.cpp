// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "tci/TciClient.h"

namespace kr::tci {

TciClient::TciClient(QUrl url, QObject *parent) : QObject(parent), url_(std::move(url)) {
    retry_.setInterval(2000);
    retry_.setSingleShot(true);
    connect(&retry_, &QTimer::timeout, this, &TciClient::open);
    connect(&socket_, &QWebSocket::connected, this, [this] { setConnected(true); });
    connect(&socket_, &QWebSocket::disconnected, this, [this] {
        setConnected(false);
        retry_.start();
    });
    connect(&socket_, &QWebSocket::textMessageReceived, this, &TciClient::onText);
    // Binary frames carry audio; the Rack does not use them yet.
}

TciClient::~TciClient() {
    // Closing the socket emits disconnected(), which would restart retry_.
    socket_.disconnect(this);
    retry_.stop();
    socket_.abort();
}

void TciClient::open() { socket_.open(url_); }

void TciClient::send(const QString &line) {
    if (connected_) socket_.sendTextMessage(line);
}

void TciClient::onText(const QString &frame) {
    for (const Command &c : parse(frame)) emit command(c);
}

void TciClient::setConnected(bool c) {
    if (connected_ == c) return;
    connected_ = c;
    emit connectedChanged(c);
}

}  // namespace kr::tci
