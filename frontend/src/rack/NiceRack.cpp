// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "NiceRack.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStyleHints>
#include <QUrl>
#include <QtEndian>
#include <algorithm>
#include <cmath>

namespace rack {

namespace {
/// A mono 32-bit float WAV at `rate`, as the engine writes Recordings; nothing for any other kind.
std::optional<QVector<float>> readWavFloat(const QString &path, int rate)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 256 << 20) return std::nullopt;
    const QByteArray b = f.readAll();
    if (b.size() < 12 || !b.startsWith("RIFF") || b.mid(8, 4) != "WAVE") return std::nullopt;
    auto u32 = [&](qsizetype at) { return qFromLittleEndian<quint32>(b.constData() + at); };
    auto u16 = [&](qsizetype at) { return qFromLittleEndian<quint16>(b.constData() + at); };
    bool fmtOk = false;
    for (qsizetype at = 12; at + 8 <= b.size();) {
        const QByteArray id = b.mid(at, 4);
        const qsizetype len = u32(at + 4), body = at + 8;
        if (body + len > b.size()) return std::nullopt;
        if (id == "fmt ") {
            if (len < 16) return std::nullopt;
            fmtOk = u16(body) == 3 && u16(body + 2) == 1 && int(u32(body + 4)) == rate && u16(body + 14) == 32;
        } else if (id == "data") {
            if (!fmtOk) return std::nullopt;
            QVector<float> out(len / 4);
            for (qsizetype i = 0; i < out.size(); ++i) out[i] = qFromLittleEndian<float>(b.constData() + body + i * 4);
            return out;
        }
        at = body + len + (len & 1);
    }
    return std::nullopt;
}
} // namespace

/// Which face each Front End wears until someone picks another, in the engine's order.
const QStringList NiceRack::faces = {"blackTouch", "ts990", "panel7851", "panel9000d", "walnut5000", "compactBlue"};

NiceRack::NiceRack(const QUrl &engine, QObject *parent)
    : QObject(parent), m_engine(engine), m_frame(new RackFrame(this))
{
    QSettings prefs("NiceRack", "NiceRack");
    for (int i = 0; i < faces.size(); ++i) {
        // A face picked earlier, if it is still one the catalog knows.
        QString style = prefs.value(QString("radio%1/face").arg(i), faces[i]).toString();
        if (panel::catalog::entry(style).id != style) style = faces[i];
        auto *radio = new KiwiRadio(i, style, &m_engine, &m_audio, this);
        connect(radio, &KiwiRadio::pickStation, this, [this, i] { setPicking(i); });
        connect(radio, &KiwiRadio::openSettings, this, &NiceRack::settingsRequested);
        connect(radio, &KiwiRadio::rackMemory, this, &NiceRack::rackMemory);
        m_radios.push_back(radio);
    }
    connect(&m_engine, &EngineLink::stateChanged, this, &NiceRack::takeState);
    connect(&m_engine, &EngineLink::refused, this, &NiceRack::refuse);
    connect(&m_engine, &EngineLink::unreachable, this, &NiceRack::engineUnreachable);
    connect(&m_engine, &EngineLink::audio, this,
            [this](int index, int rate, const QVector<float> &samples) { m_audio.add(index, rate, samples); });
    connect(&m_engine, &EngineLink::stationsArrived, this, [this](int index, const QJsonArray &list) {
        if (index != m_picking) return;
        m_stations = list.toVariantList();
        m_stationsLoaded = true;
        emit stationsChanged();
    });
    m_refusalTimer.setSingleShot(true);
    m_refusalTimer.setInterval(6000);
    connect(&m_refusalTimer, &QTimer::timeout, this, [this] {
        m_refusal.clear();
        emit refusalChanged();
    });
    // One radio's screens (three of them a turn) redraw each 50 ms, not the whole rack.
    m_timer.setInterval(50);
    connect(&m_timer, &QTimer::timeout, this, &NiceRack::tick);
    m_clock.start();
    m_rxMuted = QSettings("NiceRack", "NiceRack").value("rxMuted", false).toBool();
    m_audio.setMuted(m_rxMuted);
    fit(1600, 900);
}

void NiceRack::start()
{
    m_audio.start();
    m_engine.start();
    m_timer.start();
}

