// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// The six Kiwis, their faces, the rack they hang in and the engine connection: everything the Nice
// Rack window shows and every press it takes. Ported from NiceRackModel.swift and RackModel.swift.

#include "Arrangement.h"
#include "EngineLink.h"
#include "KiwiRadio.h"
#include "RackFrame.h"
#include "SoloAudio.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QObject>
#include <QPointF>
#include <QTimer>
#include <QVariantList>

namespace rack {

class NiceRack : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<QObject *> radios READ radios CONSTANT)
    Q_PROPERTY(QObject *frame READ frame CONSTANT)
    Q_PROPERTY(QVariantList placements READ placements NOTIFY layoutChanged)
    Q_PROPERTY(double cameraDistance READ cameraDistance NOTIFY layoutChanged)
    Q_PROPERTY(double stripHeight READ stripHeight NOTIFY layoutChanged)
    Q_PROPERTY(double fov READ fov CONSTANT)

    Q_PROPERTY(bool engineRunning READ engineRunning NOTIFY stateChanged)
    Q_PROPERTY(bool radioConnected READ radioConnected NOTIFY stateChanged)
    Q_PROPERTY(bool armed READ armed NOTIFY stateChanged)
    Q_PROPERTY(bool recording READ recording NOTIFY stateChanged)
    Q_PROPERTY(bool muteOnTx READ muteOnTx NOTIFY stateChanged)
    Q_PROPERTY(QString vfoText READ vfoText NOTIFY stateChanged)
    Q_PROPERTY(QString modeText READ modeText NOTIFY stateChanged)
    Q_PROPERTY(bool modeSupported READ modeSupported NOTIFY stateChanged)
    Q_PROPERTY(int lastOverHeard READ lastOverHeard NOTIFY stateChanged)
    /// The folder of the last saved Over, or empty: a new one means a new Over was saved.
    Q_PROPERTY(QString lastOverFolder READ lastOverFolder NOTIFY stateChanged)
    /// The radio program is keyed (an Over or a tune), and whether that is TUNE.
    Q_PROPERTY(bool keyed READ keyed NOTIFY stateChanged)
    Q_PROPERTY(bool tuneOn READ tuneOn NOTIFY stateChanged)
    /// The Solo radio (the one heard), or -1.
    Q_PROPERTY(int soloRadio READ soloRadio NOTIFY stateChanged)
    /// The radio whose last 30 seconds are replaying, or -1; and the Recording playing, or empty.
    Q_PROPERTY(int replaying READ replaying NOTIFY playbackChanged)
    Q_PROPERTY(QString playingFile READ playingFile NOTIFY playbackChanged)
    Q_PROPERTY(bool auditionRunning READ auditionRunning NOTIFY stateChanged)
    Q_PROPERTY(int auditionDone READ auditionDone NOTIFY stateChanged)
    Q_PROPERTY(int auditionTotal READ auditionTotal NOTIFY stateChanged)
    Q_PROPERTY(int directoryStations READ directoryStations NOTIFY stateChanged)
    Q_PROPERTY(QVariantList radioInfo READ radioInfo NOTIFY radioInfoChanged)
    /// Every face a slot can wear, as {id, title}.
    Q_PROPERTY(QVariantList faceChoices READ faceChoices CONSTANT)

    Q_PROPERTY(QString refusal READ refusal NOTIFY refusalChanged)
    Q_PROPERTY(int picking READ picking WRITE setPicking NOTIFY pickingChanged)
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged)
    Q_PROPERTY(bool stationsLoaded READ stationsLoaded NOTIFY stationsChanged)
    /// The radio shown alone, filling the window (-1: the whole rack).
    Q_PROPERTY(int zoomed READ zoomed NOTIFY layoutChanged)
    /// The top bar's RX switch: off silences the rack's audio. Kept for the next launch.
    Q_PROPERTY(bool rxMuted READ rxMuted WRITE setRxMuted NOTIFY rxMutedChanged)
    /// False until the user has set their own callsign: no Kiwi is connected until then.
    Q_PROPERTY(bool callsignSet READ callsignSet NOTIFY stateChanged)
    /// What the Settings window shows: callsign, homeGrid, tci, radio, flexAddress, hamlibAddress, radioDescription, radioHowTo, hearingThresholdDb, region,
    /// auditionGrid, auditionRadiusMiles, auditionSpreadMiles.
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY stateChanged)
    /// Where Audition looks: "us", "au" or "world".
    Q_PROPERTY(QString auditionRegion READ auditionRegion NOTIFY stateChanged)
    /// How a pressed AUDITION gets a signal, and a transmitting one's progress: mode ("listen",
    /// "manual", "tune"), phase, countdownMs, burstMs, txUsedMs, txLimitMs, restMs, overrun, tuneKeyed.
    Q_PROPERTY(QVariantMap auditionTx READ auditionTx NOTIFY stateChanged)
    /// A TUNE Audition transmitted: remind the user to give their callsign.
    Q_PROPERTY(bool idReminder READ idReminder NOTIFY idReminderChanged)

