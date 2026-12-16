import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

import "Icons.js" as Icons

// One line of the playlist: full width, so the selection spans the list.
Item {
    id: row
    required property int index
    required property string title
    required property string artist
    required property var duration

    readonly property bool current: index === backend.currentIndex
    readonly property bool selected: ListView.isCurrentItem
    // Being dragged to another place in the list: its own slot is left
    // empty while a copy follows the pointer.
    property bool lifted: false
    // Moved aside to make room for a track being dragged past.
    property real shift: 0
    property bool animateShift: true
    signal picked()
    signal activated()
    // Pressed and pulled up or down: where in the row it was taken, and then
    // where the pointer is, in the window.
    signal dragStarted(real grabY)
    signal dragMoved(real sceneY)
    signal dragEnded(bool dropped)

    width: ListView.view ? ListView.view.width : 0
    height: 52
    opacity: lifted ? 0 : 1
    transform: Translate {
        y: row.shift
        Behavior on y {
            enabled: row.animateShift
            NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        radius: Math.min(4, theme.radius)
        color: row.selected ? theme.line : hover.hovered ? theme.hover : "transparent"
    }

    HoverHandler { id: hover }

    // One click picks the track and plays it; pressed and pulled, it's
    // carried to another place instead.
    MouseArea {
        id: mouse
        anchors.fill: parent
        preventStealing: true
        cursorShape: dragging ? Qt.ClosedHandCursor : Qt.PointingHandCursor

        property real pressY: 0
        property bool dragging: false
        // Kept until the next press, so letting go doesn't count as a click.
        property bool dragged: false

        onPressed: (event) => {
            pressY = event.y
            dragged = false
        }
        onPositionChanged: (event) => {
            if (!dragging && Math.abs(event.y - pressY) >= Qt.styleHints.startDragDistance) {
                dragging = true
                dragged = true
                row.dragStarted(pressY)
            }
            if (dragging)
                row.dragMoved(mapToItem(null, event.x, event.y).y)
        }
        onReleased: if (dragging) { dragging = false; row.dragEnded(true) }
        onCanceled: if (dragging) { dragging = false; row.dragEnded(false) }
        onClicked: {
            if (dragged)
                return
            row.picked()
            row.activated()
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 12

        Item {
            Layout.preferredWidth: 28
            Layout.fillHeight: true
            PathIcon {
                anchors.centerIn: parent
                visible: row.current
                width: 16; height: 16
                path: backend.playing ? Icons.bars : Icons.pause
                color: theme.accent
            }
            Text {
                anchors.centerIn: parent
                visible: !row.current
                text: (row.index + 1).toLocaleString(Qt.locale(), 'f', 0)
                color: theme.subtle
                font.pixelSize: 13
                font.features: { "tnum": 1 }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                Layout.fillWidth: true
                text: row.title
                color: row.current ? theme.accent : theme.foreground
                font.pixelSize: 14
                font.weight: row.current ? Font.DemiBold : Font.Normal
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                visible: row.artist.length > 0
                text: row.artist
                color: theme.muted
                font.pixelSize: 12
                elide: Text.ElideRight
            }
        }

        Text {
            text: Icons.clock(row.duration)
            color: theme.muted
            font.pixelSize: 13
            font.features: { "tnum": 1 }
        }

        // Last in the row, and its place kept while hidden, so the time
        // doesn't jump when the pointer comes by.
        TransportButton {
            opacity: hover.hovered ? 1 : 0
            enabled: hover.hovered
            size: 28
            iconPath: Icons.close
            onClicked: backend.removeAt(row.index)
        }
    }
}
