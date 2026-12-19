// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "QuickBridge.h"

#include "Textures.h"

#include <QFile>
#include <QImageReader>
#include <cstring>

namespace panel {

PanelGeometry::PanelGeometry(const Mesh &m, QQuick3DObject *parent) : QQuick3DGeometry(parent)
{
    const int stride = 8 * sizeof(float);
    QByteArray v(int(m.pos.size()) * stride, Qt::Uninitialized);
    float *f = reinterpret_cast<float *>(v.data());
    QVector3D lo(1e9f, 1e9f, 1e9f), hi = -lo;
    for (size_t i = 0; i < m.pos.size(); ++i) {
        const QVector3D p = m.pos[i] * 1000;
        lo = QVector3D(std::min(lo.x(), p.x()), std::min(lo.y(), p.y()), std::min(lo.z(), p.z()));
        hi = QVector3D(std::max(hi.x(), p.x()), std::max(hi.y(), p.y()), std::max(hi.z(), p.z()));
        *f++ = p.x(); *f++ = p.y(); *f++ = p.z();
        *f++ = m.nor[i].x(); *f++ = m.nor[i].y(); *f++ = m.nor[i].z();
        // Pictures are stored top row first; Quick 3D samples v from the foot.
        *f++ = m.uv[i].x(); *f++ = m.uv[i].y();
    }
    QByteArray idx(int(m.idx.size() * sizeof(quint32)), Qt::Uninitialized);
    std::memcpy(idx.data(), m.idx.data(), idx.size());
    setVertexData(v);
    setIndexData(idx);
    setStride(stride);
    setBounds(lo, hi);
    setPrimitiveType(PrimitiveType::Triangles);
    addAttribute(Attribute::PositionSemantic, 0, Attribute::F32Type);
    addAttribute(Attribute::NormalSemantic, 3 * sizeof(float), Attribute::F32Type);
    addAttribute(Attribute::TexCoord0Semantic, 6 * sizeof(float), Attribute::F32Type);
    addAttribute(Attribute::IndexSemantic, 0, Attribute::U32Type);
}

void PanelTexture::setImage(const QImage &img)
{
    const QImage rgba = img.format() == QImage::Format_RGBA8888 ? img : img.convertToFormat(QImage::Format_RGBA8888);
    setSize(rgba.size());
    setFormat(Format::RGBA8);
    setHasTransparency(rgba.hasAlphaChannel());
    setTextureData(QByteArray(reinterpret_cast<const char *>(rgba.constBits()), int(rgba.sizeInBytes())));
}

PanelTexture *TextureStore::get(const QString &name)
{
    if (name.isEmpty()) return nullptr;
    if (auto *t = m_textures.value(name)) return t;
    auto *t = new PanelTexture();
    t->setParent(this);
    if (name.startsWith("file:")) {
        QImageReader r(name.mid(5));
        r.setAutoTransform(true);
        QImage img = r.read();
        if (img.isNull()) {
            img = QImage(4, 4, QImage::Format_RGBA8888);
            img.fill(Qt::transparent);
        }
        t->setImage(img);
    } else if (!isLive(name)) {
        t->setImage(textures::image(name));
    } else {
        QImage blank(4, 4, QImage::Format_RGBA8888);
        blank.fill(Qt::black);
        t->setImage(blank);
    }
    m_textures.insert(name, t);
    return t;
}

bool TextureStore::isLive(const QString &name)
{
    return name.startsWith("live:") || name.startsWith("screen:") || name.startsWith("print:");
}

void TextureStore::set(const QString &name, const QImage &img)
{
    auto *t = m_textures.value(name);
    if (!t) {
        t = new PanelTexture();
        t->setParent(this);
        m_textures.insert(name, t);
    }
    t->setImage(img);
}

PartsModel::PartsModel(std::vector<Part> parts, TextureStore *textures, QObject *parent)
    : QAbstractListModel(parent), m_parts(std::move(parts)), m_textures(textures)
{
    m_geometry.resize(m_parts.size());
    m_spin.assign(m_parts.size(), 0);
    m_press.assign(m_parts.size(), 0);
    for (int i = 0; i < int(m_parts.size()); ++i) {
        const QString &tag = m_parts[i].tag;
        if (tag.isEmpty()) continue;
        m_byTag[tag].push_back(i);
        // "cap:<control>", "solid:<control>:off", "band:<control>:lit", "push:<control>:lit" ...
        for (const char *kind : {"cap:", "solid:", "band:", "push:"})
            if (tag.startsWith(QLatin1String(kind))) m_byKey[tag.section(':', 1, 1)].push_back(i);
    }
}

QHash<int, QByteArray> PartsModel::roleNames() const
{
    return {
        {GeometryRole, "mesh"}, {BaseColorRole, "baseColor"}, {MetalnessRole, "metalness"},
        {RoughnessRole, "roughness"}, {ClearcoatRole, "clearcoat"}, {ClearcoatRoughRole, "clearcoatRough"},
        {SpecularRole, "specular"}, {EmissiveRole, "emissive"}, {UnlitRole, "unlit"}, {BlendRole, "blend"},
        {OpacityRole, "partOpacity"}, {AlphaCutRole, "alphaCut"}, {BaseTexRole, "baseTex"}, {NormalTexRole, "normalTex"},
        {UvScaleRole, "uvScale"}, {CastsShadowsRole, "castsShadow"}, {VisibleRole, "partVisible"},
        {PositionRole, "partPosition"}, {SpinRole, "spin"}, {LiveTexRole, "liveTex"},
    };
}

QVariant PartsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= int(m_parts.size())) return {};
    const int i = index.row();
    const Part &p = m_parts[i];
    const Material &m = p.mat;
    switch (role) {
    case GeometryRole: {
        auto &g = const_cast<QPointer<PanelGeometry> &>(m_geometry[i]);
        if (!g) {
            g = new PanelGeometry(p.mesh);
            g->setParent(const_cast<PartsModel *>(this));
        }
        return QVariant::fromValue<QObject *>(g.data());
    }
    case BaseColorRole:
        // A pressed key is shaded as it sinks into its bezel, so the click shows from straight in front.
        // A black cap can't get darker, so it greys a little instead, as one catches the light.
        if (m_press[i] > 0 && m.baseTex.isEmpty()) {
            const float r = m.base.redF(), g = m.base.greenF(), b = m.base.blueF();
            if (0.3f * r + 0.6f * g + 0.1f * b < 0.25f) return QColor::fromRgbF(r + 0.16f, g + 0.16f, b + 0.16f, m.base.alphaF());
            return QColor::fromRgbF(r * 0.55f, g * 0.55f, b * 0.55f, m.base.alphaF());
        }
        return m.base;
    case MetalnessRole: return m.metallic;
    case RoughnessRole: return m.roughness;
    case ClearcoatRole: return m.clearcoat;
    case ClearcoatRoughRole: return m.clearcoatRough;
    case SpecularRole: return m.specular;
    case EmissiveRole:
        // A pressed key with a printed or grained cap lifts a little, as its colour can't shade it.
        if (m_press[i] > 0 && !m.baseTex.isEmpty()) return QVector3D(0.02f, 0.02f, 0.02f);
        return QVector3D(float(m.emissive.redF()), float(m.emissive.greenF()), float(m.emissive.blueF())) * m.emissiveIntensity;
    case UnlitRole: return m.unlit;
    case BlendRole: return m.blend;
    case OpacityRole: return m.opacity;
    case AlphaCutRole: return m.alphaCut;
    case BaseTexRole: return QVariant::fromValue<QObject *>(m_textures->get(m.baseTex));
    case NormalTexRole: return QVariant::fromValue<QObject *>(m_textures->get(m.normalTex));
    case LiveTexRole: return TextureStore::isLive(m.baseTex);
    case UvScaleRole: return m.uvScale;
    case CastsShadowsRole: return m.castsShadow;
    case VisibleRole: return p.visible;
    case PositionRole: return p.pivot * 1000 - QVector3D(0, 0, m_press[i]);
    case SpinRole: return -m_spin[i] * 180 / float(M_PI);
    }
    return {};
}

void PartsModel::setVisible(const QString &tag, bool on)
{
    const auto it = m_byTag.find(tag);
    if (it == m_byTag.end()) return;
    for (int i : *it) {
        if (m_parts[i].visible == on) continue;
        m_parts[i].visible = on;
        emit dataChanged(index(i), index(i), {VisibleRole});
    }
}

void PartsModel::setPressed(const QString &controlId, float depthMm)
{
    const auto it = m_byKey.find(controlId);
    if (it == m_byKey.end()) return;
    for (int i : *it) {
        if (m_press[i] == depthMm) continue;
        m_press[i] = depthMm;
        emit dataChanged(index(i), index(i), {PositionRole, BaseColorRole, EmissiveRole});
    }
}

void PartsModel::setSpin(const QString &controlId, float radians)
{
    const auto it = m_byTag.find("spin:" + controlId);
    if (it == m_byTag.end()) return;
    for (int i : *it) {
        if (std::abs(m_spin[i] - radians) < 1e-4f) continue;
        m_spin[i] = radians;
        emit dataChanged(index(i), index(i), {SpinRole});
    }
}

} // namespace panel
