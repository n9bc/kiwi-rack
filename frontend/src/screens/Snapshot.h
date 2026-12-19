// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// What a radio's screens show: the part of the Mac Front End's RadioSnapshot the face painters
// read, filled for a Kiwi (one receiver, no transmitter, nothing tunable from the face).

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace screens {

enum class Phase { Disconnected, Connecting, Streaming, Stalled };

struct Range {
    double floor = -130, ceiling = -70;
    bool autoRange = true;
};

struct Receiver {
    bool sub = false;
    bool enabled = true;
    qint64 frequencyHz = 7074000;
    QString mode = "USB";
    int filterHz = 2700;
    std::optional<double> signalDbm;
    QString antenna = "KIWI";
    QString agc = "Med";
    bool splitTx = false, ritEnabled = false, xitEnabled = false;
    int ritOffsetHz = 0, xitOffsetHz = 0;
};

struct Snapshot {
    Phase phase = Phase::Disconnected;
    QString radioName = "KiwiSDR";
    Receiver main, sub{true, false};
    bool focusedSub = false;
    const Receiver &focused() const { return focusedSub ? sub : main; }

    struct Display {
        qint64 spanLowHz = 7044000, spanHighHz = 7104000;
        qint64 subSpanLowHz = 0, subSpanHighHz = 0;
        qint64 mainCarrierHz = 7074000, subCarrierHz = 0;
        qint64 mainPassLow = 7074100, mainPassHigh = 7076800;
        qint64 subPassLow = 0, subPassHigh = 0;
        Range dbRange{-130, -70, true}, waterfallRange{-125, -80, true};
        double zoom = 1;
        bool subSpectrumAvailable = false;
        int wheelStepHz = 100;
        bool exactTuning = false;
        double waterfallRowsPerSecond = 10;
    } display;

    struct Transmit {
        std::optional<double> fwdPowerW, swr, alcDb;
        bool voxEnabled = false;
        int drivePct = 0;
        bool keyed = false;
    } transmit;

    struct Telemetry {
        std::optional<double> paCurrentA, supplyV;
        QDateTime utc;
    } telemetry;

    struct Session {
        bool vfoLocked = true, ctunEnabled = false;
        bool recording = false;
    } session;

    struct FrontEnd {
        int lnaDb = 50;
        QString selectedInput = "KIWI";
        bool autoLna = false;
    } frontEnd;

    struct Audio {
        double volume = 0.5;
        bool muted = false;
    } audio;

    struct Filter {
        int rxLowHz = 100;
        bool bwLocked = false;
    } filter;

    QString nrMode = "Off";
};

/// "2.7k", "500"
QString bandwidthLabel(int hz);

} // namespace screens
