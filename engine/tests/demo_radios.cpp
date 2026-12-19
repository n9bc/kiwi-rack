// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// kiwi-rack-demo-radios <rack.json>: six fake KiwiSDRs and a fake SDR program (TCI), on this
// computer, and a rack.json that points the engine at them. For trying the Front End with no
// Kiwis and no radio:
//   kiwi-rack-demo-radios /tmp/demo/rack.json &
//   kiwi-rack-engine --config /tmp/demo/rack.json
//   nicerack
#include "fakes/FakeKiwiServer.h"
#include "fakes/FakeTciServer.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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
    QTextStream(stdout) << "TCI " << tci.url().toString() << ", six Kiwis; config written to " << path << "\n";
    return app.exec();
}
