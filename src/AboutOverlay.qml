import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// About H3nd-X, and every shortcut: from the i in the corner, or with ?.
Rectangle {
    id: overlay
    color: Qt.alpha(theme.background, 0.85)

    readonly property var shortcuts: [
        ["Space", qsTr("Play or pause")],
        ["N", qsTr("Next track")],
        ["P", qsTr("Previous track, or restart this one")],
        ["← →", qsTr("Back or forward 5 seconds")],
        ["Shift ← →", qsTr("Back or forward 30 seconds")],
        ["+ −", qsTr("Volume up or down")],
        ["M", qsTr("Mute")],
        ["S", qsTr("Shuffle")],
        ["R", qsTr("Repeat all, one, or off")],
        ["V", qsTr("Switch the visualization")],
        ["L", qsTr("Show or hide the playlist")],
        ["↑ ↓", qsTr("Select a track (playlist open)")],
        ["Enter", qsTr("Play the selected track")],
        ["Delete", qsTr("Remove the selected track")],
        ["Shift Delete", qsTr("Clear the playlist")],
        ["O", qsTr("Add files")],
        ["F", qsTr("Add a folder")],
        ["Ctrl Z", qsTr("Undo")],
        ["Ctrl Shift Z", qsTr("Redo")],
        ["?", qsTr("Show or hide this overlay")],
        ["Q", qsTr("Quit")]
    ]

    // A click beside the card closes it; nothing reaches the player beneath.
    MouseArea {
        anchors.fill: parent
        onClicked: win.aboutVisible = false
        onWheel: (wheel) => wheel.accepted = true
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, Math.max(header.implicitWidth, grid.implicitWidth + 16) + 48)
        height: Math.min(parent.height - 48, content.implicitHeight + 48)
        radius: theme.radius
        color: theme.surface
        border.color: theme.line

        // Clicks on the card itself leave it open.
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 24
            spacing: 16

            ColumnLayout {
                id: header
                Layout.fillWidth: true
                spacing: 4

                RowLayout {
                    spacing: 8
                    Text {
                        text: "H3nd-X"
                        color: theme.foreground
                        font.pixelSize: 22
                        font.weight: Font.DemiBold
                        Layout.alignment: Qt.AlignBaseline
                    }
                    Text {
                        text: Qt.application.version
                        color: theme.muted
                        font.pixelSize: 13
                        Layout.alignment: Qt.AlignBaseline
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("A little music player for Omarchy.")
                    color: theme.foreground
                    font.pixelSize: 13
                    wrapMode: Text.WordWrap
                }
                Text {
                    text: qsTr("MIT License")
                    color: theme.muted
                    font.pixelSize: 12
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: theme.line
            }

            Text {
                text: qsTr("Keyboard shortcuts")
                color: theme.foreground
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }

            // The list scrolls when the window is too short for all of it.
            ScrollView {
                id: scroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                GridLayout {
                    id: grid
                    width: scroll.availableWidth
                    columns: 2
                    columnSpacing: 24
                    rowSpacing: 8

                    Repeater {
                        model: overlay.shortcuts.length * 2
                        Text {
                            required property int index
                            readonly property var entry: overlay.shortcuts[Math.floor(index / 2)]
                            text: index % 2 === 0 ? entry[0] : entry[1]
                            color: index % 2 === 0 ? theme.accent : theme.foreground
                            font.pixelSize: 13
                            font.weight: index % 2 === 0 ? Font.DemiBold : Font.Normal
                            Layout.fillWidth: index % 2 === 1
                        }
                    }
                }
            }
        }
    }
}
