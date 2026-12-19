// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The 7851 face: a 416 x 140 mm black face with a large screen left of centre, four rows of dual
// knobs on the left, a band keypad over a big dial right of the screen, and three rows of dual
// knobs at the far right. Ported from IC7851Layout.swift.
#include "../LayoutKit.h"
#include "Layouts.h"

namespace panel {
using namespace kit;

namespace {
constexpr float faceW = 416, faceH = 140;
const Rect screen{-12, 14, 150, 88};
constexpr float dialX = 100, dialY = -22, dialD = 56;

Control key(const QString &id, float x, float y, float w, float h, const QString &radio, const QString &label,
            const QString &fn, const Action &action, Opt o = {})
{
    return control(id, o.round ? ControlKind::RoundKey : ControlKind::Key, x, y, w, h, radio, label, fn, action, o);
}

Control knob(const QString &id, ControlKind kind, float x, float y, float d, const QString &radio,
             const QString &label, const QString &fn, const Action &action)
{
    return control(id, kind, x, y, d, d, radio, label, fn, action,
                   {.place = label.isEmpty() ? LabelPlace::None : LabelPlace::Above});
}

using Part = std::pair<QString, Action>;
std::vector<Control> dual(const QString &id, float x, float y, const QString &radio, const QString &label,
                          const Part &outer, const Part &inner)
{
    return {knob(id + "Outer", ControlKind::DualOuter, x, y, 18, radio, label, outer.first, outer.second),
            knob(id + "Inner", ControlKind::DualInner, x, y, 10.5f, radio, "", inner.first, inner.second)};
}

Control tab(const QString &id, TabEdge edge, int i, const QString &radio, const QString &label, const QString &fn,
            const Action &action)
{
    return softTab(id, ScreenID::Main, edge, i, radio, label, fn, action);
}

std::vector<Control> leftColumn()
{
    return {
        key("power", -190, 48, 14, 5, "POWER", "POWER", "Start / stop the radio", power()),
        key("transmit", -190, 34, 14, 5, "TRANSMIT", "TRANSMIT", "MOX", transmit("mox")),
        key("tuner", -190, 21, 14, 5, "TUNER", "TUNE", "Tune carrier", transmit("tune")),
        key("timer", -190, 8, 14, 5, "TIMER", "CW SKIM", "CW Skim panel", tool("CW Skim"), {.note = "Lyra has no timer."}),
        key("twoTone", -190, -5, 14, 5, "(none)", "2-TONE", "Two-tone TX test", transmit("twoTone"),
            {.note = "Added for Lyra: the radio has no two-tone key."}),
        key("pureSignal", -190, -18, 14, 5, "(none)", "PS", "PureSignal on / off", txProtection("pureSignal"),
            {.note = "Added for Lyra: the radio has no PureSignal key.", .hold = tool("PureSignal"),
             .holdFunction = "PureSignal panel"}),
    };
}

std::vector<Control> leftKnobs()
{
    const float mx = -148, sx = -112, between = -130;
    std::vector<Control> out;
    add(out, dual("micPwr", mx, 44, "MIC/RF PWR", "MIC · DRIVE", {"TX drive", a(Act::Drive)}, {"Mic gain", a(Act::MicGain)}));
    add(out, dual("keySpeed", sx, 44, "KEY SPEED/DELAY", "MONI · TUN PWR", {"Tune power", a(Act::TunePower)},
                  {"TX monitor level", a(Act::MonitorLevel)}));
    out.push_back(key("vox", between, 44, 8, 4, "VOX/BK-IN", "VOX", "VOX", transmit("vox")));
    add(out, dual("mainAgc", mx, 16, "MAIN AGC/SQL", "MAIN AGC-T · SQL", {"AGC threshold", a(Act::AgcThreshold)},
                  {"Squelch level", a(Act::Squelch)}));
    add(out, dual("subAgc", sx, 16, "SUB AGC/SQL", "LNA · AGC MGN", {"LNA gain", a(Act::LnaGain)},
                  {"Auto AGC margin", a(Act::AutoAgcMargin)}));
    out.push_back(key("moni", between, 16, 8, 4, "MONI", "MONI", "Monitor TX audio", a(Act::Monitor)));
    add(out, {key("agcvr", -160, -5, 9, 4, "AGC VR", "AGC", "AGC mode", a(Act::AgcMode)),
              key("mainNr", -148, -5, 9, 4, "NR", "NR", "Noise reduction", dsp("nr")),
              key("mainNb", -136, -5, 9, 4, "NB", "NB", "Noise blanker", dsp("nb")),
              key("subAgcvr", -124, -5, 9, 4, "AGC VR (SUB)", "A-AGC", "Auto AGC", a(Act::AutoAgc)),
              key("subNr", -112, -5, 9, 4, "NR (SUB)", "NNR", "Neural noise reduction", dsp("nnr")),
              key("subNb", -100, -5, 9, 4, "NB (SUB)", "SNB", "Spectral noise blanker", dsp("snb"))});
    add(out, dual("mainNrNb", mx, -23, "MAIN NR/NB", "NB · LMS", {"NB level", level("nb")}, {"LMS level", level("lms")}));
    add(out, dual("subNrNb", sx, -23, "SUB NR/NB", "ANF · APF GAIN", {"ANF level", level("anf")},
                  {"APF gain", level("apfGainDb")}));
    add(out, dual("mainAf", mx, -50, "MAIN AF/RF", "MAIN AF · BAL", {"Audio balance", a(Act::Balance)},
                  {"RX1 volume", volume(Rx::Main)}));
    add(out, dual("subAf", sx, -50, "SUB AF/RF", "SUB AF · SQL LVL", {"Squelch level (DSP)", level("squelch")},
                  {"RX2 volume", volume(Rx::Sub)}));
    return out;
}

std::vector<Control> screenTabs()
{
    return {
        tab("ant", TabEdge::Left, 0, "ANT", "ANT", "RX input", a(Act::Input)),
        tab("meter", TabEdge::Left, 1, "METER", "BIN", "Binaural audio", dsp("bin")),
        tab("pamp", TabEdge::Left, 2, "P.AMP", "P.AMP", "LNA gain", a(Act::Lna)),
        tab("att", TabEdge::Left, 3, "ATT", "A-LNA", "Auto LNA", a(Act::AutoLna)),
        tab("agc", TabEdge::Left, 4, "AGC", "AGC", "AGC mode", a(Act::AgcMode)),
        tab("comp", TabEdge::Left, 5, "COMP", "COMBINATOR", "TX Combinator panel", tool("Combinator")),
        tab("vsc", TabEdge::Left, 6, "VSC", "SQL", "Squelch", dsp("sq")),
        tab("menu1", TabEdge::Bottom, 0, "MENU1", "<LAYOUT>", "Screen layout", a(Act::DisplayLayout)),
        tab("span", TabEdge::Bottom, 1, "SPAN", "ZOOM", "Spectrum zoom", a(Act::Zoom)),
        tab("scopeAtt", TabEdge::Bottom, 2, "ATT", "dB SPAN", "Spectrum dB span", a(Act::DbSpan)),
        tab("hold", TabEdge::Bottom, 3, "HOLD", "PEAK HOLD", "Peak hold", a(Act::PeakHold)),
        tab("centFix", TabEdge::Bottom, 4, "CENT/FIX", "CTUN", "Click-tune", a(Act::Ctun)),
        tab("msDual", TabEdge::Bottom, 5, "M/S DUAL", "DUAL-W", "Sub receiver", a(Act::DualWatch)),
        tab("expd", TabEdge::Bottom, 6, "EXPD/SET", "SPEED", "Waterfall speed", a(Act::WaterfallSpeed)),
    };
}

struct Row { QString radio, label, fn; Action action; };

std::vector<Control> underScreen()
{
    const float pitch = 21.4f;
    auto x = [&](int i) { return screen.x + float(i - 3) * pitch; };
    const std::vector<Row> fKeys = {
        {"F-1", "SETTINGS", "Settings window", settings()},
        {"F-2", "DSP", "DSP menu", a(Act::DspMenu)},
        {"F-3", "TOOLS", "Tools menu", a(Act::ToolsMenu)},
        {"F-4", "BW", "Bandwidth menu", a(Act::Bandwidth)},
        {"F-5", "REC", "RX recorder", a(Act::Recording)},
        {"F-6", "SPOTS", "Spot labels", a(Act::Spots)},
        {"F-7", "AVG", "Spectrum averaging", a(Act::Averaging)},
    };
    const std::vector<Row> modes = {
        {"SSB", "SSB", "LSB / USB", modePair("lsb", "usb")},
        {"CW", "CW", "CWU / CWL", modePair("cwu", "cwl")},
        {"RTTY/PSK", "DIGI", "DIGU / DIGL", modePair("digu", "digl")},
        {"AM/FM", "AM/FM", "AM / FM", modePair("am", "fm")},
        {"DATA", "DSB/SAM", "DSB / SAM", modePair("dsb", "sam")},
        {"M.SCOPE", "VISUALS", "Settings > Visuals", settings("visuals")},
        {"EXIT/SET", "EXIT", "Close what a menu key opened", a(Act::Exit)},
    };
    const std::vector<Row> knobs = {
        {"MONI GAIN", "MONI", "TX monitor level", a(Act::MonitorLevel)},
        {"COMP", "MIC", "Mic gain", a(Act::MicGain)},
        {"DRIVE", "DRIVE", "TX drive", a(Act::Drive)},
        {"VOX GAIN", "TUN PWR", "Tune power", a(Act::TunePower)},
        {"ANTI VOX", "AGC-T", "AGC threshold", a(Act::AgcThreshold)},
        {"CONTRAST", "SQL", "Squelch level", a(Act::Squelch)},
        {"BRIGHT", "BAL", "Audio balance", a(Act::Balance)},
    };
    std::vector<Control> out;
    for (int i = 0; i < int(fKeys.size()); ++i) {
        const auto &f = fKeys[i];
        out.push_back(key(QString("f%1").arg(i + 1), x(i), -37, 18, 4.5f, f.radio, f.label, f.fn, f.action,
                          {.place = LabelPlace::OnFace}));
    }
    for (int i = 0; i < int(modes.size()); ++i) {
        const auto &m = modes[i];
        out.push_back(key(QString("mode%1").arg(i + 1), x(i), -45, 18, 4.5f, m.radio, m.label, m.fn, m.action,
                          {.place = LabelPlace::OnFace}));
    }
    for (int i = 0; i < int(knobs.size()); ++i) {
        const auto &k = knobs[i];
        out.push_back(knob(QString("small%1").arg(i + 1), ControlKind::Knob, x(i), -59, 8, k.radio, k.label, k.fn, k.action));
    }
    out.push_back(key("vmRec", 65, -54, 8, 4, "REC (VOICE MEMORY)", "VK REC", "Voice Keyer panel", tool("Voice Keyer")));
    out.push_back(key("vmPlay", 65, -62, 8, 4, "PLAY (VOICE MEMORY)", "QSO", "QSO panel", tool("QSO")));
    return out;
}

std::vector<Control> keypad()
{
    const float cols[] = {80, 92, 104}, rows[] = {54, 46, 38, 30};
    struct Band { QString band, digit, fn; Action action; };
    const std::vector<Band> bands = {
        {"1.8", "1", "160 m", selectBand("160")}, {"3.5", "2", "80 m", selectBand("80")},
        {"7", "3", "40 m", selectBand("40")}, {"10", "4", "30 m", selectBand("30")},
        {"14", "5", "20 m", selectBand("20")}, {"18", "6", "17 m", selectBand("17")},
        {"21", "7", "15 m", selectBand("15")}, {"24", "8", "12 m", selectBand("12")},
        {"28", "9", "10 m", selectBand("10")}, {"GENE", ".", "Band menu with GEN slots", a(Act::Band)},
        {"50", "0", "6 m", selectBand("6")}, {"5.3", "ENT", "60 m", selectBand("60")},
    };
    std::vector<Control> out;
    for (int i = 0; i < int(bands.size()); ++i) {
        const auto &b = bands[i];
        const QString radio = i == 11 ? QStringLiteral("F-INP ENT") : b.band + " " + b.digit;
        out.push_back(key(QString("band%1").arg(i), cols[i % 3], rows[i / 3], 10, 6, radio, b.band, b.fn, b.action,
                          {.place = LabelPlace::OnFace,
                           .note = i == 11 ? QStringLiteral("Lyra has no keypad entry; this key is 60 m.") : QString(),
                           .sub = b.digit}));
    }
    add(out, {
        key("up", 116, 54, 9, 6, "UP", "UP", "Step the focused VFO up", step(true), {.place = LabelPlace::OnFace}),
        key("down", 116, 46, 9, 6, "DOWN", "DOWN", "Step the focused VFO down", step(false), {.place = LabelPlace::OnFace}),
        key("vm", 116, 38, 9, 6, "V/M", "A/B", "Swap VFO A and B", a(Act::SwapAB), {.place = LabelPlace::OnFace}),
        key("mw", 116, 30, 9, 6, "MW", "P.SAVE", "Save the profile", a(Act::SaveProfile), {.place = LabelPlace::OnFace}),
        key("xfc", 74, 20, 9, 4.5f, "XFC", "MON", "Monitor TX audio", a(Act::Monitor)),
        key("main", 86, 20, 9, 4.5f, "MAIN", "MAIN", "Focus RX1", focus(Rx::Main)),
        key("sub", 98, 20, 9, 4.5f, "SUB", "SUB", "Focus RX2", focus(Rx::Sub)),
        key("mEqS", 110, 20, 9, 4.5f, "M=S", "A>B", "Copy VFO A to B", a(Act::CopyAToB)),
        key("change", 122, 20, 9, 4.5f, "CHANGE", "A/B", "Swap VFO A and B", a(Act::SwapAB)),
    });
    return out;
}

std::vector<Control> dialKeys()
{
    return {
        knob("vfo", ControlKind::Vfo, dialX, dialY, dialD, "Main dial", "", "Tune the focused VFO", a(Act::Tune)),
        key("speech", 77, -56, 9, 4, "SPEECH", "CW DEC", "CW Decoder panel", tool("CW Decoder")),
        key("lock", 77, -64, 9, 4, "LOCK", "LOCK", "Lock the VFOs", a(Act::VfoLock)),
        key("autoTune", 89, -64, 9, 4, "AUTO TUNE", "Z-BEAT", "Zero beat", a(Act::ZeroBeat)),
    };
}

std::vector<Control> rightKnobs()
{
    const float lx = 152, rx = 188, between = 170;
    std::vector<Control> out;
    add(out, dual("pbtMain", lx, 44, "TWIN-PBT (MAIN)", "TWIN-PBT", {"Passband low edge", a(Act::PassbandLow)},
                  {"Passband high edge", a(Act::PassbandHigh)}));
    add(out, dual("pbtSub", rx, 44, "TWIN-PBT (SUB)", "NOTCH · WIDTH", {"Manual notch offset", a(Act::NotchOffset)},
                  {"Manual notch width", a(Act::NotchWidth)}));
    add(out, {
        key("filter", between, 49, 8, 4, "FILTER", "FIL", "Bandwidth menu", a(Act::Bandwidth)),
        key("pbtClear", between, 39, 8, 4, "PBT CLEAR", "PBT CL", "Low cut back to the preset", a(Act::PassbandClear)),
        knob("digiMain", ControlKind::Knob, lx, 12, 18, "DIGI-SEL/NOTCH (MAIN)", "RIT/ΔTX", "RIT / XIT offset",
             a(Act::RitXitOffset)),
        knob("digiSub", ControlKind::Knob, rx, 12, 18, "DIGI-SEL/NOTCH (SUB)", "SUB TUNE", "Tune RX2", tuneReceiver(Rx::Sub)),
        key("digisel", 154, -6, 9, 4, "DIGI-SEL", "SNB", "Spectral noise blanker", dsp("snb")),
        key("apf", between, -6, 9, 4, "APF/TPF", "APF", "CW peaking filter", dsp("apf")),
        key("notch", 186, -6, 9, 4, "NOTCH", "ANF", "Auto notch", dsp("anf")),
        key("rit", 154, -18, 9, 4, "RIT", "RIT", "RIT on / off", a(Act::Rit)),
        key("dtx", between, -18, 9, 4, "ΔTX", "ΔTX", "XIT on / off", a(Act::Xit)),
        key("clear", 186, -18, 9, 4, "CLEAR", "CLEAR", "Clear RIT and XIT", a(Act::ClearRitXit)),
        key("dualwatch", lx, -30, 11, 4.5f, "DUALWATCH", "DUAL-W", "Sub receiver", a(Act::DualWatch)),
        key("split", rx, -30, 11, 4.5f, "SPLIT", "SPLIT", "Split", a(Act::Split)),
        knob("subDial", ControlKind::Knob, between, -52, 18, "SUB dial", "", "Tune RX2", tuneReceiver(Rx::Sub)),
        key("ts", 148, -58, 9, 4, "TS", "STEP", "Tuning step", a(Act::TuningStep)),
        key("subSpeech", 192, -58, 9, 4, "SPEECH (SUB)", "CW SKIM", "CW Skim panel", tool("CW Skim")),
        key("subLock", 192, -48, 9, 4, "LOCK (SUB)", "LOCK", "Lock the VFOs", a(Act::VfoLock)),
        key("subAutoTune", 148, -48, 9, 4, "AUTO TUNE (SUB)", "CTUN", "Click-tune", a(Act::Ctun)),
    });
    return out;
}
} // namespace

const Layout &ic7851Layout()
{
    static const Layout l = [] {
        Layout l;
        l.id = "panel7851";
        l.faceWidth = faceW;
        l.faceHeight = faceH;
        l.screens = {{ScreenID::Main, screen, 3, BlackTouch::mainW, BlackTouch::mainH,
                      {ScreenView::ScopeAndWaterfall, ScreenView::ScopeOnly, ScreenView::WaterfallOnly}}};
        for (auto part : {leftColumn(), leftKnobs(), screenTabs(), underScreen(), keypad(), dialKeys(), rightKnobs()})
            add(l.controls, part);
        l.decorations = {
            deco::badge("HL2-7851", 0xFFFFFF, BadgeFont::WideRounded, -184, 62, 34, 5),
            deco::led(LED::TxRxMain, -80, 63.5f),
            deco::text("TX  RX  LOCK  MAIN", -60, 63.5f, 1.6f),
            deco::text("SPLIT", -12, 63.5f, 1.6f),
            deco::led(LED::TxRxSub, 30, 63.5f),
            deco::text("SUB  TX  FX  LOCK", 50, 63.5f, 1.6f),
            deco::text("MAIN", -148, 62, 1.8f),
            deco::text("SUB", -112, 62, 1.8f),
            deco::groupLine(-160, 2, -100, 2),
            deco::groupLine(-160, -36.5f, -100, -36.5f),
        };
        return l;
    }();
    return l;
}

} // namespace panel
