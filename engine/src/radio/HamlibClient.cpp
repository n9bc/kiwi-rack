// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "radio/HamlibClient.h"

#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcHamlib, "kr.hamlib")

namespace kr::radio {

HamlibClient::HamlibClient(const QString &address, QObject *parent) : RadioLink(parent) {
    const QString a = address.trimmed();
    const int colon = a.lastIndexOf(u':');
    if (colon > 0 && a.mid(colon + 1).toUShort() > 0) {
        host_ = a.left(colon);
        port_ = a.mid(colon + 1).toUShort();
    } else {
        host_ = a.isEmpty() ? QStringLiteral("127.0.0.1") : a;
    }
    retry_.setInterval(2000);
    retry_.setSingleShot(true);
    connect(&retry_, &QTimer::timeout, this, &HamlibClient::open);
    poll_.setInterval(kPollMs);
    connect(&poll_, &QTimer::timeout, this, &HamlibClient::poll);
    connect(&socket_, &QTcpSocket::connected, this, [this] {
        outstanding_ = 0;
        poll();
        poll_.start();
    });
    connect(&socket_, &QTcpSocket::readyRead, this, &HamlibClient::onReadyRead);
    connect(&socket_, &QTcpSocket::disconnected, this, [this] {
        poll_.stop();
        setConnected(false);
        retry_.start();
    });
    connect(&socket_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (socket_.state() != QAbstractSocket::ConnectedState && !retry_.isActive()) retry_.start();
    });
}

HamlibClient::~HamlibClient() {
    socket_.disconnect(this);
    retry_.stop();
    poll_.stop();
    socket_.abort();
}

void HamlibClient::open() {
    if (socket_.state() != QAbstractSocket::UnconnectedState) return;
    reader_ = {};
    translator_.reset();
    socket_.connectToHost(host_, port_);
}

void HamlibClient::write(const QString &text) {
    if (outstanding_ == 0) waiting_.start();
    outstanding_ += int(text.count(u'\n'));
    socket_.write(text.toUtf8());
}

void HamlibClient::poll() {
    if (outstanding_ > 0) {
        // rigctld answers every query; silence means the rig or rigctld is stuck.
        if (waiting_.elapsed() > 3000) {
            qCWarning(lcHamlib) << "rigctld stopped answering; reconnecting";
            socket_.abort();
            poll_.stop();
            setConnected(false);
            retry_.start();
        }
        return;
    }
    write(hamlib::pollQueries(translator_.split()));
}

void HamlibClient::onReadyRead() {
    for (const hamlib::Reply &r : reader_.feed(QString::fromUtf8(socket_.readAll()))) {
        outstanding_ = std::max(0, outstanding_ - 1);
        if (outstanding_ == 0) waiting_.start();
        // The radio counts as connected once rigctld has told us its frequency.
        if (r.command == u"get_freq" && r.result == 0) setConnected(true);
        if (r.result != 0 && r.command.startsWith(u"set_"))
            qCWarning(lcHamlib) << "rigctld refused" << r.command << "error" << r.result;
        for (const auto &c : translator_.apply(r)) emit command(c);
    }
}

void HamlibClient::send(const QString &tciLine) {
    if (!isConnected()) return;
    for (const auto &c : kr::tci::parse(tciLine))
        for (const QString &h : translator_.toHamlib(c)) write(h + u'\n');
}

QString HamlibClient::describe() const {
    return QStringLiteral("rigctld at %1:%2").arg(host_).arg(port_);
}

}  // namespace kr::radio