QList<QObject *> NiceRack::radios() const
{
    QList<QObject *> out;
    for (auto *r : m_radios) out << r;
    return out;
}

void NiceRack::tick()
{
    notePlayback();
    const int n = int(m_radios.size());
    for (int k = 0; k < std::min(3, n); ++k) {
        m_turn = (m_turn + 1) % n;
        m_radios[m_turn]->tick();
    }
}

// MARK: Layout

void NiceRack::fit(double width, double height)
{
    if (width < 10 || height < 10) return;
    m_view = QSizeF(width, height);
    arrange();
}

void NiceRack::arrange()
{
    // Slots are named by their place in the rack, not by their face: two slots can wear the same one.
    std::vector<RackUnit> units;
    for (int i = 0; i < int(m_radios.size()); ++i) {
        const RadioFace *f = m_radios[i]->face();
        const QSizeF fit = f->fitSizeMm(), head = f->headSizeMm();
        units.push_back({QString::number(i), float(fit.width() / 1000), float(std::max(fit.height(), head.height()) / 1000)});
    }
    // Zoomed: a rack of one, so that radio fills the window and the others aren't drawn.
    if (m_zoomed >= 0 && m_zoomed < int(units.size())) units = {units[m_zoomed]};
    const Arrangement next = Arrangement::best(units, m_view.width() / m_view.height(), m_gap);
    if (!(next == m_arr) || !m_frame->parts()) {
        m_arr = next;
        m_frame->build(m_arr);
    }
    emit layoutChanged();
}

QVariantList NiceRack::placements() const
{
    QVariantList out;
    for (int i = 0; i < int(m_radios.size()); ++i) {
        const auto it = std::find_if(m_arr.placed.begin(), m_arr.placed.end(), [&](const auto &s) { return s.id == QString::number(i); });
        if (it == m_arr.placed.end()) {
            out << QVariantMap{{"x", 0}, {"y", 0}, {"scale", 0}};
            continue;
        }
        out << QVariantMap{{"x", it->x * 1000}, {"y", it->y * 1000}, {"scale", it->scale}};
    }
    return out;
}

QRectF NiceRack::radioRect(int i) const
{
    if (i < 0 || i >= int(m_radios.size())) return {};
    for (const auto &s : m_arr.placed)
        if (s.id == QString::number(i)) return m_arr.rect(s, m_view);
    return {};
}

QPointF NiceRack::controlPoint(int i, const QString &controlId) const
{
    const panel::Control *c = m_radios[i]->face()->layout().control(controlId);
    if (!c) return {};
    const double k = m_arr.pointsPerMetre(m_view);
    for (const auto &s : m_arr.placed) {
        if (s.id != QString::number(i)) continue;
        const double x = (s.x + c->x / 1000 * s.scale) * k + m_view.width() / 2;
        const double y = m_view.height() / 2 - (s.y + c->y / 1000 * s.scale) * k;
        return {x, y};
    }
    return {};
}

QString NiceRack::hitAtView(QPointF p) const
{
    const auto at = faceAt(p);
    return at ? QString("%1:%2").arg(at->first).arg(m_radios[at->first]->face()->hitAt(at->second.x(), at->second.y())) : QString();
}

double NiceRack::cameraDistance() const
{
    // Square to the rack, so a radio's place on screen is exactly its rectangle.
    const double t = std::tan(fov() / 2 * M_PI / 180);
    return m_view.height() / m_arr.pointsPerMetre(m_view) / 2 / t * 1000;
}

// MARK: Engine state

void NiceRack::takeState()
{
    const RackState *s = state();
    // Who holds what, and the measured signals, may have changed.
    QStringList names;
    if (s)
        for (const auto &fe : s->frontEnds) names << fe.name;
    std::optional<RackState::Audition> a = s ? s->audition : std::nullopt;
    auto same = [](const std::optional<RackState::Audition> &x, const std::optional<RackState::Audition> &y) {
        if (x.has_value() != y.has_value()) return false;
        return !x || (x->running == y->running && x->done == y->done && x->total == y->total && x->results == y->results);
    };
    const bool stale = (!same(a, m_lastAudition) && !(a && a->running)) || names != m_lastNames;
    // A TUNE Audition has just ended after transmitting: time to identify.
    if (m_lastAudition && m_lastAudition->running && m_lastAudition->mode == "tune" && a && !a->running &&
        a->txUsedMs > 0 && !m_idReminder) {
        m_idReminder = true;
        emit idReminderChanged();
    }
    m_lastAudition = a;
    m_lastNames = names;
    if (stale) askStations();
    for (auto *r : m_radios) r->update(s);
    emit stateChanged();
    emit radioInfoChanged();
}

