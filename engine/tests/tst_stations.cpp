// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The station picker and Audition mode (ADR 0009, 0012).
#include "audition/Audition.h"
#include "directory/StationDirectory.h"
#include "fakes/FakeKiwiServer.h"
#include "fakes/FakeTciServer.h"
#include "rack/Rack.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace kr::rack;
using kr::directory::Station;
using kr::test::FakeKiwiServer;
using kr::test::FakeTciServer;

namespace {
Station fakeStation(const QString &name, quint16 port, const QString &host = QStringLiteral("127.0.0.1")) {
    Station s;
    s.name = name;
    s.host = host;
    s.port = port;
    s.hasGps = true;
    s.latitude = 40.0;
    s.longitude = -90.0;
    s.users = 0;
    s.usersMax = 4;
    return s;
}
}  // namespace

class TestStations : public QObject {
    Q_OBJECT
private slots:
    void parsesTheDirectory() {
        const QByteArray js =
            "var kiwisdr_com = [\n"
            "          {\"name\":\"Kiwi A\",\"url\":\"http://a.example.net:8073\",\"gps\":\"(41.5, -88.1)\",\"snr\":\"20,15\",\n"
            "           \"users\":\"1\",\"users_max\":\"4\",\"offline\":\"no\",\"bands\":\"0-30000000\",\"loc\":\"Illinois\",\"ext_api\":\"0\"},\n"
            "          {\"name\":\"Kiwi B\",\"url\":\"http://b.example.net:8074\",\"gps\":\"\",\"snr\":\"\",\"users\":\"4\",\n"
            "           \"users_max\":\"4\",\"offline\":\"yes\",\"bands\":\"0-30000000\"},\n"
            "        ];\n";
        const auto list = kr::directory::parseDirectory(js);
        QCOMPARE(list.size(), 2);
        QCOMPARE(list[0].host, QStringLiteral("a.example.net"));
        QCOMPARE(list[0].port, 8073);
        QVERIFY(list[0].hasGps);
        QCOMPARE(list[0].latitude, 41.5);
        QCOMPARE(list[0].snrDb, 15.0);
        QCOMPARE(list[0].freeChannels(), 3);
        QVERIFY(!list[0].offline);
        QVERIFY(list[1].offline);
        QVERIFY(!list[1].hasGps);
        QCOMPARE(list[1].port, 8074);
        QCOMPARE(list[0].apiChannels, 0);
        QCOMPARE(list[1].apiChannels, -1);
    }

    void gridLocators() {
        double lat = 0, lon = 0;
        QVERIFY(kr::directory::gridToLatLon(QStringLiteral("FN31pr"), &lat, &lon));
        // FN31pr is around 41.7 N, 72.7 W.
        QVERIFY2(std::abs(lat - 41.73) < 0.05 && std::abs(lon + 72.71) < 0.05,
                 qPrintable(QStringLiteral("%1 %2").arg(lat).arg(lon)));
        QVERIFY(!kr::directory::gridToLatLon(QStringLiteral("ZZ99"), &lat, &lon));
    }

    void regions() {
        Station chicago = fakeStation(QStringLiteral("W9 Chicago"), 8073);
        chicago.latitude = 41.88; chicago.longitude = -87.63; chicago.location = QStringLiteral("Chicago, IL");
        Station toronto = chicago;
        toronto.latitude = 43.65; toronto.longitude = -79.38; toronto.location = QStringLiteral("Toronto, Ontario, Canada");
        Station sydney = chicago;
        sydney.latitude = -33.87; sydney.longitude = 151.21; sydney.location = QStringLiteral("Sydney NSW");
        Station hawaii = chicago;
        hawaii.latitude = 21.3; hawaii.longitude = -157.85; hawaii.location = QStringLiteral("Honolulu");
        using kr::directory::Region;
        QVERIFY(kr::directory::inRegion(chicago, Region::UnitedStates));
        QVERIFY(kr::directory::inRegion(hawaii, Region::UnitedStates));
        QVERIFY(!kr::directory::inRegion(toronto, Region::UnitedStates));
        QVERIFY(!kr::directory::inRegion(sydney, Region::UnitedStates));
        QVERIFY(kr::directory::inRegion(sydney, Region::Australia));
        QVERIFY(!kr::directory::inRegion(chicago, Region::Australia));
        QVERIFY(kr::directory::inRegion(toronto, Region::World));
    }