public:
    /// Which face each slot wears until someone picks another, in the engine's order.
    static const QStringList faces;

    explicit NiceRack(const QUrl &engine, QObject *parent = nullptr);

    void start();

    QList<QObject *> radios() const;
    QObject *frame() const { return m_frame; }
    QVariantList placements() const;
    double cameraDistance() const;
    double stripHeight() const { return m_gap * m_arr.pointsPerMetre(m_view); }
    double fov() const { return 22; }

    bool engineRunning() const { return m_engine.state().has_value(); }
    bool radioConnected() const { return state() && state()->radioConnected; }
    bool armed() const { return state() && state()->armed; }
    bool recording() const;
    bool muteOnTx() const { return state() && state()->muteOnTx; }
    QString vfoText() const;
    QString modeText() const;
    bool modeSupported() const;
    int lastOverHeard() const;
    QString lastOverFolder() const { return state() && state()->lastOver ? state()->lastOver->folder : QString(); }
    bool keyed() const { return state() && state()->keyed; }
    bool tuneOn() const { return state() && state()->tuneOn; }
    int soloRadio() const { return state() ? state()->solo : -1; }
    int replaying() const { return m_playing.first; }
    QString playingFile() const { return m_playing.second; }
    /// The top bar's REPLAY: plays the Solo radio's last 30 seconds again, or stops a replay.
    Q_INVOKABLE void toggleReplay();
    /// Every Recording of the last Over, heard ones first and strongest first: name, file, heard,
    /// snrDb, thresholdDb, reason (why not heard), seconds. Read from the .json beside each WAV.
    Q_INVOKABLE QVariantList lastOverReport() const;
    /// Plays one of the last Over's Recordings in the rack, instead of the live audio.
    Q_INVOKABLE void playRecording(const QString &file);
    /// Stops a replay or a Recording, back to the live audio.
    Q_INVOKABLE void stopPlayback();
    bool auditionRunning() const { return state() && state()->audition && state()->audition->running; }
    int auditionDone() const { return state() && state()->audition ? state()->audition->done : 0; }
    int auditionTotal() const { return state() && state()->audition ? state()->audition->total : 0; }
    int directoryStations() const { return state() ? state()->directoryStations : 0; }
    QVariantList radioInfo() const;
    QVariantList faceChoices() const;

    /// Hangs a face (a catalog style id) in a slot. Any face can be in any slot, and in more than
    /// one; the choice is kept for the next launch.
    Q_INVOKABLE void setFace(int slot, const QString &styleId);
    /// The style id slot i wears now.
    QString faceOf(int i) const;

    QString refusal() const { return m_refusal; }
    int picking() const { return m_picking; }
    void setPicking(int i);
    QVariantList stations() const { return m_stations; }
    bool stationsLoaded() const { return m_stationsLoaded; }
    int zoomed() const { return m_zoomed; }
    bool rxMuted() const { return m_rxMuted; }
    void setRxMuted(bool on);
    bool callsignSet() const { return !state() || state()->callsignSet; }
    QVariantMap settings() const;
    QString auditionRegion() const;
    QVariantMap auditionTx() const;
    bool idReminder() const { return m_idReminder; }
    Q_INVOKABLE void dismissIdReminder()
    {
        m_idReminder = false;
        emit idReminderChanged();
    }
    /// Sends the settings that changed (the keys of `settings`).
    Q_INVOKABLE void saveSettings(const QVariantMap &values);
    Q_INVOKABLE void setAuditionRegion(const QString &region) { m_engine.settings({{"region", region}}); }
    Q_INVOKABLE void stopAudition() { m_engine.auditionStop(); }
    /// Recalls rack memory n (1-3) into the six radios, or stores the rack in it.
    Q_INVOKABLE void rackMemory(int n, bool store);

    /// Shows radio i alone, filling the window, and makes it the Solo radio so it keeps playing
    /// while the others are silent. A double-click off its controls, or Esc, goes back.
    Q_INVOKABLE void zoom(int i);
    /// Back to the whole rack. The zoomed radio stays the Solo radio.
    Q_INVOKABLE void unzoom();

    /// The view the rack is drawn in, points.
    Q_INVOKABLE void fit(double width, double height);
    /// Where a control of radio i is in the view (for checks).
    QPointF controlPoint(int i, const QString &controlId) const;
    /// The control a click at a view point lands on, as "radio:control" (for checks).
    QString hitAtView(QPointF p) const;
    /// The rack's rectangle for radio i in the view.
    Q_INVOKABLE QRectF radioRect(int i) const;

    Q_INVOKABLE void toggleArm();
    Q_INVOKABLE void audition() { m_engine.audition(); }
    Q_INVOKABLE void setMuteOnTx(bool on) { m_engine.muteOnTx(on); }
    Q_INVOKABLE void openLastOver();
    Q_INVOKABLE void pin(int index, const QString &host, int port, const QString &name) { m_engine.pin(index, host, port, name); }
    Q_INVOKABLE void autoPick(int index) { m_engine.autoPick(index); }

    // Pointer, in view points from the top left.
    Q_INVOKABLE void pointerPressed(double x, double y);
    Q_INVOKABLE void pointerMoved(double x, double y);
    Q_INVOKABLE void pointerReleased(double x, double y);
    Q_INVOKABLE void pointerCancelled();
    /// The wheel turns the knob under the pointer, when it is one that works. `angle`: eighths of a degree.
    Q_INVOKABLE void wheel(double x, double y, int angle);

