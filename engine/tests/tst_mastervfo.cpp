// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "rack/MasterVfo.h"

#include <QSignalSpy>
#include <QTest>

using namespace kr::rack;

namespace {
void feed(MasterVfo &v, const QString &frame) {
    for (const auto &c : kr::tci::parse(frame)) v.apply(c);
}
}  // namespace

class TestMasterVfo : public QObject {
    Q_OBJECT
private slots:
    void followsUsb() {
        MasterVfo v;
        feed(v, "modulation:0,USB;rx_filter_band:0,100,2800;vfo:0,0,14230000;");
        QCOMPARE(v.tuning().centerHz, 14230000.0);
        QVERIFY(v.tuning().mode == DemodMode::USB);
        QCOMPARE(v.tuning().filterHighHz, 2800.0);
        QVERIFY(v.tuning().supported);
    }
    void lsbFilterIsAlwaysBelowTheCarrier() {
        MasterVfo v;
        // Some programs send LSB's edges as positive numbers.
        feed(v, "modulation:0,LSB;rx_filter_band:0,100,2800;vfo:0,0,7150000;");
        QVERIFY(v.tuning().mode == DemodMode::LSB);
        QCOMPARE(v.tuning().filterLowHz, -2800.0);
        QCOMPARE(v.tuning().filterHighHz, -100.0);
        feed(v, "rx_filter_band:0,-2700,-150;");
        QCOMPARE(v.tuning().filterLowHz, -2700.0);
        QCOMPARE(v.tuning().filterHighHz, -150.0);
    }

    void cwUsesDdsAndFilterSign() {
        MasterVfo v;
        // Lyra: vfo = carrier + pitch, dds = carrier, plain "CW".
        feed(v, "modulation:0,CW;rx_filter_band:0,-750,-450;dds:0,7030000;vfo:0,0,7029400;");
        QCOMPARE(v.tuning().centerHz, 7030000.0);
        QVERIFY(v.tuning().mode == DemodMode::CWL);
        feed(v, "rx_filter_band:0,450,750;");
        QVERIFY(v.tuning().mode == DemodMode::CWU);
    }
    void dataModesAreHeardAsSidebands() {
        MasterVfo v;
        feed(v, "vfo:0,0,14074000;rx_filter_band:0,100,3000;modulation:0,DIGU;");
        QVERIFY(v.tuning().supported);
        QVERIFY(v.tuning().mode == DemodMode::USB);
        QCOMPARE(v.tuning().modeName, QStringLiteral("DIGU"));
        feed(v, "modulation:0,DIGL;");
        QVERIFY(v.tuning().mode == DemodMode::LSB);
        QVERIFY(v.tuning().filterHighHz < 0);     // mirrored onto the lower side
    }
    void otherModesAreNotSupported() {
        MasterVfo v;
        feed(v, "vfo:0,0,29600000;modulation:0,FM;");
        QVERIFY(!v.tuning().supported);
    }
    void tuneIsNotAnOver() {
        MasterVfo v;
        QSignalSpy started(&v, &MasterVfo::overStarted);
        feed(v, "vfo:0,0,14230000;tune:0,true;trx:0,true;");
        QCOMPARE(started.count(), 0);
        QVERIFY(v.transmitting());
        QVERIFY(v.tuneOn());
        feed(v, "trx:0,false;tune:0,false;trx:0,true;");
        QCOMPARE(started.count(), 1);
        QVERIFY(!v.tuneOn());
    }
    void holdsVfoDuringOver() {
        MasterVfo v;
        QSignalSpy changed(&v, &MasterVfo::tuningChanged);
        feed(v, "vfo:0,0,14230000;trx:0,true;");
        const int before = changed.count();
        feed(v, "vfo:0,0,14235000;");
        QCOMPARE(changed.count(), before);
        QCOMPARE(v.tuning().centerHz, 14230000.0);
        feed(v, "trx:0,false;");
        QCOMPARE(v.tuning().centerHz, 14235000.0);
    }
    void followsTransmitFrequencyInSplit() {
        MasterVfo v;
        feed(v, "modulation:0,USB;vfo:0,0,14195000;vfo:0,1,14200000;split_enable:0,true;");
        QCOMPARE(v.tuning().centerHz, 14195000.0);
        feed(v, "trx:0,true;");
        QCOMPARE(v.tuning().centerHz, 14200000.0);
        feed(v, "trx:0,false;");
        QCOMPARE(v.tuning().centerHz, 14195000.0);
    }
};

QTEST_GUILESS_MAIN(TestMasterVfo)
#include "tst_mastervfo.moc"
