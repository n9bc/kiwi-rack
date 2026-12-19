// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "fakes/FakeTciServer.h"

#include <utility>

namespace kr::test {

FakeTciServer::FakeTciServer(QObject *parent)
    : QObject(parent), server_(QStringLiteral("fake-tci"), QWebSocketServer::NonSecureMode) {
    server_.listen(QHostAddress::LocalHost, 0);
    connect(&server_, &QWebSocketServer::newConnection, this, [this] {
        QWebSocket *s = server_.nextPendingConnection();
        clients_.append(s);
        connect(s, &QWebSocket::textMessageReceived, this, [this](const QString &m) {
            received_.append(m);
            emit lineReceived(m);
        });
        connect(s, &QWebSocket::disconnected, this, [this, s] {
            clients_.removeAll(s);
            s->deleteLater();
        });
        s->sendTextMessage(QStringLiteral("protocol:ExpertSDR3,2.0;device:SunSDR2PRO;"));
        for (const QString &l : initial_) s->sendTextMessage(l);
        s->sendTextMessage(QStringLiteral("ready;"));
    });
}

FakeTciServer::~FakeTciServer() {
    const QList<QWebSocket *> clients = std::exchange(clients_, {});
    for (QWebSocket *s : clients) {
        s->disconnect(this);
        s->abort();
        delete s;
    }
    server_.close();
}

QUrl FakeTciServer::url() const {
    return QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server_.serverPort()));
}

void FakeTciServer::send(const QString &line) {
    for (QWebSocket *s : clients_) s->sendTextMessage(line);
}

void FakeTciServer::dropClients() {
    const QList<QWebSocket *> clients = clients_;
    for (QWebSocket *s : clients) s->close();
}

}  // namespace kr::test
