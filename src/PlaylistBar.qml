import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

import "Icons.js" as Icons

// A bar across the bottom of the window: previous, next and add music on
// the left, what's playing in the middle, and on the right a toggle that
// grows the bar upward into the whole playlist.
Rectangle {
    id: bar

    property bool expanded: false
    // Music is being dragged over the window.
    property bool dropping: false
    // The room above the bar's bottom edge, usually the window's height.
    property real availableHeight: 600
    // Dragging the top edge stops this far short of the window's top, so
    // grabbing it never catches the window's own edge.
    readonly property int edgeGap: 24
    // And never lower than the header and a few rows above the bar.
    readonly property real minOpenHeight: closedHeight + 120
    readonly property real maxOpenHeight: Math.max(minOpenHeight, availableHeight - edgeGap)
    // How much of the room the opened playlist takes, kept with the session.
    readonly property real openHeight: Math.max(minOpenHeight,
            Math.min(maxOpenHeight, availableHeight * backend.playlistHeight))
    // The top edge is being dragged.
    property bool resizing: false
    readonly property alias list: list
    readonly property int closedHeight: 52

    function toggle() {
        expanded = !expanded
    }
    // Plays a track from the list, which then gets out of the way.
    function play(index) {
        backend.playIndex(index)
        expanded = false
    }
    // Moves the selection, keeping it in view.
    function select(index) {
        if (backend.playlist.count === 0)
            return
        list.currentIndex = Math.max(0, Math.min(backend.playlist.count - 1, index))
        list.positionViewAtIndex(list.currentIndex, ListView.Contain)
    }

    height: expanded ? openHeight : closedHeight
    Behavior on height {
        enabled: !bar.resizing
        NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
    }
    // Closed, the bar is part of the player; opened, it's a darker sheet the
    // player shows faintly through.
    color: expanded ? Qt.alpha(theme.sunken, 0.88) : theme.background
    Behavior on color { ColorAnimation { duration: 260; easing.type: Easing.OutCubic } }
    clip: true

    // Opened over the player: clicks and scrolls on empty parts of the
    // sheet stop here rather than seeking the ring underneath.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: (wheel) => wheel.accepted = true
    }

    // A hairline of accent along the top, thicker while music is dragged in.
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: bar.dropping || edge.containsMouse || bar.resizing ? 2 : 1
        color: theme.accent
        z: 1
    }

    // Opened, the top edge is a handle: drag it to see more or less of the
    // playlist; a double-click puts it back.
    MouseArea {
        id: edge
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 8
        z: 2
        enabled: bar.expanded
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.SizeVerCursor

        property real startY: 0
        property real startHeight: 0

        onPressed: (mouse) => {
            startY = mapToItem(null, mouse.x, mouse.y).y
            startHeight = bar.height
            bar.resizing = true
        }
        onPositionChanged: (mouse) => {
            if (!pressed || bar.availableHeight <= 0)
                return
            const h = startHeight + startY - mapToItem(null, mouse.x, mouse.y).y
            backend.playlistHeight = Math.max(bar.minOpenHeight, Math.min(bar.maxOpenHeight, h))
                                     / bar.availableHeight
        }
        onReleased: bar.resizing = false
        onCanceled: bar.resizing = false
        onDoubleClicked: backend.playlistHeight = 0.75
    }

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
                color: theme.foreground
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                text: backend.playlist.count > 0
                      ? qsTr("%n tracks", "", backend.playlist.count) + " · " + Icons.clock(backend.playlist.totalDuration)
                      : ""
                color: theme.muted
                font.pixelSize: 13
                elide: Text.ElideRight
            }
            AbstractButton {
                id: clearButton
                enabled: backend.playlist.count > 0
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                onClicked: backend.clear()
                implicitHeight: 30
                implicitWidth: clearLabel.implicitWidth + 20
                background: Rectangle {
                    radius: Math.min(4, theme.radius)
                    color: clearButton.pressed ? theme.line : clearButton.hovered ? theme.hover : "transparent"
                }
                contentItem: Text {
                    id: clearLabel
                    text: qsTr("Clear all")
                    color: clearButton.enabled ? theme.muted : theme.faint
                    font.pixelSize: 13
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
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
                onActivated: bar.play(index)
            }

            Text {
                anchors.centerIn: parent
                visible: backend.playlist.count === 0
                text: qsTr("Nothing here yet")
                color: theme.subtle
                font.pixelSize: 14
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.preferredHeight: 1
            color: theme.line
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
            size: 36
            iconPath: Icons.previous
            enabled: backend.playlist.count > 0
            onClicked: backend.previous()
        }
        TransportButton {
            size: 36
            iconPath: Icons.next
            enabled: backend.playlist.count > 0
            onClicked: backend.next()
        }

        TransportButton {
            id: addButton
            size: 36
            iconPath: Icons.add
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

        // What's playing and the chevron, as one button that opens or
        // closes the playlist.
        AbstractButton {
            id: toggleButton
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            enabled: backend.playlist.count > 0 || bar.expanded
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
            onClicked: bar.toggle()

            background: Rectangle {
                radius: Math.min(4, theme.radius)
                color: toggleButton.pressed ? theme.line : toggleButton.hovered ? theme.hover : "transparent"
            }

            contentItem: RowLayout {
                spacing: 8

                Row {
                    Layout.fillWidth: true
                    Layout.leftMargin: 8
                    spacing: 8
                    Text {
                        id: titleText
                        width: Math.min(implicitWidth, parent.width)
                        text: backend.title.length > 0 ? backend.title
                              : backend.playlist.count > 0 ? qsTr("Press Space to play")
                              : qsTr("Drop music here, or press O or F")
                        color: backend.title.length > 0 ? theme.foreground : theme.muted
                        font.pixelSize: 14
                        font.weight: backend.title.length > 0 ? Font.Medium : Font.Normal
                        elide: Text.ElideRight
                    }
                    Text {
                        width: Math.max(0, parent.width - titleText.width - parent.spacing)
                        visible: backend.artist.length > 0 && width > 20
                        text: backend.artist
                        color: theme.muted
                        font.pixelSize: 14
                        elide: Text.ElideRight
                    }
                }

                PathIcon {
                    Layout.rightMargin: 8
                    width: 20
                    height: 20
                    path: Icons.expand
                    color: toggleButton.enabled ? theme.foreground : theme.faint
                    // Points up to open, down to close.
                    rotation: bar.expanded ? 180 : 0
                    Behavior on rotation { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
                }
            }
        }
    }
}
