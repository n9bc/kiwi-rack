// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// One radio face: what is on it, where, and what each control does. Ported from the Mac Front
// End's PanelSpec.swift so the six faces keep their exact layouts. Positions and sizes are
// millimetres on the face, origin at its centre, +x right, +y up.

#include <QString>
#include <QStringList>
#include <optional>
#include <vector>

namespace panel {

enum class ScreenID { Main, Sub, Meters };
enum class TabEdge { Left, Bottom, Right };
enum class Rx { Main, Sub };

/// What a control does on the radio it is styled after, as the Lyra faces name it. Nice Rack only
/// acts on a few of these (see `KiwiActions`); the rest are printed and lit as Lyra would.
enum class Act {
    Power, Dsp, Transmit, Input, Lna, AutoLna, AgcMode, Tool, DisplayLayout, DbSpan, WaterfallSpeed, Averaging,
    PeakHold, Spots, Zoom, Settings, DspMenu, ToolsMenu, Exit, Recording, ZeroBeat, CwAutoTune, Bandwidth,
    BandwidthLock, Monitor, Focus, Ctun, Band, VfoLock, SwapAB, DualWatch, Split, FocusSwap, DualLayout, Rit, Xit,
    ClearRitXit, TxLive, ModePair, SelectBand, GenSlot, TimeStation, TxProtection, TxOn, CopyAToB, CopyBToA,
    ReceiverOn, Step, ExactTuning, TuningStep, WheelStep, NrMode, NnrModel, Aepf, NpeMethod, AutoAgc, AgcOff,
    NoiseCapture, NoiseApply, SaveProfile, McpStop, McpRearm, WaterfallId, BandPlan, TxBandwidth, ScreenView,
    DataMode, FilterCycle, MainRxOnly, Mute, Megahertz, ModeMenu, LcdColour, EncoderNext,
    // Knobs.
    Encoder, Tune, AgcThreshold, Volume, Squelch, Drive, PassbandLow, PassbandHigh, PassbandClear, RitXitOffset,
    TuneReceiver, StepTune, ModeSwitch, MicGain, MonitorLevel, TunePower, LnaGain, Balance, AutoAgcMargin, Level,
    NotchOffset, NotchWidth,
};

struct Action {
    Act kind = Act::Exit;
    /// The function, tool, band, page, protection or press named by the action ("nr", "PureSignal", "40").
    QString arg;
    Rx rx = Rx::Main;
    int n = 0;
    ScreenID screen = ScreenID::Main;
    /// A mode pair's or a mode switch's modes.
    QStringList modes;

    bool operator==(const Action &o) const
    {
        return kind == o.kind && arg == o.arg && rx == o.rx && n == o.n && screen == o.screen && modes == o.modes;
    }
    bool keysTheRadio() const { return kind == Act::Transmit; }
    /// ON AIR, TUNE and the TX keys: lamps that light while the radio transmits.
    bool isTransmitLamp() const { return kind == Act::Transmit || kind == Act::TxOn; }
};

/// Shorthand for the layout tables, after the Swift enum cases.
namespace act {
inline Action a(Act k) { return {k}; }
inline Action s(Act k, const QString &arg) { Action x{k}; x.arg = arg; return x; }
inline Action r(Act k, Rx rx) { Action x{k}; x.rx = rx; return x; }
inline Action power() { return a(Act::Power); }
inline Action dsp(const QString &f) { return s(Act::Dsp, f); }
inline Action transmit(const QString &p) { return s(Act::Transmit, p); }
inline Action tool(const QString &t) { return s(Act::Tool, t); }
inline Action settings(const QString &page = {}) { return s(Act::Settings, page); }
inline Action txProtection(const QString &p) { return s(Act::TxProtection, p); }
inline Action selectBand(const QString &b) { return s(Act::SelectBand, b); }
inline Action level(const QString &l) { return s(Act::Level, l); }
inline Action volume(Rx rx) { return r(Act::Volume, rx); }
inline Action mute(Rx rx) { return r(Act::Mute, rx); }
inline Action focus(Rx rx) { return r(Act::Focus, rx); }
inline Action tuneReceiver(Rx rx) { return r(Act::TuneReceiver, rx); }
inline Action receiverOn(Rx rx) { return r(Act::ReceiverOn, rx); }
inline Action filterCycle(Rx rx) { return r(Act::FilterCycle, rx); }
inline Action txOn(bool sub) { Action x{Act::TxOn}; x.n = sub; return x; }
inline Action step(bool up) { Action x{Act::Step}; x.n = up; return x; }
inline Action megahertz(bool up) { Action x{Act::Megahertz}; x.n = up; return x; }
inline Action genSlot(int n) { Action x{Act::GenSlot}; x.n = n; return x; }
inline Action screenView(ScreenID s) { Action x{Act::ScreenView}; x.screen = s; return x; }
inline Action modePair(const QString &a1, const QString &b) { Action x{Act::ModePair}; x.modes = {a1, b}; return x; }
inline Action modeSwitch(const QStringList &m) { Action x{Act::ModeSwitch}; x.modes = m; return x; }
inline Action encoder(int e) { Action x{Act::Encoder}; x.n = e; return x; }
inline Action encoderNext(int e) { Action x{Act::EncoderNext}; x.n = e; return x; }
} // namespace act

enum class ControlKind { Key, RoundKey, Knob, DualOuter, DualInner, Vfo, SoftTab };

enum class LabelPlace { Above, OnFace, Plate, ScreenEdge, None };

enum class KeyFinish { Plain, TwoTone, Solid };

enum class ScreenView {
    ScopeAndWaterfall, ScopeOnly, WaterfallOnly, WorldTime, WorldList, Passband, Meters, BarMeterScope, DialScale,
    DualFrequency, MainFrequency, VirtualDial, Magnified, Decode, AudioScope, BarMultiMeter,
};
QString viewTitle(ScreenView v);

enum class MeterStyle { AnalogMultiScale, Bars };

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
};

