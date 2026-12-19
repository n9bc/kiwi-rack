// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The compact face (HL2-DUO): a small black brushed radio with a silver lid, on a rack shelf. A
// backlit segment LCD (cyan or amber) over round blue push keys, two silver encoders whose job the
// LCD names, and a big scalloped silver dial with a finger dimple. Ported from CompactLayout.swift.
#include "../LayoutKit.h"
#include "Layouts.h"

namespace panel {
using namespace kit;

namespace {
constexpr float faceW = 412, faceH = 168;
/// The radio's front, mm; `front.y` is its centre on the face.
const Rect front{0, -4, 404, 128};
/// How much of the lid shows above the front, mm.
constexpr float lidRise = 17;
constexpr float keyD = 10.5f;

float fy(float y) { return y + front.y; }

/// A round blue key: its name in white, and in blue under it what a held press does.
Control key(const QString &id, float x, float y, const QString &radio, const QString &label, const QString &fn,
            const Action &action, std::optional<QString> held = {}, std::optional<Action> hold = {},
            const QString &holdFn = {})
{
    return control(id, ControlKind::RoundKey, x, fy(y), keyD, keyD, radio, label, fn, action,
                   {.hold = hold, .holdFunction = holdFn, .sub = held});
}

constexpr float rowY = -50, dialX = 145;
constexpr float blockX[] = {38, 59, 80}, blockY[] = {38, 9, -20};
const Rect lcd{-105.5f, fy(6), 145, 52};

std::vector<Control> controls()
{
    const QString none = "(none)";
    return {
        key("swap", -172, rowY, "A/B", "A/B", "Swap VFO A and B", a(Act::SwapAB), "SPLIT", a(Act::Split), "Split"),
        key("copy", -150, rowY, "V>M", "A▸B", "Copy VFO A to B", a(Act::CopyAToB), "SUB", a(Act::DualWatch), "Sub receiver"),
        key("step", -128, rowY, "M>V", "STEP", "Tuning step", a(Act::TuningStep), "LOCK", a(Act::VfoLock), "VFO lock"),
        key("mode", -83, rowY, "MODE", "MODE", "Mode menu", a(Act::ModeMenu), "LCD", a(Act::LcdColour), "Cyan or amber LCD"),
        key("nr", -61, rowY, "S", "NR", "Noise reduction", dsp("nr"), "NB", dsp("nb"), "Noise blanker"),
        key("menu", -39, rowY, "MENU", "MENU", "Settings window", settings(), "TOOLS", a(Act::ToolsMenu), "Tools menu"),

        key("power", blockX[0], blockY[0], "(rear switch)", "POWER", "Start / stop the radio", power(), "MUTE",
            mute(Rx::Main), "Mute RX1"),
        key("mox", blockX[1], blockY[0], none, "MOX", "MOX", transmit("mox")),
        key("tune", blockX[2], blockY[0], none, "TUNE", "Tune carrier", transmit("tune")),
        key("vox", blockX[0], blockY[1], none, "VOX", "VOX", transmit("vox"), "MON", a(Act::Monitor), "Monitor TX audio"),
        key("twoTone", blockX[1], blockY[1], none, "2-TONE", "Two-tone TX test", transmit("twoTone")),
        key("pureSignal", blockX[2], blockY[1], none, "PS", "PureSignal on / off", txProtection("pureSignal"), "PANEL",
            tool("PureSignal"), "PureSignal panel"),
        key("band", blockX[0], blockY[2], none, "BAND", "Band menu with GEN slots", a(Act::Band), "DISP",
            a(Act::DisplayLayout), "Meter, scope or waterfall on the LCD"),
        key("rit", blockX[1], blockY[2], none, "RIT", "RIT on/off", a(Act::Rit), "CLEAR", a(Act::ClearRitXit),
            "Clear RIT and XIT"),
        key("agc", blockX[2], blockY[2], none, "AGC", "AGC mode", a(Act::AgcMode), "NOTCH", dsp("anf"), "Auto notch (ANF)"),

        control("e1", ControlKind::Knob, 1, fy(25), 32, 32, "E1", "E1",
                "What the LCD's E1 box says: volume, squelch, AGC threshold or monitor level", encoder(0)),
        control("e2", ControlKind::Knob, 1, fy(-33), 32, 32, "E2", "E2",
                "What the LCD's E2 box says: drive, RF gain, RIT, filter edges, mic gain or tune power", encoder(1)),
        softTab("e1Box", ScreenID::Main, TabEdge::Bottom, 0, "E1", "E1", "Gives E1 its next job", encoderNext(0)),
        softTab("e2Box", ScreenID::Main, TabEdge::Bottom, 1, "E2", "E2", "Gives E2 its next job", encoderNext(1)),
        control("vfo", ControlKind::Vfo, dialX, fy(0), 92, 92, "Main dial", "", "Tune the focused VFO", a(Act::Tune),
                {.place = LabelPlace::None}),
    };
}
} // namespace

std::vector<EncoderJob> encoderJobs(int encoder)
{
    if (encoder == 0)
        return {{"VOL", volume(Rx::Main)}, {"SQL", a(Act::Squelch)}, {"AGC-T", a(Act::AgcThreshold)},
                {"MON", a(Act::MonitorLevel)}};
    return {{"DRIVE", a(Act::Drive)}, {"RF GAIN", a(Act::LnaGain)}, {"RIT", a(Act::RitXitOffset)},
            {"LOW", a(Act::PassbandLow)}, {"HIGH", a(Act::PassbandHigh)}, {"MIC", a(Act::MicGain)},
            {"TUNE PWR", a(Act::TunePower)}};
}

const Layout &compactLayout()
{
    static const Layout l = [] {
        Layout l;
        l.id = "compactBlue";
        l.faceWidth = faceW;
        l.faceHeight = faceH;
        l.screens = {{ScreenID::Main, lcd, 0.7f, Compact::mainW, Compact::mainH,
                      {ScreenView::Meters, ScreenView::ScopeAndWaterfall, ScreenView::ScopeOnly,
                       ScreenView::WaterfallOnly}}};
        l.controls = controls();
        l.decorations = {
            deco::cabinet(front.x, front.y, front.w, front.h, lidRise),
            deco::screenGlow(lcd.x, lcd.y, lcd.w, lcd.h),
            deco::nameplate(-144, fy(50), 68, 14),
            deco::badge("HL2-DUO", 0x0B0C10, BadgeFont::WideSquare, -144, fy(50), 60, 8),
            deco::print("Direct sampling", -62.5f, fy(54), 59, 6),
            deco::print("TRANSCEIVER", -62.5f, fy(45.2f), 59, 5.6f),
            deco::nameplate(-105.5f, fy(37.5f), 145, 0.9f),
            deco::text("AUX", 45, fy(-38), 3.4f), deco::text("OUT", 45, fy(-42.5f), 3.4f),
            deco::jack(45, fy(-52.5f), 5, 2.6f),
            deco::symbol("headphones", 73, fy(-40.5f), 8),
            deco::jack(73, fy(-52.5f), 5, 2.6f),
        };
        l.outboardEarWidth = 30;
        return l;
    }();
    return l;
}

} // namespace panel
