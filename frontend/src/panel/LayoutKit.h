// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// Helpers for the layout tables: each face's file keeps the shape of its Swift original.

#include "PanelSpec.h"

namespace panel::kit {

using namespace panel::act;
using panel::Rx;

/// The optional parts of a control, by name (C++20 designated initialisers).
struct Opt {
    bool round = false;
    std::optional<LabelPlace> place;
    quint32 plateRgb = 0;
    QString note;
    std::optional<Action> hold;
    QString holdFunction;
    std::optional<QString> sub;
    KeyFinish finish = KeyFinish::Plain;
    quint32 finishRgb = 0;
    std::optional<ScreenSlot> slot;
    std::optional<DualFace> dual;
};

inline Control control(const QString &id, ControlKind kind, float x, float y, float w, float h, const QString &radio,
                       const QString &label, const QString &fn, const Action &action, const Opt &o = {})
{
    Control c;
    c.id = id;
    c.kind = kind;
    c.x = x; c.y = y; c.w = w; c.h = h;
    c.radioLabel = radio;
    c.printedLabel = label;
    c.function = fn;
    c.action = action;
    c.hold = o.hold;
    c.holdFunction = o.holdFunction;
    c.label = o.place.value_or(LabelPlace::Above);
    c.plateRgb = o.plateRgb;
    c.note = o.note;
    c.subLegend = o.sub;
    c.finish = o.finish;
    c.finishRgb = o.finishRgb;
    c.screenSlot = o.slot;
    c.dual = o.dual;
    return c;
}

inline Control softTab(const QString &id, ScreenID screen, TabEdge edge, int index, const QString &radio,
                       const QString &label, const QString &fn, const Action &action, const Opt &o = {})
{
    Control c = control(id, ControlKind::SoftTab, 0, 0, 0, 0, radio, label, fn, action, o);
    c.tabScreen = screen;
    c.tabEdge = edge;
    c.tabIndex = index;
    c.label = LabelPlace::ScreenEdge;
    c.labelScreen = screen;
    return c;
}

inline Rect rect(float x, float y, float w, float h) { return {x, y, w, h}; }

template <class T>
void add(std::vector<T> &to, const std::vector<T> &more) { to.insert(to.end(), more.begin(), more.end()); }

} // namespace panel::kit
