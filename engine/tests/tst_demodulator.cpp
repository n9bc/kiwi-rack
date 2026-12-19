// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "dsp/Demodulator.h"

#include <QTest>

#include <fftw3.h>

#include <cmath>
#include <complex>

using kr::dsp::Demodulator;
using kr::rack::DemodMode;

namespace {
// Runs a tone at `toneHz` from the Kiwi centre through the demodulator and
// returns the strongest audio frequency and the audio RMS.
std::pair<double, double> run(Demodulator &d, double toneHz, double seconds = 2.0,
                              double amplitude = 3000.0) {
    const int rate = d.inputRate();
    std::vector<std::complex<float>> iq(size_t(rate * seconds));
    for (size_t i = 0; i < iq.size(); ++i)
        iq[i] = std::complex<float>(std::polar(amplitude, 2.0 * M_PI * toneHz * double(i) / rate));
    std::vector<float> audio = d.process(iq);
    // Skip the first half second (filters and AGC settling).
    const size_t skip = Demodulator::kOutputRate / 2;
    if (audio.size() <= skip + 4096) return {0.0, 0.0};
    const int n = 4096;
    std::vector<double> in(n);
    double rms = 0;
    for (int i = 0; i < n; ++i) {
        in[size_t(i)] = audio[skip + size_t(i)];
        rms += in[size_t(i)] * in[size_t(i)];
    }
    // std::complex, not fftw_complex: libc++ (macOS) has no vectors of arrays.
    // FFTW documents the two as layout-compatible.
    std::vector<std::complex<double>> out(n / 2 + 1);
    fftw_plan p = fftw_plan_dft_r2c_1d(n, in.data(), reinterpret_cast<fftw_complex *>(out.data()), FFTW_ESTIMATE);
    fftw_execute(p);
    fftw_destroy_plan(p);
    int best = 1;
    double bestMag = 0;
    for (int k = 1; k <= n / 2; ++k) {
        const double mag = std::norm(out[size_t(k)]);
        if (mag > bestMag) { bestMag = mag; best = k; }
    }
    return {best * double(Demodulator::kOutputRate) / n, std::sqrt(rms / n)};
}
}  // namespace

class TestDemodulator : public QObject {
    Q_OBJECT
private slots:
    void channelsAreReused() {
        // Far more than WDSP's 32 channels, one after another.
        for (int i = 0; i < 40; ++i) kr::dsp::Demodulator d(12000);
    }