    void distances() {
        // Chicago to St. Louis is about 260 miles.
        const double d = kr::directory::milesBetween(41.88, -87.63, 38.63, -90.20);
        QVERIFY2(d > 250 && d < 270, qPrintable(QString::number(d)));
    }

    void areaAuditionLooksAroundItsOwnCentre() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        RackConfig c;
        c.clientName = QStringLiteral("N9TEST");
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/none");
        c.auditionRegion = QStringLiteral("world");
        Rack rack(c);
        Station holland = fakeStation(QStringLiteral("Holland"), 8073, QStringLiteral("nl.example"));
        holland.latitude = 52.1;
        holland.longitude = 5.1;
        Station illinois = fakeStation(QStringLiteral("Illinois"), 8073, QStringLiteral("il.example"));
        rack.directory().setStations({holland, illinois});
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known(), 5000);
        QCOMPARE(rack.auditionCandidates().size(), 2);
        // Within 300 miles of JO22 (the Netherlands): only the Dutch Kiwi.
        QVERIFY(rack.setAuditionArea(QStringLiteral("jo22"), 300, 0));
        QCOMPARE(rack.config().auditionGrid, QStringLiteral("JO22"));
        const auto near = rack.auditionCandidates();
        QCOMPARE(near.size(), 1);
        QCOMPARE(near.first().name, QStringLiteral("Holland"));
        QVERIFY(!rack.setAuditionArea(QStringLiteral("not a grid"), 300, 0));
        QVERIFY(rack.setAuditionArea(QString(), 0, 0));
        QCOMPARE(rack.auditionCandidates().size(), 2);
    }

    void auditionFillsAutoFrontEndsWithTheBest() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        FakeKiwiServer pinned, loud, quiet, silent;
        for (FakeKiwiServer *k : {&pinned, &loud, &quiet, &silent}) k->setNoise(30.0);
        loud.setTone(14231000.0, 3000.0);
        loud.setToneOn(true);
        quiet.setTone(14231000.0, 300.0);
        quiet.setToneOn(true);

        RackConfig c;

        c.clientName = QStringLiteral("N9TEST");
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/none");   // never fetched successfully
        FavoriteConfig p;
        p.name = QStringLiteral("Pinned");
        p.host = QStringLiteral("localhost");    // a different site from the others
        p.port = pinned.port();
        c.frontEnds.append(p);
        FavoriteConfig a;
        a.autoPick = true;
        c.frontEnds.append(a);
        const QString cfgPath = tmp.filePath(QStringLiteral("rack.json"));
        Rack rack(c);
        rack.setConfigPath(cfgPath);
        // The real listening time: 1.5 s was too short on a busy Windows CI machine, where the loud
        // Kiwi's frames came late and the quiet one won.
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("Pinned"), pinned.port(), QStringLiteral("localhost")),
                                      fakeStation(QStringLiteral("Quiet"), quiet.port()),
                                      fakeStation(QStringLiteral("Loud"), loud.port()),
                                      fakeStation(QStringLiteral("Silent"), silent.port())});
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known(), 5000);

        // The pinned Favorite is never a candidate.
        const auto cands = rack.auditionCandidates();
        QCOMPARE(cands.size(), 3);
        for (const auto &s : cands) QVERIFY(s.name != QStringLiteral("Pinned"));

        QString why;
        QVERIFY2(rack.runAudition(&why), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 15000);
        const auto &res = rack.audition().results();
        QCOMPARE(res.size(), 3);
        QString ranking;
        for (const auto &r : res)
            ranking += QStringLiteral("%1 %2 dB%3; ").arg(r.station.name).arg(r.scoreDb).arg(r.measured ? "" : " (not measured)");
        QVERIFY2(res[0].station.name == QStringLiteral("Loud"), qPrintable(ranking));
        QVERIFY2(res[0].scoreDb > res[1].scoreDb, qPrintable(ranking));

        // The Auto Front End took the loudest, and the choice was saved.
        QTRY_COMPARE_WITH_TIMEOUT(rack.frontEnds()[1]->favorite().name, QStringLiteral("Loud"), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[1]->status() == FrontEnd::Status::Receiving, 5000);
        QCOMPARE(rack.frontEnds()[0]->favorite().name, QStringLiteral("Pinned"));
        QFile f(cfgPath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonArray fes = QJsonDocument::fromJson(f.readAll()).object().value(u"frontEnds").toArray();
        QCOMPARE(fes.size(), 2);
        QCOMPARE(fes[1].toObject().value(u"name").toString(), QStringLiteral("Loud"));
        QCOMPARE(fes[1].toObject().value(u"auto").toBool(), true);

        // No wait between Auditions: another starts at once, and Stop ends it.
        QVERIFY2(rack.runAudition(&why), qPrintable(why));
        QVERIFY(rack.audition().running());
        QVERIFY(!rack.runAudition(&why));   // only one at a time
        rack.stopAudition();
        QVERIFY(!rack.audition().running());
        QVERIFY2(rack.restartAudition(&why), qPrintable(why));
        QVERIFY(rack.audition().running());
        QVERIFY2(rack.restartAudition(&why), qPrintable(why));   // restart while running
        QVERIFY(rack.audition().running());
        rack.stopAudition();   // a stopped Audition changes no Front End
        QVERIFY(!rack.audition().running());
        QCOMPARE(rack.frontEnds()[1]->favorite().name, QStringLiteral("Loud"));

        // Loud's only seat is held by Front End 1. A new Audition scores it from
        // that stream instead of calling it full, so the Front End stays on it.
        QVERIFY(rack.frontEnds()[1]->status() == FrontEnd::Status::Receiving);
        QVERIFY2(rack.runAudition(&why), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 15000);
        {
            const auto &again = rack.audition().results();
            QString ranking;
            for (const auto &r : again)
                ranking += QStringLiteral("%1 %2 dB%3; ").arg(r.station.name).arg(r.scoreDb).arg(r.measured ? "" : " (" + r.reason + ")");
            QVERIFY2(!again.isEmpty() && again[0].station.name == QStringLiteral("Loud") && again[0].measured,
                     qPrintable(ranking));
        }
        QCOMPARE(rack.frontEnds()[1]->favorite().name, QStringLiteral("Loud"));
        QVERIFY(rack.frontEnds()[1]->status() == FrontEnd::Status::Receiving);

        // A restart reuses the fresh Audition instead of running another.
        {
            Rack again(c);
            again.directory().setStations({});
            again.start();
            QCOMPARE(again.audition().results().size(), 3);
            QCOMPARE(again.audition().results()[0].station.name, QStringLiteral("Loud"));
        }

        // Every candidate was released.
        QTRY_VERIFY_WITH_TIMEOUT(!quiet.clientConnected() && !silent.clientConnected(), 3000);

        // The picker lists auditioned stations first and shows who holds them.
        const QJsonArray list = rack.stationList(1);
        QCOMPARE(list[0].toObject().value(u"name").toString(), QStringLiteral("Loud"));
        QCOMPARE(list[0].toObject().value(u"heldBy").toInt(), 1);

        // Pinning moves the Front End and turns Auto off; two Front Ends can't share.
        QString err;
        QVERIFY(!rack.pin(1, QStringLiteral("evil.example.com"), 8073, QString(), &err));   // not in the directory
        QVERIFY(!rack.pin(1, QStringLiteral("localhost"), pinned.port(), QStringLiteral("Pinned"), &err));
        QVERIFY(rack.pin(1, QStringLiteral("127.0.0.1"), quiet.port(), QStringLiteral("Quiet"), &err));
        QVERIFY(!rack.frontEnds()[1]->favorite().autoPick);
        QTRY_VERIFY_WITH_TIMEOUT(quiet.clientConnected(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!loud.clientConnected(), 3000);
    }
};

QTEST_GUILESS_MAIN(TestStations)
#include "tst_stations.moc"
