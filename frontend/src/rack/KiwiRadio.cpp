// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "KiwiRadio.h"

#include "SoloAudio.h"

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <cmath>

namespace rack {
using namespace panel;

namespace {
constexpr double audioStep = 0.02;
constexpr qint64 holdMs = 600;
constexpr qint64 noteMs = 1800;
/// How long an asked-for frequency stands before the radio's own report is believed again.
constexpr qint64 tuneHoldMs = 600;
/// A frequency being typed is dropped after this long without a key.
constexpr qint64 entryIdleMs = 10000;
/// The highest frequency the keypad sends (the radio refuses what it cannot tune).
constexpr double maxEntryHz = 60e6;

QString screenName(ScreenID id)
{
    return id == ScreenID::Main ? "main" : id == ScreenID::Sub ? "sub" : "meters";
}

QString agcName(int agc)
{
    switch (agc) {
    case 1: return "Long";
    case 2: return "Slow";
    case 0: return "Off";
    case 4: return "Fast";
    default: return "Med";
    }
}

/// The amateur band a band key names, in MHz.
std::optional<std::pair<double, double>> bandRange(const QString &band)
{
    static const QHash<QString, std::pair<double, double>> bands = {
        {"160", {1.8, 2.0}},   {"80", {3.5, 4.0}},     {"60", {5.25, 5.45}}, {"40", {7.0, 7.3}},
        {"30", {10.1, 10.15}}, {"20", {14.0, 14.35}},  {"17", {18.068, 18.168}}, {"15", {21.0, 21.45}},
        {"12", {24.89, 24.99}}, {"10", {28.0, 29.7}},  {"6", {50.0, 54.0}},
    };
    QString b = band.toLower();
    b.remove("m");
    const auto it = bands.constFind(b);
    if (it == bands.constEnd()) return std::nullopt;
    return *it;
}

/// What the scope keys step through: zoom, dB span, averaging, waterfall speed and the knobs' step.
const QVector<int> zoomSteps = {1, 2, 4, 8};
const QVector<int> dbSpanSteps = {60, 80, 100, 40};
const QVector<int> averageSteps = {0, 2, 4, 8};
const QVector<int> speedSteps = {1, 2, 4};
const QVector<int> knobSteps = {10, 50, 100};

int nextIn(const QVector<int> &steps, int now)
{
    const int i = int(steps.indexOf(now));
    return steps[(i + 1) % steps.size()];
}

/// Listening widths the BW / FIL keys step through (0: the radio's own filter).
QVector<int> widthSteps(const QString &mode)
{
    if (mode.startsWith("CW")) return {0, 500, 250, 100};
    if (mode == "AM" || mode == "SAM" || mode == "DSB") return {0, 6000, 4000, 3000};
    return {0, 2400, 1800, 1200, 500};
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
    m_entry.reset();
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
    if (m_keyed) tuneAsked().reset();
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
    const ListenState asked = m_fe.listen;
    m_fe = *fe;
    if (m_clock.elapsed() < m_listenHeldUntil) m_fe.listen = asked;
    m_transmitting = state->transmitting;
    m_tuneOn = state->tuneOn;
    m_split = state->split;
    m_snap.transmit.keyed = state->transmitting;
    m_snap.main.splitTx = state->split;
    m_snap.main.agc = agcName(m_fe.listen.agc);
    m_snap.display.wheelStepHz = pref("step", 10);
    m_snap.main.ritEnabled = m_fe.listen.rit;
    m_snap.main.ritOffsetHz = m_fe.listen.ritHz;
    m_snap.frontEnd.autoLna = m_fe.listen.autoRf;
    m_snap.nrMode = m_fe.listen.nr == 2 ? "NR2" : m_fe.listen.nr == 1 ? "NR" : "Off";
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
        if (const auto asked = askedHz()) m_snap.main.frequencyHz = qint64(std::llround(*asked));
        else m_snap.main.frequencyHz = qint64(std::llround(v->displayHz));
        m_masterLowHz = v->filterLowHz;
        m_masterHighHz = v->filterHighHz;
        // What is heard: the listening filter, when one is set.
        const bool narrowed = fe->listenHighHz != fe->listenLowHz;
        const double lowHz = narrowed ? fe->listenLowHz : v->filterLowHz, highHz = narrowed ? fe->listenHighHz : v->filterHighHz;
        m_snap.main.filterHz = int(std::lround(std::abs(highHz - lowHz)));
        m_snap.filter.rxLowHz = int(std::lround(std::min(std::abs(v->filterLowHz), std::abs(v->filterHighHz))));
        m_snap.display.mainCarrierHz = m_snap.main.frequencyHz;
        // A Kiwi has one receiver. The faces' second readout repeats it rather than invent one.
        m_snap.sub.frequencyHz = m_snap.main.frequencyHz;
        m_snap.sub.mode = m_snap.main.mode;
        m_snap.sub.filterHz = m_snap.main.filterHz;
        const double rit = m_fe.listen.rit ? m_fe.listen.ritHz : 0;
        const qint64 a = qint64(std::llround(v->centerHz + rit + lowHz)), b = qint64(std::llround(v->centerHz + rit + highHz));
        m_snap.display.mainPassLow = std::min(a, b);
        m_snap.display.mainPassHigh = std::max(a, b);
    }
    if (const auto sp = m_engine->spectrum(m_index)) {
        // ZOOM / SPAN shows the middle of the Kiwi's I/Q.
        const int zoom = pref("zoom", 1);
        m_snap.display.zoom = zoom;
        m_snap.display.spanLowHz = qint64(std::llround(sp->centreHz - sp->spanHz / 2 / zoom));
        m_snap.display.spanHighHz = qint64(std::llround(sp->centreHz + sp->spanHz / 2 / zoom));
        // The noise sits low on the screen on every Kiwi, however quiet its site is. The range moves
        // only when the noise has really moved.
        QVector<float> good;
        good.reserve(sp->bins.size());
        for (float b : sp->bins)
            if (std::isfinite(b) && b > screens::SpectrumFeed::floorDb) good.push_back(b);
        if (!good.isEmpty()) {
            std::nth_element(good.begin(), good.begin() + good.size() / 2, good.end());
            const double floor = good[good.size() / 2];
            if (std::abs(floor - 8 - m_snap.display.dbRange.floor) > 5) m_floorDb = std::round((floor - 8) / 5) * 5;
            // dB SPAN / REF.LEV sets how many dB the scope shows above the noise.
            const double span = pref("dbSpan", 60);
            m_snap.display.dbRange = {m_floorDb, m_floorDb + span, true};
            m_snap.display.waterfallRange = {m_floorDb + 5, m_floorDb + 5 + span * 0.75, true};
        }
    }
}

void KiwiRadio::tick()
{
    ++m_frame;
    if (const auto sp = m_engine->spectrum(m_index); sp && sp->serial != m_spectrumSerial) {
        m_spectrumSerial = sp->serial;
        if (m_snap.phase == screens::Phase::Streaming) takeSpectrum(sp->bins);
    }
    if (m_snap.phase != screens::Phase::Streaming && m_feed.spectrum()) m_feed.clear();
    if (m_entry && m_clock.elapsed() - m_entryAt > entryIdleMs) m_entry.reset();
    // A dial turned on another face shows here at once, not at the engine's next report.
    showAsked();
    refreshFace();
    paintScreens();
}

void KiwiRadio::takeSpectrum(const QVector<float> &raw)
{
    if (raw.isEmpty()) return;
    // AVG: a running average over about n spectra.
    const int avg = pref("average", 0);
    if (avg > 0 && m_average.size() == raw.size()) {
        const float k = 1.0f / float(avg);
        for (qsizetype i = 0; i < raw.size(); ++i) m_average[i] += (raw[i] - m_average[i]) * k;
    } else {
        m_average = raw;
    }
    QVector<float> bins = m_average;
    // PEAK HOLD: the trace keeps its peaks and lets them fall back slowly.
    if (pref("peakHold", 0)) {
        if (m_peak.size() != bins.size()) m_peak = bins;
        for (qsizetype i = 0; i < bins.size(); ++i) {
            m_peak[i] = std::max(bins[i], m_peak[i] - 0.25f);
            bins[i] = m_peak[i];
        }
    } else {
        m_peak.clear();
    }
    // SPEED: a slower waterfall takes only every n-th spectrum.
    if (++m_spectraSeen % pref("speed", 1) != 0) return;
    // ZOOM / SPAN: the middle of the spectrum.
    const int zoom = pref("zoom", 1);
    if (zoom > 1) {
        const qsizetype keep = std::max<qsizetype>(8, bins.size() / zoom);
        bins = bins.mid((bins.size() - keep) / 2, keep);
    }
    m_feed.take(bins);
}

void KiwiRadio::zeroBeat()
{
    // Z-BEAT: the strongest signal in the passband is moved to its middle with RIT (the CW pitch in CW).
    const auto sp = m_engine->spectrum(m_index);
    if (!sp || sp->bins.isEmpty() || sp->spanHz <= 0) return;
    const double low = double(m_snap.display.mainPassLow), high = double(m_snap.display.mainPassHigh);
    const double binHz = sp->spanHz / double(sp->bins.size()), first = sp->centreHz - sp->spanHz / 2;
    int best = -1;
    for (int i = std::max(0, int((low - first) / binHz)); i < std::min(int(sp->bins.size()), int((high - first) / binHz) + 1); ++i)
        if (best < 0 || sp->bins[i] > sp->bins[best]) best = i;
    if (best < 0) return;
    const double peakHz = first + (best + 0.5) * binHz;
    const int moved = int(std::lround(peakHz - (low + high) / 2));
    changeListen({{"ritHz", std::clamp((m_fe.listen.rit ? m_fe.listen.ritHz : 0) + moved, -9999, 9999)}, {"rit", true}});
}

// MARK: Prefs

int KiwiRadio::pref(const char *name, int fallback) const
{
    return m_prefs.value(QString("radio%1/%2").arg(m_index).arg(QLatin1String(name)), fallback).toInt();
}

void KiwiRadio::setPref(const char *name, int value)
{
    m_prefs.setValue(QString("radio%1/%2").arg(m_index).arg(QLatin1String(name)), value);
}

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
    const auto jobs = encoderJobs(e);
    const int n = int(jobs.size());
    const int stored = std::clamp(m_prefs.value(QString("radio%1/encoder%2").arg(m_index).arg(e), 0).toInt(), 0, n - 1);
    // A job that does nothing on a Kiwi (E2 starts on DRIVE) gives way to the next that does.
    for (int i = 0; i < n; ++i)
        if (worksAction(jobs[(stored + i) % n].action)) return (stored + i) % n;
    return stored;
}

