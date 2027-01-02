// A small app like swift/Example: one exercise with its mistakes, play and
// pause, the frame, and the body. --capture hides the controls.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TalktoFit

ApplicationWindow {
    id: window

    required property string dataFolder
    required property string exercise
    required property string sex
    required property string theme
    required property bool captureMode
    required property size captureSize
    property var look: ({})
    property string mistake
    property bool wrong: true

    readonly property var player: playerView.player

    visible: true
    width: captureMode ? captureSize.width / Screen.devicePixelRatio : 440
    height: captureMode ? captureSize.height / Screen.devicePixelRatio : 820
    title: player.name || "TalktoFit 3D Exercises"
    color: player.backdropEdge

    header: ToolBar {
        visible: !window.captureMode
        RowLayout {
            anchors.fill: parent
            anchors.margins: 4
            TextField {
                id: search
                Layout.preferredWidth: 110
                placeholderText: "Search"
            }
            ComboBox {
                id: exercisePicker
                Layout.fillWidth: true
                // Like the search of the Swift example: every exercise whose name has the text.
                model: window.player.exercises.filter(e => search.text === ""
                                                      || e.name.toLowerCase().includes(search.text.toLowerCase()))
                textRole: "name"
                valueRole: "id"
                onActivated: window.player.exercise = currentValue
                onModelChanged: currentIndex = indexOfValue(window.player.exercise)
                Connections {
                    target: window.player
                    function onLoaded() {
                        exercisePicker.currentIndex = exercisePicker.indexOfValue(window.player.exercise)
                    }
                }
            }
            ComboBox {
                model: ["softBlue", "softPink", "silver", "dark", "darkest"]
                currentIndex: model.indexOf(window.player.theme)
                onActivated: window.player.theme = currentText
            }
        }
    }

    PlayerView {
        id: playerView
        anchors.fill: parent
        interactive: !window.captureMode
        look: window.look
        Component.onCompleted: {
            player.theme = window.theme
            player.sex = window.sex
            player.exercise = window.exercise
            if (window.captureMode) {
                player.playing = false
                player.autoOrbit = false
            }
            player.mistake = window.mistake
            player.wrong = window.wrong
            player.dataFolder = window.dataFolder
        }
    }

    footer: Pane {
        visible: !window.captureMode
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: window.player.mistakes
                    delegate: Button {
                        required property var modelData
                        readonly property bool shown: window.player.mistake === modelData.id
                        text: shown ? modelData.label + (window.player.wrong ? ": mistake" : ": good form") : modelData.label
                        palette.button: !shown ? "#888" : window.player.wrong ? "#e0342c" : "#1fa85a"
                        palette.buttonText: "white"
                        onClicked: window.player.cycleMistake(modelData.id)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    text: window.player.playing ? "Pause" : "Play"
                    onClicked: window.player.playing = !window.player.playing
                }
                Slider {
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(0, window.player.frameCount - 1)
                    stepSize: 1
                    value: window.player.frame
                    onMoved: {
                        window.player.playing = false
                        window.player.frame = value
                    }
                }
                Label { text: window.player.frame + " / " + window.player.frameCount }
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: window.player.muscle > 0 ? window.player.muscles[window.player.muscle - 1].name
                                                   : window.player.muscles.map(m => m.name).join(", ")
                    elide: Text.ElideRight
                }
                Repeater {
                    model: [{ id: "male", label: "Male" }, { id: "female", label: "Female" }]
                    delegate: Button {
                        required property var modelData
                        text: modelData.label
                        checkable: true
                        checked: window.player.sex === modelData.id
                        highlighted: checked
                        onClicked: window.player.sex = modelData.id
                    }
                }
            }
        }
    }
}
