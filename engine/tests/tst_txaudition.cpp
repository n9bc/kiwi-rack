// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Transmitting Auditions (ADR 0014): Manual TX and TUNE, and every guard on the radio.
#include "audition/Audition.h"
#include "fakes/FakeKiwiServer.h"
#include "fakes/FakeTciServer.h"
#include "rack/Rack.h"
#include "rack/RackServer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QWebSocket>

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

using namespace kr::rack;
using kr::audition::Audition;
using kr::audition::TxMode;
using kr::directory::Station;
using kr::test::FakeKiwiServer;
using kr::test::FakeTciServer;

namespace {
Station fakeStation(const QString &name, quint16 port) {
    Station s;
    s.name = name;
    s.host = QStringLiteral("127.0.0.1");
    s.port = port;
    s.hasGps = true;
    s.latitude = 40.0;
    s.longitude = -90.0;
    s.users = 0;
    s.usersMax = 4;
    return s;
}

// A fake radio that does what the TUNE command asks, and reports it back, as Lyra does.
// While it transmits, the Kiwis that can hear it hear a carrier 1 kHz above the dial.
class Radio : public QObject {
public:
    Radio(FakeTciServer &tci, QList<FakeKiwiServer *> hearers, bool obeys = true)
        : tci_(tci), hearers_(std::move(hearers)), obeys_(obeys) {
        poll_.setInterval(10);
        connect(&poll_, &QTimer::timeout, this, [this] {
            const QStringList r = tci_.received();
            for (int i = seen_; i < r.size(); ++i) {
                const QString &line = r[i];
                if (line.contains(QStringLiteral("tune:0,true"))) {
                    ++keyDowns;
                    if (obeys_) setOn(true);
                } else if (line.contains(QStringLiteral("tune:0,false"))) {
                    ++unkeys;
                    if (on_) setOn(false);
                }
            }
            seen_ = int(r.size());
        });
        poll_.start();
    }
    void setOn(bool on) {
        if (on) clock_.start();
        else longestMs = std::max<qint64>(longestMs, clock_.elapsed());
        on_ = on;
        for (FakeKiwiServer *k : hearers_) k->setToneOn(on);
        if (trxFirst) tci_.send(on ? QStringLiteral("trx:0,true;tune:0,true;") : QStringLiteral("tune:0,false;trx:0,false;"));
        else tci_.send(on ? QStringLiteral("tune:0,true;trx:0,true;") : QStringLiteral("trx:0,false;tune:0,false;"));
    }
    bool on() const { return on_; }
    bool trxFirst = false;     // some SDR programs report trx before tune
    int keyDowns = 0;
    int unkeys = 0;
    qint64 longestMs = 0;

private:
    FakeTciServer &tci_;
    QList<FakeKiwiServer *> hearers_;
    bool obeys_;
    bool on_ = false;
    int seen_ = 0;
    QElapsedTimer clock_;
    QTimer poll_;
};

RackConfig config(const FakeTciServer &tci, const QTemporaryDir &tmp, const QString &tx) {
    RackConfig c;
    c.clientName = QStringLiteral("N9TEST");
    c.tci = tci.url();
    c.recordingsRoot = tmp.path();
    c.directoryUrl = QStringLiteral("http://127.0.0.1:1/none");
    c.auditionRegion = QStringLiteral("world");
    c.auditionTx = tx;
    c.tuneConfirmed = tx == u"tune";
    c.auditionBurstSeconds = 2;      // the shortest burst, to keep the tests quick
    FavoriteConfig a;
    a.autoPick = true;
    c.frontEnds.append(a);
    return c;
}

QString ranking(const QList<kr::audition::Result> &res) {
    QString out;
    for (const auto &r : res)
        out += QStringLiteral("%1 %2 dB%3; ").arg(r.station.name).arg(r.scoreDb, 0, 'f', 1)
                   .arg(r.measured ? QString() : " (" + r.reason + ")");
    return out;
}

const QString kInitial = QStringLiteral("modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;tune_drive:0,40;");
}  // namespace