void NiceRack::refuse(const QString &why)
{
    m_refusal = why.isEmpty() ? why : why.left(1).toUpper() + why.mid(1);
    emit refusalChanged();
    m_refusalTimer.start();
}

void NiceRack::setPicking(int i)
{
    if (i == m_picking) return;
    m_picking = i;
    m_stations.clear();
    m_stationsLoaded = false;
    emit pickingChanged();
    emit stationsChanged();
    askStations();
}

void NiceRack::askStations()
{
    if (m_picking >= 0) m_engine.stations(m_picking);
}

bool NiceRack::recording() const
{
    if (!state()) return false;
    for (const auto &fe : state()->frontEnds)
        if (fe.recording) return true;
    return false;
}

QString NiceRack::vfoText() const
{
    if (!state() || !state()->vfo || state()->vfo->displayHz <= 0) return {};
    const qint64 n = std::llround(state()->vfo->displayHz);
    return QString::asprintf("%lld.%03lld.%03lld", n / 1000000, n / 1000 % 1000, n % 1000);
}

QString NiceRack::modeText() const
{
    if (!state() || !state()->vfo) return {};
    const auto &v = *state()->vfo;
    return v.supported ? v.mode : v.mode + ": not supported, holding the last setting";
}

bool NiceRack::modeSupported() const { return !state() || !state()->vfo || state()->vfo->supported; }

int NiceRack::lastOverHeard() const
{
    return state() && state()->lastOver ? int(state()->lastOver->heard.size()) : -1;
}

// What to do so Nice Rack can reach the radio, for the setup steps.
static QString radioHowTo(const SettingsState &t)
{
    if (t.radio == u"flex")
        return t.flexAddress.isEmpty()
                   ? QStringLiteral("Turn your FlexRadio on. Nice Rack finds it on your network by itself; SmartSDR can stay open.")
                   : QStringLiteral("Turn your FlexRadio on. Nice Rack looks for it at %1.").arg(t.flexAddress);
    if (t.radio == u"hamlib")
        return QStringLiteral("Start Hamlib's rigctld for your rig, for example: rigctld -m <model> -r <serial port>. Nice Rack looks for it at %1.")
            .arg(t.hamlibAddress);
    return QStringLiteral("Turn the TCI server on in your SDR program (Lyra, ArcturusSDR, Thetis, ExpertSDR…). Nice Rack looks for it at %1.")
        .arg(t.tci.isEmpty() ? QStringLiteral("ws://127.0.0.1:40001") : t.tci);
}

QVariantMap NiceRack::settings() const
{
    const RackState *s = state();
    if (!s) return {};
    const SettingsState &t = s->settings;
    return {{"callsign", s->callsignSet ? s->clientName : QString()},
            {"homeGrid", t.homeGrid},
            {"hasHome", t.hasHome},
            {"tci", t.tci},
            {"radio", t.radio},
            {"flexAddress", t.flexAddress},
            {"hamlibAddress", t.hamlibAddress},
            {"radioCanTune", t.radioCanTune},
            {"radioDescription", t.radioDescription},
            {"radioHowTo", radioHowTo(t)},
            {"hearingThresholdDb", t.hearingThresholdDb},
            {"region", auditionRegion()},
            {"auditionGrid", t.auditionGrid},
            {"auditionRadiusMiles", t.auditionRadiusMiles},
            {"auditionSpreadMiles", t.auditionSpreadMiles},
            {"auditionTx", t.auditionTx},
            {"auditionBurstSeconds", t.auditionBurstSeconds},
            {"tuneDrivePercent", t.tuneDrivePercent},
            {"tuneConfirmed", t.tuneConfirmed}};
}

QVariantMap NiceRack::auditionTx() const
{
    const RackState *s = state();
    if (!s || !s->audition) return {{"mode", "listen"}, {"phase", "idle"}};
    const auto &a = *s->audition;
    return {{"mode", a.mode},           {"phase", a.phase},         {"countdownMs", a.countdownMs},
            {"burstMs", a.burstMs},     {"txUsedMs", a.txUsedMs},   {"txLimitMs", a.txLimitMs},
            {"restMs", a.restMs},       {"overrun", a.overrun},     {"tuneKeyed", a.tuneKeyed}};
}

