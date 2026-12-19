// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// The rack itself: the uprights with their square holes, the beams, the dark inside and any blank
// panels, for an arrangement. Ported from RackModel.buildFrame().

#include "Arrangement.h"
#include "panel/QuickBridge.h"

#include <QObject>

namespace rack {

class RackFrame : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject *parts READ parts NOTIFY partsChanged)

public:
    explicit RackFrame(QObject *parent = nullptr);
    QObject *parts() const { return m_model; }
    void build(const Arrangement &a);

signals:
    void partsChanged();

private:
    panel::TextureStore *m_textures;
    panel::PartsModel *m_model = nullptr;
};

} // namespace rack
