// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The Front End connection (ADR 0010): a screen connects, gets the state,
// spectra and Solo audio, and can arm the Rack.
#include "fakes/FakeKiwiServer.h"
#include "fakes/FakeTciServer.h"
#include "rack/Rack.h"
#include "rack/RackServer.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <QWebSocket>
#include <QtEndian>

using namespace kr::rack;
using kr::test::FakeKiwiServer;
using kr::test::FakeTciServer;

class TestRackServer : public QObject {
    Q_OBJECT
private slots:
    void screenSeesStateSpectrumAndAudio() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        FakeKiwiServer kiwi;
        kiwi.setTone(14231000.0, 3000.0);     // 1 kHz above the VFO
        kiwi.setToneOn(true);
        RackConfig c;
        c.clientName = QStringLiteral("N9TEST");
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/");
        FavoriteConfig f;
        f.name = QStringLiteral("Test Kiwi");
        f.host = QStringLiteral("127.0.0.1");
        f.port = kiwi.port();
        c.frontEnds.append(f);
        Rack rack(c);
        RackServer server(rack);
        QVERIFY(server.listen(0));
        rack.start();

        QWebSocket screen;
        QJsonObject state;
        int spectra = 0, audioSamples = 0;
        QByteArray lastSpectrum;
        connect(&screen, &QWebSocket::textMessageReceived, this, [&](const QString &t) {
            state = QJsonDocument::fromJson(t.toUtf8()).object();
        });
        connect(&screen, &QWebSocket::binaryMessageReceived, this, [&](const QByteArray &b) {
            if (b.at(0) == 1) { ++spectra; lastSpectrum = b; }
            if (b.at(0) == 2) audioSamples += int((b.size() - 8) / 4);
        });
        screen.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));

        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"frontEnds").toArray().size(), 1, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"frontEnds").toArray()[0].toObject()
                                      .value(u"status").toString(), QStringLiteral("receiving"), 8000);
        QCOMPARE(state.value(u"frontEnds").toArray()[0].toObject().value(u"name").toString(),
                 QStringLiteral("Test Kiwi"));
        QCOMPARE(state.value(u"vfo").toObject().value(u"displayHz").toDouble(), 14230000.0);
        QCOMPARE(state.value(u"armed").toBool(), false);

        QTRY_VERIFY_WITH_TIMEOUT(spectra >= 5, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(audioSamples > 48000 / 4, 5000);

        // The 1 kHz tone shows as the strongest bin, 1 kHz above the centre.
        const quint32 bins = qFromLittleEndian<quint32>(lastSpectrum.constData() + 4);
        const double span = qFromLittleEndian<double>(lastSpectrum.constData() + 16);
        QCOMPARE(bins, 1024u);
        const float *db = reinterpret_cast<const float *>(lastSpectrum.constData() + 24);
        int peak = 0;
        for (int i = 1; i < int(bins); ++i) if (db[i] > db[peak]) peak = i;
        const double peakHz = (peak - int(bins) / 2) * span / bins;
        QVERIFY2(std::abs(peakHz - 1000.0) < 30.0, qPrintable(QString::number(peakHz)));

        screen.sendTextMessage(QStringLiteral(R"({"cmd":"arm","on":true})"));
        QTRY_VERIFY_WITH_TIMEOUT(rack.armed(), 2000);
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"armed").toBool(), true, 2000);

        // Solo off: no more audio.
        screen.sendTextMessage(QStringLiteral(R"({"cmd":"solo","index":-1})"));
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"solo").toInt(), -1, 2000);
        QTest::qWait(200);
        const int before = audioSamples;
        QTest::qWait(500);
        QCOMPARE(audioSamples, before);
    }

    void callsignIsSetFromTheScreenAndSaved() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        const QString path = tmp.filePath(QStringLiteral("rack.json"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("{\"frontEnds\": []}");
        }
        QString error;
        auto c = loadRackConfig(path, &error);
        QVERIFY2(c, qPrintable(error));
        QCOMPARE(c->clientName, QStringLiteral("KA0XYZ"));   // the default until the user sets theirs
        c->tci = tci.url();
        c->recordingsRoot = tmp.path();
        c->directoryUrl = QStringLiteral("http://127.0.0.1:1/");
        Rack rack(*c);
        rack.setConfigPath(path);
        RackServer server(rack);
        QVERIFY(server.listen(0));
        rack.start();

        QWebSocket screen;
        QJsonObject state;
        connect(&screen, &QWebSocket::textMessageReceived, this, [&](const QString &t) {
            const QJsonObject o = QJsonDocument::fromJson(t.toUtf8()).object();
            if (o.value(u"type").toString() == u"state") state = o;
        });
        screen.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"clientName").toString(), QStringLiteral("KA0XYZ"), 5000);

        screen.sendTextMessage(QStringLiteral(R"({"cmd":"callsign","value":"  W1AW "})"));
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"clientName").toString(), QStringLiteral("W1AW"), 2000);
        auto saved = loadRackConfig(path, &error);
        QVERIFY2(saved, qPrintable(error));
        QCOMPARE(saved->clientName, QStringLiteral("W1AW"));

        // An empty callsign goes back to the default rather than connecting with no name.
        screen.sendTextMessage(QStringLiteral(R"({"cmd":"callsign","value":""})"));
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"clientName").toString(), QStringLiteral("KA0XYZ"), 2000);
    }

    void theScreenTunesTheRadioAndSeesItComeBack() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;vfo:0,0,7200000;")});
        RackConfig c;
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/");
        Rack rack(c);
        RackServer server(rack);
        QVERIFY(server.listen(0));
        rack.start();

        QWebSocket screen;
        QJsonObject state;
        QString error;
        connect(&screen, &QWebSocket::textMessageReceived, this, [&](const QString &t) {
            const QJsonObject o = QJsonDocument::fromJson(t.toUtf8()).object();
            if (o.value(u"type").toString() == u"state") state = o;
            if (o.value(u"type").toString() == u"error") error = o.value(u"message").toString();
        });
        screen.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));
        const auto displayHz = [&] { return state.value(u"vfo").toObject().value(u"displayHz").toDouble(); };
        QTRY_COMPARE_WITH_TIMEOUT(displayHz(), 7200000.0, 5000);

        screen.sendTextMessage(QStringLiteral(R"({"cmd":"tune","hz":7200050})"));
        QTRY_VERIFY_WITH_TIMEOUT(tci.received().contains(QStringLiteral("vfo:0,0,7200050;")), 2000);
        tci.send(QStringLiteral("vfo:0,0,7200050;"));      // the radio reports its new frequency
        QTRY_COMPARE_WITH_TIMEOUT(displayHz(), 7200050.0, 2000);

        tci.send(QStringLiteral("trx:0,true;"));
        QTRY_VERIFY_WITH_TIMEOUT(state.value(u"keyed").toBool(), 2000);
        screen.sendTextMessage(QStringLiteral(R"({"cmd":"tune","hz":7200100})"));
        QTRY_COMPARE_WITH_TIMEOUT(error, QStringLiteral("not while transmitting"), 2000);
        QVERIFY(!tci.received().contains(QStringLiteral("vfo:0,0,7200100;")));
    }

    void refusesWebPages() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        RackConfig c;
        c.clientName = QStringLiteral("N9TEST");
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/");
        Rack rack(c);
        RackServer server(rack);
        QVERIFY(server.listen(0));
        QWebSocket page(QStringLiteral("https://example.com"));
        bool gotState = false;
        connect(&page, &QWebSocket::textMessageReceived, this, [&] { gotState = true; });
        page.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));
        QTRY_VERIFY_WITH_TIMEOUT(page.state() == QAbstractSocket::UnconnectedState, 3000);
        QVERIFY(!gotState);
        page.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));
        page.sendTextMessage(QStringLiteral(R"({"cmd":"arm","on":true})"));
        QTest::qWait(300);
        QVERIFY(!rack.armed());
    }

    void waitsForTheRadioBeforeConnecting() {
        QTemporaryDir tmp;
        FakeTciServer tci;                     // no frequency yet
        FakeKiwiServer kiwi;
        RackConfig c;
        c.clientName = QStringLiteral("N9TEST");
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/");
        FavoriteConfig f;
        f.host = QStringLiteral("127.0.0.1");
        f.port = kiwi.port();
        c.frontEnds.append(f);
        Rack rack(c);
        rack.start();
        QTest::qWait(800);
        QVERIFY(!kiwi.clientConnected());
        tci.send(QStringLiteral("modulation:0,USB;vfo:0,0,7200000;"));
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Receiving, 5000);
    }

    void waitsForACallsignBeforeConnecting() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,7200000;")});
        FakeKiwiServer kiwi;
        RackConfig c;                          // the placeholder callsign
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/");
        FavoriteConfig f;
        f.host = QStringLiteral("127.0.0.1");
        f.port = kiwi.port();
        c.frontEnds.append(f);
        Rack rack(c);
        rack.start();
        QTest::qWait(1200);
        QVERIFY(!kiwi.clientConnected());
        QVERIFY(!rack.callsignSet());
        QVERIFY(rack.frontEnds()[0]->statusDetail().contains(QStringLiteral("callsign")));
        QString why;
        QVERIFY(!rack.runAudition(&why));
        QVERIFY(why.contains(QStringLiteral("callsign")));
        rack.setClientName(QStringLiteral("N9TEST"));
        QTRY_VERIFY_WITH_TIMEOUT(rack.frontEnds()[0]->status() == FrontEnd::Status::Receiving, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(kiwi.received().contains(QStringLiteral("SET ident_user=N9TEST")), 2000);
    }

    void listeningSettingsAreSetAndSaved() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;")});
        FakeKiwiServer kiwi;
        const QString path = tmp.filePath(QStringLiteral("rack.json"));
        RackConfig c;
        c.clientName = QStringLiteral("N9TEST");
        c.tci = tci.url();
        c.recordingsRoot = tmp.path();
        c.directoryUrl = QStringLiteral("http://127.0.0.1:1/");
        FavoriteConfig f;
        f.name = QStringLiteral("Kiwi");
        f.host = QStringLiteral("127.0.0.1");
        f.port = kiwi.port();
        c.frontEnds.append(f);
        QString error;
        QVERIFY(saveRackConfig(path, c, &error));
        Rack rack(c);
        rack.setConfigPath(path);
        RackServer server(rack);
        QVERIFY(server.listen(0));
        rack.start();
        QWebSocket screen;
        QJsonObject state;
        QString refused;
        connect(&screen, &QWebSocket::textMessageReceived, this, [&](const QString &t) {
            const QJsonObject o = QJsonDocument::fromJson(t.toUtf8()).object();
            if (o.value(u"type").toString() == u"state") state = o;
            if (o.value(u"type").toString() == u"error") refused = o.value(u"message").toString();
        });
        screen.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));
        auto fe = [&] { return state.value(u"frontEnds").toArray().at(0).toObject(); };
        QTRY_COMPARE_WITH_TIMEOUT(fe().value(u"status").toString(), QStringLiteral("receiving"), 8000);

        // Only the keys sent change.
        screen.sendTextMessage(QStringLiteral(R"({"cmd":"listen","index":0,"nr":2,"nb":true,"widthHz":500})"));
        QTRY_COMPARE_WITH_TIMEOUT(fe().value(u"listen").toObject().value(u"nr").toInt(), 2, 2000);
        screen.sendTextMessage(QStringLiteral(R"({"cmd":"listen","index":0,"rit":true,"ritHz":120})"));
        QTRY_COMPARE_WITH_TIMEOUT(fe().value(u"listen").toObject().value(u"ritHz").toInt(), 120, 2000);
        const QJsonObject l = fe().value(u"listen").toObject();
        QCOMPARE(l.value(u"nr").toInt(), 2);
        QCOMPARE(l.value(u"nb").toBool(), true);
        QCOMPARE(l.value(u"widthHz").toInt(), 500);
        // A 500 Hz listening filter around the middle of the radio's 100-2800 Hz.
        QCOMPARE(fe().value(u"listenLowHz").toDouble(), 1200.0);
        QCOMPARE(fe().value(u"listenHighHz").toDouble(), 1700.0);
        // The Kiwi's own noise blanker is switched on at the Kiwi.
        QTRY_VERIFY_WITH_TIMEOUT(kiwi.received().contains(QStringLiteral("SET nb type=0 en=1")), 2000);
        // The NB level knob sets the Kiwi's blanker threshold; AGC-T, AGC OFF and the manual notch.
        screen.sendTextMessage(QStringLiteral(
            R"({"cmd":"listen","index":0,"nbThreshold":70,"agc":0,"agcTopDb":60,"manualNotch":true,"notchHz":1500,"notchWidthHz":80})"));
        QTRY_VERIFY_WITH_TIMEOUT(kiwi.received().contains(QStringLiteral("SET nb type=0 param=1 pval=70")), 2000);
        QTRY_COMPARE_WITH_TIMEOUT(fe().value(u"listen").toObject().value(u"notchHz").toInt(), 1500, 2000);
        QCOMPARE(fe().value(u"listen").toObject().value(u"agc").toInt(), 0);
        QCOMPARE(fe().value(u"listen").toObject().value(u"agcTopDb").toInt(), 60);
        auto saved = loadRackConfig(path, &error);
        QVERIFY2(saved, qPrintable(error));
        QVERIFY(saved->frontEnds[0].listen.manualNotch);
        QCOMPARE(saved->frontEnds[0].listen.notchWidthHz, 80);
        QCOMPARE(saved->frontEnds[0].listen.nr, 2);
        QCOMPARE(saved->frontEnds[0].listen.ritHz, 120);
        QVERIFY(saved->frontEnds[0].listen.rit);

        // Settings from the Settings window.
        screen.sendTextMessage(QStringLiteral(
            R"({"cmd":"settings","homeGrid":"en52","hearingThresholdDb":12,"auditionGrid":"JO22","auditionRadiusMiles":500,"auditionSpreadMiles":150})"));
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"settings").toObject().value(u"homeGrid").toString(),
                                  QStringLiteral("EN52"), 2000);
        const QJsonObject set = state.value(u"settings").toObject();
        QCOMPARE(set.value(u"hearingThresholdDb").toDouble(), 12.0);
        QCOMPARE(set.value(u"auditionGrid").toString(), QStringLiteral("JO22"));
        QCOMPARE(set.value(u"auditionRadiusMiles").toDouble(), 500.0);
        QCOMPARE(set.value(u"auditionSpreadMiles").toDouble(), 150.0);
        saved = loadRackConfig(path, &error);
        QVERIFY(saved->hasHome);
        QCOMPARE(saved->auditionGrid, QStringLiteral("JO22"));
        QCOMPARE(saved->hearingThresholdDb, 12.0);
        screen.sendTextMessage(QStringLiteral(R"({"cmd":"settings","homeGrid":"nonsense"})"));
        QTRY_VERIFY_WITH_TIMEOUT(refused.contains(QStringLiteral("grid")), 2000);
    }
};

QTEST_GUILESS_MAIN(TestRackServer)
#include "tst_rackserver.moc"