QString NiceRack::auditionRegion() const
{
    const RackState *s = state();
    return s && s->audition && !s->audition->region.isEmpty() ? s->audition->region : QString("us");
}

void NiceRack::saveSettings(const QVariantMap &values)
{
    const QVariantMap now = settings();
    QJsonObject changed;
    for (auto it = values.begin(); it != values.end(); ++it) {
        if (it.key() != "confirmTune" && now.value(it.key()) == it.value()) continue;
        changed[it.key()] = QJsonValue::fromVariant(it.value());
    }
    if (!changed.isEmpty()) m_engine.settings(changed);
}

void NiceRack::rackMemory(int n, bool store)
{
    const RackState *s = state();
    if (!s) return;
    QSettings prefs("NiceRack", "NiceRack");
    const QString key = QString("rackMemory%1").arg(n);
    if (store) {
        QJsonArray rack;
        for (const auto &fe : s->frontEnds)
            rack.append(QJsonObject{{"index", fe.index}, {"host", fe.host}, {"port", fe.port}, {"name", fe.name}, {"auto", fe.autoPick}});
        prefs.setValue(key, QString::fromUtf8(QJsonDocument(rack).toJson(QJsonDocument::Compact)));
        return;
    }
    const QJsonArray rack = QJsonDocument::fromJson(prefs.value(key).toString().toUtf8()).array();
    if (rack.isEmpty()) {
        refuse(QString("Rack memory %1 is empty: hold RACK %1 to store the rack in it").arg(n));
        return;
    }
    // Auto radios go back to Audition; pinned ones to their station. The engine refuses a station
    // another radio still holds, or one that timed you out.
    for (const auto &v : rack) {
        const QJsonObject o = v.toObject();
        const int i = o["index"].toInt(-1);
        const FrontEndState *now = s->frontEnd(i);
        // A radio already as stored is left alone, so it does not reconnect.
        if (now && now->autoPick == o["auto"].toBool() && (now->autoPick || (now->host == o["host"].toString() && now->port == o["port"].toInt())))
            continue;
        if (o["auto"].toBool()) m_engine.autoPick(i);
        else if (!o["host"].toString().isEmpty()) m_engine.pin(i, o["host"].toString(), o["port"].toInt(8073), o["name"].toString());
    }
}

QVariantList NiceRack::radioInfo() const
{
    QVariantList out;
    const RackState *s = state();
    for (int i = 0; i < int(m_radios.size()); ++i) {
        const FrontEndState *fe = s ? s->frontEnd(i) : nullptr;
        const bool receiving = fe && fe->status == "receiving";
        QString note;
        if (receiving) {
            // The Kiwis hold their last frequency in a mode they can't follow, so the dial alone would mislead.
            if (s->vfo && !s->vfo->supported) note = "Not following: Kiwis can't do " + s->vfo->mode;
        } else if (!fe) {
            note = "Waiting for the engine";
        } else {
            const QString &st = fe->status;
            const QString what = st == "off" ? "Off" : st == "connecting" ? "Connecting" : st == "outOfCoverage" ? "Out of coverage"
                               : st == "unavailable"                   ? "Unavailable"
                                                                       : st;
            note = fe->detail.isEmpty() ? what : what + ": " + fe->detail;
        }
        out << QVariantMap{{"present", fe != nullptr},
                           {"face", m_radios[i]->face()->styleId()},
                           {"faceTitle", m_radios[i]->face()->title()},
                           {"name", fe ? fe->name : QString("Kiwi %1").arg(i + 1)},
                           {"auto", fe && fe->autoPick},
                           {"solo", s && s->solo == i},
                           {"muted", m_radios[i]->muted()},
                           {"recording", fe && fe->recording},
                           {"dbm", receiving && fe->sMeterDbm ? QString::asprintf("%.0f dBm", *fe->sMeterDbm) : QString()},
                           {"volume", QString::asprintf("Vol %.0f", m_radios[i]->volume() * 100)},
                           // The Kiwi's time limit, when it has one.
                           {"timeLeft", fe && fe->timeLeftSeconds >= 0 ? QString("⏳ %1 min").arg((fe->timeLeftSeconds + 59) / 60) : QString()},
                           {"timeShort", fe && fe->timeLeftSeconds >= 0 && fe->timeLeftSeconds < 5 * 60},
                           {"overloaded", fe && fe->overloaded},
                           {"note", note}};
    }
    return out;
}

