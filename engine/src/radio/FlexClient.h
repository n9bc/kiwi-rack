// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: a FlexRadio 6000/8000 followed over the SmartSDR TCP API
// (ADR 0015). With no address it listens for the radio's discovery broadcast
// on UDP 4992 and connects to the first radio it hears. Reconnects on its own.
#pragma once

#include "radio/FlexProtocol.h"
#include "radio/RadioLink.h"

#include <QTcpSocket>
#include <QTimer>
#include <QUdpSocket>

namespace kr::radio {

class FlexClient : public RadioLink {
    Q_OBJECT
public:
    // `address`: "host" or "host:port"; empty finds the radio on the network.
    explicit FlexClient(const QString &address, QObject *parent = nullptr);
    ~FlexClient() override;
    void open() override;
    void send(const QString &tciLine) override;
    QString describe() const override;

private:
    void connectTo(const QString &host, quint16 port);
    void onReadyRead();
    void onLine(const QString &line);
    void sendFlex(const QString &cmd);
    void onDatagrams();

    QString address_;
    QString host_;
    quint16 port_ = 4992;
    QString model_;
    QTcpSocket socket_;
    QUdpSocket discovery_;
    QTimer retry_;
    QByteArray buffer_;
    int seq_ = 0;
    bool ready_ = false;
    flex::Translator translator_;
};

}  // namespace kr::radio
