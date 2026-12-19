// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "radio/FlexClient.h"

#include <QLoggingCategory>
#include <QNetworkDatagram>

Q_LOGGING_CATEGORY(lcFlex, "kr.flex")

namespace kr::radio {

static constexpr quint16 kFlexPort = 4992;

FlexClient::FlexClient(const QString &address, QObject *parent)
    : RadioLink(parent), address_(address.trimmed()) {
    retry_.setInterval(2000);
    retry_.setSingleShot(true);
    connect(&retry_, &QTimer::timeout, this, &FlexClient::open);
    connect(&socket_, &QTcpSocket::readyRead, this, &FlexClient::onReadyRead);
    connect(&socket_, &QTcpSocket::disconnected, this, [this] {
        ready_ = false;
        setConnected(false);
        retry_.start();
    });
    connect(&socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (socket_.state() != QAbstractSocket::ConnectedState && !retry_.isActive()) retry_.start();
    });
    connect(&discovery_, &QUdpSocket::readyRead, this, &FlexClient::onDatagrams);
}

FlexClient::~FlexClient() {
    socket_.disconnect(this);
    retry_.stop();
    socket_.abort();
}

void FlexClient::open() {
    if (!address_.isEmpty()) {
        const int colon = address_.lastIndexOf(u':');
        const bool hasPort = colon > 0 && address_.mid(colon + 1).toUShort() > 0;
        connectTo(hasPort ? address_.left(colon) : address_,
                  hasPort ? address_.mid(colon + 1).toUShort() : kFlexPort);
        return;
    }
    // Find the radio: it broadcasts itself about once a second.
    if (discovery_.state() != QAbstractSocket::BoundState &&
        !discovery_.bind(QHostAddress::AnyIPv4, kFlexPort,
                         QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        qCWarning(lcFlex) << "cannot listen for FlexRadio discovery:" << discovery_.errorString();
        retry_.start();
    }
}

void FlexClient::onDatagrams() {
    while (discovery_.hasPendingDatagrams()) {
        const flex::Found f = flex::parseDiscovery(discovery_.receiveDatagram().data());
        if (!f.valid() || socket_.state() != QAbstractSocket::UnconnectedState) continue;
        model_ = f.nickname.isEmpty() ? f.model : QStringLiteral("%1 \"%2\"").arg(f.model, f.nickname);
        qCInfo(lcFlex) << "found" << model_ << "at" << f.ip;
        connectTo(f.ip, quint16(f.port));
    }
}

void FlexClient::connectTo(const QString &host, quint16 port) {
    if (socket_.state() != QAbstractSocket::UnconnectedState) return;
    host_ = host;
    port_ = port;
    buffer_.clear();
    translator_.reset();
    ready_ = false;
    socket_.connectToHost(host, port);
}

void FlexClient::onReadyRead() {
    buffer_ += socket_.readAll();
    int nl;
    while ((nl = buffer_.indexOf('\n')) >= 0) {
        const QString line = QString::fromUtf8(buffer_.left(nl));
        buffer_.remove(0, nl + 1);
        onLine(line);
    }
}

void FlexClient::onLine(const QString &raw) {
    const flex::Line l = flex::parseLine(raw);
    switch (l.type) {
    case flex::Line::Handle:
        // The radio is ready for commands once it has given us a handle.
        ready_ = true;
        sendFlex(QStringLiteral("sub slice all"));
        sendFlex(QStringLiteral("sub tx all"));
        sendFlex(QStringLiteral("sub radio all"));
        setConnected(true);
        return;
    case flex::Line::Reply:
        if (l.error != 0) qCWarning(lcFlex) << "radio refused command" << l.seq << Qt::hex << l.error << l.text;
        return;
    case flex::Line::Status:
        for (const auto &c : translator_.apply(l)) emit command(c);
        return;
    default:
        return;
    }
}

void FlexClient::sendFlex(const QString &cmd) {
    if (!ready_) return;
    socket_.write(QStringLiteral("C%1|%2\n").arg(++seq_).arg(cmd).toUtf8());
}

void FlexClient::send(const QString &tciLine) {
    if (!isConnected()) return;
    for (const auto &c : kr::tci::parse(tciLine))
        for (const QString &f : translator_.toFlex(c)) sendFlex(f);
}

QString FlexClient::describe() const {
    const QString who = model_.isEmpty() ? QStringLiteral("FlexRadio") : model_;
    return host_.isEmpty() ? who + QStringLiteral(" (searching the network)") : who + QStringLiteral(" at ") + host_;
}

}  // namespace kr::radio
