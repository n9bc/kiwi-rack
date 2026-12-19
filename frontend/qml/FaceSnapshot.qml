// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// A single face, lit and framed as the Mac Front End frames one: for checks and screenshots.
import QtQuick
import QtQuick3D

Item {
    id: root
    required property QtObject face
    required property QtObject studio
    width: 1600
    height: 600

    View3D {
        id: view
        anchors.fill: parent
        environment: SceneEnvironment {
            backgroundMode: SceneEnvironment.Color
            clearColor: "#101114"
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
            lightProbe: Texture { textureData: root.studio }
            probeExposure: 0.8
        }

        PerspectiveCamera {
            id: camera
            fieldOfView: 22
            clipNear: 5
            clipFar: 5000
            readonly property real t: Math.tan(fieldOfView / 2 * Math.PI / 180)
            readonly property real aspect: view.width / view.height
            readonly property real d: Math.max(root.face.fitSize.width * 1.02 / 2 / (t * aspect),
                                               root.face.fitSize.height / 2 / t) + 4
            position: Qt.vector3d(0, d * 0.01, d)
            eulerRotation.x: -Math.atan2(d * 0.01, d) * 180 / Math.PI
        }

        // Key light high and left, rim light behind, fill from the right: FrontPanelModel's rig.
        DirectionalLight {
            brightness: 1.4
            eulerRotation: Qt.vector3d(-53, -22, 0)
            castsShadow: true
            shadowMapQuality: Light.ShadowMapQualityHigh
            shadowFactor: 35
        }
        DirectionalLight {
            brightness: 0.6
            eulerRotation: Qt.vector3d(-45, 172, 0)
        }
        PointLight {
            position: Qt.vector3d(450, 350, 250)
            brightness: 0.9
            quadraticFade: 0
            linearFade: 0
        }

        FaceNode { face: root.face }
    }
}
