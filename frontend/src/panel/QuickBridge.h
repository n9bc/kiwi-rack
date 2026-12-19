// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

#include "PanelBuilder.h"

#include <QAbstractListModel>
#include <QHash>
#include <QPointer>
#include <QQuick3DGeometry>
#include <QQuick3DTextureData>
#include <QVector3D>

namespace panel {

/// A mesh for Qt Quick 3D, in millimetres.
class PanelGeometry : public QQuick3DGeometry {
    Q_OBJECT
public:
    explicit PanelGeometry(const Mesh &m, QQuick3DObject *parent = nullptr);
};

/// A picture for Qt Quick 3D, replaceable while shown (the screens and the print layers).
class PanelTexture : public QQuick3DTextureData {
    Q_OBJECT
public:
    explicit PanelTexture(QQuick3DObject *parent = nullptr) : QQuick3DTextureData(parent) {}
    void setImage(const QImage &img);
};

/// Every texture the scene uses, by name: made pictures, files, and live ones set from C++.
class TextureStore : public QObject {
    Q_OBJECT
public:
    explicit TextureStore(QObject *parent = nullptr) : QObject(parent) {}
    PanelTexture *get(const QString &name);
    void set(const QString &name, const QImage &img);
    /// True for the textures C++ keeps replacing (the screens and the print layers). They must not
    /// be mipmapped: the mip levels are made once, from the first picture, and a face drawn small
    /// in the rack shows those levels, so its screens would never change.
    static bool isLive(const QString &name);

private:
    QHash<QString, PanelTexture *> m_textures;
};

/// The drawable parts of one radio (or of the rack frame), for a Repeater3D.
class PartsModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role {
        GeometryRole = Qt::UserRole + 1, BaseColorRole, MetalnessRole, RoughnessRole, ClearcoatRole,
        ClearcoatRoughRole, SpecularRole, EmissiveRole, UnlitRole, BlendRole, OpacityRole, AlphaCutRole,
        BaseTexRole, NormalTexRole, UvScaleRole, CastsShadowsRole, VisibleRole, PositionRole, SpinRole,
        LiveTexRole,
    };

    PartsModel(std::vector<Part> parts, TextureStore *textures, QObject *parent = nullptr);

    int rowCount(const QModelIndex & = {}) const override { return int(m_parts.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// Shows or hides every part whose tag is `tag`.
    void setVisible(const QString &tag, bool on);
    /// Turns a knob's spinning parts, radians clockwise from the top.
    void setSpin(const QString &controlId, float radians);
    /// Pushes a key's cap (and its lamp band) into the panel while it is held, by `depthMm`.
    void setPressed(const QString &controlId, float depthMm);

private:
    std::vector<Part> m_parts;
    std::vector<QPointer<PanelGeometry>> m_geometry;
    std::vector<float> m_spin;
    std::vector<float> m_press;
    /// The parts of each key that move when it is pressed.
    QHash<QString, std::vector<int>> m_byKey;
    QHash<QString, std::vector<int>> m_byTag;
    TextureStore *m_textures;
};

} // namespace panel
