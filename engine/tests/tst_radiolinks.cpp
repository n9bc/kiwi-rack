// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The FlexRadio and Hamlib links (ADR 0015): their protocols as pure
// functions, and each client against a fake radio on a local socket. Neither
// has been tried against a real radio by these tests.
#include "radio/FlexClient.h"
#include "radio/FlexProtocol.h"
#include "radio/HamlibClient.h"
#include "radio/HamlibProtocol.h"
#include "rack/MasterVfo.h"
#include "rack/Rack.h"
#include "rack/RackConfig.h"

#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace kr::radio;
using kr::rack::DemodMode;
using kr::rack::MasterVfo;

namespace {
QStringList names(const QList<kr::tci::Command> &cs) {
    QStringList out;
    for (const auto &c : cs) out << c.name + u':' + c.args.join(u',');
    return out;
}
void flexFeed(flex::Translator &t, MasterVfo &v, const QString &line) {
    for (const auto &c : t.apply(flex::parseLine(line))) v.apply(c);
}
void hamlibFeed(hamlib::Translator &t, MasterVfo &v, const QString &text) {
    hamlib::ReplyReader r;
    for (const auto &rep : r.feed(text))
        for (const auto &c : t.apply(rep)) v.apply(c);
}
// A rigctld that answers Nice Rack's queries from a little state.
class FakeRigctld : public QObject {
public:
    FakeRigctld() {
        server.listen(QHostAddress::LocalHost);
        connect(&server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = server.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s] {
                buf += s->readAll();
                int nl;
                while ((nl = buf.indexOf('\n')) >= 0) {
                    const QByteArray q = buf.left(nl).trimmed();
                    buf.remove(0, nl + 1);
                    received << QString::fromLatin1(q);
                    if (q == "+f") s->write("get_freq:\nFrequency: " + QByteArray::number(hz) + "\nRPRT 0\n");
                    else if (q == "+m") s->write("get_mode:\nMode: USB\nPassband: 2400\nRPRT 0\n");
                    else if (q == "+t") s->write("get_ptt:\nPTT: 0\nRPRT 0\n");
                    else if (q == "+s") s->write("get_split_vfo:\nSplit: 0\nTX VFO: VFOA\nRPRT 0\n");
                    else if (q.startsWith("+F ")) { hz = q.mid(3).toLongLong(); s->write("set_freq: " + q.mid(3) + "\nRPRT 0\n"); }
                    else s->write("RPRT -11\n");
                }
            });
        });
    }
    QString address() const { return QStringLiteral("127.0.0.1:%1").arg(server.serverPort()); }
    QTcpServer server;
    QByteArray buf;
    QStringList received;
    qlonglong hz = 7074000;
};

kr::rack::RackConfig rackConfig(const QTemporaryDir &tmp) {
    kr::rack::RackConfig c;
    c.clientName = QStringLiteral("N9TEST");
    c.recordingsRoot = tmp.path();
    c.directoryUrl = QStringLiteral("http://127.0.0.1:1/none");
    return c;
}
}  // namespace

class TestRadioLinks : public QObject {
    Q_OBJECT
private slots:
    // ---- shared ----
    void diffSendsOnlyChanges() {
        TciDiff d;
        const QList<kr::tci::Command> a{{"vfo", {"0", "0", "100"}}, {"vfo", {"0", "1", "200"}}, {"trx", {"0", "false"}}};
        QCOMPARE(d.changes(a).size(), 3);
        QVERIFY(d.changes(a).isEmpty());
        QList<kr::tci::Command> b = a;
        b[1].args[2] = "300";
        QCOMPARE(names(d.changes(b)), QStringList{"vfo:0,1,300"});
    }
    void kindNames() {
        Kind k;
        QVERIFY(kindFromName("Flex", &k) && k == Kind::Flex);
        QVERIFY(kindFromName("hamlib", &k) && k == Kind::Hamlib);
        QVERIFY(kindFromName("tci", &k) && k == Kind::Tci);
        QVERIFY(!kindFromName("cat", &k));
        QCOMPARE(kindName(Kind::Hamlib), QStringLiteral("hamlib"));
    }