// MARK: What the face shows

bool KiwiRadio::lit(const Action &a) const
{
    switch (a.kind) {
    case Act::Power: return m_snap.phase != screens::Phase::Disconnected;
    // A Kiwi has one receiver: the sub keys and knobs work the same sound.
    case Act::Mute: return m_snap.audio.muted;
    case Act::ReceiverOn: return !m_snap.audio.muted;
    case Act::Zoom: return pref("zoom", 1) > 1;
    case Act::Averaging: return pref("average", 0) > 0;
    case Act::PeakHold: return pref("peakHold", 0);
    case Act::WaterfallSpeed: return pref("speed", 1) > 1;
    case Act::DbSpan: return pref("dbSpan", 60) != 60;
    case Act::BandwidthLock: return pref("bwLock", 0);
    case Act::AgcOff: return m_fe.listen.agc == 0;
    case Act::AutoAgc: return m_fe.listen.agc == 3 && m_fe.listen.agcTopDb == ListenState{}.agcTopDb;
    case Act::Recording: return m_snap.session.recording;
    case Act::VfoLock: return m_snap.session.vfoLocked;
    case Act::LcdColour: return m_prefs.value(QString("radio%1/lcdAmber").arg(m_index)).toBool();
    case Act::Dsp: {
        const ListenState &l = m_fe.listen;
        if (a.arg == "nr" || a.arg == "lms") return l.nr == 1;
        if (a.arg == "nnr") return l.nr == 2;
        if (a.arg == "nb") return l.nb;
        if (a.arg == "snb") return l.snb;
        if (a.arg == "anf") return l.notch;
        if (a.arg == "nf") return l.manualNotch;
        if (a.arg == "apf") return l.apf;
        if (a.arg == "sq") return l.squelch > 0;
        return false;
    }
    case Act::NrMode: return m_fe.listen.nr > 0;
    case Act::Bandwidth:
    case Act::FilterCycle: return m_fe.listen.widthHz > 0 || m_fe.listen.shiftHz != 0;
    case Act::Rit: return m_fe.listen.rit;
    case Act::AutoLna: return m_fe.listen.autoRf;
    case Act::Lna: return m_fe.overloaded;
    case Act::Transmit:
        if (a.arg == "mox") return m_transmitting && !m_tuneOn;
        if (a.arg == "tune") return m_tuneOn;
        return false;
    case Act::TxOn: return a.n == 0 && m_transmitting;
    case Act::Split: return m_split;
    case Act::TimeStation: return m_fe.timeLeftSeconds >= 0 && m_fe.timeLeftSeconds < 5 * 60;
    case Act::ModePair:
    case Act::ModeSwitch: {
        // A mode key lights for the radio program's mode; it never changes it.
        const QString mode = m_snap.main.mode.toLower();
        for (const QString &m : a.modes)
            if (m == mode || (mode == "cw" && m.startsWith("cw"))) return m_snap.phase != screens::Phase::Disconnected;
        return false;
    }
    case Act::DataMode: return m_snap.main.mode.startsWith("DIG") && m_snap.phase != screens::Phase::Disconnected;
    case Act::SelectBand: {
        const auto r = bandRange(a.arg);
        const double mhz = m_snap.main.frequencyHz / 1e6;
        return r && mhz >= r->first && mhz <= r->second && m_snap.phase != screens::Phase::Disconnected;
    }
    case Act::Tool: return a.arg == "Voice Keyer" && m_audio && m_audio->replaying() == m_index;
    default: return false;
    }
}

