// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "hearing/HearingMeter.h"

#include <QTest>

#include <cmath>
#include <random>

using kr::hearing::HearingMeter;

namespace {
constexpr double kRate = 12000.0;

// Feeds `seconds` of noise (and a tone at `toneHz` when amp > 0) starting at t.
void feed(HearingMeter &m, double &t, double seconds, double noiseRms, double toneHz, double amp,
          std::mt19937 &rng, bool clipped = false) {
    std::normal_distribution<double> g(0.0, noiseRms / std::sqrt(2.0));
    const int block = 512;
    const int blocks = int(seconds * kRate / block);
    static double phase = 0.0;
    for (int b = 0; b < blocks; ++b) {
        std::vector<std::complex<float>> iq(block);
        for (auto &s : iq) {
            std::complex<double> v(g(rng), g(rng));
            if (amp > 0) v += amp * std::polar(1.0, phase);
            phase += 2.0 * M_PI * toneHz / kRate;
            s = std::complex<float>(v);
        }
        t += block / kRate;
        m.feed(iq, t, clipped);
    }
}
}  // namespace

class TestHearing : public QObject {
    Q_OBJECT
private slots:
    void strongSignalIsHeard() {
        std::mt19937 rng(1);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 3.0, 100, 1000, 2000, rng);
        const double keyDown = t;
        const auto r = m.evaluate(keyUp, keyDown, 0.0, 15.0);
        QVERIFY2(r.heard, qPrintable(QString::number(r.snrDb)));
        QVERIFY(r.snrDb > 15);
        QVERIFY(!r.noiseUnreliable);
        QCOMPARE(r.noiseFrames, 20);
    }
    void weakSignalIsNotHeard() {
        std::mt19937 rng(2);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 3.0, 100, 1000, 30, rng);
        const auto r = m.evaluate(keyUp, t, 0.0, 15.0);
        QVERIFY(!r.heard);
    }
    void signalOutsideTheFilterIsNotCounted() {
        std::mt19937 rng(3);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 3.0, 100, -1500, 2000, rng);    // lower sideband
        QVERIFY(!m.evaluate(keyUp, t, 0.0, 15.0).heard);
    }
    void pausesInSpeechDoNotHideTheSignal() {
        std::mt19937 rng(4);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        for (int i = 0; i < 4; ++i) {      // 70 % of the time silent
            feed(m, t, 0.3, 100, 800, 2000, rng);
            feed(m, t, 0.7, 100, 0, 0, rng);
        }
        QVERIFY(m.evaluate(keyUp, t, 0.0, 15.0).heard);
    }
    void delayShiftsTheWindows() {
        std::mt19937 rng(5);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 1.5, 100, 0, 0, rng);           // the Kiwi is 1.5 s behind
        feed(m, t, 3.0, 100, 1000, 2000, rng);
        const double keyDown = t - 1.5;
        QVERIFY(m.evaluate(keyUp, keyDown, 1.5, 15.0).heard);
        QVERIFY(!m.evaluate(keyUp, keyUp + 1.0, 0.0, 15.0).heard);
    }
    void qrmThatStaysAfterUnkeyIsNotHeard() {
        // Another station starts at key-up and keeps going after unkey.
        std::mt19937 rng(7);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 3.0, 100, 1500, 2000, rng);
        const double keyDown = t;
        feed(m, t, 1.5, 100, 1500, 2000, rng);
        const auto r = m.evaluate(keyUp, keyDown, 0.0, 15.0);
        QVERIFY(r.snrDb > 15);
        QVERIFY(!r.heard);
        QVERIFY(!r.goneAfterUnkey);
    }

    void signalThatStopsAtUnkeyIsHeard() {
        std::mt19937 rng(8);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 3.0, 100, 1500, 2000, rng);
        const double keyDown = t;
        feed(m, t, 1.5, 100, 0, 0, rng);
        const auto r = m.evaluate(keyUp, keyDown, 0.0, 15.0);
        QVERIFY2(r.heard, qPrintable(r.reason));
        QVERIFY(r.afterFrames >= 3);
        QVERIFY(r.goneAfterUnkey);
    }

    void aShortBurstIsNotHeard() {
        // A burst of someone else for a fifth of the Over.
        std::mt19937 rng(9);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 0.6, 100, 1500, 2000, rng);
        feed(m, t, 2.4, 100, 0, 0, rng);
        const double keyDown = t;
        const auto r = m.evaluate(keyUp, keyDown, 0.0, 15.0);
        QVERIFY(r.snrDb > 15);
        QVERIFY(!r.heard);
        QVERIFY(r.onFraction < 0.3);
    }

    void unknownDelayStillFindsTheSignal_data() {
        QTest::addColumn<double>("overSeconds");
        QTest::addColumn<double>("trueDelay");
        for (double over : {1.0, 2.0, 10.0})
            for (double delay : {0.2, 1.5})
                QTest::addRow("%.0fs over, %.1fs delay", over, delay) << over << delay;
    }

    void unknownDelayStillFindsTheSignal() {
        QFETCH(double, overSeconds);
        QFETCH(double, trueDelay);
        std::mt19937 rng(10);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t - trueDelay;    // it arrives trueDelay after key-up
        feed(m, t, overSeconds, 100, 1500, 2000, rng);
        const double keyDown = t - trueDelay;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const auto r = m.evaluate(keyUp, keyDown, HearingMeter::kUnknownMinDelay,
                                  HearingMeter::kUnknownMaxDelay, 15.0);
        QVERIFY2(r.heard, qPrintable(r.reason + QStringLiteral(" snr %1 on %2").arg(r.snrDb).arg(r.onFraction)));
        QVERIFY2(r.onFraction > 0.7, qPrintable(QString::number(r.onFraction)));
    }

    void unknownDelayStillCatchesQrm() {
        // Another station all the way through, unknown delay.
        std::mt19937 rng(11);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 3.0, 100, 0, 0, rng);
        const double keyUp = t;
        feed(m, t, 8.0, 100, 1500, 2000, rng);
        const auto r = m.evaluate(keyUp, keyUp + 4.0, HearingMeter::kUnknownMinDelay,
                                  HearingMeter::kUnknownMaxDelay, 15.0);
        QVERIFY(!r.heard);
    }

    void flagsNoisyNoiseWindowAndClipping() {
        std::mt19937 rng(6);
        HearingMeter m(kRate);
        m.setBand(100, 2800);
        double t = 0;
        feed(m, t, 1.0, 100, 0, 0, rng);
        feed(m, t, 1.0, 100, 1000, 3000, rng);     // QRM just before key-up
        const double keyUp = t;
        feed(m, t, 2.0, 100, 1000, 3000, rng, true);
        const auto r = m.evaluate(keyUp, t, 0.0, 15.0);
        QVERIFY(r.noiseUnreliable);
        QVERIFY(r.clipped);
    }
};

QTEST_GUILESS_MAIN(TestHearing)
#include "tst_hearing.moc"