    // ---- FlexRadio ----
    void flexParsesLines() {
        auto l = flex::parseLine("S5F3A2B10|slice 0 RF_frequency=14.074000 mode=DIGU filter_lo=100 filter_hi=3000 active=1");
        QCOMPARE(l.type, flex::Line::Status);
        QCOMPARE(l.handle, QStringLiteral("5F3A2B10"));
        QCOMPARE(l.object, (QStringList{"slice", "0"}));
        QCOMPARE(l.values.value("RF_frequency"), QStringLiteral("14.074000"));
        l = flex::parseLine("R12|5000002D|bad");
        QCOMPARE(l.type, flex::Line::Reply);
        QCOMPARE(l.seq, 12);
        QCOMPARE(l.error, 0x5000002Du);
        QCOMPARE(flex::parseLine("H1234ABCD").type, flex::Line::Handle);
        QCOMPARE(flex::parseLine("V1.4.0.0").type, flex::Line::Version);
    }
    void flexDiscovery() {
        QByteArray d(28, '\x01');     // a VITA-49 header stand-in
        d += "discovery_protocol_version=3.0.0.2 model=FLEX-6600 serial=1234-5678 nickname=Shack\x7fRig ip=192.168.1.20 port=4992 status=Available";
        d += QByteArray(3, '\0');
        const auto f = flex::parseDiscovery(d);
        QCOMPARE(f.ip, QStringLiteral("192.168.1.20"));
        QCOMPARE(f.port, 4992);
        QCOMPARE(f.model, QStringLiteral("FLEX-6600"));
        QCOMPARE(f.nickname, QStringLiteral("Shack Rig"));
    }
    void flexFollowsTheActiveSlice() {
        flex::Translator t;
        MasterVfo v;
        flexFeed(t, v, "S1|slice 0 in_use=1 RF_frequency=7.150000 mode=LSB filter_lo=-2800 filter_hi=-100 active=0 tx=1");
        flexFeed(t, v, "S1|slice 1 in_use=1 RF_frequency=14.230000 mode=USB filter_lo=100 filter_hi=2800 active=1 tx=0");
        QCOMPARE(t.activeSlice(), 1);
        QCOMPARE(v.tuning().centerHz, 14230000.0);
        QVERIFY(v.tuning().mode == DemodMode::USB);
        QCOMPARE(v.tuning().filterHighHz, 2800.0);
        QVERIFY(v.split());     // slice 0 transmits: split, VFO B = 7.150
        // The user clicks slice 0.
        flexFeed(t, v, "S1|slice 0 active=1");
        QCOMPARE(t.activeSlice(), 0);
        QCOMPARE(v.tuning().centerHz, 7150000.0);
        QVERIFY(v.tuning().mode == DemodMode::LSB);
        QVERIFY(!v.split());
        flexFeed(t, v, "S1|slice 0 RF_frequency=7.151500");
        QCOMPARE(v.displayHz(), 7151500.0);
        flexFeed(t, v, "S1|slice 0 in_use=0");
        QCOMPARE(t.activeSlice(), 1);
    }
    void flexCwCentresOnTheCarrier() {
        flex::Translator t;
        MasterVfo v;
        flexFeed(t, v, "S1|transmit pitch=700");
        flexFeed(t, v, "S1|slice 0 RF_frequency=7.030000 mode=CW filter_lo=-200 filter_hi=200 active=1 tx=1");
        QVERIFY(v.tuning().mode == DemodMode::CWU);
        // The Kiwi sits 700 Hz below, so a station on 7.030 is heard at the pitch.
        QCOMPARE(v.tuning().centerHz, 7029300.0);
        QCOMPARE(v.tuning().filterLowHz, 500.0);
        QCOMPARE(v.tuning().filterHighHz, 900.0);
        QCOMPARE(v.displayHz(), 7030000.0);
    }
    void flexTransmitAndTune() {
        flex::Translator t;
        MasterVfo v;
        QSignalSpy started(&v, &MasterVfo::overStarted), ended(&v, &MasterVfo::overEnded);
        flexFeed(t, v, "S1|slice 0 RF_frequency=14.230000 mode=USB filter_lo=100 filter_hi=2800 active=1 tx=1");
        flexFeed(t, v, "S1|interlock state=PTT_REQUESTED source=SW");
        QVERIFY(!v.transmitting());
        flexFeed(t, v, "S1|interlock state=TRANSMITTING source=SW");
        QVERIFY(v.transmitting());
        QCOMPARE(started.size(), 1);
        flexFeed(t, v, "S1|interlock state=READY");
        QCOMPARE(ended.size(), 1);
        // A tune carrier is not an Over.
        flexFeed(t, v, "S1|transmit tune=1 tunepower=10");
        QVERIFY(v.tuneOn());
        QCOMPARE(v.tuneDrive(), 10);
        flexFeed(t, v, "S1|interlock state=TRANSMITTING source=TUNE");
        QVERIFY(v.transmitting());
        QCOMPARE(started.size(), 1);
    }
    void flexCommandsFromTheRack() {
        flex::Translator t;
        t.apply(flex::parseLine("S1|slice 2 RF_frequency=14.230000 mode=USB active=1"));
        const auto one = [&t](const QString &tci) { return t.toFlex(kr::tci::parse(tci).front()); };
        QCOMPARE(one("vfo:0,0,14231250;"), QStringList{"slice tune 2 14.231250"});
        QCOMPARE(one("tune:0,true;"), QStringList{"transmit tune 1"});
        QCOMPARE(one("tune:0,false;"), QStringList{"transmit tune 0"});
        QCOMPARE(one("tune_drive:0,8;"), QStringList{"transmit set tunepower=8"});
        QVERIFY(one("modulation:0,AM;").isEmpty());
    }
    void flexClientAgainstAFakeRadio() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        FlexClient c(QStringLiteral("127.0.0.1:%1").arg(server.serverPort()));
        MasterVfo v;
        connect(&c, &RadioLink::command, &v, &MasterVfo::apply);
        QSignalSpy connected(&c, &RadioLink::connectedChanged);
        c.open();
        QVERIFY(server.waitForNewConnection(3000));
        QTcpSocket *radio = server.nextPendingConnection();
        radio->write("V1.4.0.0\nH1234ABCD\n");
        QTRY_VERIFY(c.isConnected());
        QByteArray got;
        QTRY_VERIFY((got += radio->readAll()).contains("sub slice all"));
        QVERIFY(got.contains("C1|"));
        radio->write("S1234ABCD|slice 0 RF_frequency=3.573000 mode=DIGU filter_lo=100 filter_hi=3000 active=1 tx=1\n");
        QTRY_COMPARE(v.tuning().centerHz, 3573000.0);
        c.send("vfo:0,0,3574000;tune:0,true;");
        got.clear();
        QTRY_VERIFY((got += radio->readAll()).contains("transmit tune 1"));
        QVERIFY(got.contains("slice tune 0 3.574000"));
        radio->disconnectFromHost();
        QTRY_VERIFY(!c.isConnected());
    }

    // ---- Hamlib rigctld ----
    void hamlibReadsBlocks() {
        hamlib::ReplyReader r;
        auto got = r.feed("get_freq:\nFrequency: 14074000\nRPRT 0\nget_mode:\nMode: PKT");
        QCOMPARE(got.size(), 1);
        QCOMPARE(got[0].command, QStringLiteral("get_freq"));
        QCOMPARE(got[0].values.value("Frequency"), QStringLiteral("14074000"));
        got = r.feed("USB\nPassband: 3000\nRPRT 0\nget_split_vfo:\nSplit: 1\nTX VFO: VFOB\nRPRT 0\nset_freq: 7151000\nRPRT -1\n");
        QCOMPARE(got.size(), 3);
        QCOMPARE(got[0].values.value("Mode"), QStringLiteral("PKTUSB"));
        QCOMPARE(got[1].values.value("TX VFO"), QStringLiteral("VFOB"));
        QCOMPARE(got[2].command, QStringLiteral("set_freq"));
        QCOMPARE(got[2].result, -1);
    }
    void hamlibFollowsTheRig() {
        hamlib::Translator t;
        MasterVfo v;
        hamlibFeed(t, v, "get_freq:\nFrequency: 7074000\nRPRT 0\nget_mode:\nMode: PKTLSB\nPassband: 2400\nRPRT 0\n");
        QCOMPARE(v.tuning().centerHz, 7074000.0);
        QVERIFY(v.tuning().mode == DemodMode::LSB);
        QCOMPARE(v.tuning().filterLowHz, -2500.0);
        QCOMPARE(v.tuning().filterHighHz, -100.0);
        hamlibFeed(t, v, "get_mode:\nMode: CW\nPassband: 500\nRPRT 0\n");
        QVERIFY(v.tuning().mode == DemodMode::CWU);
        QCOMPARE(v.tuning().centerHz, 7073400.0);
        hamlibFeed(t, v, "get_mode:\nMode: CWR\nPassband: 500\nRPRT 0\n");
        QVERIFY(v.tuning().mode == DemodMode::CWL);
        QCOMPARE(v.tuning().centerHz, 7074600.0);
        hamlibFeed(t, v, "get_mode:\nMode: FM\nPassband: 15000\nRPRT 0\n");
        QVERIFY(!v.tuning().supported);
        hamlibFeed(t, v, "get_split_vfo:\nSplit: 1\nTX VFO: VFOB\nRPRT 0\nget_split_freq:\nTX Frequency: 7080000\nRPRT 0\n");
        QVERIFY(v.split() && t.split());
        QSignalSpy started(&v, &MasterVfo::overStarted);
        hamlibFeed(t, v, "get_ptt:\nPTT: 1\nRPRT 0\n");
        QVERIFY(v.transmitting());
        QCOMPARE(started.size(), 1);
        // Errors leave the state alone.
        hamlibFeed(t, v, "get_freq:\nRPRT -11\n");
        QCOMPARE(v.displayHz(), 7074000.0);
    }
    void hamlibCommandsFromTheRack() {
        hamlib::Translator t;
        QCOMPARE(t.toHamlib(kr::tci::parse("vfo:0,0,7151000;").front()), QStringList{"+F 7151000"});
        QVERIFY(t.toHamlib(kr::tci::parse("tune:0,true;").front()).isEmpty());
        QVERIFY(!HamlibClient(QString()).canTune());
    }
    void hamlibClientAgainstAFakeRigctld() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        HamlibClient c(QStringLiteral("127.0.0.1:%1").arg(server.serverPort()));
        MasterVfo v;
        connect(&c, &RadioLink::command, &v, &MasterVfo::apply);
        c.open();
        QVERIFY(server.waitForNewConnection(3000));
        QTcpSocket *rig = server.nextPendingConnection();
        QByteArray asked;
        QTRY_VERIFY((asked += rig->readAll()).contains("+s\n"));
        QVERIFY(asked.startsWith("+f\n+m\n+t\n"));
        rig->write("get_freq:\nFrequency: 10136000\nRPRT 0\nget_mode:\nMode: USB\nPassband: 3000\nRPRT 0\n"
                   "get_ptt:\nPTT: 0\nRPRT 0\nget_split_vfo:\nSplit: 0\nTX VFO: VFOA\nRPRT 0\n");
        QTRY_VERIFY(c.isConnected());
        QTRY_COMPARE(v.tuning().centerHz, 10136000.0);
        c.send("vfo:0,0,10137000;");
        asked.clear();
        QTRY_VERIFY((asked += rig->readAll()).contains("+F 10137000\n"));
    }

    // ---- the Rack through a link ----
    void radioSettingsAreSaved() {
        QString err;
        auto c = kr::rack::parseRackConfig(R"({"radio":"flex","flexAddress":"10.0.0.5"})", &err);
        QVERIFY(c);
        QVERIFY(c->radio == Kind::Flex);
        QCOMPARE(c->flexAddress, QStringLiteral("10.0.0.5"));
        QCOMPARE(c->hamlibAddress, QStringLiteral("127.0.0.1:4532"));
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("rack.json"));
        QVERIFY(kr::rack::saveRackConfig(path, *c, &err));
        const auto back = kr::rack::loadRackConfig(path, &err);
        QVERIFY(back && back->radio == Kind::Flex && back->flexAddress == u"10.0.0.5");
        // An old rack.json, with no "radio", stays on TCI.
        QVERIFY(kr::rack::parseRackConfig("{}", &err)->radio == Kind::Tci);
    }
    void rackFollowsAndTunesAHamlibRig() {
        QTemporaryDir tmp;
        FakeRigctld rig;
        auto cfg = rackConfig(tmp);
        cfg.radio = Kind::Hamlib;
        cfg.hamlibAddress = rig.address();
        kr::rack::Rack rack(cfg);
        rack.start();
        QTRY_VERIFY_WITH_TIMEOUT(rack.radioConnected() && rack.masterVfo().known(), 5000);
        QCOMPARE(rack.masterVfo().displayHz(), 7074000.0);
        QString why;
        QVERIFY2(rack.tuneRadio(7075500, &why), qPrintable(why));
        QTRY_VERIFY(rig.received.contains(QStringLiteral("+F 7075500")));
        QTRY_COMPARE(rack.masterVfo().displayHz(), 7075500.0);
        // No tune carrier through Hamlib.
        QVERIFY(!rack.radioCanTune());
        QVERIFY(!rack.setAuditionTx(QStringLiteral("tune"), true, &why));
        QVERIFY(why.contains(QStringLiteral("Hamlib")));
    }
    void rackSwitchesRadios() {
        QTemporaryDir tmp;
        FakeRigctld rig;
        auto cfg = rackConfig(tmp);
        cfg.tci = QUrl(QStringLiteral("ws://127.0.0.1:1"));     // nothing there
        cfg.auditionTx = QStringLiteral("tune");
        cfg.tuneConfirmed = true;
        kr::rack::Rack rack(cfg);
        rack.start();
        QVERIFY(!rack.radioConnected());
        QString why;
        QVERIFY(!rack.setRadio(QStringLiteral("icom"), QString(), &why));
        QVERIFY(!rack.setRadioAddress(Kind::Hamlib, QString(), &why));
        QVERIFY2(rack.setRadioAddress(Kind::Hamlib, rig.address(), &why), qPrintable(why));
        QVERIFY2(rack.setRadio(QStringLiteral("hamlib"), QString(), &why), qPrintable(why));
        QVERIFY(rack.config().radio == Kind::Hamlib);
        QCOMPARE(rack.config().auditionTx, QStringLiteral("manual"));    // TUNE is not possible
        QTRY_VERIFY_WITH_TIMEOUT(rack.radioConnected(), 5000);
        QVERIFY(rack.radioDescription().contains(QStringLiteral("rigctld")));
    }
};

QTEST_GUILESS_MAIN(TestRadioLinks)
#include "tst_radiolinks.moc"
