import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Every shortcut, shown with ?.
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
        ["L", qsTr("Show or hide the playlist")],
        ["↑ ↓", qsTr("Select a track (playlist open)")],
        ["Enter", qsTr("Play the selected track")],
        ["Delete", qsTr("Remove the selected track")],
        ["Shift Delete", qsTr("Clear the playlist")],
        ["O", qsTr("Add files")],
        ["F", qsTr("Add a folder")],
        ["Ctrl Z", qsTr("Undo")],
        ["Ctrl Shift Z", qsTr("Redo")],
        ["?", qsTr("Show or hide shortcuts")],
        ["Q", qsTr("Quit")]
    ]

    MouseArea {
        anchors.fill: parent
        onClicked: win.helpVisible = false
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, grid.implicitWidth + 64)
        height: Math.min(parent.height - 48, content.implicitHeight + 48)
        radius: theme.radius
        color: theme.surface
        border.color: theme.line

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 24
            spacing: 16

            Text {
                text: qsTr("Keyboard shortcuts")
                color: theme.foreground
                font.pixelSize: 18
                font.weight: Font.DemiBold
            }

            GridLayout {
                id: grid
                columns: 2
                columnSpacing: 24
                rowSpacing: 8
                Layout.fillWidth: true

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