struct ScreenSpec {
    ScreenID id = ScreenID::Main;
    Rect rect;
    float bezel = 0;
    /// The texture size in points (drawn at 2x).
    int pixelWidth = 0, pixelHeight = 0;
    std::vector<ScreenView> views;
};

enum class BadgeFont { WideRounded, WideSquare, BoldItalic, Plain };

enum class LED { TxRxMain, TxRxSub, Rx, Tx };

struct Decoration {
    enum Kind { Text, GroupLine, Jack, MicConnector, Slot, Led, Lamp, ChromeFrame, Cabinet, ScreenGlow, Nameplate,
                Print, Symbol, Hatched, Badge };
    Kind kind = Text;
    QString text;
    float x = 0, y = 0, w = 0, h = 0, size = 0;
    /// GroupLine's far end; Jack's hole; ChromeFrame's width and height; Cabinet's lid; Lamp's radius.
    float x1 = 0, y1 = 0;
    LED led = LED::TxRxMain;
    quint32 rgb = 0;
    BadgeFont font = BadgeFont::Plain;
};

namespace deco {
Decoration text(const QString &s, float x, float y, float size);
Decoration groupLine(float x0, float y0, float x1, float y1);
Decoration jack(float x, float y, float r, float hole);
Decoration micConnector(float x, float y, float r);
Decoration slot(float x, float y, float w, float h);
Decoration led(LED l, float x, float y);
Decoration lamp(LED l, float x, float y, float r);
Decoration chromeFrame(float x, float y, float w, float h, float width, float height);
Decoration cabinet(float x, float y, float w, float h, float lid);
Decoration screenGlow(float x, float y, float w, float h);
Decoration nameplate(float x, float y, float w, float h);
Decoration print(const QString &s, float x, float y, float w, float h);
Decoration symbol(const QString &name, float x, float y, float h);
Decoration hatched(float x, float y, float w, float h);
Decoration badge(const QString &s, quint32 rgb, BadgeFont f, float x, float y, float w, float h);
} // namespace deco

struct ScreenSlot {
    ScreenID screen = ScreenID::Main;
    TabEdge edge = TabEdge::Left;
    int index = 0;
};

struct DualFace {
    QString label;
    Action action;
};

struct Control {
    QString id;
    ControlKind kind = ControlKind::Key;
    float x = 0, y = 0, w = 0, h = 0;
    QString radioLabel, printedLabel, function;
    Action action;
    std::optional<Action> hold;
    QString holdFunction;
    LabelPlace label = LabelPlace::Above;
    quint32 plateRgb = 0;
    /// The screen a .screenEdge label is drawn on.
    ScreenID labelScreen = ScreenID::Main;
    KeyFinish finish = KeyFinish::Plain;
    quint32 finishRgb = 0;
    QString note;
    std::optional<ScreenSlot> screenSlot;
    std::optional<QString> subLegend;
    std::optional<DualFace> dual;
    /// Its part in typing a frequency on the face's keypad (KiwiLabels.cpp): "0" to "9", ".",
    /// "ENT" or "CLR"; empty: none. A digit, "." and "ENT" always type; "CLR" clears a frequency
    /// being typed and otherwise does its own job.
    QString keypad;
    /// A soft tab's screen, edge and index.
    ScreenID tabScreen = ScreenID::Main;
    TabEdge tabEdge = TabEdge::Left;
    int tabIndex = 0;

    bool isKnob() const
    {
        return kind == ControlKind::Knob || kind == ControlKind::DualOuter || kind == ControlKind::DualInner
            || kind == ControlKind::Vfo;
    }
    bool isSoftTab() const { return kind == ControlKind::SoftTab; }
    Action heldAction() const { return hold.value_or(action); }
};

struct Layout {
    QString id;
    float faceWidth = 0, faceHeight = 0;
    std::vector<Rect> sections;
    std::vector<ScreenSpec> screens;
    std::vector<Control> controls;
    std::vector<Decoration> decorations;
    /// Ears bolted outside the face for a face too wide for a 19-inch panel, mm; none: a rack plate.
    std::optional<float> outboardEarWidth;

    const Control *control(const QString &id) const;
    const ScreenSpec *screen(ScreenID id) const;
    /// The soft tabs on one edge of one screen, in order (and the keys that label a screen slot).
    std::vector<const Control *> softTabs(ScreenID screen, TabEdge edge) const;
};

/// One face style as the catalog lists it.
struct StyleEntry {
    QString id, title;
    const Layout *layout = nullptr;
    MeterStyle meterStyle = MeterStyle::AnalogMultiScale;
};

/// A face as Nice Rack prints it for a Kiwi: labels that would promise what a receiver cannot do
/// are changed or blanked (KiwiLabels.cpp).
Layout kiwiLabelled(const Layout &radio);

namespace catalog {
const std::vector<StyleEntry> &all();
const StyleEntry &entry(const QString &id);
} // namespace catalog

// The six faces.
const Layout &blackTouchLayout();
const Layout &ts990Layout();
const Layout &ic7851Layout();
const Layout &ftdx9000dLayout();
const Layout &walnutLayout();
const Layout &compactLayout();

/// What each of the compact face's two encoders (0: E1, 1: E2) can be set to turn; the LCD names
/// the job in force and a click on its box gives the encoder its next one.
struct EncoderJob {
    QString title;
    Action action;
};
std::vector<EncoderJob> encoderJobs(int encoder);

} // namespace panel
