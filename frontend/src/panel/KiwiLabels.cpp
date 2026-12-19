// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "PanelSpec.h"

#include <algorithm>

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