QVariantList NiceRack::faceChoices() const
{
    QVariantList out;
    for (const auto &e : panel::catalog::all()) out << QVariantMap{{"id", e.id}, {"title", e.title}};
    return out;
}

QString NiceRack::faceOf(int i) const
{
    return i >= 0 && i < int(m_radios.size()) ? m_radios[i]->face()->styleId() : QString();
}

void NiceRack::setFace(int slot, const QString &styleId)
{
    if (slot < 0 || slot >= int(m_radios.size())) return;
    if (panel::catalog::entry(styleId).id != styleId || faceOf(slot) == styleId) return;
    QSettings("NiceRack", "NiceRack").setValue(QString("radio%1/face").arg(slot), styleId);
    if (m_press && m_press->radio == slot) m_press.reset();
    m_radios[slot]->setStyle(styleId);
    // Faces differ in height, so the rack is arranged again round the new one.
    arrange();
    emit radioInfoChanged();
}

void NiceRack::toggleArm() { m_engine.arm(!armed()); }

void NiceRack::openLastOver()
{
    if (!state() || !state()->lastOver) return;
    // The folder only: the path comes from the engine's connection, and nothing in it is run.
    const QString folder = state()->lastOver->folder;
    if (QDir(folder).exists()) QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

void NiceRack::notePlayback()
{
    const std::pair<int, QString> now{m_audio.replaying(), m_audio.playingFile()};
    if (now == m_playing) return;
    m_playing = now;
    emit playbackChanged();
}

void NiceRack::toggleReplay()
{
    if (m_audio.replaying() >= 0 || !m_audio.playingFile().isEmpty()) {
        stopPlayback();
        return;
    }
    const int i = soloRadio();
    if (i < 0 || !m_audio.replay(i)) refuse("Nothing heard from the selected radio yet: REPLAY plays its last 30 seconds");
    notePlayback();
}

void NiceRack::stopPlayback()
{
    m_audio.stopReplay();
    notePlayback();
}

QVariantList NiceRack::lastOverReport() const
{
    QVariantList out;
    if (!state() || !state()->lastOver) return out;
    const auto &o = *state()->lastOver;
    auto add = [&](const QString &wav, bool heard) {
        const QFileInfo fi(wav);
        QFile f(fi.path() + "/" + fi.completeBaseName() + ".json");
        const QJsonObject j = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.read(1 << 20)).object() : QJsonObject();
        out.append(QVariantMap{{"name", j.value("remoteReceiver").toString(fi.completeBaseName())},
                               {"file", wav},
                               {"heard", heard},
                               {"snrDb", j.contains("snrDb") ? j.value("snrDb").toDouble() : QVariant()},
                               {"reason", j.value("notHeardBecause").toString()},
                               {"thresholdDb", j.value("thresholdDb").toDouble(15)},
                               {"seconds", j.value("seconds").toDouble()}});
    };
    for (const QString &w : o.heard) add(w, true);
    for (const QString &w : o.notHeard) add(w, false);
    std::stable_sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap x = a.toMap(), y = b.toMap();
        if (x["heard"].toBool() != y["heard"].toBool()) return x["heard"].toBool();
        return x["snrDb"].toDouble() > y["snrDb"].toDouble();
    });
    return out;
}

void NiceRack::playRecording(const QString &file)
{
    // Only a Recording the engine named for the last Over: the path comes from its connection.
    if (!state() || !state()->lastOver) return;
    const auto &o = *state()->lastOver;
    if (!o.heard.contains(file) && !o.notHeard.contains(file)) return;
    if (m_audio.playingFile() == file) {
        stopPlayback();
        return;
    }
    const auto samples = readWavFloat(file, SoloQueue::rate);
    if (!samples) {
        refuse("Can't play that Recording: " + QFileInfo(file).fileName());
        return;
    }
    m_audio.playFile(file, *samples);
    notePlayback();
}

