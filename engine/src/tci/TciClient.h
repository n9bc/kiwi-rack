// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the TCI connection to the user's SDR program. Reconnects on its
// own; while it is down the Rack keeps the last Master VFO (HANDOFF).
#pragma once

#include "tci/TciParser.h"

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QWebSocket>

namespace kr::tci {

class TciClient : public QObject {
    Q_OBJECT
public:
    explicit TciClient(QUrl url, QObject *parent = nullptr);
    ~TciClient() override;
    void open();
    bool isConnected() const { return connected_; }
    // Sends one TCI command line, such as "vfo:0,0,7151000;". Dropped while not connected.
    void send(const QString &line);

signals:
    void command(const kr::tci::Command &command);
    void connectedChanged(bool connected);

private:
    void onText(const QString &frame);
    void setConnected(bool c);

    QUrl url_;
    QWebSocket socket_;
    QTimer retry_;
    bool connected_ = false;
};

}  // namespace kr::tci