std::optional<QString> KiwiRadio::setting(const Action &a) const
{
    switch (a.kind) {
    case Act::Volume:
        if (m_snap.audio.muted) return QString("MUTED");
        return QString("%1%").arg(int(std::lround(m_snap.audio.volume * 100)));
    case Act::Zoom: return QString("x%1").arg(pref("zoom", 1));
    case Act::DbSpan: return QString("%1 dB").arg(pref("dbSpan", 60));
    case Act::Averaging: return pref("average", 0) ? QString("AVG %1").arg(pref("average", 0)) : QString("OFF");
    case Act::PeakHold:
    case Act::BandwidthLock:
    case Act::AgcOff: return lit(a) ? "ON" : "OFF";
    case Act::WaterfallSpeed: {
        const int n = pref("speed", 1);
        return n == 1 ? "FAST" : n == 2 ? "MED" : "SLOW";
    }
    case Act::TuningStep:
    case Act::WheelStep: return QString("%1 Hz").arg(pref("step", 10));
    case Act::AgcThreshold:
    case Act::AutoAgcMargin:
    case Act::AutoAgc: return QString("%1 %2 dB").arg(agcName(m_fe.listen.agc).toUpper()).arg(m_fe.listen.agcTopDb);
    case Act::NotchOffset:
    case Act::NotchWidth:
        return QString("%1 %2 Hz / %3 Hz").arg(m_fe.listen.manualNotch ? "ON" : "OFF").arg(m_fe.listen.notchHz).arg(m_fe.listen.notchWidthHz);
    case Act::Level:
        if (a.arg == "squelch") return m_fe.listen.squelch > 0 ? QString::number(m_fe.listen.squelch) : QString("OFF");
        if (a.arg == "nb") return QString("%1%2").arg(m_fe.listen.nbThreshold).arg(m_fe.listen.nb ? "" : " (NB OFF)");
        if (a.arg == "apfGainDb") return QString("%1 dB%2").arg(m_fe.listen.apfGainDb).arg(m_fe.listen.apf ? "" : " (APF OFF)");
        return std::nullopt;
    case Act::ZeroBeat: return m_fe.listen.rit ? QString::asprintf("RIT %+d Hz", m_fe.listen.ritHz) : QString("NOTHING HEARD");
    case Act::Exit:
    case Act::Settings:
        if (a.kind == Act::Settings && a.arg != "visuals") return std::nullopt;
        return viewTitle(view(ScreenID::Main));
    case Act::LnaGain: return QString::asprintf("%+d dB", m_snap.frontEnd.lnaDb);
    case Act::Mute:
    case Act::ReceiverOn:
    case Act::Recording:
    case Act::Dsp:
    case Act::Rit:
    case Act::AutoLna: return lit(a) ? "ON" : "OFF";
    case Act::NrMode: return m_fe.listen.nr == 2 ? "NR2" : m_fe.listen.nr == 1 ? "NR" : "OFF";
    case Act::AgcMode: return agcName(m_fe.listen.agc).toUpper();
    case Act::Bandwidth:
    case Act::FilterCycle:
    case Act::PassbandLow:
    case Act::PassbandHigh:
    case Act::PassbandClear: {
        const ListenState &l = m_fe.listen;
        const QString locked = pref("bwLock", 0) ? "LOCKED " : "";
        if (l.widthHz == 0 && l.shiftHz == 0) return locked + QString("RADIO %1").arg(screens::bandwidthLabel(radioWidthHz()));
        const QString w = screens::bandwidthLabel(l.widthHz > 0 ? l.widthHz : radioWidthHz());
        return locked + (l.shiftHz ? QString::asprintf("%s %+d", qPrintable(w), l.shiftHz) : w);
    }
    case Act::Squelch: return m_fe.listen.squelch > 0 ? QString::number(m_fe.listen.squelch) : QString("OFF");
    case Act::RitXitOffset:
    case Act::ClearRitXit: return m_fe.listen.rit ? QString::asprintf("%+d Hz", m_fe.listen.ritHz) : QString("OFF");
    case Act::Lna: return m_fe.adcOverflow ? "KIWI ADC" : m_fe.overloaded ? "CLIPPING" : "OK";
    case Act::Transmit:
    case Act::TxOn: return "NEVER KEYS";
    case Act::TimeStation:
        if (m_fe.timeLeftSeconds < 0) return "NO LIMIT";
        return QString("%1 MIN").arg((m_fe.timeLeftSeconds + 59) / 60);
    case Act::Tool:
        if (a.arg != "Voice Keyer") return std::nullopt;
        if (m_audio && m_audio->replaying() == m_index) return "PLAYING";
        return m_audio && m_audio->heldSeconds(m_index) > 0 ? "STOPPED" : "NOTHING HEARD YET";
    case Act::GenSlot:
        if (!m_memoryNote) return std::nullopt;
        return *m_memoryNote ? "RECALLED" : "STORED";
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
    if (m_entry) {
        // The digits as they are typed, with the unit they will be read in.
        const QString unit = m_entry->contains('.') ? "MHz" : "kHz";
        in.note = screens::Note{"FREQUENCY", m_entry->isEmpty() ? QString("_ %1").arg(unit) : *m_entry + "_ " + unit};
        return in;
    }
    if (m_entryNote && m_clock.elapsed() - m_entryNote->second < noteMs) {
        in.note = m_entryNote->first;
        return in;
    }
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
        if (c.action.kind == Act::Encoder) continue;
        // Every face's main dial sits at the angle of the one shared frequency, so the six turn
        // together, whichever dial (or the radio's own knob) moved it.
        if (a.kind == Act::Tune) m_face->setSpin(c.id, dialAngle(double(m_snap.main.frequencyHz)));
        if (a.kind == Act::Volume) m_face->setKnob(c.id, m_snap.audio.volume);
        if (a.kind == Act::AgcThreshold || a.kind == Act::AutoAgcMargin) m_face->setKnob(c.id, (m_fe.listen.agcTopDb - 20) / 100.0);
        if (a.kind == Act::RitXitOffset) m_face->setKnob(c.id, 0.5 + (m_fe.listen.rit ? m_fe.listen.ritHz : 0) / 4000.0);
        if (a.kind == Act::PassbandLow || a.kind == Act::PassbandHigh) {
            // Each PBT knob turns with its edge: straight up at your radio's own filter.
            const ListenState &l = m_fe.listen;
            const int spread = l.widthHz > 0 ? (l.widthHz - radioWidthHz()) / 2 : 0;
            const int moved = a.kind == Act::PassbandHigh ? l.shiftHz + spread : l.shiftHz - spread;
            m_face->setKnob(c.id, 0.5 + (a.kind == Act::PassbandHigh ? moved : -moved) / 6000.0);
        }
        if (a.kind == Act::NotchOffset) m_face->setKnob(c.id, (m_fe.listen.notchHz - 100) / 3900.0);
        if (a.kind == Act::NotchWidth) m_face->setKnob(c.id, (m_fe.listen.notchWidthHz - 20) / 580.0);
        if (a.kind == Act::Level && a.arg == "squelch") m_face->setKnob(c.id, m_fe.listen.squelch / 100.0);
        if (a.kind == Act::Level && a.arg == "nb") m_face->setKnob(c.id, m_fe.listen.nbThreshold / 100.0);
        if (a.kind == Act::Level && a.arg == "apfGainDb") m_face->setKnob(c.id, m_fe.listen.apfGainDb / 20.0);
        if (a.kind == Act::LnaGain && c.action.kind != Act::Encoder) m_face->setKnob(c.id, m_snap.frontEnd.lnaDb / 120.0);
        if (a.kind == Act::Squelch && c.action.kind != Act::Encoder) m_face->setKnob(c.id, m_fe.listen.squelch / 100.0);
    }
    m_face->setLit(litIds, heldIds);
    const bool connected = m_snap.phase != screens::Phase::Disconnected;
    m_face->setLeds(connected, connected, false, connected && m_transmitting);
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
    case Act::ReceiverOn:
    // The scope and the knobs' step.
    case Act::Zoom:
    case Act::DbSpan:
    case Act::Averaging:
    case Act::PeakHold:
    case Act::WaterfallSpeed:
    case Act::TuningStep:
    case Act::WheelStep:
    // AGC, the manual notch, zero beat and the filter lock.
    case Act::AgcThreshold:
    case Act::AutoAgcMargin:
    case Act::AgcOff:
    case Act::AutoAgc:
    case Act::NotchOffset:
    case Act::NotchWidth:
    case Act::ZeroBeat:
    case Act::BandwidthLock:
    case Act::Exit: return true;
    case Act::Level: return a.arg == "squelch" || a.arg == "nb" || a.arg == "apfGainDb";
    case Act::Bandwidth:
    case Act::FilterCycle: return true;
    case Act::Dsp: return QStringList{"nr", "lms", "nnr", "nb", "snb", "anf", "nf", "apf", "sq"}.contains(a.arg);
    case Act::NrMode:
    case Act::AgcMode:
    case Act::PassbandLow:
    case Act::PassbandHigh:
    case Act::PassbandClear:
    case Act::Squelch:
    case Act::Rit:
    case Act::RitXitOffset:
    case Act::ClearRitXit:
    case Act::AutoLna:
    case Act::Lna:
    case Act::TimeStation:
    case Act::Input:
    case Act::GenSlot: return true;
    // Lamps for the radio program's state: a press says what they show.
    case Act::Transmit: return a.arg == "mox" || a.arg == "tune";
    case Act::TxOn: return a.n == 0;
    case Act::Settings: return a.arg.isEmpty() || a.arg == "visuals";
    case Act::Tool: return a.arg == "Voice Keyer";
    default: return false;
    }
}

