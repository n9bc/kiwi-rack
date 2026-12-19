// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the KiwiSDR client protocol, as pure functions (no sockets).
//
// Message shapes follow the KiwiSDR server (github.com/jks-prv/KiwiSDR) and the
// reference client kiwiclient (github.com/jks-prv/kiwiclient, kiwi/client.py).
#pragma once

#include <QByteArray>
#include <QList>
#include <QStringList>
#include <QString>

#include <complex>
#include <optional>
#include <vector>

namespace kr::kiwi {

// One "name=value" (or bare "name") item of a "MSG ..." message.
struct MsgParam {
    QString name;
    QString value;      // URL-decoded; empty when the item has no value
    bool hasValue = false;
};

// Parses the text after the "MSG" tag (leading space allowed).
QList<MsgParam> parseMsgBody(const QByteArray &body);

// Flags byte of a SND frame.
inline constexpr quint8 kSndFlagAdcOverflow = 0x02;
inline constexpr quint8 kSndFlagStereo = 0x08;      // I/Q: 2 channels
inline constexpr quint8 kSndFlagCompressed = 0x10;
inline constexpr quint8 kSndFlagLittleEndian = 0x80;

// A decoded SND (audio) frame in I/Q mode.
struct SndFrame {
    quint8 flags = 0;
    quint32 sequence = 0;
    double rssiDbm = 0.0;               // whole Kiwi passband, before AGC
    quint8 lastGpsSolution = 0;         // seconds since the last GPS fix; 255 = none
    quint32 gpsSeconds = 0;             // GPS time of the first sample (0 when off)
    quint32 gpsNanoseconds = 0;
    std::vector<std::complex<float>> iq;    // full scale = 32768
    bool clipped = false;               // a sample hit the 16-bit limit
    bool adcOverflow = false;           // the Kiwi's own ADC overloaded (whole antenna, all listeners)
};

// Decodes a whole SND message (starting with the "SND" tag). Returns nothing
// for a frame that is not stereo I/Q or is compressed: the Rack asks for
// uncompressed I/Q only.
std::optional<SndFrame> parseSndIq(const QByteArray &message);

// Builds a SND I/Q message (used by the fake Kiwi server in tests).
QByteArray encodeSndIq(quint32 sequence, double rssiDbm,
                       const std::vector<std::complex<float>> &iq,
                       quint32 gpsSeconds = 0, quint32 gpsNanoseconds = 0, quint8 extraFlags = 0);

// Commands the Rack sends. Frequencies are in kHz, at baseband (after removing
// any frequency offset the Kiwi reports).
QString authCommand();
QString identCommand(const QString &clientName);
QString audioRateCommand(int inRate, int outRate);
QString iqModeCommand(double frequencyKHz, int halfWidthHz);
QString manualGainCommand(int manualGain);
QString compressionOffCommand();
QString squelchOffCommand();
QString keepaliveCommand();
// The Kiwi's own noise blanker on this channel (the standard blanker, as the
// Kiwi web page and kiwiclient set it). Setting the algorithm clears every
// enable, so the whole set is always sent.
QStringList noiseBlankerCommands(bool on, int gateUs = 100, int threshold = 50);
// Asks for the user list (MSG user_cb). Does not count as activity, like keepalive.
QString getUsersCommand();

// One busy channel of a Kiwi, from MSG user_cb (rx_users() in rx_util.cpp).
struct KiwiUser {
    int channel = -1;
    QString name;              // the listener's ident_user
    double frequencyHz = 0.0;
    int limitType = 0;         // 0 none, 1 inactivity, 2 24 hour per-IP limit
    int secondsLeft = 0;       // until that limit; 0 with no limit
};
QList<KiwiUser> parseUsers(const QString &json);
// Our own entry: the listener with our name nearest our frequency.
std::optional<KiwiUser> findOwnUser(const QList<KiwiUser> &users, const QString &clientName,
                                    double frequencyHz);

// Why a Kiwi ended or refused a connection.
enum class EndReason {
    None,
    Full,                 // too_busy, or redirect to another Kiwi
    PasswordRequired,     // badp=1
    InactivityTimeout,    // inactivity_timeout
    IpLimit,              // ip_limit (24 hour per-IP limit)
    Kicked,               // kiwi_kick
    Down,                 // the station says it is down or updating
    Closed,               // the socket closed without a reason
    Error,                // network error
};

// Maps a MSG item to an end reason; EndReason::None for ordinary items.
EndReason endReasonFor(const MsgParam &param);

// True when a Station has timed the user out: the Rack never reconnects to it
// (HANDOFF Connections, ADR 0009).
bool isTimeout(EndReason reason);

QString toString(EndReason reason);

}  // namespace kr::kiwi
