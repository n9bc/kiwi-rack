// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the local connection the Front End screens plug into (ADR 0010).
//
// A WebSocket server on 127.0.0.1. See docs/front-end-protocol.md.
#pragma once

#include "rack/Rack.h"

#include <QObject>
#include <QTimer>
#include <QWebSocketServer>

#include <QList>

namespace kr::rack {

class RackServer : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 kDefaultPort = 40110;

    RackServer(Rack &rack, QObject *parent = nullptr);
    ~RackServer() override;

    bool listen(quint16 port = kDefaultPort);
    quint16 port() const { return server_.serverPort(); }
    QByteArray stateJson() const;

private:
    void onNewConnection();
    void onText(const QString &text);
    void sendState();
    void sendError(QWebSocket *client, const QString &message);
    void broadcast(const QByteArray &binary);

    Rack &rack_;
    QWebSocketServer server_;
    QList<QWebSocket *> clients_;
    QTimer stateTimer_;
    QTimer vfoReport_;
};

}  // namespace kr::rack
