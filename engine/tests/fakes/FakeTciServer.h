// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack tests: a fake SDR program with a TCI server. Sends what Lyra sends
// on connect, then whatever a test scripts.
#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <QWebSocket>
#include <QWebSocketServer>

namespace kr::test {

class FakeTciServer : public QObject {
    Q_OBJECT
public:
    explicit FakeTciServer(QObject *parent = nullptr);
    ~FakeTciServer() override;

    QUrl url() const;
    // Lines sent to each new client before "ready;".
    void setInitialState(const QStringList &lines) { initial_ = lines; }
    void send(const QString &line);        // to every client
    void dropClients();
    int clientCount() const { return int(clients_.size()); }
    // Every text frame a client has sent, oldest first.
    QStringList received() const { return received_; }

signals:
    // A text frame from a client.
    void lineReceived(const QString &line);

private:
    QWebSocketServer server_;
    QList<QWebSocket *> clients_;
    QStringList initial_;
    QStringList received_;
};

}  // namespace kr::test