void NiceRack::solo(int i)
{
    if (!state() || state()->solo != i) m_engine.solo(i);
}

void NiceRack::setRxMuted(bool on)
{
    if (on == m_rxMuted) return;
    m_rxMuted = on;
    m_audio.setMuted(on);
    QSettings("NiceRack", "NiceRack").setValue("rxMuted", on);
    emit rxMutedChanged();
}

void NiceRack::zoom(int i)
{
    if (i < 0 || i >= int(m_radios.size())) return;
    m_engine.solo(i);
    if (i == m_zoomed) return;
    m_zoomed = i;
    m_press.reset();
    arrange();
}

void NiceRack::unzoom()
{
    if (m_zoomed < 0) return;
    m_zoomed = -1;
    m_press.reset();
    arrange();
}

// MARK: Pointer

std::optional<std::pair<int, QPointF>> NiceRack::faceAt(QPointF p) const
{
    const double k = m_arr.pointsPerMetre(m_view);
    for (const auto &s : m_arr.placed) {
        if (!m_arr.rect(s, m_view).contains(p)) continue;
        bool ok = false;
        const int i = s.id.toInt(&ok);
        if (!ok || i < 0 || i >= int(m_radios.size())) return std::nullopt;
        const double x = ((p.x() - m_view.width() / 2) / k - s.x) / s.scale, y = ((m_view.height() / 2 - p.y()) / k - s.y) / s.scale;
        return std::pair{i, QPointF(x * 1000, y * 1000)};
    }
    return std::nullopt;
}

QString NiceRack::workingControl(int radio, QPointF mm) const
{
    const QString id = m_radios[radio]->face()->hitAt(mm.x(), mm.y());
    return m_radios[radio]->works(id) ? id : QString();
}

void NiceRack::pointerPressed(double x, double y)
{
    m_press.reset();
    const auto at = faceAt({x, y});
    if (!at) return;
    const QString id = workingControl(at->first, at->second);
    m_press = Press{at->first, id, !id.isEmpty(), {x, y}};
    if (m_press->works) m_radios[at->first]->pointerDown(id);
}

void NiceRack::pointerMoved(double x, double y)
{
    if (!m_press || !m_press->works) return;
    m_radios[m_press->radio]->pointerMoved(x - m_press->start.x(), y - m_press->start.y());
    emit radioInfoChanged();
}

void NiceRack::pointerReleased(double x, double y)
{
    if (!m_press) return;
    const Press p = *m_press;
    m_press.reset();
    if (p.works) {
        m_radios[p.radio]->pointerEnded();
        emit radioInfoChanged();
        return;
    }
    if (std::hypot(x - p.start.x(), y - p.start.y()) >= 14) return;
    // A second click soon after, near the first and on the same radio, is a double-click: it
    // zooms in on that radio, or back out to the whole rack.
    const qint64 now = m_clock.elapsed();
    const bool twice = m_lastClick && m_lastClick->radio == p.radio && now - m_lastClick->ms <= QGuiApplication::styleHints()->mouseDoubleClickInterval()
                    && std::hypot(x - m_lastClick->at.x(), y - m_lastClick->at.y()) < 14;
    if (twice) {
        m_lastClick.reset();
        if (m_zoomed >= 0) unzoom();
        else zoom(p.radio);
        return;
    }
    m_lastClick = Click{p.radio, {x, y}, now};
    // A click anywhere else on a radio selects it: it becomes the Solo radio, the one heard. A
    // second click leaves it selected; the RX switch in the top bar silences the rack.
    solo(p.radio);
}

void NiceRack::pointerCancelled()
{
    if (m_press && m_press->works) m_radios[m_press->radio]->pointerCancelled();
    m_press.reset();
}

void NiceRack::wheel(double x, double y, int angle)
{
    // A notch is 120 (15 degrees); finer wheels and touchpads send less, a detent when it adds up.
    m_wheelAccum += angle;
    const int ticks = m_wheelAccum / 120;
    if (ticks == 0) return;
    m_wheelAccum -= ticks * 120;
    const auto at = faceAt({x, y});
    if (!at) return;
    const QString id = workingControl(at->first, at->second);
    if (id.isEmpty() || !m_radios[at->first]->isKnob(id)) return;
    m_radios[at->first]->turn(id, ticks);
    emit radioInfoChanged();
}

} // namespace rack
