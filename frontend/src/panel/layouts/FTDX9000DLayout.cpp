// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The 9000D face: a big black HF transceiver with twin analog meters top left, a frequency LCD over
// a large main dial in the middle, a wide TFT with band keys down both sides at the right, rows of
// dual knobs at the left and a sub-receiver knob row along the bottom. Positions were measured on
// Brent's front photo (1100 x 417 px) for a 530 x 175 mm face. Ported from FTDX9000DLayout.swift.
#include "../LayoutKit.h"
#include "Layouts.h"

namespace panel {
using namespace kit;

namespace {
constexpr float faceW = 530, faceH = 175, k = 530.0f / 1054.0f;

std::pair<float, float> px(float x, float y) { return {(x - 555) * k, (228.5f - y) * k}; }
float pw(float v) { return v * k; }
Rect prect(float x0, float y0, float x1, float y1)
{
    auto [cx, cy] = px((x0 + x1) / 2, (y0 + y1) / 2);
    return {cx, cy, pw(x1 - x0), pw(y1 - y0)};
}

// Key colours: the radio's coloured keys, the whole cap.
constexpr quint32 salmon = 0xE88880, gray = 0xC4C8D4, blue = 0x8FA8E0, green = 0x78D088, txBlue = 0xA8B8EA,
                  magenta = 0xE0457E, orange = 0xE57A22;

Control key(const QString &id, float x, float y, float w, float h, const QString &radio, const QString &label,
            const QString &fn, const Action &action, Opt o = {})
{
    auto [mx, my] = px(x, y);
    if (!o.place)
        o.place = LabelPlace::OnFace;
    return control(id, o.round ? ControlKind::RoundKey : ControlKind::Key, mx, my, w, h, radio, label, fn, action, o);
}

Control knob(const QString &id, float x, float y, float d, const QString &radio, const QString &label,
             const QString &fn, const Action &action)
{
    auto [mx, my] = px(x, y);
    return control(id, ControlKind::Knob, mx, my, d, d, radio, label, fn, action);
}

std::vector<Control> dual(const QString &id, float x, float y, float outer, float inner, const QString &radio,
                          const QString &label, const QString &outerFn, const Action &outerAction,
                          const QString &innerFn, const Action &innerAction)
{
    auto [mx, my] = px(x, y);
    return {control(id + "Outer", ControlKind::DualOuter, mx, my, outer, outer, radio, label, outerFn, outerAction),
            control(id + "Inner", ControlKind::DualInner, mx, my, inner, inner, radio, "", innerFn, innerAction,
                    {.place = LabelPlace::None})};
}

Control fKey(int i, float x, const QString &radio, const QString &label, const QString &fn, const Action &action)
{
    return key(QString("f%1").arg(i + 1), x, 260, 12.5f, 4.4f, radio, label, fn, action,
               {.place = LabelPlace::ScreenEdge, .slot = ScreenSlot{ScreenID::Main, TabEdge::Bottom, i}});
}

template <class... More>
std::vector<Control> cat(std::vector<Control> first, const More &...more)
{
    (add(first, more), ...);
    return first;
}

/// MOX, VOX and DIM beside the meters; POWER under them.
std::vector<Control> leftColumn()
{
    return cat(std::vector<Control>{
        key("mox", 54, 92, 11, 5.5, "MOX", "MOX", "MOX", transmit("mox")),
        key("vox", 54, 115, 11, 5.5, "VOX", "VOX", "VOX", transmit("vox"), {.hold = settings("vox"), .holdFunction = "Settings > VOX"}),
        // Brent asked for 2-TONE with the TX keys (2026-12-10); Lyra has no dimmer.
        key("dim", 54, 138, 11, 5.5, "DIM", "2-TONE", "Two-tone TX test", transmit("twoTone"), {.note = "The radio's DIM; Lyra has no dimmer."}),
        key("ps", 54, 161, 11, 5.5, "(none)", "PS", "PureSignal on/off", txProtection("pureSignal"), {.note = "Added for Lyra: Brent wants PureSignal on every face.", .hold = tool("PureSignal"), .holdFunction = "PureSignal panel"}),
        key("power", 84, 240, 15, 9, "POWER", "POWER", "Start / stop the radio", power(), {.place = LabelPlace::Above}),
    });
}

/// IPO and ANTENNA SELECT keys, TUNE, then two rows of knobs with their small round keys.
std::vector<Control> leftKnobs()
{
    return cat(std::vector<Control>{
        key("ipoA", 80, 197, 11, 5.5, "IPO (A)", "P.AMP", "LNA gain steps", a(Act::Lna), {.note = "IPO bypasses the preamp; Lyra steps the HL2's LNA.", .finish = KeyFinish::Solid, .finishRgb = gray}),
        key("ipoB", 113, 197, 11, 5.5, "IPO (B)", "A-LNA", "Auto LNA", a(Act::AutoLna), {.finish = KeyFinish::Solid, .finishRgb = gray}),
        key("ant1", 145, 197, 10, 5, "ANT 1", "ATT TX", "Attenuate on TX", txProtection("attOnTx")),
        key("ant2", 170, 197, 10, 5, "ANT 2", "SWR P", "SWR protection", txProtection("swrProtect")),
        key("ant3", 195, 197, 10, 5, "ANT 3", "TX LIVE", "Console TX enable", a(Act::TxLive)),
        key("ant4", 221, 197, 10, 5, "ANT 4", "TX-FIL", "TX filter width", a(Act::TxBandwidth)),
        key("antRx", 246, 197, 10, 5, "ANT RX", "INPUT", "RX input", a(Act::Input), {.note = "The HL2 has one antenna; Lyra's RX input is the nearest."}),
        key("tune", 279, 197, 11, 5.5, "TUNE", "TUNE", "Tune carrier for an external tuner", transmit("tune"), {.hold = tool("Tuner"), .holdFunction = "Tuner panel", .finish = KeyFinish::Solid, .finishRgb = salmon}),

        knob("meter", 137, 241, 14, "METER", "STEP TUNE", "Tune the focused VFO by its step", a(Act::StepTune)),
        key("moni", 176, 258, 6, 6, "MONI", "MONI", "Monitor TX audio", a(Act::Monitor), {.round = true, .place = LabelPlace::Above}),
    }, dual("moniPitch", 211, 241, 14, 8.5, "MONI ◎ PITCH", "MONI ◎ APF", "Monitor level", a(Act::MonitorLevel), "APF gain (Lyra's CW pitch lives in Settings)", level("apfGainDb")),
      dual("agcAtt", 277, 241, 14, 8.5, "AGC ◎ ATT", "A-AGC ◎ LNA", "Auto AGC margin", a(Act::AutoAgcMargin), "LNA gain (the HL2 has no attenuator)", a(Act::LnaGain)),
      dual("micProc", 92, 294, 14, 8.5, "MIC ◎ PROC", "MIC ◎ NR-C", "Mic gain", a(Act::MicGain), "NR-C strength (Lyra has no processor level)", level("noiseStrength")),
      dual("voxDelay", 151, 294, 14, 8.5, "VOX ◎ DELAY", "SMOOTH ◎ NNR", "NR-C smoothing", level("noiseSmoothing"), "NNR mask floor", level("nnrMaskFloorDb")),
      dual("speedDelay", 210, 294, 14, 8.5, "SPEED ◎ CW DELAY", "BIN ◎ NR-C FLR", "Binaural depth", level("binDepth"), "NR-C floor", level("noiseFloorDb")),
      dual("nbSql", 268, 294, 14, 8.5, "NB ◎ SQL", "NB ◎ SQL", "Noise blanker level", level("nb"), "Squelch", a(Act::Squelch)),
      std::vector<Control>{
        key("proc", 121, 318, 6, 6, "PROC", "PROC", "TX Combinator panel", tool("Combinator"), {.round = true, .place = LabelPlace::Above, .hold = settings("tx"), .holdFunction = "Settings > TX, mic and speech"}),
        key("keyer", 180, 318, 6, 6, "KEYER", "KEYER", "Settings > CW, keyer and break-in", settings("cw"), {.round = true, .place = LabelPlace::Above}),
        key("bkin", 239, 318, 6, 6, "BK-IN / SPOT", "Z-BEAT", "Zero-beat indicator", a(Act::ZeroBeat), {.round = true, .place = LabelPlace::Above}),
        key("nb", 297, 318, 6, 6, "NB", "NB", "Noise blanker", dsp("nb"), {.round = true, .place = LabelPlace::Above}),
    });
}

/// CONT ◎ DNR and VRF ◎ NTCH with their keys, and the roofing filter column.
std::vector<Control> middle()
{
    return cat(dual("contDnr", 348, 212, 16, 9.5, "CONT ◎ DNR", "LMS ◎ ANF", "LMS level", level("lms"), "Auto notch level", level("anf")),
      dual("vrfNtch", 348, 288, 16, 9.5, "VRF/μ-T ◎ NTCH", "NTCH W ◎ NOTCH", "Manual notch width", a(Act::NotchWidth), "Manual notch frequency", a(Act::NotchOffset)),
      std::vector<Control>{
        key("cont", 326, 244, 7, 4.5, "CONT", "LMS", "LMS noise reduction", dsp("lms")),
        key("dnr", 370, 244, 7, 4.5, "DNR", "NR", "Noise reduction", dsp("nr")),
        key("vrf", 326, 320, 7, 4.5, "VRF/μ-T", "APF", "CW peaking filter", dsp("apf")),
        key("ntch", 370, 320, 7, 4.5, "NTCH", "NOTCH", "Manual notch", dsp("nf")),
        key("r15k", 391, 192, 5.5, 3.4, "15k", "BW", "Filter bandwidth menu", a(Act::Bandwidth), {.place = LabelPlace::Above}),
        key("r6k", 391, 208, 5.5, 3.4, "6k", "BW LK", "Bandwidth lock", a(Act::BandwidthLock), {.place = LabelPlace::Above}),
        key("r3k", 391, 224, 5.5, 3.4, "3k", "SNB", "Spectral noise blanker", dsp("snb"), {.place = LabelPlace::Above}),
        key("rAuto", 391, 240, 5.5, 3.4, "AUTO", "BIN", "Binaural audio", dsp("bin"), {.place = LabelPlace::Above}),
        key("rflt", 391, 266, 5.5, 9, "R.FLT", "NNR", "Neural noise reduction model", a(Act::NnrModel), {.place = LabelPlace::Above}),
        key("dnf", 391, 314, 5.5, 9, "DNF", "ANF", "Auto notch", dsp("anf"), {.place = LabelPlace::Above}),
    });
}

/// VFO A/B, the mode keys, QMB, the keys round the main dial, and the dial.
std::vector<Control> modeAndDial()
{
    return cat(std::vector<Control>{
        key("vfoA", 422, 202, 13, 5.5, "A", "A", "Focus VFO A", focus(Rx::Main), {.finish = KeyFinish::Solid, .finishRgb = salmon}),
        key("vfoB", 460, 202, 13, 5.5, "B", "B", "Focus VFO B", focus(Rx::Sub), {.finish = KeyFinish::Solid, .finishRgb = gray}),
        key("lsb", 431, 220, 10.5, 5.5, "LSB", "LSB", "Mode LSB", modePair("lsb", "lsb")),
        key("usb", 431, 238, 10.5, 5.5, "USB", "USB", "Mode USB", modePair("usb", "usb")),
        key("cw", 428, 255, 10.5, 5.5, "CW", "CW", "Mode CWU, again for CWL", modePair("cwu", "cwl")),
        key("am", 428, 272, 10.5, 5.5, "AM", "AM", "Mode AM, again for SAM", modePair("am", "sam"), {.hold = modePair("dsb", "dsb"), .holdFunction = "Mode DSB"}),
        key("fm", 431, 289, 10.5, 5.5, "FM", "FM", "Mode FM", modePair("fm", "fm")),
        key("rtty", 434, 306, 10.5, 5.5, "RTTY", "DIGL", "Mode DIGL", modePair("digl", "digl")),
        key("pkt", 441, 322, 10.5, 5.5, "PKT", "DIGU", "Mode DIGU", modePair("digu", "digu")),
        key("sto", 469, 224, 11, 5.5, "QMB STO", "GEN 1", "GEN slot 1", genSlot(1), {.note = "Lyra has no quick memory bank; GEN slots are its stored frequencies.", .finish = KeyFinish::Solid, .finishRgb = blue}),
        key("rcl", 467, 242, 11, 5.5, "QMB RCL", "GEN 2", "GEN slot 2", genSlot(2), {.finish = KeyFinish::Solid, .finishRgb = blue}),
        key("nar", 466, 263, 11, 5.5, "NAR", "FIL", "Next filter preset", filterCycle(Rx::Main)),
        key("split", 469, 282, 11, 5.5, "SPLIT", "SPLIT", "Split", a(Act::Split)),
        key("txw", 475, 302, 11, 5.5, "TXW", "DUAL-W", "Sub receiver on", a(Act::DualWatch), {.note = "TXW listens on the TX frequency; Lyra's dual watch is the nearest."}),
        key("cs", 490, 323, 11, 5, "CS", "TOOLS", "Tools menu", a(Act::ToolsMenu)),
        key("rxA", 487, 186, 15, 4.5, "RX (A)", "RX", "Main receiver on", receiverOn(Rx::Main), {.finish = KeyFinish::Solid, .finishRgb = green}),
        key("txA", 669, 186, 15, 4.5, "TX (A)", "TX", "Transmit on Main", txOn(false), {.finish = KeyFinish::Solid, .finishRgb = txBlue}),
        key("fast", 669, 203, 10, 5, "FAST", "STEP", "Wheel step", a(Act::WheelStep)),
        key("lock", 699, 203, 10, 5, "LOCK", "LOCK", "VFO lock", a(Act::VfoLock)),
        key("aToB", 689, 224, 11, 5.5, "A►B", "A►B", "Copy A to B", a(Act::CopyAToB)),
        key("bToA", 691, 243, 11, 5.5, "B►A", "B►A", "Copy B to A", a(Act::CopyBToA)),
        key("swap", 691, 262, 11, 5.5, "A↔B", "A↔B", "Swap A and B", a(Act::SwapAB)),
        key("vm", 688, 281, 11, 5.5, "V/M", "CTUN", "Click-tune", a(Act::Ctun), {.note = "Lyra has no memory channels; V/M is click-tune."}),
        key("mToA", 683, 300, 11, 5.5, "M►A", "UP", "Focused VFO up 1 MHz", megahertz(true)),
        key("aToM", 675, 319, 11, 5.5, "A►M", "DOWN", "Focused VFO down 1 MHz", megahertz(false)),
        control("vfo", ControlKind::Vfo, px(576, 266).first, px(576, 266).second, 64, 64, "Main dial (VFO-A)", "",
                "Tune VFO A", tuneReceiver(Rx::Main), {.place = LabelPlace::None}),
    });
}

/// Band keys down both sides of the TFT, and F1-F7 and DISP under it.
std::vector<Control> tftKeys()
{
    const float ys[] = {95, 114, 134, 154, 174, 194, 213, 233};
    const QStringList left[] = {{"1.8", "160"}, {"3.5", "80"}, {"5", "60"}, {"7", "40"},
                                {"10", "30"}, {"14", "20"}, {"18", "17"}, {"21", "15"}};
    std::vector<Control> out;
    for (int i = 0; i < 8; ++i) {
        const auto &b = left[i];
        out.push_back(key("band" + b[1], 726, ys[i], 11, 5.5f, b[0], b[0], b[1] + " m band", selectBand(b[1])));
    }
    return cat(out, std::vector<Control>{
            key("band12", 1055, ys[0], 11, 5.5, "24.5", "24.5", "12 m band", selectBand("12")),
            key("band10", 1055, ys[1], 11, 5.5, "28", "28", "10 m band", selectBand("10")),
            key("band6", 1055, ys[2], 11, 5.5, "50", "50", "6 m band", selectBand("6")),
            key("trv", 1055, ys[3], 11, 5.5, "TRV", "WWV", "Time station cycle", a(Act::TimeStation), {.note = "Lyra has no transverter key."}),
            key("gen", 1055, ys[4], 11, 5.5, "GEN", "GEN 3", "GEN slot 3", genSlot(3)),
            key("ent", 1055, ys[5], 11, 5.5, "ENT", "BAND", "Band menu with GEN slots", a(Act::Band)),
            key("vb", 1055, ys[6], 11, 5.5, "V-B", "EXIT", "Close what a menu key opened", a(Act::Exit)),
            key("menu", 1055, ys[7], 11, 5.5, "MENU", "MENU", "Settings window", settings()),
            fKey(0, 764, "F1", "ZOOM", "Spectrum zoom", a(Act::Zoom)),
            fKey(1, 800, "F2", "dB SPAN", "dB span menu", a(Act::DbSpan)),
            fKey(2, 836, "F3", "AVG", "Spectrum averaging", a(Act::Averaging)),
            fKey(3, 872, "F4", "PEAK", "Peak hold menu", a(Act::PeakHold)),
            fKey(4, 908, "F5", "SPOTS", "Spot labels", a(Act::Spots)),
            fKey(5, 944, "F6", "PLAN", "Band plan", a(Act::BandPlan)),
            fKey(6, 980, "F7", "WF SPD", "Waterfall speed", a(Act::WaterfallSpeed)),
            fKey(7, 1016, "DISP", "DISPLAY", "Main screen view: scope and waterfall, scope, waterfall, world time, world cities", screenView(ScreenID::Main)),
    });
}

/// AF ◎ RF and SHIFT ◎ WIDTH under the TFT, CLAR ◎ VFO-B and its keys.
std::vector<Control> rightKnobs()
{
    return cat(dual("afRf", 766, 323, 33, 22, "AF GAIN ◎ RF GAIN", "AF GAIN ◎ AGC-T", "AGC threshold (Lyra's RF gain)", a(Act::AgcThreshold), "VFO A volume", volume(Rx::Main)),
      dual("shiftWidth", 870, 323, 33, 22, "SHIFT ◎ WIDTH", "PBT LOW ◎ HIGH", "Filter low edge", a(Act::PassbandLow), "Filter high edge", a(Act::PassbandHigh)),
      dual("clarVfoB", 993, 326, 33, 25, "CLAR ◎ VFO-B", "CLAR ◎ VFO-B", "RIT or XIT offset", a(Act::RitXitOffset), "Tune VFO B", tuneReceiver(Rx::Sub)),
      std::vector<Control>{
        key("pback", 807, 372, 10, 5, "P.BACK", "REC", "RX recorder", a(Act::Recording)),
        key("afl", 830, 372, 8, 4.5, "AFL", "AEPF", "Audio peaking filter (AEPF)", a(Act::Aepf)),
        key("acm", 910, 372, 10, 5, "ACM", "NR MODE", "Noise reduction mode", a(Act::NrMode)),
        key("rxB", 934, 278, 14, 4.5, "RX (B)", "RX", "Sub receiver on", receiverOn(Rx::Sub), {.finish = KeyFinish::Solid, .finishRgb = green}),
        key("txB", 1052, 278, 14, 4.5, "TX (B)", "TX", "Transmit on Sub", txOn(true), {.finish = KeyFinish::Solid, .finishRgb = magenta}),
        key("clarRx", 934, 296, 9, 5, "CLAR RX", "RIT", "RIT on/off", a(Act::Rit)),
        key("bandMhz", 932, 318, 9, 5, "BAND/MHz", "T.STEP", "Tuning step", a(Act::TuningStep)),
        key("bDisp", 932, 345, 9, 5, "B-DISP OFF", "B-DISP", "VFO B's readout on/off", screenView(ScreenID::Sub)),
        key("mchGrp", 939, 372, 9, 5, "MCH/GRP", "EXACT", "Exact tuning (round to the step)", a(Act::ExactTuning)),
        key("clarTx", 1055, 298, 9, 5, "CLAR TX", "XIT", "XIT on/off", a(Act::Xit)),
        key("bMode", 1057, 320, 9, 5, "B-MODE", "B FIL", "Next VFO B filter preset", filterCycle(Rx::Sub)),
        key("clear", 1057, 345, 9, 5, "CLEAR", "CLEAR", "Clear RIT and XIT", a(Act::ClearRitXit)),
        key("ab", 1045, 372, 11, 4.5, "A/B", "MAIN RX", "Back to VFO A alone", a(Act::MainRxOnly)),
    });
}

/// The sub-receiver row along the bottom: its knobs act on the focused receiver, as Lyra's DSP does.
std::vector<Control> subRow()
{
    return cat(dual("bAgcAtt", 117, 364, 12, 7, "AGC ◎ ATT (B)", "A-AGC ◎ LNA", "Auto AGC margin", a(Act::AutoAgcMargin), "LNA gain", a(Act::LnaGain)),
      dual("bVrfNtch", 176, 364, 12, 7, "VRF ◎ NTCH (B)", "NTCH W ◎ NOTCH", "Manual notch width", a(Act::NotchWidth), "Manual notch frequency", a(Act::NotchOffset)),
      dual("bNbSql", 237, 364, 12, 7, "NB ◎ SQL (B)", "NB ◎ SQL", "Noise blanker level", level("nb"), "Squelch", a(Act::Squelch)),
      dual("bShiftWidth", 297, 364, 12, 7, "SHIFT ◎ WIDTH (B)", "PBT LOW ◎ HIGH", "Filter low edge", a(Act::PassbandLow), "Filter high edge", a(Act::PassbandHigh)),
      dual("bContDnr", 356, 364, 12, 7, "CONT ◎ DNR (B)", "LMS ◎ ANF", "LMS level", level("lms"), "Auto notch level", level("anf")),
      dual("bAfRf", 437, 364, 12, 7, "AF GAIN ◎ RF GAIN (B)", "BAL ◎ SUB AF", "Main / sub balance", a(Act::Balance), "VFO B volume", volume(Rx::Sub)),
      dual("rfPwrBias", 504, 364, 12, 7, "RF PWR ◎ BIAS", "DRIVE ◎ TUNE PWR", "TX drive", a(Act::Drive), "Tune power", a(Act::TunePower)),
      std::vector<Control>{
        key("bFlt", 88, 370, 4.5, 7, "FLT (B)", "AGC", "AGC mode", a(Act::AgcMode), {.place = LabelPlace::Above}),
        key("bVrf", 146, 370, 4.5, 7, "VRF (B)", "MUTE B", "Mute VFO B", mute(Rx::Sub), {.place = LabelPlace::Above}),
        key("bNtch", 207, 370, 4.5, 7, "NTCH (B)", "NNR", "Neural noise reduction", dsp("nnr"), {.place = LabelPlace::Above}),
        key("bNb", 267, 370, 4.5, 7, "NB (B)", "NR CAP", "NR-C noise capture", a(Act::NoiseCapture), {.place = LabelPlace::Above}),
        key("bCont", 327, 370, 4.5, 7, "CONT (B)", "NR-C", "Apply NR-C profile", a(Act::NoiseApply), {.place = LabelPlace::Above}),
        key("bDnr", 388, 372, 4.5, 7, "DNR (B)", "SQ", "Squelch on/off", dsp("sq"), {.place = LabelPlace::Above}),
        key("bDnf", 408, 372, 4.5, 7, "DNF (B)", "AUTO AGC", "Auto AGC", a(Act::AutoAgc), {.place = LabelPlace::Above}),
        key("bAfl", 467, 372, 4.5, 7, "AFL (B)", "AGC OFF", "AGC off", a(Act::AgcOff), {.place = LabelPlace::Above}),
        key("classA", 537, 372, 4.5, 7, "CLASS-A", "PA", "PA on/off", txProtection("pa"),
            {.place = LabelPlace::Above, .finish = KeyFinish::Solid, .finishRgb = orange}),
    });
}
} // namespace

const Layout &ftdx9000dLayout()
{
    static const Layout l = [] {
        Layout l;
        l.id = "panel9000d";
        l.faceWidth = faceW;
        l.faceHeight = faceH;
        l.screens = {
            {ScreenID::Main, prect(744, 78, 1037, 242), 2.4f, FTDX9000D::mainW, FTDX9000D::mainH,
             {ScreenView::ScopeAndWaterfall, ScreenView::ScopeOnly, ScreenView::WaterfallOnly, ScreenView::WorldTime,
              ScreenView::WorldList}},
            {ScreenID::Sub, prect(452, 68, 694, 149), 2.6f, FTDX9000D::subW, FTDX9000D::subH,
             {ScreenView::DualFrequency, ScreenView::MainFrequency}},
            {ScreenID::Meters, prect(79, 79, 433, 150), 2.6f, FTDX9000D::meterW, FTDX9000D::meterH, {ScreenView::Meters}},
        };
        for (auto part : {leftColumn(), leftKnobs(), middle(), modeAndDial(), tftKeys(), rightKnobs(), subRow()})
            add(l.controls, part);
        const Rect badge = prect(80, 58, 156, 70);
        auto [hx, hy] = px(270, 168);
        auto [ax, ay] = px(197, 186);
        auto [mx, my] = px(436, 186);
        auto [qx, qy] = px(510, 207);
        auto [l1x, l1y] = px(486, 159);
        auto [l2x, l2y] = px(549, 159);
        auto [t1x, t1y] = px(486, 165);
        auto [t2x, t2y] = px(549, 165);
        auto [bx, by] = px(392, 343);
        l.decorations = {
            deco::badge("HL2-9000D", 0xFFFFFF, BadgeFont::WideSquare, badge.x, badge.y, badge.w, badge.h),
            deco::text("HF TRANSCEIVER", hx, hy, 1.8f),
            deco::text("TX · RX INPUT", ax, ay, 1.7f),
            deco::text("MODE", mx, my, 2),
            deco::text("GEN", qx, qy, 1.7f),
            deco::text("B", bx, by, 2.4f),
            deco::led(LED::TxRxMain, l1x, l1y),
            deco::text("A  TX/RX", t1x, t1y, 1.5f),
            deco::led(LED::TxRxSub, l2x, l2y),
            deco::text("B  TX/RX", t2x, t2y, 1.5f),
        };
        l.outboardEarWidth = 34;
        return l;
    }();
    return l;
}

} // namespace panel
