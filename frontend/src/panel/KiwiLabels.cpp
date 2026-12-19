// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "PanelSpec.h"

#include <QHash>

#include <algorithm>
#include <optional>

// The faces are printed for a Kiwi: a control keeps its radio's label when that label says what
// it does on a Kiwi, and is relabelled when it would not. Keys that do nothing on a receiver that
// never transmits are left blank, so no label promises what Nice Rack does not do.

namespace panel {

namespace {
void relabel(Control &c, const QString &label, const QString &function)
{
    c.printedLabel = label;
    if (!function.isEmpty()) c.function = function;
}

void blank(Control &c)
{
    c.printedLabel.clear();
    c.subLegend.reset();
    c.function = "Nothing on a Kiwi";
    c.hold.reset();
    c.holdFunction.clear();
}
/// What a control does on a Kiwi, in the words its screen note shows; none: keep the radio's words.
std::optional<QString> kiwiFunction(const Action &a)
{
    switch (a.kind) {
    case Act::Dsp:
        if (a.arg == "nr" || a.arg == "lms") return "Noise reduction (NR)";
        if (a.arg == "nnr") return "Noise reduction 2 (NR2)";
        if (a.arg == "nb") return "Kiwi noise blanker";
        if (a.arg == "snb") return "Spectral noise blanker";
        if (a.arg == "anf") return "Auto notch";
        if (a.arg == "nf") return "Manual notch";
        if (a.arg == "apf") return "CW peaking filter";
        if (a.arg == "sq") return "Squelch on / off";
        return std::nullopt;
    case Act::Level:
        if (a.arg == "nb") return "Kiwi noise blanker threshold";
        if (a.arg == "apfGainDb") return "CW peaking filter gain";
        if (a.arg == "squelch") return "Squelch level";
        return std::nullopt;
    case Act::NrMode: return "Noise reduction: off, NR, NR2";
    case Act::LnaGain: return "Kiwi RF gain";
    case Act::Volume: return "Volume (press: mute)";
    case Act::Mute: return "Mute";
    case Act::ReceiverOn: return "Hear this radio (un-mute)";
    case Act::Squelch: return "Squelch level";
    case Act::AgcMode: return "AGC: fast, medium, slow, long";
    case Act::AgcThreshold:
    case Act::AutoAgcMargin: return "AGC threshold (most AGC gain)";
    case Act::AgcOff: return "AGC off / on";
    case Act::AutoAgc: return "AGC back to medium, 80 dB";
    case Act::Bandwidth:
    case Act::FilterCycle: return "Listening width";
    case Act::PassbandLow: return "Passband low edge";
    case Act::PassbandHigh: return "Passband high edge";
    case Act::PassbandClear: return "Passband back to your radio's filter";
    case Act::BandwidthLock: return "Lock the listening width";
    case Act::NotchOffset: return "Manual notch frequency";
    case Act::NotchWidth: return "Manual notch width";
    case Act::Rit: return "RIT on / off";
    case Act::RitXitOffset: return "RIT";
    case Act::ClearRitXit: return "Clear RIT";
    case Act::ZeroBeat: return "Zero beat (moves RIT)";
    case Act::TuningStep:
    case Act::WheelStep: return "Knob step for RIT and notch";
    case Act::Zoom: return "Scope zoom";
    case Act::DbSpan: return "Scope dB span";
    case Act::Averaging: return "Scope averaging";
    case Act::PeakHold: return "Scope peak hold";
    case Act::WaterfallSpeed: return "Waterfall speed";
    case Act::Exit: return "First screen page";
    case Act::Settings:
        if (a.arg == "visuals") return "Next screen page";
        if (a.arg.isEmpty()) return "Settings";
        return std::nullopt;
    case Act::Recording: return "Record the rack";
    case Act::Input: return "Choose this radio's Kiwi";
    default: return std::nullopt;
    }
}
} // namespace

Layout kiwiLabelled(const Layout &radio)
{
    Layout l = radio;
    // A face with no REC key records with its TOOLS key (key or hold), which has no tools to open here.
    const bool hasRec = std::any_of(l.controls.begin(), l.controls.end(),
                                    [](const Control &c) { return c.action.kind == Act::Recording; });
    for (Control &c : l.controls) {
        if (c.action.kind == Act::DspMenu) {
            // DSP steps the noise reduction: off, NR, NR2.
            c.action = Action{Act::NrMode};
            c.function = "Noise reduction: off, NR, NR2";
        }
        // Dual knobs whose label names a ring's radio job rather than its Kiwi one.
        static const QHash<QString, QString> dualLabels = {
            {"NOTCH ◎ AGC", "NTCH W ◎ AGC-T"},   // 990 sub: notch width outside, AGC threshold inside
            {"AGC MGN ◎ MONI", "AGC-T ◎ MONI"},  // 990 CW pitch pair: the outer ring is AGC-T
            {"LNA · AGC MGN", "RF GAIN · AGC-T"},  // 7851: Kiwi RF gain and AGC threshold
            {"A-AGC ◎ LNA", "AGC-T ◎ RF GAIN"},  // 9000D A and B
        };
        if (const auto it = dualLabels.constFind(c.printedLabel); it != dualLabels.constEnd()) c.printedLabel = *it;
        if (c.action.kind == Act::Dsp && c.action.arg == "nnr" && c.printedLabel == "NNR") c.printedLabel = "NR2";
        if (const auto f = kiwiFunction(c.action)) c.function = *f;
        if (c.hold)
            if (const auto f = kiwiFunction(*c.hold)) c.holdFunction = *f;
        if (hasRec) continue;
        if (c.action.kind == Act::ToolsMenu) {
            c.action = Action{Act::Recording};
            relabel(c, "REC", "Record the rack");
        } else if (c.hold && c.hold->kind == Act::ToolsMenu) {
            c.hold = Action{Act::Recording};
            c.holdFunction = "Record the rack";
            if (c.subLegend) c.subLegend = "REC";
        }
    }
    for (Control &c : l.controls) {
        const Action &a = c.action;
        switch (a.kind) {
        case Act::Transmit:
            if (a.arg == "mox") relabel(c, "ON AIR", "On air: lights while your radio transmits; Nice Rack keys it only for a TUNE Audition you turned on");
            else if (a.arg == "tune") c.function = "Tune: lights while your radio tunes; Nice Rack keys it only for a TUNE Audition you turned on";
            else blank(c); // VOX, 2-TONE
            break;
        case Act::TxProtection: blank(c); break; // PS
        case Act::TxOn:
            if (a.n == 0) c.function = "TX: lights while your radio transmits";
            else blank(c); // a Kiwi has one receiver
            break;
        case Act::AutoLna: relabel(c, "AUTO RF", "Auto RF gain"); break;
        case Act::Lna: relabel(c, "OVL", "Overload"); break;
        case Act::TimeStation: relabel(c, "TIME LEFT", "Time left on this Kiwi"); break;
        case Act::Tool:
            if (a.arg == "Voice Keyer") relabel(c, "REPLAY", "Replay the last 30 seconds");
            break;
        case Act::GenSlot: relabel(c, QString("RACK %1").arg(a.n), QString("Rack memory %1 (hold to store)").arg(a.n)); break;
        case Act::RitXitOffset:
            if (c.printedLabel == "RIT/ΔTX" || c.printedLabel == "RIT/XIT") c.printedLabel = "RIT";
            c.function = "RIT";
            break;
        case Act::PassbandHigh:
            // The 990's pair turns the passband's high and low edges here, not shift and width.
            if (c.printedLabel == "HI/SHIFT ◎ LO/WIDTH") c.printedLabel = "HIGH ◎ LOW";
            break;
        default: break;
        }
        // A key's hold that is blanked above keeps its own job only if it does one on a Kiwi.
        if (c.hold && c.hold->kind == Act::Tool && c.hold->arg == "PureSignal") {
            c.hold.reset();
            c.holdFunction.clear();
            c.subLegend.reset();
        }
    }
    return l;
}

} // namespace panel
