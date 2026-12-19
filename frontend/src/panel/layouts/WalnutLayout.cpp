// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The wood-grain face (HL2 Robyn): a 1970s mobile rig blown up to rack width. A walnut plate inside
// a chrome bezel, one chrome-framed window holding a lit S/TX-PWR meter and a red LED readout,
// chrome pointer knobs, black push keys, and green RX and red TX lamps beside a big tuning knob.
// Ported from WalnutLayout.swift.
#include "../LayoutKit.h"
#include "Layouts.h"

#include <cmath>

namespace panel {
using namespace kit;

namespace {
constexpr float faceW = 400, faceH = 118, bezel = 5;
constexpr float modeX = -58, knobY = -24, knobD = 24;
const Rect walnut{0, 0, faceW - 2 * bezel, faceH - 2 * bezel};
/// The mode switch's positions, left to right: AM, USB and LSB sit at the top as on the radio.
const QStringList modes = {"CWL", "CWU", "AM", "USB", "LSB", "FM", "DIGL", "DIGU"};

Control push(const QString &id, int col, int row, const QString &radio, const QString &label, const QString &fn,
             const Action &action, std::optional<Action> hold = {}, const QString &holdFn = {})
{
    return control(id, ControlKind::Key, -182 + 18.5f * float(col), row == 0 ? 40.5f : 15.5f, 11.5f, 15, radio, label,
                   fn, action, {.hold = hold, .holdFunction = holdFn});
}

Control small(const QString &id, int i, const QString &label, const QString &fn, const Action &action)
{
    return control(id, ControlKind::Key, -181 + 22 * float(i), -48.5f, 18.5f, 6.5f, "(none)", label, fn, action,
                   {.place = LabelPlace::OnFace});
}

Control knob(const QString &id, float x, const QString &radio, const QString &label, const QString &fn,
             const Action &action)
{
    return control(id, ControlKind::Knob, x, knobY, knobD, knobD, radio, label, fn, action);
}

std::vector<Control> controls()
{
    QStringList modeKeys;
    for (const auto &m : modes)
        modeKeys << m.toLower();
    return {
        push("power", 0, 0, "(volume switch)", "POWER", "Start / stop the radio", power()),
        push("mute", 1, 0, "EXT SP", "MUTE", "Mute RX1", mute(Rx::Main)),
        push("nb", 2, 0, "NB", "NB", "Noise blanker", dsp("nb")),
        push("nr", 3, 0, "(none)", "NR", "Noise reduction", dsp("nr")),
        push("notch", 4, 0, "(none)", "NOTCH", "Auto notch (ANF)", dsp("anf")),
        push("apf", 5, 0, "(none)", "APF", "CW peaking filter", dsp("apf")),
        push("pa", 0, 1, "PA", "PA", "The radio's power amplifier on / off", txProtection("pa")),
        push("mox", 1, 1, "(microphone key)", "MOX", "MOX", transmit("mox")),
        push("tune", 2, 1, "(none)", "TUNE", "Tune carrier", transmit("tune")),
        push("vox", 3, 1, "(none)", "VOX", "VOX", transmit("vox")),
        push("twoTone", 4, 1, "(none)", "2-TONE", "Two-tone TX test", transmit("twoTone")),
        push("pureSignal", 5, 1, "(none)", "PS", "PureSignal on / off", txProtection("pureSignal"), tool("PureSignal"),
             "PureSignal panel"),

        knob("volume", -168, "VOLUME", "VOLUME", "RX1 volume", volume(Rx::Main)),
        knob("squelch", -114, "SQUELCH", "SQUELCH", "Squelch level", a(Act::Squelch)),
        // No name over it: its positions are printed round it, as on the radio.
        control("mode", ControlKind::Knob, modeX, knobY, knobD, knobD, "AM / USB / LSB", "",
                "Mode of the focused receiver", modeSwitch(modeKeys)),
        knob("clarifier", 0, "CLARIFIER", "CLARIFIER", "RIT or XIT offset", a(Act::RitXitOffset)),
        knob("rfGain", 49, "RF GAIN", "RF GAIN", "LNA gain", a(Act::LnaGain)),
        knob("drive", 98, "(none)", "DRIVE", "TX drive", a(Act::Drive)),
        control("vfo", ControlKind::Vfo, 152, -10, 62, 62, "Channel selector", "", "Tune the focused VFO", a(Act::Tune),
                {.place = LabelPlace::None}),

        small("band", 0, "BAND", "Band menu with GEN slots", a(Act::Band)),
        small("step", 1, "STEP", "Tuning step", a(Act::TuningStep)),
        small("bw", 2, "BW", "Filter bandwidth", a(Act::Bandwidth)),
        small("agc", 3, "AGC", "AGC mode", a(Act::AgcMode)),
        small("rit", 4, "RIT", "RIT on/off", a(Act::Rit)),
        small("clear", 5, "CLEAR", "Clear RIT and XIT", a(Act::ClearRitXit)),
        small("lock", 6, "LOCK", "VFO lock", a(Act::VfoLock)),
        small("sub", 7, "SUB", "Sub receiver on", a(Act::DualWatch)),
        small("ab", 8, "A/B", "Swap VFO A and B", a(Act::SwapAB)),
        small("split", 9, "SPLIT", "Split", a(Act::Split)),
        small("disp", 10, "DISP", "Meter, scope or waterfall in the window", a(Act::DisplayLayout)),
        small("dsp", 11, "DSP", "DSP menu", a(Act::DspMenu)),
        small("tools", 12, "TOOLS", "Tools menu", a(Act::ToolsMenu)),
    };
}
} // namespace

const Layout &walnutLayout()
{
    static const Layout l = [] {
        Layout l;
        const float hw = walnut.w / 2, hh = walnut.h / 2;
        l.id = "walnut5000";
        l.faceWidth = faceW;
        l.faceHeight = faceH;
        // The face itself is the chrome bezel; the walnut is laid in it.
        l.sections = {walnut};
        l.screens = {{ScreenID::Main, {12, 30, 168, 36}, 4, Walnut::mainW, Walnut::mainH,
                      {ScreenView::Meters, ScreenView::ScopeAndWaterfall, ScreenView::ScopeOnly,
                       ScreenView::WaterfallOnly}}};
        l.controls = controls();
        l.decorations = {
            deco::chromeFrame(0, 0, faceW + 3, faceH + 3, bezel + 2.2f, 3.6f),
            deco::chromeFrame(12, 30, 176, 44, 4.6f, 4.4f),
            // The dark gap where the walnut meets the chrome.
            deco::slot(0, hh, walnut.w, 1), deco::slot(0, -hh, walnut.w, 1),
            deco::slot(-hw, 0, 1, walnut.h), deco::slot(hw, 0, 1, walnut.h),
            deco::badge("HL2 Robyn", 0xF2E9D2, BadgeFont::WideRounded, 152, 42, 46, 7),
            deco::lamp(LED::Rx, 117, 42, 3.4f), deco::text("RX", 117, 35.5f, 2.4f),
            deco::lamp(LED::Tx, 187, 42, 3.4f), deco::text("TX", 187, 35.5f, 2.4f),
        };
        // The mode names round the mode switch, where its pointer stops.
        for (int i = 0; i < modes.size(); ++i) {
            const float p = float(i) / float(modes.size() - 1);
            const float ang = std::clamp(p, 0.0f, 1.0f) * 5 - 2.5f;
            const float r = knobD / 2 + 5.4f;
            // A touch wider than round, so the side names clear the knob.
            l.decorations.push_back(deco::text(modes[i], modeX + std::sin(ang) * (r + 2), knobY + std::cos(ang) * r, 2.3f));
        }
        return l;
    }();
    return l;
}

} // namespace panel
