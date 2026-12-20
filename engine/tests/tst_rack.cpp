// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The Rack end to end, against two fake Kiwis and a fake TCI radio: one Kiwi
// hears the Over, the other does not.
#include "fakes/FakeKiwiServer.h"
#include "fakes/FakeTciServer.h"
#include "rack/Rack.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTest>

using namespace kr::rack;
using kr::test::FakeKiwiServer;
using kr::test::FakeTciServer;

namespace {
RackConfig configFor(const QTemporaryDir &tmp, const FakeTciServer &tci,
                     const QList<std::pair<QString, quint16>> &kiwis) {
    RackConfig c;
    c.clientName = QStringLiteral("N9TEST");
    c.tci = tci.url();
    c.recordingsRoot = tmp.path();
    c.assumedDelaySeconds = 0.2;
    c.tailSeconds = 0.5;
    c.armed = true;
    c.directoryUrl = QStringLiteral("http://127.0.0.1:1/");   // no network in tests
    for (const auto &[name, port] : kiwis) {
        FavoriteConfig f;
        f.name = name;
        f.host = QStringLiteral("127.0.0.1");
        f.port = port;
        c.frontEnds.append(f);
    }
    return c;
}

QJsonObject readJson(const QString &path) {
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    return QJsonDocument::fromJson(f.readAll()).object();
}
}  // namespace

