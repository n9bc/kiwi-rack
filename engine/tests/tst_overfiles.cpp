// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "record/OverFiles.h"
#include "record/WavWriter.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QtEndian>

using namespace kr::record;

class TestOverFiles : public QObject {
    Q_OBJECT
private slots:
    void namesTheOverFolder() {
        const QDateTime t(QDate(2026, 12, 14), QTime(15, 30, 12), QTimeZone::utc());
        QCOMPARE(overFolderName(t, 14230000.0), QStringLiteral("2026-12-14_153012Z_14230.000kHz"));
        QCOMPARE(overTimeFromFolder(QStringLiteral("2026-12-14_153012Z_14230.000kHz")), t);
    }
    void makesSafeFileNames() {
        QCOMPARE(safeFileName(QStringLiteral("Twente / NL: 📡 KiwiSDR")), QStringLiteral("Twente - NL- KiwiSDR"));
        QCOMPARE(safeFileName(QStringLiteral("CON")), QStringLiteral("_CON"));
        QCOMPARE(safeFileName(QStringLiteral("...")), QStringLiteral("Remote Receiver"));
        QCOMPARE(safeFileName(QStringLiteral("W1AW. ")), QStringLiteral("W1AW"));
    }
    void avoidsNameClashes() {
        QTemporaryDir tmp;
        QDir d(tmp.path());
        QCOMPARE(uniqueBaseName(d, QStringLiteral("Kiwi")), QStringLiteral("Kiwi"));
        QFile(d.filePath("Kiwi.wav")).open(QIODevice::WriteOnly);
        QCOMPARE(uniqueBaseName(d, QStringLiteral("Kiwi")), QStringLiteral("Kiwi (2)"));
    }
    void writesFloatWav() {
        QTemporaryDir tmp;
        const QString p = tmp.filePath("a.wav");
        QVERIFY(writeWavFloat(p, {0.0f, 0.5f, -0.5f}, 48000));
        QFile f(p);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray b = f.readAll();
        QCOMPARE(b.left(4), QByteArray("RIFF"));
        QCOMPARE(b.mid(8, 4), QByteArray("WAVE"));
        QCOMPARE(b.size(), 58 + 12);
        QCOMPARE(qFromLittleEndian<quint16>(b.constData() + 20), quint16(3));   // float
        QCOMPARE(qFromLittleEndian<quint32>(b.constData() + 24), 48000u);
    }
    void purgesNotHeardAfterADay() {
        QTemporaryDir tmp;
        QDir root(tmp.path());
        root.mkpath("2026-12-12_100000Z_14230.000kHz/Not heard");
        root.mkpath("2026-12-14_100000Z_14230.000kHz/Not heard");
        QFile(root.filePath("2026-12-12_100000Z_14230.000kHz/kept.wav")).open(QIODevice::WriteOnly);
        const QDateTime now(QDate(2026, 12, 14), QTime(12, 0), QTimeZone::utc());
        QCOMPARE(purgeNotHeard(root.path(), now), 1);
        QVERIFY(!root.exists("2026-12-12_100000Z_14230.000kHz/Not heard"));
        QVERIFY(root.exists("2026-12-12_100000Z_14230.000kHz/kept.wav"));
        QVERIFY(root.exists("2026-12-14_100000Z_14230.000kHz/Not heard"));
    }
    void defaultRootIsBesideLyrasRecordings() {
        QVERIFY(defaultRoot().endsWith(QStringLiteral("Lyra/Rack")));
        QVERIFY(!defaultRoot().contains(QStringLiteral("Recordings")));
    }
};

QTEST_GUILESS_MAIN(TestOverFiles)
#include "tst_overfiles.moc"
