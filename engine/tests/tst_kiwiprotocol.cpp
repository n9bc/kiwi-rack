// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "kiwi/KiwiProtocol.h"

#include <QTest>

using namespace kr::kiwi;

class TestKiwiProtocol : public QObject {
    Q_OBJECT
private slots:
    void parsesMsgItems() {
        const auto p = parseMsgBody(" sample_rate=12001.188 freq_offset=0.000 camp ident=N9BC%20Rack");
        QCOMPARE(p.size(), 4);
        QCOMPARE(p[0].name, QStringLiteral("sample_rate"));
        QCOMPARE(p[0].value.toDouble(), 12001.188);
        QVERIFY(!p[2].hasValue);
        QCOMPARE(p[3].value, QStringLiteral("N9BC Rack"));
    }
    void roundTripsIqFrame() {
        std::vector<std::complex<float>> iq{{100, -200}, {32767, 0}, {-5, 7}};
        const QByteArray m = encodeSndIq(42, -93.5, iq, 345600, 250000000);
        const auto f = parseSndIq(m);
        QVERIFY(f.has_value());
        QCOMPARE(f->sequence, 42u);
        QCOMPARE(f->rssiDbm, -93.5);
        QCOMPARE(f->gpsSeconds, 345600u);
        QCOMPARE(f->gpsNanoseconds, 250000000u);
        QCOMPARE(f->iq.size(), size_t(3));
        QCOMPARE(f->iq[0], std::complex<float>(100, -200));
        QVERIFY(f->clipped);
    }
    void rejectsMonoOrCompressedAudio() {
        QByteArray m = encodeSndIq(1, -100, {{1, 1}});
        m[3] = char(kSndFlagCompressed);
        QVERIFY(!parseSndIq(m).has_value());
        QVERIFY(!parseSndIq(QByteArrayLiteral("SND")).has_value());
    }
    void buildsCommands() {
        QCOMPARE(identCommand(QStringLiteral("N9BC")), QStringLiteral("SET ident_user=N9BC"));
        QCOMPARE(iqModeCommand(14230.0, 5999),
                 QStringLiteral("SET mod=iq low_cut=-5999 high_cut=5999 freq=14230.000"));
        QCOMPARE(manualGainCommand(50),
                 QStringLiteral("SET agc=0 hang=0 thresh=-100 slope=6 decay=1000 manGain=50"));
    }
    void readsAdcOverflow() {
        const auto plain = parseSndIq(encodeSndIq(1, -100, {{1, 1}}));
        QVERIFY(plain && !plain->adcOverflow);
        const auto over = parseSndIq(encodeSndIq(1, -100, {{1, 1}}, 0, 0, kSndFlagAdcOverflow));
        QVERIFY(over && over->adcOverflow);
    }
    void buildsNoiseBlankerCommands() {
        const QStringList on = noiseBlankerCommands(true);
        QCOMPARE(on.first(), QStringLiteral("SET nb algo=1"));     // clears every enable, so it goes first
        QVERIFY(on.contains(QStringLiteral("SET nb type=0 param=0 pval=100")));
        QVERIFY(on.contains(QStringLiteral("SET nb type=0 param=1 pval=50")));
        QCOMPARE(on.last(), QStringLiteral("SET nb type=0 en=1"));
        QCOMPARE(noiseBlankerCommands(false).last(), QStringLiteral("SET nb type=0 en=0"));
        QCOMPARE(getUsersCommand(), QStringLiteral("SET GET_USERS"));
    }
    void findsOurTimeLeft() {
        // As rx_users() sends it, after the MSG body is URL-decoded.
        const auto items = parseMsgBody(
            " user_cb=[{\"i\":0,\"n\":\"N9BC%20Rack\",\"f\":7030000,\"rt\":0,\"rn\":0},"
            "{\"i\":1,\"n\":\"N9BC%20Rack\",\"f\":14230000,\"rt\":1,\"rn\":1500},"
            "{\"i\":2,\"n\":\"someone\",\"f\":14230000,\"rt\":2,\"rn\":60}]");
        QCOMPARE(items.size(), 1);
        const auto users = parseUsers(items.first().value);
        QCOMPARE(users.size(), 3);
        const auto own = findOwnUser(users, QStringLiteral("N9BC Rack"), 14230000.0);
        QVERIFY(own.has_value());
        QCOMPARE(own->channel, 1);
        QCOMPARE(own->limitType, 1);
        QCOMPARE(own->secondsLeft, 1500);
        QVERIFY(!findOwnUser(users, QStringLiteral("W1AW"), 14230000.0).has_value());
    }
    void classifiesEndReasons() {
        auto reason = [](const char *body) { return endReasonFor(parseMsgBody(body).first()); };
        QVERIFY(reason("too_busy=4") == EndReason::Full);
        QVERIFY(reason("badp=1") == EndReason::PasswordRequired);
        QVERIFY(reason("badp=0") == EndReason::None);       // password accepted
        QVERIFY(reason("inactivity_timeout=30") == EndReason::InactivityTimeout);
        QVERIFY(reason("ip_limit=1440,1.2.3.4") == EndReason::IpLimit);
        QVERIFY(reason("kiwi_kick=1") == EndReason::Kicked);
        QVERIFY(isTimeout(EndReason::InactivityTimeout));
        QVERIFY(!isTimeout(EndReason::Full));
        QVERIFY(!isTimeout(EndReason::PasswordRequired));
    }
};

QTEST_GUILESS_MAIN(TestKiwiProtocol)
#include "tst_kiwiprotocol.moc"