class TestTxAudition : public QObject {
    Q_OBJECT
private slots:
    void listenOnlyIsTheDefaultAndNeverKeys() {
        RackConfig c;
        QCOMPARE(c.auditionTx, QStringLiteral("listen"));
        QCOMPARE(c.tuneConfirmed, false);
        // A saved "tune" without the confirmation is read back as listen only.
        QString err;
        auto parsed = parseRackConfig(R"({"auditionTx":"tune","auditionBurstSeconds":60,"tuneDrivePercent":100})", &err);
        QVERIFY(parsed);
        QCOMPARE(parsed->auditionTx, QStringLiteral("listen"));
        QCOMPARE(parsed->auditionBurstSeconds, 10);    // the ceiling cannot be raised
        QCOMPARE(parsed->tuneDrivePercent, 25);
        parsed = parseRackConfig(R"({"auditionTx":"tune","tuneConfirmed":true,"auditionBurstSeconds":1})", &err);
        QCOMPARE(parsed->auditionTx, QStringLiteral("tune"));
        QCOMPARE(parsed->auditionBurstSeconds, 2);
    }

    void tuneNeedsConfirmingOnce() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        Rack rack(config(tci, tmp, QStringLiteral("listen")));
        QString why;
        QVERIFY(!rack.setAuditionTx(QStringLiteral("tune"), false, &why));
        QCOMPARE(rack.config().auditionTx, QStringLiteral("listen"));
        QVERIFY(rack.setAuditionTx(QStringLiteral("tune"), true, &why));
        QVERIFY(rack.config().tuneConfirmed);
        QVERIFY(rack.setAuditionTx(QStringLiteral("manual"), false, &why));
        QVERIFY(rack.setAuditionTx(QStringLiteral("tune"), false, &why));   // confirmed already
        QVERIFY(!rack.setAuditionTx(QStringLiteral("loud"), false, &why));
        rack.setAuditionBurstSeconds(30);
        QCOMPARE(rack.config().auditionBurstSeconds, 10);
        rack.setTuneDrivePercent(80);
        QCOMPARE(rack.config().tuneDrivePercent, 25);
    }

    void tuneAuditionKeysShortBurstsAndRanksTheKiwis() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer loud, quiet, deaf;
        for (FakeKiwiServer *k : {&loud, &quiet, &deaf}) k->setNoise(30.0);
        loud.setTone(14231000.0, 3000.0);
        quiet.setTone(14231000.0, 300.0);
        Radio radio(tci, {&loud, &quiet});

        Rack rack(config(tci, tmp, QStringLiteral("tune")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("Quiet"), quiet.port()),
                                      fakeStation(QStringLiteral("Deaf"), deaf.port()),
                                      fakeStation(QStringLiteral("Loud"), loud.port())});
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);
        QCOMPARE(rack.masterVfo().tuneDrive(), 40);

        // An automatic Audition only ever listens, whatever the setting.
        QString why;
        QVERIFY2(rack.runAudition(&why), qPrintable(why));
        QCOMPARE(rack.audition().mode(), TxMode::Listen);
        rack.stopAudition();

        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        QCOMPARE(rack.audition().mode(), TxMode::Tune);
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 30000);
        const auto &res = rack.audition().results();
        QVERIFY2(res.size() == 3 && res[0].station.name == u"Loud" && res[0].measured, qPrintable(ranking(res)));
        QVERIFY2(res[1].station.name == u"Quiet" && res[1].scoreDb > res[2].scoreDb + 3, qPrintable(ranking(res)));

        // One burst, at the chosen drive, as long as asked and never longer than the ceiling,
        // then the radio's own tune drive back.
        QCOMPARE(radio.keyDowns, 1);
        QVERIFY(!radio.on());
        QVERIFY2(radio.longestMs >= 1800 && radio.longestMs < 3500, qPrintable(QString::number(radio.longestMs)));
        const QString sent = tci.received().join(QString());
        QVERIFY2(sent.indexOf(QStringLiteral("tune_drive:0,10;")) >= 0 &&
                     sent.indexOf(QStringLiteral("tune_drive:0,10;")) < sent.indexOf(QStringLiteral("tune:0,true;")),
                 qPrintable(sent));
        QVERIFY2(sent.lastIndexOf(QStringLiteral("tune_drive:0,40;")) > sent.indexOf(QStringLiteral("tune:0,false;")),
                 qPrintable(sent));
        QVERIFY(rack.audition().txUsedMs() >= 1800 && rack.audition().txUsedMs() < 3500);

        // The radio rests at least as long as it transmitted before another TUNE Audition.
        QVERIFY(rack.audition().restRemainingMs() > 0);
        QVERIFY(!rack.runAudition(&why, true));
        QVERIFY2(why.contains(QStringLiteral("resting")), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(rack.audition().restRemainingMs() == 0, 5000);
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        // Stop drops the carrier at once.
        QTRY_VERIFY_WITH_TIMEOUT(radio.on(), 15000);
        rack.stopAudition();
        QTRY_VERIFY_WITH_TIMEOUT(!radio.on(), 1000);
        QVERIFY(!rack.tuneKeyedByRack());
    }

    void manyKiwisTakeSeveralBurstsWithRestBetween() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        std::vector<std::unique_ptr<FakeKiwiServer>> kiwis;
        QList<FakeKiwiServer *> hearers;
        QList<Station> stations;
        for (int i = 0; i < 10; ++i) {
            kiwis.push_back(std::make_unique<FakeKiwiServer>());
            kiwis.back()->setNoise(30.0);
            kiwis.back()->setTone(14231000.0, 100.0 * std::pow(1.6, i));
            hearers.append(kiwis.back().get());
            stations.append(fakeStation(QStringLiteral("Kiwi %1").arg(i), kiwis.back()->port()));
        }
        Radio radio(tci, hearers);
        radio.trxFirst = true;
        Rack rack(config(tci, tmp, QStringLiteral("tune")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations(stations);
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);
        QString why;
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        // 10 Kiwis, 8 at a time: two bursts with a rest between them.
        QTRY_VERIFY_WITH_TIMEOUT(radio.keyDowns == 1 && !radio.on(), 15000);
        QElapsedTimer rest;
        rest.start();
        QTRY_VERIFY_WITH_TIMEOUT(radio.keyDowns == 2, 15000);
        QVERIFY2(rest.elapsed() >= 1900, qPrintable(QString::number(rest.elapsed())));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 15000);
        const auto &res = rack.audition().results();
        QVERIFY2(res.size() == 10 && res[0].station.name == u"Kiwi 9", qPrintable(ranking(res)));
        QVERIFY(radio.longestMs < Audition::kHardCeilingMs);
    }

    void tuneRefusesABusyFrequency() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer a, b;
        for (FakeKiwiServer *k : {&a, &b}) {
            k->setNoise(30.0);
            k->setTone(14231000.0, 3000.0);
            k->setToneOn(true);           // someone is already on the frequency
        }
        Radio radio(tci, {});
        Rack rack(config(tci, tmp, QStringLiteral("tune")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("A"), a.port()), fakeStation(QStringLiteral("B"), b.port())});
        QSignalSpy notices(&rack, &Rack::notice);
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);
        QString why;
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 15000);
        QCOMPARE(radio.keyDowns, 0);
        QVERIFY(!notices.isEmpty());
        QVERIFY2(notices.last().first().toString().contains(QStringLiteral("busy")), qPrintable(notices.last().first().toString()));
    }

    void noiseAloneIsNotBusy() {
        // The busy threshold sits well above what plain noise scores.
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer a;
        a.setNoise(30.0);
        Rack rack(config(tci, tmp, QStringLiteral("listen")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("A"), a.port())});
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known(), 5000);
        QString why;
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 15000);
        const auto &res = rack.audition().results();
        QVERIFY2(res.size() == 1 && res[0].measured && res[0].scoreDb < Audition::kBusyDb - 4, qPrintable(ranking(res)));
    }

    void tuneStopsWhenTheRadioDoesNotKey() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer a;
        a.setNoise(30.0);
        Radio radio(tci, {}, /*obeys=*/false);
        Rack rack(config(tci, tmp, QStringLiteral("tune")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("A"), a.port())});
        QSignalSpy notices(&rack, &Rack::notice);
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);
        QString why;
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 15000);
        QCOMPARE(radio.keyDowns, 1);
        QVERIFY(radio.unkeys >= 1);           // asked to stop anyway
        QVERIFY(!notices.isEmpty());
        QVERIFY(!rack.tuneKeyedByRack());
    }

    void tuneStopsWhenTheRadioGoesAwayAndUnkeysWhenItIsBack() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer a;
        a.setNoise(30.0);
        a.setTone(14231000.0, 3000.0);
        Radio radio(tci, {&a});
        Rack rack(config(tci, tmp, QStringLiteral("tune")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("A"), a.port())});
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);
        QString why;
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(radio.on(), 15000);
        const int before = radio.unkeys;
        tci.dropClients();
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 2000);
        QVERIFY(!rack.tuneKeyedByRack());
        // Back again: the first thing it hears is TUNE off.
        QTRY_VERIFY_WITH_TIMEOUT(rack.radioConnected(), 8000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.unkeys > before, 2000);
    }

    void tuneStopsWhenTheUserKeys() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer a;
        a.setNoise(30.0);
        Radio radio(tci, {});
        Rack rack(config(tci, tmp, QStringLiteral("tune")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("A"), a.port())});
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);
        QString why;
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        QTRY_VERIFY_WITH_TIMEOUT(rack.audition().phase() == Audition::Phase::Quiet, 10000);
        tci.send(QStringLiteral("trx:0,true;"));          // the user's own PTT
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 2000);
        QCOMPARE(radio.keyDowns, 0);
        tci.send(QStringLiteral("trx:0,false;"));
    }

    void manualAuditionMeasuresTheUsersOwnOverAndNeverKeys() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer loud, quiet;
        for (FakeKiwiServer *k : {&loud, &quiet}) k->setNoise(30.0);
        loud.setTone(14231000.0, 3000.0);
        quiet.setTone(14231000.0, 300.0);
        Radio radio(tci, {});
        Rack rack(config(tci, tmp, QStringLiteral("manual")));
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("Quiet"), quiet.port()),
                                      fakeStation(QStringLiteral("Loud"), loud.port())});
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);
        QString why;
        QVERIFY2(rack.runAudition(&why, true), qPrintable(why));
        QCOMPARE(rack.audition().mode(), TxMode::Manual);
        // Told to key; the user keys and talks.
        QTRY_VERIFY_WITH_TIMEOUT(rack.audition().phase() == Audition::Phase::WaitKey, 15000);
        for (FakeKiwiServer *k : {&loud, &quiet}) k->setToneOn(true);
        tci.send(QStringLiteral("trx:0,true;"));
        QTRY_VERIFY_WITH_TIMEOUT(rack.audition().phase() == Audition::Phase::Keyed, 2000);
        QVERIFY(rack.audition().running());   // an Over does not stop a Manual Audition
        // At the end of the countdown it says to unkey; it never unkeys the radio itself.
        QTRY_VERIFY_WITH_TIMEOUT(rack.audition().phase() == Audition::Phase::Unkey, 4000);
        for (FakeKiwiServer *k : {&loud, &quiet}) k->setToneOn(false);
        tci.send(QStringLiteral("trx:0,false;"));
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 10000);
        const auto &res = rack.audition().results();
        QVERIFY2(res.size() == 2 && res[0].station.name == u"Loud" && res[0].measured, qPrintable(ranking(res)));
        QCOMPARE(radio.keyDowns, 0);
        for (const QString &line : tci.received()) QVERIFY2(!line.contains(QStringLiteral("tune")), qPrintable(line));
    }

    void theWindowChoosesTheModeSeesTheCountdownAndClosingItStopsTune() {
        QTemporaryDir tmp;
        FakeTciServer tci;
        tci.setInitialState({kInitial});
        FakeKiwiServer a;
        a.setNoise(30.0);
        a.setTone(14231000.0, 3000.0);
        Radio radio(tci, {&a});
        RackConfig c = config(tci, tmp, QStringLiteral("listen"));
        c.auditionBurstSeconds = 5;
        Rack rack(c);
        rack.audition().setTimes(300, 3000);
        rack.directory().setStations({fakeStation(QStringLiteral("A"), a.port())});
        RackServer server(rack);
        QVERIFY(server.listen(0));
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.masterVfo().known() && rack.radioConnected(), 5000);

        auto screen = std::make_unique<QWebSocket>();
        QJsonObject state;
        QStringList errors;
        connect(screen.get(), &QWebSocket::textMessageReceived, this, [&](const QString &t) {
            const QJsonObject o = QJsonDocument::fromJson(t.toUtf8()).object();
            if (o.value(u"type").toString() == u"state") state = o;
            else if (o.value(u"type").toString() == u"error") errors << o.value(u"message").toString();
        });
        screen->open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));
        QTRY_VERIFY_WITH_TIMEOUT(!state.isEmpty(), 5000);
        auto send = [&](const QJsonObject &o) { screen->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson())); };
        QCOMPARE(state.value(u"audition").toObject().value(u"mode").toString(), QStringLiteral("listen"));

        // TUNE without the confirmation is refused; with it, it is kept.
        send({{"cmd", "settings"}, {"auditionTx", "tune"}});
        QTRY_VERIFY_WITH_TIMEOUT(!errors.isEmpty(), 2000);
        QCOMPARE(rack.config().auditionTx, QStringLiteral("listen"));
        // The longest burst, so the carrier can only drop below because the window went away, never
        // because the burst ended on its own just before (which a slow machine could otherwise hit).
        send({{"cmd", "settings"}, {"auditionTx", "tune"}, {"confirmTune", true}, {"tuneDrivePercent", 5},
              {"auditionBurstSeconds", 10}});
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"settings").toObject().value(u"auditionTx").toString(), QStringLiteral("tune"), 2000);
        QCOMPARE(state.value(u"settings").toObject().value(u"tuneConfirmed").toBool(), true);
        QCOMPARE(state.value(u"settings").toObject().value(u"tuneDrivePercent").toInt(), 5);
        QCOMPARE(state.value(u"audition").toObject().value(u"mode").toString(), QStringLiteral("tune"));

        send({{"cmd", "audition"}});
        QTRY_COMPARE_WITH_TIMEOUT(state.value(u"audition").toObject().value(u"phase").toString(), QStringLiteral("keyed"), 15000);
        const QJsonObject aud = state.value(u"audition").toObject();
        QVERIFY(aud.value(u"tuneKeyed").toBool());
        QVERIFY(aud.value(u"countdownMs").toInt() > 0 && aud.value(u"countdownMs").toInt() <= 10000);
        QCOMPARE(aud.value(u"txLimitMs").toInt(), Audition::kMaxTotalTxMs);
        QVERIFY(tci.received().join(QString()).contains(QStringLiteral("tune_drive:0,5;")));

        // The window goes away mid-burst: the carrier drops at once.
        QVERIFY(radio.on());
        screen.reset();
        QTRY_VERIFY_WITH_TIMEOUT(!radio.on(), 1000);
        QTRY_VERIFY_WITH_TIMEOUT(!rack.audition().running(), 1000);
    }
};

QTEST_GUILESS_MAIN(TestTxAudition)
#include "tst_txaudition.moc"