bool KiwiRadio::works(const QString &id) const
{
    const Control *c = m_face->layout().control(id);
    return c && (!c->keypad.isEmpty() || worksAction(c->action) || (c->hold && worksAction(*c->hold)));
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

QElapsedTimer &KiwiRadio::sharedClock()
{
    static QElapsedTimer clock = [] { QElapsedTimer t; t.start(); return t; }();
    return clock;
}

std::optional<std::pair<double, qint64>> &KiwiRadio::tuneAsked()
{
    static std::optional<std::pair<double, qint64>> asked;
    return asked;
}

std::optional<double> KiwiRadio::askedHz()
{
    auto &asked = tuneAsked();
    if (asked && sharedClock().elapsed() >= asked->second) asked.reset();
    return asked ? std::optional(asked->first) : std::nullopt;
}

void KiwiRadio::showAsked()
{
    const auto asked = askedHz();
    if (!asked) return;
    m_snap.main.frequencyHz = m_snap.sub.frequencyHz = m_snap.display.mainCarrierHz = qint64(std::llround(*asked));
}

double KiwiRadio::dialAngle(double hz)
{
    // As far round as the dial turns when dragged there: 0.12 rad a 10 Hz step.
    return std::fmod(hz / dragStepHz * 0.12, 2 * M_PI);
}

bool KiwiRadio::canTune() const
{
    return m_radioConnected && m_vfoKnown && !m_keyed;
}

std::optional<double> KiwiRadio::entryHz(const QString &typed)
{
    // With a point it is MHz (14.23), without one kHz (14230), as on most radios' keypads.
    if (typed.isEmpty() || typed.count('.') > 1) return std::nullopt;
    bool ok = false;
    const double v = typed.toDouble(&ok);
    if (!ok) return std::nullopt;
    const double hz = std::round(v * (typed.contains('.') ? 1e6 : 1e3));
    if (!(hz > 0 && hz <= maxEntryHz)) return std::nullopt;
    return hz;
}

bool KiwiRadio::keypadPress(const Control &c)
{
    const QString &k = c.keypad;
    if (k.isEmpty()) return false;
    if (k == "CLR") {
        if (!m_entry) return false;     // not typing: the key does its own job
        m_entry.reset();
    } else if (k == "ENT") {
        if (!m_entry || m_entry->isEmpty()) {
            m_entry.reset();
        } else {
            const QString typed = *m_entry;
            m_entry.reset();
            const auto hz = entryHz(typed);
            QString why;
            if (!hz) why = "NO SUCH FREQUENCY";
            else if (m_keyed) why = "NOT WHILE TX";
            else if (!m_radioConnected || !m_vfoKnown) why = "NO RADIO";
            if (why.isEmpty()) {
                tuneTo(*hz);
                m_entryNote = std::pair{screens::Note{"FREQUENCY", QString("%1 MHz").arg(*hz / 1e6, 0, 'f', std::fmod(*hz, 1000) == 0 ? 3 : 6)},
                                        m_clock.elapsed()};
            } else {
                m_entryNote = std::pair{screens::Note{"FREQUENCY " + typed, why}, m_clock.elapsed()};
            }
        }
    } else {
        QString e = m_entry.value_or(QString());
        if (k == "." && e.contains('.')) return true;     // one point only
        if (e.size() < 10) e += k;
        m_entry = e;
    }
    m_entryAt = m_clock.elapsed();
    m_worked.reset();
    refreshFace();
    paintScreens();
    return true;
}

void KiwiRadio::tuneTo(double hz)
{
    tuneAsked() = std::pair{hz, sharedClock().elapsed() + tuneHoldMs};
    showAsked();
    m_engine->tune(hz);
}

void KiwiRadio::tuneBy(int detents, double stepHz)
{
    if (!canTune()) return;
    const double from = askedHz().value_or(double(m_snap.main.frequencyHz));
    if (from <= 0) return;
    // Land on the step, as a radio's dial does: the first detent from 7,151,234 goes to 7,151,240.
    double to = std::round(from / stepHz) * stepHz;
    if (to == from || (detents > 0) != (to > from)) to += detents * stepHz;
    else to += (detents - (detents > 0 ? 1 : -1)) * stepHz;
    if (to <= 0) return;
    tuneTo(to);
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
    case Act::EncoderNext: {
        // Only the jobs that work a Kiwi: E2 skips DRIVE, MIC and TUNE PWR, E1 skips MON.
        const auto jobs = encoderJobs(a.n);
        int next = encoderJob(a.n);
        for (int i = 0; i < int(jobs.size()); ++i) {
            next = (next + 1) % int(jobs.size());
            if (worksAction(jobs[next].action)) break;
        }
        m_prefs.setValue(QString("radio%1/encoder%2").arg(m_index).arg(a.n), next);
        break;
    }
    case Act::Mute:
    case Act::ReceiverOn:
    case Act::Volume: // a press on the AF knob
        m_snap.audio.muted = !m_snap.audio.muted;
        tellVolume();
        break;
    case Act::Zoom: setPref("zoom", nextIn(zoomSteps, pref("zoom", 1))); break;
    case Act::DbSpan: setPref("dbSpan", nextIn(dbSpanSteps, pref("dbSpan", 60))); break;
    case Act::Averaging: setPref("average", nextIn(averageSteps, pref("average", 0))); break;
    case Act::PeakHold: setPref("peakHold", !pref("peakHold", 0)); break;
    case Act::WaterfallSpeed: setPref("speed", nextIn(speedSteps, pref("speed", 1))); break;
    case Act::TuningStep:
    case Act::WheelStep: setPref("step", nextIn(knobSteps, pref("step", 10))); break;
    case Act::BandwidthLock: setPref("bwLock", !pref("bwLock", 0)); break;
    case Act::AgcOff: changeListen({{"agc", m_fe.listen.agc == 0 ? 3 : 0}}); break;
    case Act::AutoAgc: changeListen({{"agc", 3}, {"agcTopDb", ListenState{}.agcTopDb}}); break;
    case Act::ZeroBeat: zeroBeat(); break;
    case Act::Exit:
        // Back to the screen's first page.
        if (const auto *spec = m_face->layout().screen(ScreenID::Main); spec && !spec->views.empty())
            m_prefs.setValue(QString("radio%1/view.main").arg(m_index), int(spec->views.front()));
        break;
    case Act::Dsp: {
        const ListenState &l = m_fe.listen;
        if (a.arg == "nr" || a.arg == "lms") changeListen({{"nr", l.nr == 1 ? 0 : 1}});
        else if (a.arg == "nnr") changeListen({{"nr", l.nr == 2 ? 0 : 2}});
        else if (a.arg == "nb") changeListen({{"nb", !l.nb}});
        else if (a.arg == "snb") changeListen({{"snb", !l.snb}});
        else if (a.arg == "anf") changeListen({{"notch", !l.notch}});
        else if (a.arg == "nf") changeListen({{"manualNotch", !l.manualNotch}});
        else if (a.arg == "apf") changeListen({{"apf", !l.apf}});
        else if (a.arg == "sq") changeListen({{"squelch", l.squelch > 0 ? 0 : 30}});
        break;
    }
    case Act::NrMode: changeListen({{"nr", (m_fe.listen.nr + 1) % 3}}); break;
    case Act::AgcMode: {
        // Fast, medium, slow, long, and round again.
        static const int next[] = {3, 4, 1, 2, 3};
        changeListen({{"agc", next[std::clamp(m_fe.listen.agc, 1, 4)]}});
        break;
    }
    case Act::Bandwidth:
    case Act::FilterCycle: {
        if (pref("bwLock", 0)) break;
        const QVector<int> steps = widthSteps(m_snap.main.mode);
        const int now = int(steps.indexOf(m_fe.listen.widthHz));
        changeListen({{"widthHz", steps[(now + 1) % steps.size()]}, {"shiftHz", 0}});
        break;
    }
    case Act::PassbandClear:
        if (!pref("bwLock", 0)) changeListen({{"widthHz", 0}, {"shiftHz", 0}});
        break;
    case Act::Rit: changeListen({{"rit", !m_fe.listen.rit}}); break;
    case Act::ClearRitXit: changeListen({{"ritHz", 0}}); break;
    case Act::AutoLna: changeListen({{"autoRf", !m_fe.listen.autoRf}}); break;
    case Act::Input: emit pickStation(); break;
    case Act::Settings:
        if (a.arg == "visuals") nextView(ScreenID::Main); // VISUALS steps the screen's pages
        else emit openSettings();
        break;
    case Act::GenSlot: {
        const bool store = m_holdFired;
        m_memoryNote = !store;
        emit rackMemory(a.n, store);
        break;
    }
    case Act::Tool:
        if (a.arg != "Voice Keyer" || !m_audio) break;
        if (m_audio->replaying() == m_index) m_audio->stopReplay();
        else m_audio->replay(m_index);
        break;
    default: break;   // lamps (OVL, TIME LEFT, transmit) only show their note
    }
    refreshFace();
    paintScreens();
}