signals:
    void layoutChanged();
    void stateChanged();
    void radioInfoChanged();
    void refusalChanged();
    void pickingChanged();
    void stationsChanged();
    void rxMutedChanged();
    void idReminderChanged();
    void playbackChanged();
    /// No engine answered (see EngineLink::unreachable).
    void engineUnreachable(const QString &why);
    /// A MENU or SETTINGS key was pressed.
    void settingsRequested();

private:
    const RackState *state() const { return m_engine.state() ? &*m_engine.state() : nullptr; }
    void takeState();
    void refuse(const QString &why);
    void askStations();
    void tick();
    /// The radio under a view point, and where on its face, mm from its centre, y up.
    std::optional<std::pair<int, QPointF>> faceAt(QPointF p) const;
    QString workingControl(int radio, QPointF faceMm) const;
    void solo(int i);
    void arrange();

    EngineLink m_engine;
    SoloAudio m_audio;
    std::vector<KiwiRadio *> m_radios;
    RackFrame *m_frame;
    Arrangement m_arr;
    QSizeF m_view;
    const float m_gap = 0.016f;
    QTimer m_timer;
    int m_turn = 0;

    QString m_refusal;
    QTimer m_refusalTimer;
    int m_picking = -1;
    QVariantList m_stations;
    bool m_stationsLoaded = false;
    std::optional<RackState::Audition> m_lastAudition;
    bool m_idReminder = false;
    QStringList m_lastNames;

    struct Press {
        int radio;
        QString control;
        bool works;
        QPointF start;
    };
    std::optional<Press> m_press;
    /// The last click off a radio's controls, to tell a double-click.
    struct Click {
        int radio;
        QPointF at;
        qint64 ms;
    };
    std::optional<Click> m_lastClick;
    QElapsedTimer m_clock;
    int m_zoomed = -1;
    bool m_rxMuted = false;
    int m_wheelAccum = 0;
    /// What SoloAudio is replaying, as last seen (it ends on the audio thread).
    std::pair<int, QString> m_playing{-1, {}};
    void notePlayback();
};

} // namespace rack
