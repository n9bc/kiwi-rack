// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The 7760 face: a black touch-screen transceiver face with two analog multi-meters over a
// bandscope, a big dial at the right with its keys around it, keys and dual knobs at the left.
// Positions were measured on a front photo 788 px wide for a 340 x 118 mm face, then turned into
// face millimetres (`px`). Ported from BlackTouchLayout in PanelCatalog.swift.
#include "../LayoutKit.h"
#include "Layouts.h"

namespace panel {
using namespace kit;

namespace {
constexpr float faceW = 340, faceH = 118, k = 340.0f / 788.0f;

std::pair<float, float> px(float x, float y) { return {(x - 402) * k, (307 - y) * k}; }
float pw(float v) { return v * k; }

Rect prect(float x0, float y0, float x1, float y1)
{
    auto [cx, cy] = px((x0 + x1) / 2, (y0 + y1) / 2);
    return {cx, cy, pw(x1 - x0), pw(y1 - y0)};
}

Control key(const QString &id, float x, float y, float w, float h, const QString &radio, const QString &label,
            const QString &fn, const Action &action, Opt o = {})
{
    auto [mx, my] = px(x, y);
    return control(id, o.round ? ControlKind::RoundKey : ControlKind::Key, mx, my, pw(w), pw(h), radio, label, fn,
                   action, o);
}

Control knob(const QString &id, ControlKind kind, float x, float y, float d, const QString &radio,
             const QString &label, const QString &fn, const Action &action)
{
    auto [mx, my] = px(x, y);
    return control(id, kind, mx, my, pw(d), pw(d), radio, label, fn, action,
                   {.place = label.isEmpty() ? LabelPlace::None : LabelPlace::Above});
}

Control tab(const QString &id, ScreenID screen, TabEdge edge, int i, const QString &radio, const QString &label,
            const QString &fn, const Action &action, std::optional<DualFace> dual = {})
{
    return softTab(id, screen, edge, i, radio, label, fn, action, {.dual = dual});
}

DualFace df(const QString &l, const Action &a) { return {l, a}; }

std::vector<Control> controls()
{
    return {
        // Left section: keys with their labels printed above.
        key("timer", 118, 199, 34, 10, "TIMER", "CW SKIM", "CW Skim panel", tool("CW Skim"), {.note = "Lyra has no timer."}),
        key("power", 37, 226, 30, 10, "POWER", "POWER", "Start / stop the radio", power()),
        key("apf", 80, 226, 34, 10, "APF/TPF", "APF", "CW peaking filter", dsp("apf")),
        key("notch", 118, 226, 34, 10, "NOTCH", "NOTCH", "Auto notch (ANF)", dsp("anf")),
        key("transmit", 37, 258, 30, 10, "TRANSMIT", "TRANSMIT", "MOX", transmit("mox")),
        key("tuner", 37, 291, 30, 10, "TUNER", "TUNE", "Tune carrier", transmit("tune")),
        key("twoTone", 37, 323, 30, 10, "(none)", "2-TONE", "Two-tone TX test", transmit("twoTone"),
            {.note = "Added for Lyra: the radio has no two-tone key."}),
        key("vox", 37, 355, 30, 10, "VOX/BK-IN", "VOX", "VOX", transmit("vox")),
        key("pureSignal", 37, 387, 30, 10, "(none)", "PS", "PureSignal on / off", txProtection("pureSignal"),
            {.note = "Added for Lyra: the radio has no PureSignal key.", .hold = tool("PureSignal"),
             .holdFunction = "PureSignal panel"}),
        key("nb", 80, 323, 34, 10, "NB", "NB", "Noise blanker", dsp("nb")),
        key("nr", 118, 323, 34, 10, "NR", "NR", "Noise reduction", dsp("nr")),
        knob("mainRF", ControlKind::DualOuter, 98, 278, 46, "MAIN RF/SQL", "MAIN AF · AGC-T", "RX1 AGC threshold",
             a(Act::AgcThreshold)),
        knob("mainAF", ControlKind::DualInner, 98, 278, 26, "MAIN AF", "", "RX1 volume", volume(Rx::Main)),
        knob("subSQL", ControlKind::DualOuter, 98, 378, 46, "SUB RF/SQL", "SUB AF · SQL", "Squelch level",
             a(Act::Squelch)),
        knob("subAF", ControlKind::DualInner, 98, 378, 26, "SUB AF", "", "RX2 volume", volume(Rx::Sub)),

        // Main screen: left soft tabs, top to bottom.
        tab("ant", ScreenID::Main, TabEdge::Left, 0, "ANT", "ANT", "RX input", a(Act::Input)),
        tab("pamp", ScreenID::Main, TabEdge::Left, 1, "P.AMP", "P.AMP", "LNA gain", a(Act::Lna)),
        tab("att", ScreenID::Main, TabEdge::Left, 2, "ATT", "A-LNA", "Auto LNA", a(Act::AutoLna)),
        tab("digisel", ScreenID::Main, TabEdge::Left, 3, "DIGI-SEL", "SNB", "Spectral noise blanker", dsp("snb")),
        tab("ipplus", ScreenID::Main, TabEdge::Left, 4, "IP+", "BIN", "Binaural audio", dsp("bin")),
        tab("agc", ScreenID::Main, TabEdge::Left, 5, "AGC", "AGC", "AGC mode", a(Act::AgcMode)),
        tab("comp", ScreenID::Main, TabEdge::Left, 6, "COMP", "COMBINATOR", "TX Combinator panel", tool("Combinator")),

        // Main screen: bottom tab row.
        tab("menu2", ScreenID::Main, TabEdge::Bottom, 0, "<MENU2>", "<LAYOUT>", "Screen layout", a(Act::DisplayLayout),
            df("<LAYOUT>", a(Act::DualLayout))),
        tab("ref", ScreenID::Main, TabEdge::Bottom, 1, "REF", "dB SPAN", "Spectrum dB span", a(Act::DbSpan),
            df("EDGE", a(Act::BandPlan))),
        tab("speed", ScreenID::Main, TabEdge::Bottom, 2, "SPEED", "SPEED", "Waterfall speed", a(Act::WaterfallSpeed),
            df("HOLD", a(Act::PeakHold))),
        tab("rbw", ScreenID::Main, TabEdge::Bottom, 3, "RBW", "AVG", "Spectrum averaging", a(Act::Averaging),
            df("CENT/FIX", a(Act::Ctun))),
        tab("vbw", ScreenID::Main, TabEdge::Bottom, 4, "VBW", "PEAK HOLD", "Peak hold", a(Act::PeakHold),
            df("MAIN/SUB", a(Act::FocusSwap))),
        tab("marker", ScreenID::Main, TabEdge::Bottom, 5, "MARKER", "SPOTS", "Spot labels", a(Act::Spots),
            df("DUAL", a(Act::DualWatch))),
        tab("expd", ScreenID::Main, TabEdge::Bottom, 6, "EXPD/SET", "ZOOM", "Spectrum zoom", a(Act::Zoom),
            df("EXPD/SET", a(Act::Zoom))),

        // Long flat keys under the main screen.
        key("menu", 189, 424, 56, 9, "MENU", "SETTINGS", "Settings window", settings()),
        key("function", 247, 424, 56, 9, "FUNCTION", "DSP", "DSP menu", a(Act::DspMenu)),
        key("mscope", 306, 424, 56, 9, "M.SCOPE", "VISUALS", "Settings > Visuals", settings("visuals")),
        key("quick", 365, 424, 56, 9, "QUICK", "TOOLS", "Tools menu", a(Act::ToolsMenu)),
        key("exit", 420, 424, 46, 9, "EXIT", "EXIT", "Close what a menu key opened", a(Act::Exit)),
        key("rec", 461, 424, 28, 9, "REC", "REC", "RX recorder", a(Act::Recording)),
        key("play", 492, 424, 28, 9, "PLAY", "VOICE KEYER", "Voice Keyer panel", tool("Voice Keyer")),
        key("autotune", 543, 424, 38, 9, "AUTOTUNE", "Z-BEAT", "Zero-beat indicator", a(Act::ZeroBeat)),

        // Sub screen soft tabs.
        tab("fil", ScreenID::Sub, TabEdge::Bottom, 0, "FIL2", "BW", "Filter bandwidth", a(Act::Bandwidth)),
        tab("sharp", ScreenID::Sub, TabEdge::Bottom, 1, "SHARP", "BW LOCK", "Bandwidth lock", a(Act::BandwidthLock)),
        tab("mn", ScreenID::Sub, TabEdge::Bottom, 2, "MN", "MN", "Manual notch", dsp("nf")),

        // Keys round the main dial.
        key("xfc", 550, 305, 17, 17, "XFC", "MON", "Monitor TX audio", a(Act::Monitor), {.round = true}),
        key("main", 570, 290, 20, 8, "MAIN", "MAIN", "Focus RX1", focus(Rx::Main)),
        key("sub", 670, 290, 20, 8, "SUB", "SUB", "Focus RX2", focus(Rx::Sub)),
        key("subdisp", 688, 302, 14, 14, "SUB DISP", "CTUN", "Click-tune", a(Act::Ctun), {.round = true}),
        key("mpad", 698, 322, 14, 14, "MPAD", "BAND", "Band menu with GEN slots", a(Act::Band), {.round = true}),
        knob("vfo", ControlKind::Vfo, 620, 357, 128, "Main dial", "", "Tune the focused VFO", a(Act::Tune)),
        key("speech", 690, 421, 22, 7, "SPEECH", "CW DECODER", "CW Decoder panel", tool("CW Decoder")),
        key("lock", 690, 437, 22, 6, "LOCK", "LOCK", "VFO lock", a(Act::VfoLock)),

        // Far-right column.
        knob("multi", ControlKind::Knob, 750, 213, 44, "MULTI", "DRIVE", "TX drive", a(Act::Drive)),
        key("change", 723, 262, 26, 9, "CHANGE", "CHANGE", "Swap VFO A and B", a(Act::SwapAB)),
        key("dualw", 750, 262, 26, 9, "DUAL-W", "DUAL-W", "Sub receiver on", a(Act::DualWatch)),
        key("split", 777, 262, 26, 9, "SPLIT", "SPLIT", "Split", a(Act::Split)),
        knob("pbtOuter", ControlKind::DualOuter, 750, 309, 44, "TWIN-PBT", "TWIN-PBT", "Filter low edge",
             a(Act::PassbandLow)),
        knob("pbtInner", ControlKind::DualInner, 750, 309, 25, "TWIN-PBT", "", "Filter high edge", a(Act::PassbandHigh)),
        key("rit", 723, 357, 26, 9, "RIT", "RIT", "RIT on/off", a(Act::Rit)),
        key("dtx", 750, 357, 26, 9, "ΔTX", "ΔTX", "XIT on/off", a(Act::Xit)),
        key("clear", 777, 357, 26, 9, "CLEAR", "CLEAR", "Clear RIT and XIT", a(Act::ClearRitXit)),
        knob("ritKnob", ControlKind::Knob, 750, 402, 40, "RIT/ΔTX", "RIT/ΔTX", "RIT or XIT offset",
             a(Act::RitXitOffset)),
    };
}
} // namespace

const Layout &blackTouchLayout()
{
    static const Layout l = [] {
        Layout l;
        const Rect main = prect(150, 180, 520, 398), sub = prect(559, 186, 677, 271);
        const Rect badge = prect(14, 174, 92, 188);
        auto [l1x, l1y] = px(129, 254);
        auto [l2x, l2y] = px(129, 353);
        auto [t1x, t1y] = px(138, 254);
        auto [t2x, t2y] = px(138, 353);
        l.id = "blackTouch";
        l.faceWidth = faceW;
        l.faceHeight = faceH;
        l.sections = {prect(8, 170, 146, 444), prect(706, 170, 796, 444)};
        l.screens = {
            {ScreenID::Main, main, 2.6f, BlackTouch::mainW, BlackTouch::mainH,
             {ScreenView::ScopeAndWaterfall, ScreenView::ScopeOnly, ScreenView::WaterfallOnly}},
            // The audio spectrum first, as the radio opens (Brent, 2026-12-10).
            {ScreenID::Sub, sub, 2.2f, BlackTouch::subW, BlackTouch::subH,
             {ScreenView::AudioScope, ScreenView::Passband, ScreenView::BarMultiMeter}},
        };
        l.controls = controls();
        // Brent asked for no PHONES jack, MIC connector or SD slot on this face (2026-12-10).
        l.decorations = {
            // The maker's logo spot: Brent's HL2 badge, white silk print like the radio's lettering.
            deco::badge("HL2-7760", 0xFFFFFF, BadgeFont::WideRounded, badge.x, badge.y, badge.w, badge.h),
            deco::led(LED::TxRxMain, l1x, l1y),
            deco::text("TX/RX", t1x, t1y, 1.7f),
            deco::led(LED::TxRxSub, l2x, l2y),
            deco::text("TX/RX", t2x, t2y, 1.7f),
        };
        return l;
    }();
    return l;
}

} // namespace panel
