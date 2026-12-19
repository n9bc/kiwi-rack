// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The 990 face: a black, key-dense HF transceiver face in the TS-990 style: analog multi-meter and
// bandscope on the main screen, a sub screen over the big dial, a band keypad, and a framed
// sub-receiver column. Translated from TS990Layout.swift (itself generated from the prototype's
// measurements) by tools/swift2cpp.py.
#include "../LayoutKit.h"
#include "Layouts.h"

namespace panel {
using namespace kit;

namespace {
std::vector<Control> controls()
{
    return {
        control("power", ControlKind::Key, -213.52, 58.48, 14.13, 7.85, "POWER", "PWR", "Start / stop the radio", power(), {.place = LabelPlace::OnFace}),
        control("timer", ControlKind::Key, -213.52, 46.71, 13.34, 5.49, "TIMER", "TX LIVE", "Console TX enable (Lyra has no timer)", a(Act::TxLive), {.place = LabelPlace::OnFace}),
        control("dim", ControlKind::Key, -213.52, 36.5, 13.34, 5.49, "DIM", "CTUN", "Click-tune (Lyra has no dimmer)", a(Act::Ctun), {.place = LabelPlace::OnFace, .hold = settings("visuals"), .holdFunction = "Settings > Visuals (the radio's hold opens its dimmer screen)"}),
        control("send", ControlKind::Key, -213.52, 26.3, 13.34, 5.49, "SEND", "SEND", "MOX", transmit("mox"), {.place = LabelPlace::OnFace}),
        control("at", ControlKind::Key, -213.52, 16.88, 13.34, 5.49, "AT", "TUNE", "Tune carrier for an external tuner (the HL2 has no internal ATU)", transmit("tune"), {.place = LabelPlace::OnFace, .hold = tool("Tuner"), .holdFunction = "Tuner panel (the radio's hold starts the ATU tune)"}),
        control("pfA", ControlKind::Key, -213.52, 7.46, 13.34, 5.49, "PF A", "2-TONE", "Two-tone test (the console's 2-Tone key, same TX gate); lit while on", transmit("twoTone"), {.place = LabelPlace::OnFace}),
        control("pureSignal", ControlKind::Key, -213.52, -1.96, 13.34, 5.49, "(none)", "PS", "PureSignal on / off; lit while on", txProtection("pureSignal"), {.place = LabelPlace::OnFace, .hold = tool("PureSignal"), .holdFunction = "PureSignal panel"}),
        control("side1", ControlKind::Key, -22.76, 54.56, 11.77, 8.63, "soft key R1 (ANT1 in the prototype)", "TIME", "Time station cycle", a(Act::TimeStation), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Right, 0}}),
        control("side2", ControlKind::Key, -22.76, 42.78, 11.77, 8.63, "soft key R2 (ATT in the prototype)", "A-LNA", "Auto LNA (the HL2 has no RX attenuator)", a(Act::AutoLna), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Right, 1}}),
        control("side3", ControlKind::Key, -22.76, 31.01, 11.77, 8.63, "soft key R3 (P.SEL in the prototype)", "BIN", "Binaural (Lyra has no preselector)", dsp("bin"), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Right, 2}}),
        control("side4", ControlKind::Key, -22.76, 19.23, 11.77, 8.63, "soft key R4 (P.AMP in the prototype)", "P.AMP", "LNA gain steps", a(Act::Lna), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Right, 3}}),
        control("side5", ControlKind::Key, -22.76, 7.46, 11.77, 8.63, "soft key R5 (MAX-Po in the prototype)", "ATT TX", "Attenuate on TX", txProtection("attOnTx"), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Right, 4}}),
        control("side6", ControlKind::Key, -22.76, -4.32, 11.77, 8.63, "soft key R6 (METER in the prototype)", "SWR P", "SWR protection", txProtection("swrProtect"), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Right, 5}}),
        control("side7", ControlKind::Key, -22.76, -16.09, 11.77, 8.63, "soft key R7 (TX-FIL in the prototype)", "TX-FIL", "TX filter width", a(Act::TxBandwidth), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Right, 6}}),
        control("mode1", ControlKind::Key, -22.76, -34.15, 11.77, 8.63, "LSB/USB", "LSB/USB", "Mode LSB / USB on the focused receiver", modePair("lsb", "usb"), {.place = LabelPlace::OnFace}),
        control("mode2", ControlKind::Key, -22.76, -45.14, 11.77, 8.63, "CW/CW-R", "CW/CW-R", "Mode CWU / CWL on the focused receiver", modePair("cwu", "cwl"), {.place = LabelPlace::OnFace}),
        control("mode3", ControlKind::Key, -22.76, -56.13, 11.77, 8.63, "FSK/PSK", "DIGU/DIGL", "Mode DIGU / DIGL on the focused receiver", modePair("digu", "digl"), {.place = LabelPlace::OnFace}),
        control("mode4", ControlKind::Key, -22.76, -67.12, 11.77, 8.63, "FM/AM", "FM/AM", "Mode FM / AM on the focused receiver", modePair("fm", "am"), {.place = LabelPlace::OnFace, .hold = modePair("sam", "dsb"), .holdFunction = "Mode SAM / DSB (Lyra has no FM-N)"}),
        control("mode5", ControlKind::Key, -22.76, -78.11, 11.77, 8.63, "DATA", "DATA", "Data mode: USB to DIGU, LSB to DIGL and back", a(Act::DataMode), {.place = LabelPlace::OnFace, .hold = settings("audio"), .holdFunction = "Settings > Audio (the radio's hold opens its modulation source screen)"}),
        control("esc", ControlKind::Key, -187.61, -46.71, 14.13, 6.28, "ESC", "ESC", "Close what a menu key opened", a(Act::Exit), {.place = LabelPlace::OnFace}),
        control("f1", ControlKind::Key, -168.54, -46.71, 14.13, 6.28, "F1", "SPAN", "Spectrum zoom", a(Act::Zoom), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, 0}}),
        control("f2", ControlKind::Key, -149.46, -46.71, 14.13, 6.28, "F2", "REF.LEV", "dB span menu", a(Act::DbSpan), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, 1}}),
        control("f3", ControlKind::Key, -130.39, -46.71, 14.13, 6.28, "F3", "AVE.", "Spectrum averaging", a(Act::Averaging), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, 2}}),
        control("f4", ControlKind::Key, -111.31, -46.71, 14.13, 6.28, "F4", "MAX.HLD", "Peak hold menu", a(Act::PeakHold), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, 3}}),
        control("f5", ControlKind::Key, -92.24, -46.71, 14.13, 6.28, "F5", "SPOTS", "Spot labels", a(Act::Spots), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, 4}}),
        control("f6", ControlKind::Key, -73.16, -46.71, 14.13, 6.28, "F6", "PLAN", "Band plan", a(Act::BandPlan), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, 5}}),
        control("f7", ControlKind::Key, -54.09, -46.71, 14.13, 6.28, "F7", "WF SPD", "Waterfall speed", a(Act::WaterfallSpeed), {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, 6}}),
        control("scp", ControlKind::Key, -35.01, -46.71, 14.13, 6.28, "SCP", "SCP", "Main screen view: scope, bar meter, dial", screenView(ScreenID::Main), {.place = LabelPlace::OnFace}),
        control("vox", ControlKind::Key, -167.2, -54.56, 12.56, 4.71, "VOX", "VOX", "VOX", transmit("vox"), {.place = LabelPlace::OnFace, .hold = settings("vox"), .holdFunction = "Settings > VOX (the radio's VOX screen)"}),
        control("proc", ControlKind::Key, -131.88, -54.56, 12.56, 4.71, "PROC", "PROC", "TX Combinator panel (the speech processor)", tool("Combinator"), {.place = LabelPlace::OnFace, .hold = settings("tx"), .holdFunction = "Settings > TX, mic and speech (the radio's speech processor screen)"}),
        control("fbk", ControlKind::Key, -96.55, -54.56, 12.56, 4.71, "FBK", "NR CAP", "NR-C noise capture (Lyra has no full break-in key)", a(Act::NoiseCapture), {.place = LabelPlace::OnFace, .hold = settings("cw"), .holdFunction = "Settings > CW, keyer and break-in"}),
        control("moni", ControlKind::Key, -61.23, -54.56, 12.56, 4.71, "MONI", "MONI", "Monitor TX audio", a(Act::Monitor), {.place = LabelPlace::OnFace}),
        control("micVoxOuter", ControlKind::DualOuter, -185.26, -73.4, 18.84, 18.84, "MIC ◎ VOX GAIN", "MIC ◎ APF GAIN", "Mic gain", a(Act::MicGain)),
        control("micVoxInner", ControlKind::DualInner, -185.26, -73.4, 10.93, 10.93, "MIC ◎ VOX GAIN", "", "APF gain (Lyra has no VOX gain knob)", level("apfGainDb"), {.place = LabelPlace::None}),
        control("procOuter", ControlKind::DualOuter, -149.15, -73.4, 18.84, 18.84, "PROC IN ◎ PROC OUT", "NR-C ◎ SMOOTH", "NR-C strength", level("noiseStrength")),
        control("procInner", ControlKind::DualInner, -149.15, -73.4, 10.93, 10.93, "PROC IN ◎ PROC OUT", "", "NR-C smoothing", level("noiseSmoothing"), {.place = LabelPlace::None}),
        control("pwrOuter", ControlKind::DualOuter, -113.82, -73.4, 18.84, 18.84, "PWR ◎ CAR", "PWR ◎ TUNE PWR", "TX drive", a(Act::Drive)),
        control("pwrInner", ControlKind::DualInner, -113.82, -73.4, 10.93, 10.93, "PWR ◎ CAR", "", "Tune power", a(Act::TunePower), {.place = LabelPlace::None}),
        control("keySpeedOuter", ControlKind::DualOuter, -78.5, -73.4, 18.84, 18.84, "KEY SPEED ◎ DELAY", "NR-C FLR ◎ BIN", "NR-C floor", level("noiseFloorDb")),
        control("keySpeedInner", ControlKind::DualInner, -78.5, -73.4, 10.93, 10.93, "KEY SPEED ◎ DELAY", "", "Binaural depth", level("binDepth"), {.place = LabelPlace::None}),
        control("cwPitchOuter", ControlKind::DualOuter, -43.96, -73.4, 18.84, 18.84, "CW PITCH ◎ MONITOR", "AGC MGN ◎ MONI", "Auto-AGC margin", a(Act::AutoAgcMargin)),
        control("cwPitchInner", ControlKind::DualInner, -43.96, -73.4, 10.93, 10.93, "CW PITCH ◎ MONITOR", "", "Monitor level", a(Act::MonitorLevel), {.place = LabelPlace::None}),
        control("mainRx", ControlKind::Key, 0.0, -7.46, 12.56, 6.28, "MAIN RX", "RX", "Main alone: sub receiver off (focus Main when it already is)", a(Act::MainRxOnly), {.place = LabelPlace::OnFace}),
        control("mainTx", ControlKind::Key, 0.0, -17.66, 12.56, 6.28, "MAIN TX", "TX", "Transmit on Main (split off)", txOn(false), {.place = LabelPlace::OnFace}),
        control("mToS", ControlKind::Key, 16.48, -9.81, 10.99, 5.49, "M▶S", "M▶S", "Copy Main to Sub (A to B)", a(Act::CopyAToB), {.place = LabelPlace::OnFace}),
        control("split", ControlKind::Key, 33.75, -5.1, 14.13, 6.28, "SPLIT", "SPLIT", "Split", a(Act::Split)),
        control("mSwap", ControlKind::Key, 51.02, -9.81, 10.99, 5.49, "M/S", "M/S", "Swap Main and Sub", a(Act::SwapAB), {.place = LabelPlace::OnFace}),
        control("subRx", ControlKind::Key, 67.51, -7.46, 12.56, 6.28, "SUB RX", "RX", "Sub receiver on", a(Act::DualWatch), {.place = LabelPlace::OnFace}),
        control("subTx", ControlKind::Key, 67.51, -17.66, 12.56, 6.28, "SUB TX", "TX", "Transmit on Sub (split on)", txOn(true), {.place = LabelPlace::OnFace}),
        control("tfSet", ControlKind::Key, 67.51, -27.87, 10.99, 5.49, "TF-SET", "S▶M", "Copy Sub to Main (B to A)", a(Act::CopyBToA), {.place = LabelPlace::OnFace}),
        control("vfo", ControlKind::Vfo, 33.75, -46.71, 48.67, 48.67, "Main dial", "", "Tune the focused receiver", a(Act::Tune), {.place = LabelPlace::None}),
        control("cwT", ControlKind::Key, 1.57, -53.77, 7.06, 4.32, "CW T.", "CW T.", "Tune onto the CW signal", a(Act::CwAutoTune)),
        control("filSel", ControlKind::Key, 1.57, -63.98, 7.06, 4.32, "FIL/SEL", "FIL/SEL", "Main's next filter preset", filterCycle(Rx::Main), {.hold = a(Act::Bandwidth), .holdFunction = "Filter bandwidth menu (the radio's receive filter screen)"}),
        control("fine", ControlKind::Key, 1.57, -74.18, 7.06, 4.32, "FINE", "FINE", "Exact tuning", a(Act::ExactTuning)),
        control("voice", ControlKind::Key, 11.77, -81.25, 7.06, 4.32, "VOICE", "VK", "Voice Keyer panel", tool("Voice Keyer")),
        control("lock", ControlKind::Key, 23.55, -81.25, 7.06, 4.32, "LOCK", "LOCK", "VFO lock", a(Act::VfoLock)),
        control("subCwT", ControlKind::Key, 69.86, -53.77, 7.06, 4.32, "CW T. (sub)", "CW DEC", "CW Decoder panel", tool("CW Decoder")),
        control("subFilSel", ControlKind::Key, 65.94, -63.98, 7.06, 4.32, "FIL/SEL (sub)", "FIL/SEL", "Sub's next filter preset", filterCycle(Rx::Sub), {.hold = a(Act::BandwidthLock), .holdFunction = "Bandwidth lock"}),
        control("subFine", ControlKind::Key, 65.94, -74.18, 7.06, 4.32, "FINE (sub)", "STEP", "Tuning step", a(Act::TuningStep)),
        control("subVoice", ControlKind::Key, 55.73, -81.25, 7.06, 4.32, "VOICE (sub)", "QSO", "QSO Tracker panel", tool("QSO")),
        control("subLock", ControlKind::Key, 43.96, -81.25, 7.06, 4.32, "LOCK (sub)", "WHEEL", "Wheel step", a(Act::WheelStep)),
        control("tracking", ControlKind::Key, 109.11, -49.06, 7.06, 4.32, "TRACKING", "SQL", "Squelch on/off", dsp("sq")),
        control("pfB", ControlKind::Key, 126.38, -49.06, 7.06, 4.32, "PF B", "QRV", "QRV panel", tool("QRV")),
        control("subVfo", ControlKind::Knob, 117.75, -71.04, 25.12, 25.12, "Sub dial", "", "Tune the sub receiver", tuneReceiver(Rx::Sub), {.place = LabelPlace::None}),
        control("rxAnt", ControlKind::Key, 83.21, 59.27, 14.13, 6.28, "RX ANT", "RX ANT", "RX input", a(Act::Input), {.place = LabelPlace::OnFace}),
        control("drv", ControlKind::Key, 100.48, 59.27, 14.13, 6.28, "DRV", "PA", "Onboard PA on/off (off: low-level drive out)", txProtection("pa"), {.place = LabelPlace::OnFace}),
        control("xvtr", ControlKind::Key, 117.75, 59.27, 14.13, 6.28, "XVTR", "TUNER", "Tuner panel", tool("Tuner"), {.place = LabelPlace::OnFace}),
        control("band1_8", ControlKind::Key, 83.21, 48.28, 14.13, 8.63, "1.8", "1.8", "160 m band", selectBand("160"), {.place = LabelPlace::OnFace, .sub = QString("1"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band3_5", ControlKind::Key, 100.48, 48.28, 14.13, 8.63, "3.5", "3.5", "80 m band", selectBand("80"), {.place = LabelPlace::OnFace, .sub = QString("2"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band7", ControlKind::Key, 117.75, 48.28, 14.13, 8.63, "7", "7", "40 m band", selectBand("40"), {.place = LabelPlace::OnFace, .sub = QString("3"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band10", ControlKind::Key, 83.21, 38.07, 14.13, 8.63, "10", "10", "30 m band", selectBand("30"), {.place = LabelPlace::OnFace, .sub = QString("4"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band14", ControlKind::Key, 100.48, 38.07, 14.13, 8.63, "14", "14", "20 m band", selectBand("20"), {.place = LabelPlace::OnFace, .sub = QString("5"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band18", ControlKind::Key, 117.75, 38.07, 14.13, 8.63, "18", "18", "17 m band", selectBand("17"), {.place = LabelPlace::OnFace, .sub = QString("6"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band21", ControlKind::Key, 83.21, 27.87, 14.13, 8.63, "21", "21", "15 m band", selectBand("15"), {.place = LabelPlace::OnFace, .sub = QString("7"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band24", ControlKind::Key, 100.48, 27.87, 14.13, 8.63, "24", "24", "12 m band", selectBand("12"), {.place = LabelPlace::OnFace, .sub = QString("8"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("band28", ControlKind::Key, 117.75, 27.87, 14.13, 8.63, "28", "28", "10 m band", selectBand("10"), {.place = LabelPlace::OnFace, .sub = QString("9"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("clr", ControlKind::Key, 83.21, 17.66, 14.13, 6.28, "CLR", "5.3", "60 m band", selectBand("60"), {.place = LabelPlace::OnFace}),
        control("band50", ControlKind::Key, 100.48, 17.66, 14.13, 8.63, "50", "50", "6 m band", selectBand("6"), {.place = LabelPlace::OnFace, .sub = QString("0"), .finish = KeyFinish::TwoTone, .finishRgb = 0x8585CC}),
        control("ent", ControlKind::Key, 117.75, 17.66, 14.13, 6.28, "ENT", "GEN3", "GEN slot 3", genSlot(3), {.place = LabelPlace::OnFace}),
        control("gen1", ControlKind::Key, 83.21, 7.46, 14.13, 6.28, "GEN 1", "GEN 1", "GEN slot 1", genSlot(1), {.place = LabelPlace::OnFace}),
        control("gen2", ControlKind::Key, 100.48, 7.46, 14.13, 6.28, "GEN 2", "GEN 2", "GEN slot 2", genSlot(2), {.place = LabelPlace::OnFace}),
        control("menu", ControlKind::Key, 117.75, 7.46, 14.13, 6.28, "MENU", "MENU", "Settings window", settings(), {.place = LabelPlace::OnFace}),
        control("up", ControlKind::Key, 100.48, -0.39, 14.13, 5.49, "UP", "UP", "Focused receiver up 1 MHz", megahertz(true), {.place = LabelPlace::OnFace}),
        control("mainSel", ControlKind::Key, 83.21, -5.1, 14.13, 5.49, "◀MAIN", "◀MAIN", "Focus Main", focus(Rx::Main), {.place = LabelPlace::OnFace}),
        control("subSel", ControlKind::Key, 117.75, -5.1, 14.13, 5.49, "SUB▶", "SUB▶", "Focus Sub", focus(Rx::Sub), {.place = LabelPlace::OnFace}),
        control("down", ControlKind::Key, 100.48, -9.81, 14.13, 5.49, "DOWN", "DOWN", "Focused receiver down 1 MHz", megahertz(false), {.place = LabelPlace::OnFace}),
        control("mv", ControlKind::Key, 83.21, -20.02, 14.13, 5.49, "M/V", "NR-C", "NR-C apply", a(Act::NoiseApply), {.place = LabelPlace::OnFace}),
        control("mIn", ControlKind::Key, 100.48, -20.02, 14.13, 5.49, "M.IN", "P.SAVE", "Save the profile", a(Act::SaveProfile), {.place = LabelPlace::OnFace}),
        control("mToV", ControlKind::Key, 117.75, -20.02, 14.13, 5.49, "M▶V", "WF ID", "Waterfall ID", a(Act::WaterfallId), {.place = LabelPlace::OnFace}),
        control("rec", ControlKind::Key, 83.21, -30.22, 14.13, 5.49, "REC", "REC", "RX recorder", a(Act::Recording), {.place = LabelPlace::OnFace, .hold = settings("recording"), .holdFunction = "Settings > Recording (the radio's hold starts constant recording)"}),
        control("stop", ControlKind::Key, 100.48, -30.22, 14.13, 5.49, "STOP", "MCP OFF", "MCP TX stop", a(Act::McpStop), {.place = LabelPlace::OnFace}),
        control("play", ControlKind::Key, 117.75, -30.22, 14.13, 5.49, "PLAY", "MCP ON", "MCP TX re-arm", a(Act::McpRearm), {.place = LabelPlace::OnFace}),
        control("sDisp", ControlKind::Key, 83.21, -40.43, 14.13, 5.49, "S.DISP", "S.DISP", "Sub screen view: v.dial, dual, large, decode", screenView(ScreenID::Sub), {.place = LabelPlace::OnFace}),
        control("mr", ControlKind::Key, 100.48, -40.43, 14.13, 5.49, "MR", "CW SKIM", "CW Skim panel", tool("CW Skim"), {.place = LabelPlace::OnFace}),
        control("qmIn", ControlKind::Key, 117.75, -40.43, 14.13, 5.49, "M.IN (quick memo)", "CW CONS", "CW Console panel", tool("CW"), {.place = LabelPlace::OnFace}),
        control("ritKnob", ControlKind::Knob, 142.87, 49.85, 21.98, 21.98, "RIT/XIT", "RIT/XIT", "RIT or XIT offset", a(Act::RitXitOffset)),
        control("rit", ControlKind::Key, 134.23, 29.44, 7.85, 4.71, "RIT", "RIT", "RIT on/off", a(Act::Rit), {.place = LabelPlace::OnFace}),
        control("xit", ControlKind::Key, 143.65, 29.44, 7.85, 4.71, "XIT", "XIT", "XIT on/off", a(Act::Xit), {.place = LabelPlace::OnFace}),
        control("cl", ControlKind::Key, 153.07, 29.44, 7.85, 4.71, "CL", "CL", "Clear RIT and XIT", a(Act::ClearRitXit), {.place = LabelPlace::OnFace}),
        control("multi", ControlKind::Knob, 142.87, 4.32, 21.98, 21.98, "MULTI/CH", "MULTI/CH", "Focused receiver by its tuning step per detent", a(Act::StepTune)),
        control("nbOuter", ControlKind::DualOuter, 167.2, 54.56, 14.91, 14.91, "NB1 ◎ NB2", "NB1 ◎ ANF", "NB level", level("nb")),
        control("nbInner", ControlKind::DualInner, 167.2, 54.56, 8.65, 8.65, "NB1 ◎ NB2", "", "ANF level (Lyra's SNB has no level)", level("anf"), {.place = LabelPlace::None}),
        control("nrOuter", ControlKind::DualOuter, 192.32, 54.56, 14.91, 14.91, "NR1 ◎ NR2", "LMS ◎ NNR FLR", "LMS level", level("lms")),
        control("nrInner", ControlKind::DualInner, 192.32, 54.56, 8.65, 8.65, "NR1 ◎ NR2", "", "NNR mask floor", level("nnrMaskFloorDb"), {.place = LabelPlace::None}),
        control("notchOuter", ControlKind::DualOuter, 167.2, 12.17, 15.7, 15.7, "NOTCH ◎ SQL", "NOTCH ◎ SQL", "Manual notch frequency", a(Act::NotchOffset)),
        control("notchInner", ControlKind::DualInner, 167.2, 12.17, 9.11, 9.11, "NOTCH ◎ SQL", "", "Squelch level", a(Act::Squelch), {.place = LabelPlace::None}),
        control("shiftOuter", ControlKind::DualOuter, 192.32, 12.17, 15.7, 15.7, "HI/SHIFT ◎ LO/WIDTH", "HI/SHIFT ◎ LO/WIDTH", "Filter high edge", a(Act::PassbandHigh)),
        control("shiftInner", ControlKind::DualInner, 192.32, 12.17, 9.11, 9.11, "HI/SHIFT ◎ LO/WIDTH", "", "Filter low edge", a(Act::PassbandLow), {.place = LabelPlace::None}),
        control("afRfOuter", ControlKind::DualOuter, 167.2, -56.91, 15.7, 15.7, "AF ◎ RF", "AF ◎ RF", "RX1 volume", volume(Rx::Main)),
        control("afRfInner", ControlKind::DualInner, 167.2, -56.91, 9.11, 9.11, "AF ◎ RF", "", "LNA gain", a(Act::LnaGain), {.place = LabelPlace::None}),
        control("nb1", ControlKind::Key, 160.14, 34.15, 7.06, 4.32, "NB1", "NB1", "Noise blanker", dsp("nb")),
        control("nb2", ControlKind::Key, 174.27, 34.15, 7.06, 4.32, "NB2", "NB2", "Second blanker (SNB)", dsp("snb")),
        control("nr1", ControlKind::Key, 185.26, 34.15, 7.06, 4.32, "NR1", "NR1", "Noise reduction", dsp("nr")),
        control("nr2", ControlKind::Key, 199.39, 34.15, 7.06, 4.32, "NR2", "NR2", "Neural NR (NNR)", dsp("nnr")),
        control("nch", ControlKind::Key, 160.14, -9.81, 7.06, 4.32, "NCH/SEL", "NCH", "Manual notch on/off", dsp("nf")),
        control("bef", ControlKind::Key, 174.27, -9.81, 7.06, 4.32, "BEF/SEL", "NNR", "NNR model", a(Act::NnrModel), {.hold = settings("noise"), .holdFunction = "Settings > Noise"}),
        control("agc", ControlKind::Key, 185.26, -9.81, 7.06, 4.32, "AGC/SEL", "AGC", "AGC mode", a(Act::AgcMode), {.hold = settings("dsp"), .holdFunction = "Settings > DSP (the radio's AGC screen)"}),
        control("agcOff", ControlKind::Key, 199.39, -9.81, 7.06, 4.32, "AGC OFF", "AGC OFF", "AGC off / back on", a(Act::AgcOff)),
        control("aNch", ControlKind::Key, 160.14, -20.8, 7.06, 4.32, "A.NCH/SEL", "A.NCH", "Auto notch (ANF)", dsp("anf"), {.hold = settings("dsp"), .holdFunction = "Settings > DSP (the radio's auto notch screen)"}),
        control("bc", ControlKind::Key, 174.27, -20.8, 7.06, 4.32, "BC", "AEPF", "AEPF", a(Act::Aepf)),
        control("rxEq", ControlKind::Key, 185.26, -20.8, 7.06, 4.32, "RX EQ/SEL", "RX EQ", "RX EQ panel", tool("RX EQ")),
        control("txEq", ControlKind::Key, 199.39, -20.8, 7.06, 4.32, "TX EQ/SEL", "TX EQ", "TX EQ panel", tool("EQ")),
        control("apf", ControlKind::Key, 185.26, -52.2, 7.06, 4.32, "APF/SEL", "APF", "Audio peak filter", dsp("apf")),
        control("mute", ControlKind::Key, 199.39, -52.2, 7.06, 4.32, "MUTE", "MUTE", "Main receiver mute", mute(Rx::Main)),
        control("subAgc", ControlKind::Key, 217.44, 30.22, 12.56, 3.92, "AGC/SEL (sub)", "A-AGC", "Auto AGC", a(Act::AutoAgc), {.hold = settings("dsp"), .holdFunction = "Settings > DSP (the radio's sub AGC screen)"}),
        control("subAgcOff", ControlKind::Key, 217.44, 20.8, 12.56, 3.92, "AGC OFF (sub)", "AMP", "Amp View panel", tool("Amp")),
        control("subNb1", ControlKind::Key, 217.44, 11.38, 12.56, 3.92, "NB1/SEL (sub)", "NR MD", "NR mode 1-4", a(Act::NrMode), {.hold = settings("noise"), .holdFunction = "Settings > Noise (the radio's NB1 screen)"}),
        control("subNb2", ControlKind::Key, 217.44, 1.96, 12.56, 3.92, "NB2/SEL (sub)", "NPE", "EMNR noise estimator", a(Act::NpeMethod), {.hold = settings("noise"), .holdFunction = "Settings > Noise (the radio's NB2 screen)"}),
        control("subNr1", ControlKind::Key, 217.44, -7.46, 12.56, 3.92, "NR1/SEL (sub)", "LMS", "LMS noise reduction", dsp("lms"), {.hold = settings("noise"), .holdFunction = "Settings > Noise (the radio's NR1 screen)"}),
        control("subNr2", ControlKind::Key, 217.44, -16.88, 12.56, 3.92, "NR2/SEL (sub)", "A-LNA", "Auto LNA", a(Act::AutoLna), {.hold = settings("noise"), .holdFunction = "Settings > Noise (the radio's NR2 screen)"}),
        control("subApf", ControlKind::Key, 217.44, -26.3, 12.56, 3.92, "APF/SEL (sub)", "BAND", "Band menu with GEN slots", a(Act::Band)),
        control("subMute", ControlKind::Key, 217.44, -35.72, 12.56, 3.92, "MUTE (sub)", "MUTE", "Sub receiver mute", mute(Rx::Sub)),
        control("subNotchOuter", ControlKind::DualOuter, 217.44, 46.71, 14.13, 14.13, "NOTCH ◎ SQL (sub)", "NOTCH ◎ AGC", "Manual notch width", a(Act::NotchWidth)),
        control("subNotchInner", ControlKind::DualInner, 217.44, 46.71, 8.2, 8.2, "NOTCH ◎ SQL (sub)", "", "AGC threshold", a(Act::AgcThreshold), {.place = LabelPlace::None}),
        control("subAfOuter", ControlKind::DualOuter, 217.44, -58.48, 14.13, 14.13, "AF ◎ RF (sub)", "AF ◎ BAL", "RX2 volume", volume(Rx::Sub)),
        control("subAfInner", ControlKind::DualInner, 217.44, -58.48, 8.2, 8.2, "AF ◎ RF (sub)", "", "Balance", a(Act::Balance), {.place = LabelPlace::None}),
    };
}

std::vector<Decoration> decorations()
{
    return {
        deco::text("SET", -213.52, 51.97, 1.8),
        deco::text("SEL", -213.52, 41.05, 1.8),
        deco::badge("HL2-990", 0xFFFFFF, BadgeFont::WideSquare, -213, 75, 28, 6),
        deco::text("◀", -30.14, 54.56, 1.6),
        deco::text("◀", -30.14, 42.78, 1.6),
        deco::text("◀", -30.14, 31.01, 1.6),
        deco::text("◀", -30.14, 19.23, 1.6),
        deco::text("◀", -30.14, 7.46, 1.6),
        deco::text("◀", -30.14, -4.32, 1.6),
        deco::text("◀", -30.14, -16.09, 1.6),
        deco::text("▲", -168.54, -41.84, 1.8),
        deco::text("▲", -149.46, -41.84, 1.8),
        deco::text("▲", -130.39, -41.84, 1.8),
        deco::text("▲", -111.31, -41.84, 1.8),
        deco::text("▲", -92.24, -41.84, 1.8),
        deco::text("▲", -73.16, -41.84, 1.8),
        deco::text("▲", -54.09, -41.84, 1.8),
        deco::text("SEL", -167.2, -51.1, 1.6),
        deco::text("SEL", -131.88, -51.1, 1.6),
        deco::text("MAIN", 0.0, 0.39, 2.4),
        deco::text("SUB", 67.51, 0.39, 2.4),
        deco::groupLine(76.14, -15.7, 93.02, -15.7),
        deco::groupLine(107.94, -15.7, 124.81, -15.7),
        deco::text("MEMORY", 100.48, -15.94, 2.2),
        deco::groupLine(76.14, -25.9, 91.06, -25.9),
        deco::groupLine(109.9, -25.9, 124.81, -25.9),
        deco::text("RECORDER", 100.48, -26.14, 2.2),
        deco::groupLine(76.14, -36.11, 89.1, -36.11),
        deco::groupLine(111.86, -36.11, 124.81, -36.11),
        deco::text("QUICK MEMO", 100.48, -36.34, 2.2),
        deco::text("SUB RECEIVER", 217.44, 67.9, 2.6),
        deco::groupLine(-195.46, 83.6, -195.46, -83.6),
        deco::groupLine(129.52, 83.6, 129.52, -83.6),
        deco::led(LED::TxRxMain, 10.2, 71.04),
        deco::led(LED::TxRxSub, 36.89, 71.04),
        deco::text("MAIN BUSY / TX", 10.2, 73.79, 2.1),
        deco::text("SUB BUSY / TX", 36.89, 73.79, 2.1),
    };
}
} // namespace

const Layout &ts990Layout()
{
    static const Layout l = [] {
        Layout l;
        l.id = "ts990";
        l.faceWidth = 460;
        l.faceHeight = 170;
        l.screens = {
            {ScreenID::Main, {-110.29f, 17.27f, 146.79f, 88.7f}, 3.92f, TS990::mainW, TS990::mainH,
             {ScreenView::ScopeAndWaterfall, ScreenView::BarMeterScope, ScreenView::DialScale}},
            {ScreenID::Sub, {23.55f, 35.72f, 50.24f, 58.09f}, 3.14f, TS990::subW, TS990::subH,
             {ScreenView::VirtualDial, ScreenView::DualFrequency, ScreenView::Magnified, ScreenView::Decode}},
        };
        l.controls = controls();
        l.decorations = decorations();
        l.outboardEarWidth = 34;
        return l;
    }();
    return l;
}

} // namespace panel
