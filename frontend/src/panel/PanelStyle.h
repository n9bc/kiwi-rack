// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

#include "Material.h"

#include <optional>

namespace panel {

/// Round push keys, their names printed above in two lines: the press, then the hold.
struct PushKeys {
    Material cap, lit;
    QColor holdInk;
    /// The size of both names, m.
    float size = 0.004f;
};

enum class FaceFinish { Gloss, BrushedBlack };

/// Every material and colour one face style draws with (PanelStyle.swift and its extensions).
struct PanelStyle {
    Material face, sectionFinish;
    bool faceGrain = false;
    Material frame, handle, screw, jackMetal, knurl, smoothKnob, spunFace, chrome;
    std::optional<Material> dialRing;
    Material hole, key, bezel, rackPlate;
    QColor silk, silkLit;
    std::optional<QColor> activeRing;
    QColor tick;
    std::optional<QColor> knobRing;
    QColor knobIndex = Qt::white;
    bool pointerKnobs = false, turnedKnobs = false;
    std::optional<PushKeys> pushKeys;
    bool softShadows = false;
    std::optional<QColor> hatch;
    QColor ledGreen, ledRed, ledBlue;
    bool keyWell = true;
    FaceFinish faceFinish = FaceFinish::Gloss;

    static const PanelStyle &forID(const QString &id);
    static Material solidKey(quint32 rgb, bool lit);
    /// A plain key that keys the radio, lit: red, while the radio transmits.
    static Material transmitLamp();
    static QColor bandColor(quint32 rgb, bool lit);
    static QColor solidKeyInk() { return gray(0.06); }
    QColor labelInk(bool lit, bool onBand) const;
    PanelStyle withFinish(FaceFinish f) const;
};

} // namespace panel
