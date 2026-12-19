// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "KiwiRadio.h"

#include "SoloAudio.h"

#include <QDateTime>
#include <cmath>

namespace rack {
using namespace panel;

namespace {
constexpr double audioStep = 0.02;
constexpr qint64 holdMs = 600;
constexpr qint64 noteMs = 1800;
/// How long an asked-for frequency stands before the radio's own report is believed again.
constexpr qint64 tuneHoldMs = 600;

QString screenName(ScreenID id)
{
    return id == ScreenID::Main ? "main" : id == ScreenID::Sub ? "sub" : "meters";
}
} // namespace

KiwiRadio::KiwiRadio(int index, const QString &styleId, EngineLink *engine, SoloAudio *audio, QObject *parent)
    : QObject(parent), m_index(index), m_engine(engine), m_audio(audio), m_face(new RadioFace(styleId, QStringLiteral(":/logos/hermanati-seal.png"), this)),
      m_prefs("NiceRack", "NiceRack")
{
    m_clock.start();
    makePainter();
    m_snap.phase = screens::Phase::Disconnected;
    m_snap.main.signalDbm.reset();
    m_snap.session.vfoLocked = true; // until the radio is connected and its frequency known
    m_snap.audio.volume = 0.5;
    m_holdTimer.setSingleShot(true);
    connect(&m_holdTimer, &QTimer::timeout, this, [this] {
        if (m_pressId.isEmpty() || m_pressMoved) return;
        m_holdFired = true;
        hold();
    });
    tellVolume();
    refreshFace();
    paintScreens();
}

void KiwiRadio::makePainter()
{
    // Six radios share the window, so a screen shows small. The two with one wide glowing display
    // cost most to paint, so they paint at a lower scale.
    const QString styleId = m_face->styleId();
    const bool glowing = styleId == "walnut5000" || styleId == "compactBlue";
    m_painter = screens::ScreenPainter::make(styleId, m_feed, glowing ? 1.0 : 1.5);
}

void KiwiRadio::setStyle(const QString &styleId)
{
    if (styleId == m_face->styleId()) return;
    // A press or a spun knob on the old face means nothing on the new one.
    m_holdTimer.stop();
    m_pressId.clear();
    m_worked.reset();
    m_spins.clear();
    RadioFace *old = m_face;
    m_face = new RadioFace(styleId, QStringLiteral(":/logos/hermanati-seal.png"), this);
    makePainter();
    refreshFace();
    paintScreens();
    emit faceChanged();
    old->deleteLater();
}

// MARK: Engine state

void KiwiRadio::update(const RackState *state)
{
    m_radioConnected = state && state->radioConnected;
    m_keyed = state && state->keyed;
    m_vfoKnown = state && state->vfo && state->vfo->displayHz > 0;
    if (m_keyed) m_tuneAsked.reset();
    // The dial shows LOCK while it cannot move the radio.
    m_snap.session.vfoLocked = !canTune();
    const FrontEndState *fe = state ? state->frontEnd(m_index) : nullptr;
    if (!fe) {
        m_snap.phase = screens::Phase::Disconnected;
        m_snap.main.signalDbm.reset();
        m_snap.session.recording = false;
        m_poweredOn = false;
        return;
    }
    m_armed = state->armed;
    m_poweredOn = fe->poweredOn;
    m_snap.radioName = fe->name;
    if (!fe->poweredOn || fe->status == "off") m_snap.phase = screens::Phase::Disconnected;
    else if (fe->status == "receiving") m_snap.phase = screens::Phase::Streaming;
    else if (fe->status == "connecting") m_snap.phase = screens::Phase::Connecting;
    else m_snap.phase = screens::Phase::Stalled; // on, but not receiving: the power key must still turn it off
    if (fe->status == "receiving" && fe->sMeterDbm) m_snap.main.signalDbm = std::round(*fe->sMeterDbm * 10) / 10;
    else m_snap.main.signalDbm.reset();
    m_snap.session.recording = fe->recording;
    if (m_asked && m_clock.elapsed() < m_asked->second) m_snap.frontEnd.lnaDb = m_asked->first;
    else {
        m_asked.reset();
        m_snap.frontEnd.lnaDb = int(std::lround(fe->gain));
    }
    if (const auto &v = state->vfo) {
        static const QStringList modes = {"LSB", "USB", "CWL", "CWU", "AM", "SAM", "FM", "NFM", "DIGL", "DIGU", "DSB",
                                          "SPEC", "DRM", "CW"};
        const QString mode = v->mode.toUpper();
        if (modes.contains(mode)) m_snap.main.mode = mode;
        if (m_tuneAsked && m_clock.elapsed() < m_tuneAsked->second)
            m_snap.main.frequencyHz = qint64(std::llround(m_tuneAsked->first));
        else {
            m_tuneAsked.reset();
            m_snap.main.frequencyHz = qint64(std::llround(v->displayHz));
        }
        m_snap.main.filterHz = int(std::lround(std::abs(v->filterHighHz - v->filterLowHz)));
        m_snap.filter.rxLowHz = int(std::lround(std::min(std::abs(v->filterLowHz), std::abs(v->filterHighHz))));
        m_snap.display.mainCarrierHz = m_snap.main.frequencyHz;
        // A Kiwi has one receiver. The faces' second readout repeats it rather than invent one.
        m_snap.sub.frequencyHz = m_snap.main.frequencyHz;
        m_snap.sub.mode = m_snap.main.mode;
        m_snap.sub.filterHz = m_snap.main.filterHz;
        const qint64 a = qint64(std::llround(v->centerHz + v->filterLowHz)),
                     b = qint64(std::llround(v->centerHz + v->filterHighHz));
        m_snap.display.mainPassLow = std::min(a, b);
        m_snap.display.mainPassHigh = std::max(a, b);
    }
    if (const auto sp = m_engine->spectrum(m_index)) {
        m_snap.display.spanLowHz = qint64(std::llround(sp->centreHz - sp->spanHz / 2));
        m_snap.display.spanHighHz = qint64(std::llround(sp->centreHz + sp->spanHz / 2));
        // The noise sits low on the screen on every Kiwi, however quiet its site is. The range moves
        // only when the noise has really moved.
        QVector<float> good;
        good.reserve(sp->bins.size());
        for (float b : sp->bins)
            if (std::isfinite(b) && b > screens::SpectrumFeed::floorDb) good.push_back(b);
        if (!good.isEmpty()) {
            std::nth_element(good.begin(), good.begin() + good.size() / 2, good.end());
            const double floor = good[good.size() / 2];
            if (std::abs(floor - 8 - m_snap.display.dbRange.floor) > 5) {
                const double low = std::round((floor - 8) / 5) * 5;
                m_snap.display.dbRange = {low, low + 60, true};
                m_snap.display.waterfallRange = {low + 5, low + 50, true};
            }
        }
    }
}

void KiwiRadio::tick()
{
    ++m_frame;
    if (const auto sp = m_engine->spectrum(m_index); sp && sp->serial != m_spectrumSerial) {
        m_spectrumSerial = sp->serial;
        if (m_snap.phase == screens::Phase::Streaming) m_feed.take(sp->bins);
    }
    if (m_snap.phase != screens::Phase::Streaming && m_feed.spectrum()) m_feed.clear();
    refreshFace();
    paintScreens();
}

// MARK: Prefs

ScreenView KiwiRadio::view(ScreenID screen) const
{
    const auto *spec = m_face->layout().screen(screen);
    if (!spec || spec->views.empty()) return screen == ScreenID::Main ? ScreenView::ScopeAndWaterfall : ScreenView::Passband;
    const QString key = QString("radio%1/view.%2").arg(m_index).arg(screenName(screen));
    if (m_prefs.contains(key)) {
        const auto stored = ScreenView(m_prefs.value(key).toInt());
        if (std::find(spec->views.begin(), spec->views.end(), stored) != spec->views.end()) return stored;
    }
    return spec->views.front();
}

void KiwiRadio::nextView(ScreenID screen)
{
    const auto *spec = m_face->layout().screen(screen);
    if (!spec || spec->views.empty()) return;
    auto views = spec->views;
    // The world clock pages are not drawn on Linux yet: a Kiwi's 9000D steps past them.
    std::erase_if(views, [](ScreenView v) { return v == ScreenView::WorldTime || v == ScreenView::WorldList; });
    const auto now = std::find(views.begin(), views.end(), view(screen));
    const ScreenView next = now == views.end() ? views.front() : views[(now - views.begin() + 1) % views.size()];
    m_prefs.setValue(QString("radio%1/view.%2").arg(m_index).arg(screenName(screen)), int(next));
}

int KiwiRadio::encoderJob(int e) const
{
    const int n = int(encoderJobs(e).size());
    return std::clamp(m_prefs.value(QString("radio%1/encoder%2").arg(m_index).arg(e), 0).toInt(), 0, n - 1);
}

// MARK: What the face shows

bool KiwiRadio::lit(const Action &a) const
{
    switch (a.kind) {
    case Act::Power: return m_snap.phase != screens::Phase::Disconnected;
    case Act::Mute: return a.rx == Rx::Main && m_snap.audio.muted;
    case Act::ReceiverOn: return a.rx == Rx::Main && !m_snap.audio.muted;
    case Act::Recording: return m_snap.session.recording;
    case Act::VfoLock: return m_snap.session.vfoLocked;
    case Act::LcdColour: return m_prefs.value(QString("radio%1/lcdAmber").arg(m_index)).toBool();
    default: return false;
    }
}

std::optional<QString> KiwiRadio::setting(const Action &a) const
{
    switch (a.kind) {
    case Act::Volume:
        if (a.rx == Rx::Main) return QString("%1%").arg(int(std::lround(m_snap.audio.volume * 100)));
        return std::nullopt;
    case Act::LnaGain: return QString::asprintf("%+d dB", m_snap.frontEnd.lnaDb);
    case Act::Mute:
    case Act::ReceiverOn:
    case Act::Recording: return lit(a) ? "ON" : "OFF";
    default: return std::nullopt;
    }
}

std::optional<QString> KiwiRadio::tabValue(const Action &a) const
{
    if (a.kind == Act::DisplayLayout) return viewTitle(view(ScreenID::Main));
    if (a.kind == Act::ScreenView && a.screen == ScreenID::Main) return viewTitle(view(ScreenID::Main));
    return std::nullopt;
}

screens::ScreenInput KiwiRadio::screenInput() const
{
    screens::ScreenInput in;
    in.snapshot = m_snap;
    in.mainView = view(ScreenID::Main);
    in.subView = view(ScreenID::Sub);
    in.lcdAmber = m_prefs.value(QString("radio%1/lcdAmber").arg(m_index)).toBool();
    const Layout &L = m_face->layout();
    auto faces = [&](ScreenID screen, TabEdge edge) {
        QVector<screens::TabFace> out;
        for (const Control *c : L.softTabs(screen, edge)) {
            if (c->action.kind == Act::EncoderNext) {
                const auto jobs = encoderJobs(c->action.n);
                const auto &job = jobs[encoderJob(c->action.n)];
                out.push_back({job.title, setting(job.action), false});
                continue;
            }
            out.push_back({c->printedLabel, tabValue(c->action), lit(c->action)});
        }
        return out;
    };
    in.leftTabs = faces(ScreenID::Main, TabEdge::Left);
    in.bottomTabs = faces(ScreenID::Main, TabEdge::Bottom);
    in.rightTabs = faces(ScreenID::Main, TabEdge::Right);
    in.subTabs = faces(ScreenID::Sub, TabEdge::Bottom);
    for (int e = 0; e < 2; ++e) in.encoderJob[e] = encoderJobs(e)[encoderJob(e)].title;
    if (m_worked && m_clock.elapsed() - m_worked->at < noteMs) {
        if (const auto v = setting(m_worked->action)) {
            const QString title = m_worked->action == m_worked->control->action ? m_worked->control->function
                                                                                : m_worked->control->holdFunction;
            in.note = screens::Note{title, *v};
        }
    }
    return in;
}

void KiwiRadio::refreshFace()
{
    QSet<QString> litIds, heldIds;
    const Layout &L = m_face->layout();
    for (const Control &c : L.controls) {
        if (lit(c.action)) litIds.insert(c.id);
        if (c.hold && lit(*c.hold)) heldIds.insert(c.id);
        const Action a = encoderAction(c.action);
        if (a.kind == Act::Volume && a.rx == Rx::Main && c.action.kind != Act::Encoder) m_face->setKnob(c.id, m_snap.audio.volume);
        if (a.kind == Act::LnaGain && c.action.kind != Act::Encoder) m_face->setKnob(c.id, m_snap.frontEnd.lnaDb / 120.0);
    }
    m_face->setLit(litIds, heldIds);
    const bool connected = m_snap.phase != screens::Phase::Disconnected;
    m_face->setLeds(connected, connected, false, false);
    const bool amber = m_prefs.value(QString("radio%1/lcdAmber").arg(m_index)).toBool();
    const bool streaming = m_snap.phase == screens::Phase::Streaming;
    m_face->setGlow(streaming && !amber, streaming && amber);
}

void KiwiRadio::paintScreens()
{
    const auto input = screenInput();
    for (const auto &spec : m_face->layout().screens) {
        // The sub screen changes more slowly: every other frame.
        if (spec.id == ScreenID::Sub && m_frame % 2 == 1) continue;
        const QImage img = m_painter->paint(spec.id, input);
        if (!img.isNull()) m_face->setScreen(screenName(spec.id), img);
    }
}

// MARK: Controls

bool KiwiRadio::worksAction(const Action &a)
{
    switch (a.kind) {
    case Act::Power:
    case Act::LnaGain:
    case Act::Recording:
    case Act::DisplayLayout:
    case Act::ScreenView:
    case Act::LcdColour:
    case Act::Encoder:
    case Act::EncoderNext:
    case Act::Tune: return true;
    case Act::Volume:
    case Act::Mute:
    case Act::ReceiverOn: return a.rx == Rx::Main;
    default: return false;
    }
}

bool KiwiRadio::works(const QString &id) const
{
    const Control *c = m_face->layout().control(id);
    return c && (worksAction(c->action) || (c->hold && worksAction(*c->hold)));
}

bool KiwiRadio::isKnob(const QString &id) const
{
    const Control *c = m_face->layout().control(id);
    return c && c->isKnob();
}

Action KiwiRadio::encoderAction(const Action &a) const
{
    if (a.kind != Act::Encoder) return a;
    return encoderJobs(a.n)[encoderJob(a.n)].action;
}

void KiwiRadio::tellVolume()
{
    if (m_audio) m_audio->setVolume(m_index, m_snap.audio.muted ? 0 : m_snap.audio.volume);
}

bool KiwiRadio::canTune() const
{
    return m_radioConnected && m_vfoKnown && !m_keyed;
}

void KiwiRadio::tuneBy(int detents, double stepHz)
{
    if (!canTune()) return;
    const qint64 now = m_clock.elapsed();
    const double from = m_tuneAsked && now < m_tuneAsked->second ? m_tuneAsked->first : double(m_snap.main.frequencyHz);
    if (from <= 0) return;
    // Land on the step, as a radio's dial does: the first detent from 7,151,234 goes to 7,151,240.
    double to = std::round(from / stepHz) * stepHz;
    if (to == from || (detents > 0) != (to > from)) to += detents * stepHz;
    else to += (detents - (detents > 0 ? 1 : -1)) * stepHz;
    if (to <= 0) return;
    m_tuneAsked = std::pair{to, now + tuneHoldMs};
    m_snap.main.frequencyHz = m_snap.sub.frequencyHz = m_snap.display.mainCarrierHz = qint64(std::llround(to));
    m_engine->tune(to);
}

void KiwiRadio::press(const Action &a)
{
    switch (a.kind) {
    case Act::Power: m_engine->power(m_index, !m_poweredOn); break;
    case Act::Recording: m_engine->arm(!m_armed); break;
    case Act::DisplayLayout: nextView(ScreenID::Main); break;
    case Act::ScreenView: nextView(a.screen); break;
    case Act::LcdColour: {
        const QString key = QString("radio%1/lcdAmber").arg(m_index);
        m_prefs.setValue(key, !m_prefs.value(key).toBool());
        break;
    }
    case Act::EncoderNext:
        m_prefs.setValue(QString("radio%1/encoder%2").arg(m_index).arg(a.n),
                         (encoderJob(a.n) + 1) % int(encoderJobs(a.n).size()));
        break;
    case Act::Mute:
    case Act::ReceiverOn:
        if (a.rx != Rx::Main) break;
        m_snap.audio.muted = !m_snap.audio.muted;
        tellVolume();
        break;
    default: break;
    }
    refreshFace();
    paintScreens();
}

void KiwiRadio::turnControl(const Control &c, int detents, double tuneStepHz)
{
    if (detents == 0) return;
    const Action a = encoderAction(c.action);
    m_worked = Worked{&c, a, m_clock.elapsed()};
    if (a.kind == Act::Volume && a.rx == Rx::Main) {
        m_snap.audio.volume = std::clamp(m_snap.audio.volume + detents * audioStep, 0.0, 1.0);
        tellVolume();
    } else if (a.kind == Act::LnaGain) {
        const int g = std::clamp(m_snap.frontEnd.lnaDb + detents, 0, 120);
        m_snap.frontEnd.lnaDb = g;
        // The engine reports five times a second: a turning knob must not be put back in between.
        m_asked = std::pair{g, m_clock.elapsed() + 600};
        m_engine->gain(m_index, g);
    } else if (a.kind == Act::Tune) {
        if (!canTune()) return;     // locked: the dial stays still, as a locked radio's does
        tuneBy(detents, tuneStepHz);
    }
    if (c.action.kind == Act::Encoder || c.action.kind == Act::Tune) {
        // A free-running knob: its mark turns with the hand.
        m_spins[c.id] += detents * 0.12;
        m_face->setSpin(c.id, m_spins[c.id]);
    }
    refreshFace();
    paintScreens();
}

void KiwiRadio::turn(const QString &controlId, int detents)
{
    const Control *c = m_face->layout().control(controlId);
    if (c && c->isKnob() && worksAction(encoderAction(c->action))) turnControl(*c, detents, wheelStepHz);
}

void KiwiRadio::pointerDown(const QString &controlId)
{
    m_pressId = controlId;
    m_pressMoved = false;
    m_holdFired = false;
    m_dragSent = 0;
    const Control *c = m_face->layout().control(controlId);
    if (c && !c->isKnob()) m_holdTimer.start(int(holdMs));
}

void KiwiRadio::pointerMoved(double dx, double dy)
{
    const Control *c = m_face->layout().control(m_pressId);
    if (!c) return;
    // A knob starts turning at once; a key forgives a hand that moves the mouse as it clicks.
    const double slop = c->isKnob() ? 3 : 14;
    if (!m_pressMoved && std::hypot(dx, dy) >= slop) {
        m_pressMoved = true;
        m_holdTimer.stop();
    }
    if (!m_pressMoved || !c->isKnob()) return;
    const double perDetent = c->kind == ControlKind::Vfo ? 3 : 8;
    const int total = int(std::trunc((dx - dy) / perDetent));
    const int delta = total - m_dragSent;
    if (delta == 0) return;
    m_dragSent = total;
    if (worksAction(encoderAction(c->action))) turnControl(*c, delta, dragStepHz);
}

void KiwiRadio::pointerEnded()
{
    m_holdTimer.stop();
    if (!m_pressId.isEmpty() && !m_pressMoved && !m_holdFired) tap();
    m_pressId.clear();
}

void KiwiRadio::pointerCancelled()
{
    m_holdTimer.stop();
    m_pressId.clear();
}

void KiwiRadio::tap()
{
    const Control *c = m_face->layout().control(m_pressId);
    if (!c || c->isKnob()) return;
    m_worked = Worked{c, c->action, m_clock.elapsed()};
    press(c->action);
}

void KiwiRadio::hold()
{
    const Control *c = m_face->layout().control(m_pressId);
    if (!c || c->isKnob()) return;
    const Action a = c->heldAction();
    m_worked = Worked{c, a, m_clock.elapsed()};
    press(a);
}

} // namespace rack