    void refusesRatesWdspCannotTake() {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, kr::dsp::Demodulator(20250));
    }

    void demodulatesUsb() {
        Demodulator d(12000);
        d.setMode(DemodMode::USB);
        d.setFilter(100, 2800);
        const auto [freq, rms] = run(d, 1000.0);
        QVERIFY2(std::abs(freq - 1000.0) < 25.0, qPrintable(QString::number(freq)));
        QVERIFY(rms > 0.01);
    }
    void rejectsTheOppositeSideband() {
        Demodulator usb(12000);
        usb.setMode(DemodMode::USB);
        usb.setFilter(100, 2800);
        const double wanted = run(usb, 1000.0).second;
        Demodulator lsbSignal(12000);
        lsbSignal.setMode(DemodMode::USB);
        lsbSignal.setFilter(100, 2800);
        const double unwanted = run(lsbSignal, -1000.0).second;
        QVERIFY2(unwanted < wanted / 10.0, qPrintable(QStringLiteral("%1 vs %2").arg(unwanted).arg(wanted)));
    }
    void shiftsLocally() {
        // The signal sits 2 kHz above the Kiwi centre; the offset brings its
        // carrier to the centre, so a 2.7 kHz tone comes out at 700 Hz.
        Demodulator d(12000);
        d.setMode(DemodMode::USB);
        d.setFilter(100, 2800);
        d.setOffset(2000.0);
        const auto [freq, rms] = run(d, 2700.0);
        QVERIFY2(std::abs(freq - 700.0) < 25.0, qPrintable(QString::number(freq)));
        QVERIFY(rms > 0.01);
    }
    void demodulatesLsb() {
        Demodulator d(12000);
        d.setMode(DemodMode::LSB);
        d.setFilter(-2800, -100);
        const auto [freq, rms] = run(d, -1200.0);
        QVERIFY2(std::abs(freq - 1200.0) < 25.0, qPrintable(QString::number(freq)));
        QVERIFY(rms > 0.01);
    }

    // The noise keys clean up the sound; none of them may lose the signal.
    void noiseKeysKeepTheSignal() {
        for (int key = 0; key < 4; ++key) {
            Demodulator d(12000);
            d.setMode(DemodMode::USB);
            d.setFilter(100, 2800);
            if (key == 0) d.setNoiseReduction(1);
            if (key == 1) d.setNoiseReduction(2);
            if (key == 2) d.setSpectralBlanker(true);
            if (key == 3) d.setAgc(4);
            const auto [freq, rms] = run(d, 1000.0, 3.0);
            QVERIFY2(std::abs(freq - 1000.0) < 25.0, qPrintable(QStringLiteral("key %1: %2 Hz").arg(key).arg(freq)));
            QVERIFY2(rms > 0.005, qPrintable(QStringLiteral("key %1: rms %2").arg(key).arg(rms)));
        }
    }
    void noiseReductionModes() {
        Demodulator d(12000);
        QCOMPARE(d.noiseReduction(), 0);
        d.setNoiseReduction(2);
        QCOMPARE(d.noiseReduction(), 2);
        d.setNoiseReduction(7);
        QCOMPARE(d.noiseReduction(), 2);
        QCOMPARE(d.agc(), 3);                  // medium, as Recordings use (ADR 0007)
    }
    void peakFilterKeepsTheCwNote() {
        Demodulator d(12000);
        d.setMode(DemodMode::CWU);
        d.setFilter(450, 750);
        d.setPeakFilter(true, 600.0);
        const auto [freq, rms] = run(d, 600.0);
        QVERIFY2(std::abs(freq - 600.0) < 25.0, qPrintable(QString::number(freq)));
        QVERIFY(rms > 0.005);
    }
    void squelchMutesWeakSignals() {
        Demodulator open(12000);
        open.setMode(DemodMode::USB);
        open.setFilter(100, 2800);
        open.setSquelch(10);                   // opens about 92 dB below full scale
        const double heard = run(open, 1000.0, 2.0, 30.0).second;      // 61 dB below
        Demodulator shut(12000);
        shut.setMode(DemodMode::USB);
        shut.setFilter(100, 2800);
        shut.setSquelch(80);                   // opens 36 dB below full scale
        const double muted = run(shut, 1000.0, 2.0, 30.0).second;
        QVERIFY2(heard > 0.005, qPrintable(QString::number(heard)));
        QVERIFY2(muted < heard / 20.0, qPrintable(QStringLiteral("%1 vs %2").arg(muted).arg(heard)));
    }
    // The faces' MN key and NOTCH knobs: one notch at an audio pitch, on either sideband.
    void manualNotchTakesOutOneTone() {
        for (const bool lsb : {false, true}) {
            auto rmsOf = [&](bool notch, double toneHz) {
                Demodulator d(12000);
                d.setMode(lsb ? DemodMode::LSB : DemodMode::USB);
                lsb ? d.setFilter(-2800, -100) : d.setFilter(100, 2800);
                d.setAgc(0);
                d.setManualNotch(notch, lsb ? -1000.0 : 1000.0, 100.0);
                return run(d, lsb ? -toneHz : toneHz).second;
            };
            const double open = rmsOf(false, 1000.0), notched = rmsOf(true, 1000.0);
            QVERIFY2(notched < open / 10.0, qPrintable(QStringLiteral("lsb %1: %2 vs %3").arg(lsb).arg(notched).arg(open)));
            // A tone away from the notch is still heard.
            const double beside = rmsOf(true, 1600.0);
            QVERIFY2(beside > rmsOf(false, 1600.0) / 2.0, qPrintable(QStringLiteral("lsb %1: %2").arg(lsb).arg(beside)));
        }
    }
    // The faces' AGC-T knobs: less AGC gain leaves a weak signal quieter.
    void agcTopLimitsTheGain() {
        auto rmsAt = [](double top) {
            Demodulator d(12000);
            d.setMode(DemodMode::USB);
            d.setFilter(100, 2800);
            d.setAgcTop(top);
            return run(d, 1000.0, 2.0, 3.0).second;
        };
        const double full = rmsAt(100), low = rmsAt(30);
        QVERIFY2(low < full / 3.0, qPrintable(QStringLiteral("%1 vs %2").arg(low).arg(full)));
        Demodulator d(12000);
        d.setAgcTop(500);
        QCOMPARE(d.agcTop(), 120.0);
        d.setAgc(0);
        QCOMPARE(d.agc(), 0);                  // AGC OFF
    }
};

QTEST_GUILESS_MAIN(TestDemodulator)
#include "tst_demodulator.moc"
