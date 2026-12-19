// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "tci/TciParser.h"

#include <QTest>

using namespace kr::tci;

class TestTciParser : public QObject {
    Q_OBJECT
private slots:
    void splitsFrames() {
        const auto c = parse(QStringLiteral("VFO:0,0,14230000;modulation:0,usb;  ready;"));
        QCOMPARE(c.size(), 3);
        QCOMPARE(c[0].name, QStringLiteral("vfo"));
        QCOMPARE(c[0].args, (QStringList{"0", "0", "14230000"}));
        QCOMPARE(c[1].args.value(1), QStringLiteral("usb"));
        QCOMPARE(c[2].name, QStringLiteral("ready"));
        QVERIFY(c[2].args.isEmpty());
    }
    void readsBooleans() {
        QVERIFY(argBool(QStringLiteral("true")));
        QVERIFY(argBool(QStringLiteral("TRUE")));
        QVERIFY(!argBool(QStringLiteral("false")));
    }
};

QTEST_GUILESS_MAIN(TestTciParser)
#include "tst_tciparser.moc"
