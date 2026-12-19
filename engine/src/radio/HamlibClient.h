// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: a radio followed through Hamlib's rigctld (ADR 0015). rigctld
// does not report changes, so this asks for frequency, mode, PTT and split
// four times a second. It cannot key a tune carrier.
#pragma once

#include "radio/HamlibProtocol.h"
#include "radio/RadioLink.h"

#include <QElapsedTimer>
#include <QTcpSocket>
#include <QTimer>

namespace kr::radio {

class HamlibClient : public RadioLink {
    Q_OBJECT
public:
    // `address`: "host:port" of rigctld; the port defaults to 4532.
    explicit HamlibClient(const QString &address, QObject *parent = nullptr);
    ~HamlibClient() override;
    void open() override;
    void send(const QString &tciLine) override;
    bool canTune() const override { return false; }
    QString describe() const override;

    static constexpr int kPollMs = 250;

private:
    void poll();
    void write(const QString &text);
    void onReadyRead();

    QString host_;
    quint16 port_ = 4532;
    QTcpSocket socket_;
    QTimer retry_;
    QTimer poll_;
    QElapsedTimer waiting_;     // since the oldest unanswered query
    int outstanding_ = 0;       // answers still to come
    hamlib::ReplyReader reader_;
    hamlib::Translator translator_;
};

}  // namespace kr::radio
