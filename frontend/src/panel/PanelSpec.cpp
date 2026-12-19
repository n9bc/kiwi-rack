// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "PanelSpec.h"

#include <algorithm>

namespace panel {

QString viewTitle(ScreenView v)
{
    switch (v) {
    case ScreenView::ScopeAndWaterfall: return "SPEC+WF";
    case ScreenView::ScopeOnly: return "SPEC";
    case ScreenView::WaterfallOnly: return "WF";
    case ScreenView::WorldTime: return "WORLD";
    case ScreenView::WorldList: return "CITIES";
    case ScreenView::Passband: return "PASSBAND";
    case ScreenView::Meters: return "METERS";
    case ScreenView::BarMeterScope: return "BAR METER";
    case ScreenView::DialScale: return "DIAL";
    case ScreenView::DualFrequency: return "DUAL";
    case ScreenView::MainFrequency: return "VFO A";
    case ScreenView::VirtualDial: return "V.DIAL";
    case ScreenView::Magnified: return "LARGE";
    case ScreenView::Decode: return "DECODE";
    case ScreenView::AudioScope: return "AUDIO";
    case ScreenView::BarMultiMeter: return "METER";
    }
    return {};
}

namespace deco {
Decoration text(const QString &s, float x, float y, float size)
{
    Decoration d; d.kind = Decoration::Text; d.text = s; d.x = x; d.y = y; d.size = size; return d;
}
Decoration groupLine(float x0, float y0, float x1, float y1)
{
    Decoration d; d.kind = Decoration::GroupLine; d.x = x0; d.y = y0; d.x1 = x1; d.y1 = y1; return d;
}
Decoration jack(float x, float y, float r, float hole)
{
    Decoration d; d.kind = Decoration::Jack; d.x = x; d.y = y; d.w = r; d.x1 = hole; return d;
}
Decoration micConnector(float x, float y, float r)
{
    Decoration d; d.kind = Decoration::MicConnector; d.x = x; d.y = y; d.w = r; return d;
}
Decoration slot(float x, float y, float w, float h)
{
    Decoration d; d.kind = Decoration::Slot; d.x = x; d.y = y; d.w = w; d.h = h; return d;
}
Decoration led(LED l, float x, float y)
{
    Decoration d; d.kind = Decoration::Led; d.led = l; d.x = x; d.y = y; return d;
}
Decoration lamp(LED l, float x, float y, float r)
{
    Decoration d; d.kind = Decoration::Lamp; d.led = l; d.x = x; d.y = y; d.w = r; return d;
}
Decoration chromeFrame(float x, float y, float w, float h, float width, float height)
{
    Decoration d; d.kind = Decoration::ChromeFrame; d.x = x; d.y = y; d.w = w; d.h = h; d.x1 = width; d.y1 = height;
    return d;
}
Decoration cabinet(float x, float y, float w, float h, float lid)
{
    Decoration d; d.kind = Decoration::Cabinet; d.x = x; d.y = y; d.w = w; d.h = h; d.x1 = lid; return d;
}
Decoration screenGlow(float x, float y, float w, float h)
{
    Decoration d; d.kind = Decoration::ScreenGlow; d.x = x; d.y = y; d.w = w; d.h = h; return d;
}
Decoration nameplate(float x, float y, float w, float h)
{
    Decoration d; d.kind = Decoration::Nameplate; d.x = x; d.y = y; d.w = w; d.h = h; return d;
}
Decoration print(const QString &s, float x, float y, float w, float h)
{
    Decoration d; d.kind = Decoration::Print; d.text = s; d.x = x; d.y = y; d.w = w; d.h = h; return d;
}
Decoration symbol(const QString &name, float x, float y, float h)
{
    Decoration d; d.kind = Decoration::Symbol; d.text = name; d.x = x; d.y = y; d.h = h; return d;
}
Decoration hatched(float x, float y, float w, float h)
{
    Decoration d; d.kind = Decoration::Hatched; d.x = x; d.y = y; d.w = w; d.h = h; return d;
}
Decoration badge(const QString &s, quint32 rgb, BadgeFont f, float x, float y, float w, float h)
{
    Decoration d; d.kind = Decoration::Badge; d.text = s; d.rgb = rgb; d.font = f; d.x = x; d.y = y; d.w = w; d.h = h;
    return d;
}
} // namespace deco

const Control *Layout::control(const QString &id) const
{
    for (const auto &c : controls)
        if (c.id == id) return &c;
    return nullptr;
}

const ScreenSpec *Layout::screen(ScreenID id) const
{
    for (const auto &s : screens)
        if (s.id == id) return &s;
    return nullptr;
}

std::vector<const Control *> Layout::softTabs(ScreenID screen, TabEdge edge) const
{
    std::vector<std::pair<int, const Control *>> v;
    for (const auto &c : controls) {
        if (c.kind == ControlKind::SoftTab && c.tabScreen == screen && c.tabEdge == edge) v.push_back({c.tabIndex, &c});
        else if (c.screenSlot && c.screenSlot->screen == screen && c.screenSlot->edge == edge)
            v.push_back({c.screenSlot->index, &c});
    }
    std::stable_sort(v.begin(), v.end(), [](auto &a, auto &b) { return a.first < b.first; });
    std::vector<const Control *> out;
    for (auto &p : v) out.push_back(p.second);
    return out;
}

namespace catalog {
const std::vector<StyleEntry> &all()
{
    // Printed for a Kiwi; kept for the life of the program.
    auto kiwi = [](const Layout &l) { return new Layout(kiwiLabelled(l)); };
    static const std::vector<StyleEntry> v = {
        {"blackTouch", "7760", kiwi(blackTouchLayout()), MeterStyle::AnalogMultiScale},
        {"ts990", "990", kiwi(ts990Layout()), MeterStyle::AnalogMultiScale},
        {"panel7851", "7851", kiwi(ic7851Layout()), MeterStyle::Bars},
        {"panel9000d", "9000D", kiwi(ftdx9000dLayout()), MeterStyle::AnalogMultiScale},
        {"walnut5000", "HL2 Robyn", kiwi(walnutLayout()), MeterStyle::AnalogMultiScale},
        {"compactBlue", "HL2-DUO", kiwi(compactLayout()), MeterStyle::Bars},
    };
    return v;
}

const StyleEntry &entry(const QString &id)
{
    for (const auto &e : all())
        if (e.id == id) return e;
    return all().front();
}
} // namespace catalog

} // namespace panel
