import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

import "Icons.js" as Icons

// A bar along the bottom: add music on the left, what's playing in the
// middle, and on the right a toggle that grows the bar upward into the
// whole playlist.
Rectangle {
    id: bar

    property bool expanded: false
    // Music is being dragged over the window.
    property bool dropping: false
    // How tall the bar may grow, opened.
    property real openHeight: 400
    readonly property alias list: list
    readonly property int closedHeight: 52

    function toggle() {
        expanded = !expanded
    }
    // Moves the selection, keeping it in view.
    function select(index) {
        if (backend.playlist.count === 0)
            return
        list.currentIndex = Math.max(0, Math.min(backend.playlist.count - 1, index))
        list.positionViewAtIndex(list.currentIndex, ListView.Contain)
    }

    height: expanded ? openHeight : closedHeight
    Behavior on height { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
    radius: Math.max(6, theme.radius)
    color: "#141417"
    border.width: 1
    border.color: dropping ? theme.accent : "#24242a"
    clip: true

    onExpandedChanged: if (expanded) select(backend.currentIndex)
    Connections {
        target: backend
        function onCurrentChanged() { if (!bar.expanded) list.currentIndex = backend.currentIndex }
    }

    // The playlist, above the bar's own row; there only while opened.
    ColumnLayout {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: row.top
        anchors.topMargin: 12
        spacing: 4
        opacity: bar.height > bar.closedHeight + 40 ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 160 } }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 10
            spacing: 8
            Text {
                text: qsTr("Playlist")
                color: "#e6e6ea"
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                text: backend.playlist.count > 0
                      ? qsTr("%n tracks", "", backend.playlist.count) + " · " + Icons.clock(backend.playlist.totalDuration)
                      : ""
                color: "#8a8a92"
                font.pixelSize: 13
                elide: Text.ElideRight
            }
            TransportButton {
                size: 32
                iconPath: Icons.clear
                enabled: backend.playlist.count > 0
                tip: qsTr("Clear the playlist (Shift Delete)")
                onClicked: backend.clear()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: backend.playlist
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            keyNavigationEnabled: false
            ScrollBar.vertical: ScrollBar {}
            delegate: TrackRow {
                onPicked: list.currentIndex = index
                onActivated: backend.playIndex(index)
            }

            Text {
                anchors.centerIn: parent
                visible: backend.playlist.count === 0
                text: qsTr("Nothing here yet")
                color: "#6d6d75"
                font.pixelSize: 14
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.preferredHeight: 1
            color: "#24242a"
        }
    }

    // The bar itself: always there, at the bottom.
    RowLayout {
        id: row
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: bar.closedHeight
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 6

        TransportButton {
            id: addButton
            size: 36
            iconPath: Icons.folder
            tip: qsTr("Add music")
            onClicked: addMenu.open()

            Menu {
                id: addMenu
                y: -implicitHeight - 6
                MenuItem {
                    text: qsTr("Add files… (O)")
                    onTriggered: backend.addFiles()
                }
                MenuItem {
                    text: qsTr("Add a folder… (F)")
                    onTriggered: backend.addFolder()
                }
            }
        }

        // What's playing; clicking it opens or closes the list too.
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            MouseArea {
                anchors.fill: parent
                enabled: backend.playlist.count > 0
                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: bar.toggle()
            }

            Row {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                spacing: 8
                Text {
                    id: titleText
                    width: Math.min(implicitWidth, parent.width)
                    text: backend.title.length > 0 ? backend.title
                          : backend.playlist.count > 0 ? qsTr("Press Space to play")
                          : qsTr("Drop music here, or press O or F")
                    color: backend.title.length > 0 ? "#e6e6ea" : "#8a8a92"
                    font.pixelSize: 14
                    font.weight: backend.title.length > 0 ? Font.Medium : Font.Normal
                    elide: Text.ElideRight
                }
                Text {
                    width: Math.max(0, parent.width - titleText.width - parent.spacing)
                    visible: backend.artist.length > 0 && width > 20
                    text: backend.artist
                    color: "#8a8a92"
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }
            }
        }

        TransportButton {
            size: 36
            iconPath: Icons.expand
            enabled: backend.playlist.count > 0 || bar.expanded
            tip: bar.expanded ? qsTr("Hide the playlist (L)") : qsTr("Show the playlist (L)")
            onClicked: bar.toggle()
            // Points up to open, down to close.
            rotation: bar.expanded ? 180 : 0
            Behavior on rotation { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
        }
    }
}
