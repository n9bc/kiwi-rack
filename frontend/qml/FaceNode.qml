// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// One radio face: every part of it, from the C++ RadioFace. Scene units are millimetres.
import QtQuick
import QtQuick3D

Node {
    id: root
    required property QtObject face

    Repeater3D {
        model: root.face.parts
        delegate: Model {
            id: part
            required property QtObject mesh
            required property color baseColor
            required property real metalness
            required property real roughness
            required property real clearcoat
            required property real clearcoatRough
            required property real specular
            required property vector3d emissive
            required property bool unlit
            required property bool blend
            required property real partOpacity
            required property real alphaCut
            required property QtObject baseTex
            required property bool liveTex
            required property QtObject normalTex
            required property vector2d uvScale
            required property bool castsShadow
            required property bool partVisible
            required property vector3d partPosition
            required property real spin

            geometry: part.mesh
            visible: partVisible
            position: partPosition
            eulerRotation.z: spin
            castsShadows: castsShadow
            receivesShadows: !unlit
            materials: PrincipledMaterial {
                baseColor: part.baseColor
                metalness: part.metalness
                roughness: part.roughness
                clearcoatAmount: part.clearcoat
                clearcoatRoughnessAmount: part.clearcoatRough
                specularAmount: part.specular
                emissiveFactor: part.emissive
                lighting: part.unlit ? PrincipledMaterial.NoLighting : PrincipledMaterial.FragmentLighting
                alphaMode: part.blend ? PrincipledMaterial.Blend
                         : part.alphaCut > 0 ? PrincipledMaterial.Mask : PrincipledMaterial.Opaque
                alphaCutoff: part.alphaCut
                opacity: part.partOpacity
                cullMode: Material.NoCulling
                baseColorMap: part.baseTex ? baseMap : null
                normalMap: part.normalTex ? normalMap : null
            }
            Texture {
                id: baseMap
                textureData: part.baseTex
                scaleU: part.uvScale.x
                scaleV: part.uvScale.y
                tilingModeHorizontal: Texture.Repeat
                tilingModeVertical: Texture.Repeat
                // Not for the screens and print layers: their mip levels would keep the first picture.
                generateMipmaps: !part.liveTex
                mipFilter: Texture.Linear
            }
            Texture {
                id: normalMap
                textureData: part.normalTex
                scaleU: part.uvScale.x
                scaleV: part.uvScale.y
                tilingModeHorizontal: Texture.Repeat
                tilingModeVertical: Texture.Repeat
            }
        }
    }
}