class TestRack : public QObject {
    Q_OBJECT
private slots:
    void recordsAnOverAndKeepsOnlyHearingReceivers() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;"),
                             QStringLiteral("dds:0,14230000;vfo:0,0,14230000;trx:0,false;")});
        FakeKiwiServer near, far;
        near.setTone(14231000.0, 3000.0);      // 1 kHz into USB
        far.setTone(14231000.0, 5.0);          // far below its noise

        Rack rack(configFor(tmp, tci, {{"Near / Kiwi", near.port()}, {"Far", far.port()}}));
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(near.tunedHz() == 14230000.0 && far.tunedHz() == 14230000.0, 5000);
        QVERIFY(near.received().contains(QStringLiteral("SET ident_user=N9TEST")));
        QVERIFY(near.received().contains(QStringLiteral("SET compression=0")));
        QTRY_VERIFY_WITH_TIMEOUT(
            rack.frontEnds()[0]->status() == FrontEnd::Status::Receiving &&
            rack.frontEnds()[1]->status() == FrontEnd::Status::Receiving, 5000);
        QTest::qWait(2500);                    // pre-key noise

        QSignalSpy saved(&rack, &Rack::overSaved);
        near.setToneOn(true);
        far.setToneOn(true);
        tci.send(QStringLiteral("trx:0,true;"));
        QTest::qWait(2000);
        tci.send(QStringLiteral("trx:0,false;"));
        QTest::qWait(200);
        near.setToneOn(false);
        far.setToneOn(false);
        QVERIFY(saved.wait(5000));

        const auto summary = saved.at(0).at(0).value<OverSummary>();
        QCOMPARE(summary.heard.size(), 1);
        QCOMPARE(summary.notHeard.size(), 1);
        const QDir over(summary.folder);
        QVERIFY(over.dirName().endsWith(QStringLiteral("_14230.000kHz")));
        QVERIFY(over.exists(QStringLiteral("Near - Kiwi.wav")));
        QVERIFY(over.exists(QStringLiteral("Not heard/Far.wav")));

        const QJsonObject info = readJson(over.filePath(QStringLiteral("Near - Kiwi.json")));
        QCOMPARE(info.value("heard").toBool(), true);
        QCOMPARE(info.value("agc").toString(), QStringLiteral("medium"));
        QCOMPARE(info.value("mode").toString(), QStringLiteral("USB"));
        QVERIFY(info.value("snrDb").toDouble() > 15.0);
        QVERIFY(info.value("seconds").toDouble() > 2.0);
        QCOMPARE(readJson(over.filePath(QStringLiteral("Not heard/Far.json"))).value("heard").toBool(), false);
    }

    void listeningSettingsStayOutOfRecordings() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;"),
                             QStringLiteral("dds:0,14230000;vfo:0,0,14230000;trx:0,false;")});
        FakeKiwiServer kiwi;
        kiwi.setTone(14231000.0, 3000.0);
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        ListenConfig l;
        l.nr = 1;
        l.widthHz = 400;
        l.rit = true;
        l.ritHz = 300;
        l.squelch = 50;
        rack.setListen(0, l);
        rack.start();
        FrontEnd &fe = *rack.frontEnds()[0];
        QTRY_VERIFY_WITH_TIMEOUT(fe.status() == FrontEnd::Status::Receiving, 5000);
        QCOMPARE(fe.listeningFilter(), std::make_pair(1250.0, 1650.0));
        QTest::qWait(2500);                    // pre-key noise

        QSignalSpy saved(&rack, &Rack::overSaved);
        kiwi.setToneOn(true);
        tci.send(QStringLiteral("trx:0,true;"));
        // While recording: the radio's own filter, and nothing else (ADR 0007).
        QTRY_VERIFY_WITH_TIMEOUT(fe.recording(), 2000);
        QCOMPARE(fe.listeningFilter(), std::make_pair(100.0, 2800.0));
        QTest::qWait(2000);
        tci.send(QStringLiteral("trx:0,false;"));
        QTest::qWait(200);
        kiwi.setToneOn(false);
        QVERIFY(saved.wait(5000));
        QCOMPARE(fe.listeningFilter(), std::make_pair(1250.0, 1650.0));
        QCOMPARE(fe.listen().ritHz, 300);
        const auto summary = saved.at(0).at(0).value<OverSummary>();
        // The 1 kHz tone was heard although the listening filter would have cut it.
        QCOMPARE(summary.heard.size(), 1);
        const QJsonObject info = readJson(QDir(summary.folder).filePath(QStringLiteral("Kiwi.json")));
        QCOMPARE(info.value("localOffsetHz").toDouble(), 0.0);
        QCOMPARE(info.value("filterLowHz").toDouble(), 100.0);
    }

    void doesNotRecordWhenDisarmed() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        RackConfig c = configFor(tmp, tci, {{"Kiwi", kiwi.port()}});
        c.armed = false;
        Rack rack(c);
        QSignalSpy saved(&rack, &Rack::overSaved);
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Receiving, 5000);
        tci.send(QStringLiteral("trx:0,true;"));
        QTest::qWait(500);
        tci.send(QStringLiteral("trx:0,false;"));
        QTest::qWait(1000);
        QCOMPARE(saved.count(), 0);
        QVERIFY(QDir(tmp.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
    }

    void retunesTheKiwiOnEveryVfoMove() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        FakeKiwiServer kiwi;
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.start();
        QTRY_COMPARE_WITH_TIMEOUT(kiwi.tunedHz(), 14230000.0, 5000);
        tci.send(QStringLiteral("vfo:0,0,14230050;"));     // a 50 Hz turn of the knob
        QTRY_COMPARE_WITH_TIMEOUT(kiwi.tunedHz(), 14230050.0, 2000);
        tci.send(QStringLiteral("vfo:0,0,14240000;"));
        QTRY_COMPARE_WITH_TIMEOUT(kiwi.tunedHz(), 14240000.0, 2000);
    }

    void aSpinningKnobDoesNotFloodTheKiwi() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        FakeKiwiServer kiwi;
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.start();
        QTRY_COMPARE_WITH_TIMEOUT(kiwi.tunedHz(), 14230000.0, 5000);
        const auto tunes = [&] {
            int n = 0;
            for (const QString &m : kiwi.received())
                if (m.startsWith(u"SET mod=iq")) ++n;
            return n;
        };
        const int before = tunes();
        // 100 steps of 10 Hz in one burst, as from a fast knob.
        QString burst;
        for (int i = 1; i <= 100; ++i)
            burst += QStringLiteral("vfo:0,0,%1;").arg(14230000 + i * 10);
        tci.send(burst);
        // The last frequency always arrives.
        QTRY_COMPARE_WITH_TIMEOUT(kiwi.tunedHz(), 14231000.0, 2000);
        QTest::qWait(200);
        QVERIFY2(tunes() - before <= 5, qPrintable(QString::number(tunes() - before)));
    }

    void theDialTunesTheRadioNotTheRack() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        FakeKiwiServer kiwi;
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.start();
        QTRY_COMPARE_WITH_TIMEOUT(kiwi.tunedHz(), 14230000.0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(rack.radioConnected(), 2000);
        QVERIFY(rack.tuneRadio(14230050.0));
        QTRY_VERIFY_WITH_TIMEOUT(tci.received().contains(QStringLiteral("vfo:0,0,14230050;")), 2000);
        // Nothing moves until the radio reports its new frequency.
        QTest::qWait(200);
        QCOMPARE(rack.masterVfo().displayHz(), 14230000.0);
        QCOMPARE(kiwi.tunedHz(), 14230000.0);
        tci.send(QStringLiteral("vfo:0,0,14230050;"));
        QTRY_COMPARE_WITH_TIMEOUT(kiwi.tunedHz(), 14230050.0, 2000);
    }

    void aSpinningDialDoesNotFloodTheRadio() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.radioConnected() && rack.masterVfo().known(), 5000);
        for (int i = 1; i <= 100; ++i) QVERIFY(rack.tuneRadio(7200000 + i * 10));
        // The last frequency always goes out.
        QTRY_VERIFY_WITH_TIMEOUT(tci.received().contains(QStringLiteral("vfo:0,0,7201000;")), 2000);
        QTest::qWait(200);
        QVERIFY2(tci.received().size() <= 5, qPrintable(tci.received().join(u' ')));
    }

    void theDialIsLockedWhileKeyedOrDisconnected() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        QVERIFY(!rack.tuneRadio(7200100));     // not started: no radio
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.radioConnected() && rack.masterVfo().known(), 5000);
        tci.send(QStringLiteral("trx:0,true;"));
        QTRY_VERIFY_WITH_TIMEOUT(rack.keyed(), 2000);
        QString why;
        QVERIFY(!rack.tuneRadio(7200100, &why));
        QCOMPARE(why, QStringLiteral("not while transmitting"));
        tci.send(QStringLiteral("trx:0,false;"));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.keyed(), 2000);
        QVERIFY(!rack.tuneRadio(-5));
        QVERIFY(rack.tuneRadio(7200100));
        QTRY_VERIFY_WITH_TIMEOUT(tci.received().contains(QStringLiteral("vfo:0,0,7200100;")), 2000);
        QVERIFY(!tci.received().join(u' ').contains(u"trx"));     // tuning never keys the radio
    }

    void aLostRadioEndsTheOver() {
        // A radio that drops while transmitting never says it unkeyed: the
        // Over must end anyway, so RECORD and the lamps don't stay on.
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;trx:0,false;")});
        FakeKiwiServer kiwi;
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        QSignalSpy saved(&rack, &Rack::overSaved);
        rack.start();
        FrontEnd &fe = *rack.frontEnds()[0];
        QTRY_VERIFY_WITH_TIMEOUT(rack.radioConnected() && fe.status() == FrontEnd::Status::Receiving, 5000);
        tci.send(QStringLiteral("trx:0,true;"));
        QTRY_VERIFY_WITH_TIMEOUT(rack.keyed() && fe.recording(), 2000);
        tci.setInitialState({});               // reconnects find nothing to say
        tci.dropClients();
        QTRY_VERIFY_WITH_TIMEOUT(!rack.radioConnected(), 2000);
        QVERIFY(!rack.keyed());
        QVERIFY(saved.wait(5000));             // the Over so far is kept
        QVERIFY(!fe.recording());
    }

    void neverReconnectsAfterATimeout() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Receiving, 5000);
        kiwi.sendMsg(QStringLiteral("inactivity_timeout=30"));
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Unavailable, 2000);
        QTest::qWait(1500);
        QVERIFY(!kiwi.clientConnected());
    }

    void passwordStationsAreUnavailable() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        kiwi.setRefusal(QStringLiteral("badp=1"));
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Unavailable, 5000);
        QVERIFY(rack.frontEnds()[0]->statusDetail().startsWith(QStringLiteral("password required")));
    }

    void retriesAFullFavorite() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        kiwi.setRefusal(QStringLiteral("too_busy=4"));
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.frontEnds()[0]->setRetrySeconds(0.5);
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Unavailable, 5000);
        kiwi.setRefusal({});
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Receiving, 5000);
    }

    void firstRetryWaitsOneIntervalThenDoubles() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        kiwi.setRefusal(QStringLiteral("too_busy=4"));
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        FrontEnd *fe = rack.frontEnds()[0].get();
        fe->setRetrySeconds(1.0);
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(fe->status() == FrontEnd::Status::Unavailable, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(fe->nextRetryMs(), 2000, 2000);   // first retry scheduled
        QElapsedTimer t;
        t.start();
        kiwi.setRefusal({});
        QTRY_VERIFY_WITH_TIMEOUT(fe->status() == FrontEnd::Status::Receiving, 5000);
        // One interval, not two (a running QTimer restarts when its interval changes).
        QVERIFY2(t.elapsed() < 1700, qPrintable(QString::number(t.elapsed())));
        QCOMPARE(fe->nextRetryMs(), 1000);                             // reset once connected
    }

    void handlesAWideBandKiwi() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        FakeKiwiServer kiwi;
        kiwi.setRate(20250);
        kiwi.setTone(14231000.0, 3000.0);
        kiwi.setToneOn(true);
        Rack rack(configFor(tmp, tci, {{"Wide", kiwi.port()}}));
        FrontEnd *fe = rack.frontEnds()[0].get();
        int samples = 0;
        double peakHz = 0.0;
        connect(fe, &FrontEnd::audio, this, [&](const QVector<float> &a) { samples += int(a.size()); });
        connect(fe, &FrontEnd::spectrum, this, [&](const QVector<float> &db, double, double span) {
            int peak = 0;
            for (int i = 1; i < db.size(); ++i) if (db[i] > db[peak]) peak = i;
            peakHz = (peak - db.size() / 2) * span / db.size();
        });
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(fe->status() == FrontEnd::Status::Receiving, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(samples > 48000, 5000);     // a second of audio, no crash
        QVERIFY2(std::abs(peakHz - 1000.0) < 30.0, qPrintable(QString::number(peakHz)));
    }

    void measuresDelayFromGpsTimestamps() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        kiwi.setGpsTimestamps(true);          // stamps say "sent 0.5 s ago"
        Rack rack(configFor(tmp, tci, {{"Kiwi", kiwi.port()}}));
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->delayMeasured(), 5000);
        QTest::qWait(500);
        const double d = rack.frontEnds()[0]->delaySeconds();
        QVERIFY2(d > 0.4 && d < 0.7, qPrintable(QString::number(d)));
    }
};

Q_DECLARE_METATYPE(kr::rack::OverSummary)
QTEST_GUILESS_MAIN(TestRack)
#include "tst_rack.moc"