void KiwiRadio::changeListen(const QJsonObject &delta)
{
    ListenState &l = m_fe.listen;
    for (auto it = delta.begin(); it != delta.end(); ++it) {
        const QString k = it.key();
        if (k == "nr") l.nr = it->toInt();
        else if (k == "notch") l.notch = it->toBool();
        else if (k == "nb") l.nb = it->toBool();
        else if (k == "snb") l.snb = it->toBool();
        else if (k == "apf") l.apf = it->toBool();
        else if (k == "widthHz") l.widthHz = it->toInt();
        else if (k == "shiftHz") l.shiftHz = it->toInt();
        else if (k == "agc") l.agc = it->toInt();
        else if (k == "squelch") l.squelch = it->toInt();
        else if (k == "rit") l.rit = it->toBool();
        else if (k == "ritHz") l.ritHz = it->toInt();
        else if (k == "autoRf") l.autoRf = it->toBool();
        else if (k == "agcTopDb") l.agcTopDb = it->toInt();
        else if (k == "manualNotch") l.manualNotch = it->toBool();
        else if (k == "notchHz") l.notchHz = it->toInt();
        else if (k == "notchWidthHz") l.notchWidthHz = it->toInt();
        else if (k == "nbThreshold") l.nbThreshold = it->toInt();
        else if (k == "apfGainDb") l.apfGainDb = it->toInt();
    }
    // The engine reports five times a second: a turning knob must not be put back in between.
    m_listenHeldUntil = m_clock.elapsed() + 800;
    m_engine->listen(m_index, delta);
}

