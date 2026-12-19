// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// One Kiwi as its radio face sees it: the snapshot its screens draw, built from the engine's state
// for that Front End, and what its face's controls do. Frequency and mode follow the radio program;
// the main dial asks the radio program to retune (the frequency then comes back from it, like any
// other move of the radio's VFO). Every other control either works this Kiwi (power, RF gain, the
// noise keys, the listening filter, AGC, squelch and RIT, local volume and mute, record, replay, the
// scope, the screens' layout), shows the radio program's state as a lamp (transmit, tune, mode,
// band, split), or is only a place to click the radio. Ported from
// KiwiRadioBackend.swift and the parts of FrontPanelModel.swift that Nice Rack uses.

#include "EngineLink.h"
#include "RadioFace.h"
#include "screens/ScreenPainter.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <memory>

namespace rack {

class SoloAudio;

class KiwiRadio : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject *face READ faceObject NOTIFY faceChanged)

public:
    KiwiRadio(int index, const QString &styleId, EngineLink *engine, SoloAudio *audio, QObject *parent = nullptr);

    int index() const { return m_index; }
    RadioFace *face() const { return m_face; }
    QObject *faceObject() const { return m_face; }
    const screens::Snapshot &snapshot() const { return m_snap; }
    /// Hangs another face on this Kiwi (a style id from the catalog). The station, gain, volume
    /// and the rest stay with the Kiwi; only what the radio looks like changes.
    void setStyle(const QString &styleId);
    double volume() const { return m_snap.audio.volume; }
    bool muted() const { return m_snap.audio.muted; }

    /// The engine's state for this radio (none: the engine is away).
    void update(const RackState *state);
    /// Takes a new spectrum, repaints the screens and brings lamps and knobs up to date.
    void tick();

    /// Whether a control does anything on a Kiwi (otherwise a click on it solos the radio).
    bool works(const QString &controlId) const;
    bool isKnob(const QString &controlId) const;

    // A press on a control that works: it moves (turns a knob), is held (a key's hold), or is a click.
    void pointerDown(const QString &controlId);
    void pointerMoved(double dx, double dy);
    void pointerEnded();
    void pointerCancelled();
    /// Scroll-wheel detents on a knob.
    void turn(const QString &controlId, int detents);
    /// Tuning per detent of the main dial: dragged by hand, and per notch of a scroll wheel.
    static constexpr double dragStepHz = 10;
    static constexpr double wheelStepHz = 50;

signals:
    void faceChanged();
    /// ANT / RX ANT / INPUT: choosing a Kiwi is choosing an antenna.
    void pickStation();
    /// MENU / SETTINGS.
    void openSettings();
    /// RACK 1-3 (the GEN keys): a tap recalls rack memory n, a hold stores the rack in it.
    void rackMemory(int n, bool store);

private:
    void makePainter();
    static bool worksAction(const panel::Action &a);
    void press(const panel::Action &a);
    void tap();
    void hold();
    void turnControl(const panel::Control &c, int detents, double tuneStepHz);
    panel::Action encoderAction(const panel::Action &a) const;
    void tellVolume();
    void tuneBy(int detents, double stepHz);
    void tuneTo(double hz);
    /// A press on a key of the face's keypad; false: the key is not typing now (CLR while nothing is
    /// typed does its own job).
    bool keypadPress(const panel::Control &c);
public:
    /// The frequency typed on a keypad, Hz: MHz with a point ("14.23"), kHz without ("14230").
    static std::optional<double> entryHz(const QString &typed);
private:
    /// Whether the main dial may move the radio now: it is connected, its frequency is known and it
    /// is not transmitting.
    bool canTune() const;
    /// The main dial's angle for a frequency, radians.
    static double dialAngle(double hz);
    /// The frequency a main dial last asked the radio for, and until when it stands (sharedClock()
    /// ms), held until the radio has had time to report it. There is one radio, so the six faces
    /// share it: every face's readout and dial show it at once, a spin adds each step to it rather
    /// than to an older report, and nothing jumps back between reports.
    static std::optional<std::pair<double, qint64>> &tuneAsked();
    static QElapsedTimer &sharedClock();
    static std::optional<double> askedHz();
    /// Puts the asked-for frequency, while it stands, on this face's readouts.
    void showAsked();
    /// Sends a change to this radio's listening settings, and shows it at once.
    void changeListen(const QJsonObject &delta);
    /// The listening filter's width and shift as the PBT knobs move its edges (audio Hz).
    void movePassbandEdge(bool high, int hz);
    int radioWidthHz() const;
    void refreshFace();
    void paintScreens();
    screens::ScreenInput screenInput() const;
    bool lit(const panel::Action &a) const;
    std::optional<QString> setting(const panel::Action &a) const;
    std::optional<QString> tabValue(const panel::Action &a) const;
    panel::ScreenView view(panel::ScreenID screen) const;
    void nextView(panel::ScreenID screen);
    int encoderJob(int e) const;
    /// This radio's own setting (scope, knob step, filter lock), kept between runs.
    int pref(const char *name, int fallback) const;
    void setPref(const char *name, int value);
    /// Averages, holds peaks, slows and zooms a new spectrum for the screens.
    void takeSpectrum(const QVector<float> &raw);
    void zeroBeat();

    int m_index;
    EngineLink *m_engine;
    SoloAudio *m_audio;
    RadioFace *m_face;
    screens::Snapshot m_snap;
    screens::SpectrumFeed m_feed;
    std::unique_ptr<screens::ScreenPainter> m_painter;
    QSettings m_prefs;
    bool m_armed = false;
    bool m_poweredOn = false;
    /// The engine's state for this radio and the radio program's transmit state.
    FrontEndState m_fe;
    bool m_transmitting = false, m_tuneOn = false, m_split = false;
    double m_masterLowHz = 100, m_masterHighHz = 2800;
    /// Listening settings just asked for, shown until the engine has had time to confirm them.
    qint64 m_listenHeldUntil = 0;
    /// Rack memory n was just recalled (true) or stored (false), for the note.
    std::optional<bool> m_memoryNote;
    /// The RF gain just asked for, held until the engine has had time to confirm it.
    std::optional<std::pair<int, qint64>> m_asked;
    /// The frequency being typed on this face's keypad, and when the last key was pressed.
    std::optional<QString> m_entry;
    qint64 m_entryAt = 0;
    /// What the last ENT did, shown for a moment.
    std::optional<std::pair<screens::Note, qint64>> m_entryNote;
    bool m_radioConnected = false, m_keyed = false, m_vfoKnown = false;
    quint64 m_spectrumSerial = 0;
    QVector<float> m_average, m_peak;
    quint64 m_spectraSeen = 0;
    double m_floorDb = -130;
    int m_frame = 0;
    QElapsedTimer m_clock;

    // The press in progress.
    QString m_pressId;
    bool m_pressMoved = false, m_holdFired = false;
    int m_dragSent = 0;
    QTimer m_holdTimer;
    /// The control worked last, the action it ran and when; its setting shows on a screen.
    struct Worked {
        const panel::Control *control;
        panel::Action action;
        qint64 at;
    };
    std::optional<Worked> m_worked;
    QHash<QString, double> m_spins;
};

} // namespace rack
