// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the TCI connection to the user's SDR program. Reconnects on its
// own; while it is down the Rack keeps the last Master VFO (HANDOFF).
#pragma once

#include "radio/RadioLink.h"
#include "tci/TciParser.h"

#include <QTimer>
#include <QUrl>
#include <QWebSocket>

namespace kr::tci {

class TciClient : public kr::radio::RadioLink {
    Q_OBJECT
public:
    explicit TciClient(QUrl url, QObject *parent = nullptr);
    ~TciClient() override;
    void open() override;
    // Sends one TCI command line, such as "vfo:0,0,7151000;". Dropped while not connected.
    void send(const QString &line) override;
    QString describe() const override { return url_.toString(); }

private:
    void onText(const QString &frame);

    QUrl url_;
    QWebSocket socket_;
    QTimer retry_;
};

}  // namespace kr::tci
