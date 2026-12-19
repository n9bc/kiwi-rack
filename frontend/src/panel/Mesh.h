// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

#include <QMatrix4x4>
#include <QVector2D>
#include <QVector3D>
#include <vector>

// Triangle meshes for the faces, built the way the Mac Front End's RealityKit scene builds them
// (generateBox, generateCylinder, lathe, arch, frame and merged boxes). Units are metres; the
// scene shows them in millimetres. Every generator is centred on its origin like RealityKit's.
namespace panel {

struct Mesh {
    std::vector<QVector3D> pos, nor;
    std::vector<QVector2D> uv;
    std::vector<quint32> idx;

    bool empty() const { return idx.empty(); }
    /// Appends `m` moved by `t` (normals by its rotation).
    void append(const Mesh &m, const QMatrix4x4 &t = QMatrix4x4());
    /// The bounding box, after the fact.
    void bounds(QVector3D &lo, QVector3D &hi) const;
};

/// An oriented box: centre, right-handed axes and half extents along them.
struct PanelBox {
    QVector3D c, x, y, z, h;
};

namespace mesh {
/// A box with rounded edges, `corner` the edge radius (RealityKit's generateBox).
Mesh box(float w, float h, float d, float corner = 0);
/// A cylinder about Y, centred (RealityKit's generateCylinder).
Mesh cylinder(float height, float radius, int sides = 64);
Mesh sphere(float radius, int rings = 16, int sides = 24);
/// A plane in XY facing +Z (generatePlane(width:height:)).
Mesh plane(float w, float h);
/// A plane in XZ facing +Y (generatePlane(width:depth:)).
Mesh planeXZ(float w, float d);
/// Many boxes in one mesh.
Mesh boxes(const std::vector<PanelBox> &b);
/// A turned part: `profile` (radius, height) spun about Y; uv laid flat from above.
Mesh lathe(const std::vector<QVector2D> &profile, float radius, int sides = 72);
/// A bar along Z from z0 to z1, its top arched by `bulge` (the pointer knob's bar).
Mesh arch(float w, float z0, float z1, float base, float top, float bulge);
/// A rectangular half-round frame, `t` wide and `z` high.
Mesh frame(float w, float h, float t, float z);
/// Ridges round a knob's rim.
Mesh ridges(int count, float radius, float from, float height, float size);
Mesh scallop(float r, float depth, int count, float y0, float y1);
Mesh scallopLip(float r, float depth, int count, float inner, float y0, float y1);
Mesh bowl(float r);
/// The compact radio's front plate and bevelled rim.
void plates(float w, float h, float rTop, float rBot, float bevel, Mesh &face, Mesh &rim);
Mesh lid(float w, float h, float r, float rise);
/// A knob's 48-sided prism, for picking only.
} // namespace mesh

/// Rotation of a knob's pivot: its Y axis out of the panel (+90 degrees about X).
QMatrix4x4 pivotAt(float x, float y, float z = 0);

} // namespace panel
