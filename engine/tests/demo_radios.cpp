// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// kiwi-rack-demo-radios <rack.json>: six fake KiwiSDRs and a fake SDR program (TCI), on this
// computer, and a rack.json that points the engine at them. For trying the Front End with no
// Kiwis and no radio:
//   kiwi-rack-demo-radios /tmp/demo/rack.json &
//   kiwi-rack-engine --config /tmp/demo/rack.json
//   nicerack
// Type `key` and `unkey` (then Enter) to key and unkey the fake radio, as if you had pressed your
// PTT. From the first `key` on, the signal is yours: the Kiwis hear it only while keyed, so an Over
// and the Audio Check can be tried too. (The Hearing test needs 2 s of quiet before key-up, so the
// first key waits that long after silencing the signal.)
#include "fakes/FakeKiwiServer.h"
#include "fakes/FakeTciServer.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSocketNotifier>
#include <QTimer>
#include <cstdio>
#include <QTextStream>

using namespace kr::test;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().size() < 2) {
        QTextStream(stderr) << "usage: kiwi-rack-demo-radios <rack.json>\n";
        return 2;
    }
    const QString path = app.arguments()[1];
    FakeTciServer tci;
    tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;"),
                         QStringLiteral("dds:0,7151000;vfo:0,0,7151000;trx:0,false;")});
    // Like a real SDR program, the fake radio retunes when a client sets its VFO (a face's dial or
    // keypad) and tells every client its new frequency.
    QObject::connect(&tci, &FakeTciServer::lineReceived, &app, [&tci](const QString &frame) {
        for (const QString &cmd : frame.split(';', Qt::SkipEmptyParts)) {
            const QStringList p = cmd.trimmed().split(':');
            if (p.size() != 2 || p[0].toLower() != "vfo") continue;
            const QStringList a = p[1].split(',');
            if (a.size() != 3 || a[0] != "0" || a[1] != "0") continue;
            tci.send(QStringLiteral("vfo:0,0,%1;dds:0,%1;").arg(a[2]));
        }
    });
    const char *names[] = {"Twente", "Hack Green", "Bodø", "Kuju", "Utah", "Wellington"};
    // A signal 1 kHz into USB, strong on some Kiwis and lost in the noise on others.
    const double levels[] = {3000, 800, 200, 60, 1500, 15};
    QJsonArray fronts;
    QList<FakeKiwiServer *> kiwis;
    for (int i = 0; i < 6; ++i) {
        auto *k = new FakeKiwiServer(&app);
        k->setTone(7152000.0, levels[i]);
        k->setToneOn(true);
        k->setGpsTimestamps(i % 2 == 0);
        kiwis << k;
        fronts.append(QJsonObject{{"name", names[i]}, {"host", "127.0.0.1"}, {"port", int(k->port())},
                                  {"manualGain", 50}, {"poweredOn", true}});
    }
    const QString dir = QFileInfo(path).absolutePath();
    QDir().mkpath(dir);
    const QJsonObject config{{"tci", tci.url().toString()},
                             {"clientName", "N0DEMO"},     // the fake Kiwis need a callsign too
                             {"recordingsRoot", dir + "/recordings"},
                             {"armed", false},
                             {"directoryUrl", "http://127.0.0.1:9/none"},
                             {"frontEnds", fronts}};
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        QTextStream(stderr) << "cannot write " << path << "\n";
        return 1;
    }
    f.write(QJsonDocument(config).toJson());
    f.close();
    QTextStream(stdout) << "TCI " << tci.url().toString() << ", six Kiwis; config written to " << path << "\n"
                        << "Type key or unkey to key the fake radio\n";
    // key / unkey on standard input: the fake radio reports TX, and the Kiwis hear the signal only then.
    QSocketNotifier input(fileno(stdin), QSocketNotifier::Read);
    bool keying = false;
    QObject::connect(&input, &QSocketNotifier::activated, &app, [&] {
        char line[64];
        if (!fgets(line, sizeof line, stdin)) {
            input.setEnabled(false);
            return;
        }
        const QString cmd = QString::fromLatin1(line).trimmed();
        if (cmd != "key" && cmd != "unkey") return;
        const bool on = cmd == "key";
        auto apply = [&tci, &kiwis, on] {
            for (auto *k : kiwis) k->setToneOn(on);
            tci.send(on ? QStringLiteral("trx:0,true;") : QStringLiteral("trx:0,false;"));
            QTextStream(stdout) << (on ? "Keyed" : "Unkeyed") << Qt::endl;
        };
        if (on && !keying) {
            keying = true;
            for (auto *k : kiwis) k->setToneOn(false);
            QTextStream(stdout) << "Quiet for 2.5 s, then keyed" << Qt::endl;
            QTimer::singleShot(2500, &app, apply);
            return;
        }
        keying = true;
        apply();
    });
    return app.exec();
}