int KiwiRadio::radioWidthHz() const
{
    return int(std::lround(std::abs(m_masterHighHz - m_masterLowHz)));
}

void KiwiRadio::movePassbandEdge(bool high, int hz)
{
    // In audio terms: the low edge up narrows from below, the high edge up widens above.
    const ListenState &l = m_fe.listen;
    const int width = l.widthHz > 0 ? l.widthHz : radioWidthHz();
    int newWidth = std::clamp(high ? width + hz : width - hz, 50, 10000);
    const int moved = high ? newWidth - width : width - newWidth;
    int shift = std::clamp(l.shiftHz + moved / 2, -3000, 3000);
    if (newWidth == radioWidthHz() && shift == 0) newWidth = 0;
    changeListen({{"widthHz", newWidth}, {"shiftHz", shift}});
}

void KiwiRadio::turnControl(const Control &c, int detents, double tuneStepHz)
{
    if (detents == 0) return;
    const Action a = encoderAction(c.action);
    m_worked = Worked{&c, a, m_clock.elapsed()};
    if (a.kind == Act::Volume) {
        m_snap.audio.volume = std::clamp(m_snap.audio.volume + detents * audioStep, 0.0, 1.0);
        tellVolume();
    } else if (a.kind == Act::LnaGain) {
        const int g = std::clamp(m_snap.frontEnd.lnaDb + detents, 0, 120);
        m_snap.frontEnd.lnaDb = g;
        // The engine reports five times a second: a turning knob must not be put back in between.
        m_asked = std::pair{g, m_clock.elapsed() + 600};
        m_engine->gain(m_index, g);
    } else if (a.kind == Act::PassbandLow || a.kind == Act::PassbandHigh) {
        if (!pref("bwLock", 0)) movePassbandEdge(a.kind == Act::PassbandHigh, detents * 50);
    } else if (a.kind == Act::Squelch || (a.kind == Act::Level && a.arg == "squelch")) {
        changeListen({{"squelch", std::clamp(m_fe.listen.squelch + detents * 2, 0, 100)}});
    } else if (a.kind == Act::Level && a.arg == "nb") {
        changeListen({{"nbThreshold", std::clamp(m_fe.listen.nbThreshold + detents * 2, 0, 100)}});
    } else if (a.kind == Act::Level && a.arg == "apfGainDb") {
        changeListen({{"apfGainDb", std::clamp(m_fe.listen.apfGainDb + detents, 0, 20)}});
    } else if (a.kind == Act::RitXitOffset) {
        // Turning the RIT knob switches RIT on, as on a radio. STEP sets how far a detent goes.
        changeListen({{"ritHz", std::clamp(m_fe.listen.ritHz + detents * pref("step", 10), -9999, 9999)}, {"rit", true}});
    } else if (a.kind == Act::AgcThreshold || a.kind == Act::AutoAgcMargin) {
        changeListen({{"agcTopDb", std::clamp(m_fe.listen.agcTopDb + detents, 20, 120)}});
    } else if (a.kind == Act::NotchOffset) {
        // Turning the notch knob switches the manual notch on.
        changeListen({{"notchHz", std::clamp(m_fe.listen.notchHz + detents * pref("step", 10), 100, 4000)}, {"manualNotch", true}});
    } else if (a.kind == Act::NotchWidth) {
        changeListen({{"notchWidthHz", std::clamp(m_fe.listen.notchWidthHz + detents * 10, 20, 600)}});
    } else if (a.kind == Act::Zoom) {
        const int i = std::clamp(int(zoomSteps.indexOf(pref("zoom", 1))) + (detents > 0 ? 1 : -1), 0, int(zoomSteps.size()) - 1);
        setPref("zoom", zoomSteps[i]);
    } else if (a.kind == Act::Tune) {
        m_entry.reset();     // turning the dial drops a frequency being typed
        if (!canTune()) return;     // locked: the dial stays still, as a locked radio's does
        tuneBy(detents, tuneStepHz);
    }
    if (c.action.kind == Act::Encoder) {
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
    if (c && !c->isKnob()) {
        m_holdTimer.start(int(holdMs));
        m_face->setPressed(controlId, true);
    }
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
    if (!m_pressId.isEmpty()) m_face->setPressed(m_pressId, false);
    if (!m_pressId.isEmpty() && !m_pressMoved && !m_holdFired) tap();
    m_pressId.clear();
}

void KiwiRadio::pointerCancelled()
{
    m_holdTimer.stop();
    if (!m_pressId.isEmpty()) m_face->setPressed(m_pressId, false);
    m_pressId.clear();
}

void KiwiRadio::tap()
{
    const Control *c = m_face->layout().control(m_pressId);
    if (!c) return;
    if (c->isKnob()) {
        // A press on an AF knob (or E1 on VOL) mutes and un-mutes, as on many radios.
        const Action a = encoderAction(c->action);
        if (a.kind != Act::Volume) return;
        m_worked = Worked{c, a, m_clock.elapsed()};
        press(a);
        return;
    }
    if (keypadPress(*c)) return;
    m_worked = Worked{c, c->action, m_clock.elapsed()};
    press(c->action);
}

void KiwiRadio::hold()
{
    const Control *c = m_face->layout().control(m_pressId);
    if (!c || c->isKnob()) return;
    // A slow press on a keypad key with no hold of its own still types.
    if (!c->hold && keypadPress(*c)) return;
    const Action a = c->heldAction();
    m_worked = Worked{c, a, m_clock.elapsed()};
    press(a);
}

} // namespace rack
