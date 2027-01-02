// The scene of one exercise: the Qt Quick 3D counterpart of
// ExercisePlayerView.swift. Drag to turn, pinch or scroll to zoom, tap a
// muscle to show only that one.
import QtQuick
import QtQuick3D
import TalktoFit

Item {
    id: root

    property alias player: player
    property bool interactive: true
    // RealityKit's lights are in lux and it adds its own image based light.
    // These numbers were fitted so the Qt frames match the Swift ones (see
    // README): brightness = lux * lightScale, plus a grey ambient, ACES.
    property var look: ({})
    readonly property real lightScale: look.lightScale ?? 0.0007
    readonly property real ambient: look.ambient ?? 0.3
    readonly property real emissiveScale: look.emissiveScale ?? 1.0
    readonly property string tonemap: look.tonemap ?? "aces"
    readonly property real equipmentGlow: look.equipmentGlow ?? 0.13
    readonly property real equipmentLift: look.equipmentLift ?? 0.01
    readonly property real waterOpacity: look.waterOpacity ?? 0.35
    readonly property real waterWhite: look.waterWhite ?? 0.85
    // RealityKit blends the muscle paint in linear light, Qt Quick 3D in
    // sRGB, which paints it darker and redder. A lower opacity evens it out.
    readonly property real muscleOpacity: look.muscleOpacity ?? 0.55
    // The same for the mark of a mistake; green shifts more than red.
    readonly property real guideOpacity: look.guideOpacity ?? (player.showingGood ? 0.5 : 0.7)
    // Only the backdrop, for measuring what is drawn over it.
    readonly property bool backdropOnly: look.backdropOnly ?? false

    function linear(c) {
        function f(v) { return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) }
        return Qt.vector3d(f(c.r), f(c.g), f(c.b))
    }

    ExercisePlayer {
        id: player
        objectName: "player"
        viewSize: Qt.size(root.width, root.height)
    }

    View3D {
        id: view
        anchors.fill: parent
        environment: SceneEnvironment {
            backgroundMode: SceneEnvironment.Color
            clearColor: player.backdropEdge
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
            tonemapMode: root.tonemap === "aces" ? SceneEnvironment.TonemapModeAces
                       : root.tonemap === "filmic" ? SceneEnvironment.TonemapModeFilmic
                       : root.tonemap === "hejl" ? SceneEnvironment.TonemapModeHejlDawson
                       : root.tonemap === "none" ? SceneEnvironment.TonemapModeNone
                       : SceneEnvironment.TonemapModeLinear
        }

        // Six degrees, from far away: almost no perspective, like the Swift player.
        camera: camera
        PerspectiveCamera {
            id: camera
            fieldOfView: 6
            clipNear: 5
            clipFar: 200
            function aim() {
                camera.position = player.cameraPosition
                camera.lookAt(player.cameraTarget)
            }
            Component.onCompleted: aim()

            // The backdrop: one unlit panel 90 m in front of the camera, a bit
            // larger than the view, so it blends with the scene in linear light.
            Model {
                readonly property real h: 2 * 90 * Math.tan(Math.PI / 60) * 1.01
                source: "#Rectangle"
                position: Qt.vector3d(0, 0, -90)
                scale: Qt.vector3d(h * root.width / root.height / 100, h / 100, 1)
                materials: CustomMaterial {
                    shadingMode: CustomMaterial.Unshaded
                    vertexShader: "qrc:/shaders/flat.vert"
                    fragmentShader: "qrc:/shaders/backdrop.frag"
                    property TextureInput picture: TextureInput {
                        texture: Texture { textureData: StudioTexture { player: player; kind: StudioTexture.Backdrop } }
                    }
                }
            }
            Connections {
                target: player
                function onCameraChanged() { camera.aim() }
            }
        }

        // Three lights fixed in the world, as in ExercisePlayerView.setLighting.
        Repeater3D {
            model: [
                { from: Qt.vector3d(-2.5, 5, 3.5), intensity: 1640, rim: false },
                { from: Qt.vector3d(2, 2, -3), intensity: 1450, rim: true },
                { from: Qt.vector3d(1, 0, 2), intensity: 410, rim: false },
            ]
            delegate: DirectionalLight {
                required property var modelData
                required property int index
                position: modelData.from
                color: modelData.rim ? player.rimColor : "white"
                brightness: modelData.intensity * root.lightScale
                ambientColor: index === 0 ? Qt.rgba(root.ambient, root.ambient, root.ambient, 1) : "black"
                // Shines from `from` towards the origin.
                rotation: Quaternion.lookAt(modelData.from, Qt.vector3d(0, 0, 0), Qt.vector3d(0, 0, -1), Qt.vector3d(0, 1, 0))
            }
        }

        Texture {
            id: skinTexture
            source: player.skin
            generateMipmaps: true
            mipFilter: Texture.Linear
        }
        Texture {
            id: fade
            textureData: StudioTexture { player: player; kind: StudioTexture.Fade }
            tilingModeHorizontal: Texture.ClampToEdge
            tilingModeVertical: Texture.ClampToEdge
            mipFilter: Texture.None
        }

        // Soft spots under the feet: a 2.5 m square on the floor. A pool has
        // its water instead.
        Model {
            visible: !root.backdropOnly && !player.hasWater
            source: "#Rectangle"
            scale: Qt.vector3d(0.025, 0.025, 0.025)
            eulerRotation.x: -90
            // Row 0 of the picture is z = -1.25, behind the body.
            materials: CustomMaterial {
                shadingMode: CustomMaterial.Unshaded
                vertexShader: "qrc:/shaders/flat.vert"
                fragmentShader: "qrc:/shaders/shadow.frag"
                sourceBlend: CustomMaterial.SrcAlpha
                destinationBlend: CustomMaterial.OneMinusSrcAlpha
                depthDrawMode: Material.NeverDepthDraw
                property TextureInput spots: TextureInput {
                    texture: Texture { textureData: StudioTexture { player: player; kind: StudioTexture.Shadow } }
                }
            }
        }

        // The surface of a pool: see-through, so the body shows above and below.
        Model {
            visible: player.hasWater && !root.backdropOnly
            source: "#Rectangle"
            y: player.waterHeight
            scale: Qt.vector3d(0.016, 0.033, 1)
            eulerRotation.x: -90
            materials: PrincipledMaterial {
                baseColor: Qt.rgba(0.29 + 0.71 * root.waterWhite, 0.64 + 0.36 * root.waterWhite, 0.85 + 0.15 * root.waterWhite, 1)
                roughness: 0.15
                opacity: root.waterOpacity
                cullMode: Material.NoCulling
            }
        }

        // Weights, benches and machines: meshes that stand still or move.
        Component {
            id: equipmentPaint
            PrincipledMaterial {
                property color tint
                baseColor: tint
                emissiveFactor: root.linear(tint).times(root.equipmentGlow * root.emissiveScale).plus(Qt.vector3d(root.equipmentLift, root.equipmentLift, root.equipmentLift))
                roughness: 0.72
                cullMode: Material.NoCulling
            }
        }
        Repeater3D {
            model: root.backdropOnly ? [] : player.equipment
            delegate: Model {
                id: piece
                required property var modelData
                required property int index
                readonly property var pose: player.equipmentPoses[index]
                position: pose ? pose.position : Qt.vector3d(0, 0, 0)
                rotation: pose ? pose.rotation : Qt.quaternion(1, 0, 0, 0)
                geometry: EquipmentGeometry { id: mesh; player: root.player; name: piece.modelData.name }
                materials: mesh.colors.map(c => equipmentPaint.createObject(piece, { tint: c }))
            }
        }

        // Simple shapes: cylinders, boxes and balls between two ends.
        RoundedBoxGeometry { id: roundedBox; radius: 0.06 }
        Repeater3D {
            model: root.backdropOnly ? [] : player.parts
            delegate: Model {
                required property var modelData
                required property int index
                readonly property var pose: player.partPoses[index]
                // The built-in meshes are 100 units across, the box is 1.
                readonly property real unit: modelData.shape === 1 ? 1 : 0.01
                source: modelData.shape === 0 ? "#Cylinder" : modelData.shape === 2 ? "#Sphere" : ""
                geometry: modelData.shape === 1 ? roundedBox : null
                visible: pose ? pose.visible : false
                position: pose ? pose.position : Qt.vector3d(0, 0, 0)
                rotation: pose ? pose.rotation : Qt.quaternion(1, 0, 0, 0)
                scale: pose ? pose.scale.times(unit) : Qt.vector3d(unit, unit, unit)
                materials: PrincipledMaterial {
                    baseColor: modelData.color
                    metalness: modelData.metalness
                    roughness: modelData.roughness
                    emissiveFactor: Qt.vector3d(root.equipmentLift, root.equipmentLift, root.equipmentLift)
                    // Faded when it hides the mark of a mistake.
                    opacity: pose ? pose.opacity : 1
                }
            }
        }

        Model {
            id: body
            visible: !root.backdropOnly
            geometry: BodyGeometry { player: player }
            materials: PrincipledMaterial {
                cullMode: Material.NoCulling
                baseColor: player.bodyColor
                baseColorMap: skinTexture
                roughness: 0.49
                emissiveMap: skinTexture
                emissiveFactor: root.linear(player.bodyColor).times(0.07 * root.emissiveScale)
            }
        }

        Model {
            visible: player.muscleVisible && !root.backdropOnly
            geometry: OverlayGeometry { player: player; kind: OverlayGeometry.Muscles }
            materials: PrincipledMaterial {
                baseColor: player.accent
                baseColorMap: fade
                alphaMode: PrincipledMaterial.Blend
                opacity: root.muscleOpacity
                roughness: 0.72
                specularAmount: 0.12
                emissiveFactor: root.linear(player.accent).times(0.22 * root.emissiveScale)
            }
        }

        Model {
            visible: player.guideVisible
            geometry: OverlayGeometry { player: player; kind: OverlayGeometry.Guide }
            readonly property color tint: player.showingGood ? Qt.rgba(0.01, 0.82, 0.45, 1) : Qt.rgba(1, 0.14, 0.09, 1)
            materials: PrincipledMaterial {
                baseColor: parent.tint
                baseColorMap: fade
                alphaMode: PrincipledMaterial.Blend
                opacity: root.guideOpacity
                roughness: 0.72
                emissiveFactor: root.linear(parent.tint).times(0.36 * root.emissiveScale)
            }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: player.error !== ""
        text: player.error
        color: "#a00"
    }

    // Turn, zoom, pick a muscle.
    DragHandler {
        enabled: root.interactive
        target: null
        property point last
        onActiveChanged: if (active) { last = centroid.position; player.takeControl() }
        onCentroidChanged: {
            if (!active) return
            player.orbit(centroid.position.x - last.x, centroid.position.y - last.y)
            last = centroid.position
        }
    }
    PinchHandler {
        enabled: root.interactive
        target: null
        property real last: 1
        onActiveChanged: last = 1
        onActiveScaleChanged: { player.zoom(activeScale / last); last = activeScale }
    }
    WheelHandler {
        enabled: root.interactive
        target: null
        onWheel: (event) => player.zoom(Math.pow(1.0015, event.angleDelta.y))
    }
    TapHandler {
        enabled: root.interactive
        onTapped: (point) => {
            const near = view.mapTo3DScene(Qt.vector3d(point.position.x, point.position.y, 0))
            const far = view.mapTo3DScene(Qt.vector3d(point.position.x, point.position.y, 1))
            player.tap(near, far.minus(near))
        }
    }
}
