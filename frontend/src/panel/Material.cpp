// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "Material.h"

namespace panel {

QString Material::key() const
{
    return QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16|%17")
        .arg(base.name(QColor::HexArgb))
        .arg(metallic).arg(roughness).arg(clearcoat).arg(clearcoatRough).arg(specular)
        .arg(emissive.name()).arg(emissiveIntensity)
        .arg(unlit).arg(blend).arg(opacity).arg(alphaCut)
        .arg(baseTex, normalTex)
        .arg(uvScale.x()).arg(uvScale.y()).arg(castsShadow);
}

Material Material::pbr(const QColor &c, float metallic, float rough, float clearcoat)
{
    Material m;
    m.base = c;
    m.metallic = metallic;
    m.roughness = rough;
    m.clearcoat = clearcoat;
    return m;
}

Material Material::flat(const QColor &c)
{
    Material m;
    m.base = c;
    m.unlit = true;
    m.castsShadow = false;
    return m;
}

} // namespace panel
