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

            // A track being carried to another place: where it came from,
            // where it would land, and where its floating copy is (in the
            // bar's coordinates, taken where it was grabbed).
            property int dragFrom: -1
            property int dropTo: -1
            property real dragY: 0
            property real grabY: 0
            // Rows slide aside while dragging, but not when the drop
            // reorders them for real.
            property bool animateShift: true
            property bool settling: false
            property string dragTitle
            property string dragArtist
            property var dragDuration
            readonly property int rowHeight: 52
            readonly property real ghostY: {
                const top = mapToItem(bar, 0, 0).y
                return Math.max(top - rowHeight / 2,
                                Math.min(top + height - rowHeight / 2, dragY - grabY))
            }
            property real settleY: 0

            // The slot the copy's middle is over.
            function updateDrop() {
                const middle = contentItem.mapFromItem(bar, 0, ghostY + rowHeight / 2).y - originY
                dropTo = Math.max(0, Math.min(count - 1, Math.floor(middle / rowHeight)))
            }
            function slotY(index) {
                return contentItem.mapToItem(bar, 0, originY + index * rowHeight).y
            }
            // Lets go: the copy glides into its slot, then the track moves.
            function release(dropped) {
                if (!dropped)
                    dropTo = dragFrom
                settling = true
                settleY = ghostY
                settle.to = slotY(dropTo)
                settle.start()
            }
            function finishDrag() {
                const from = dragFrom, to = dropTo
                animateShift = false
                dragFrom = -1
                dropTo = -1
                settling = false
                if (to >= 0 && to !== from) {
                    backend.move(from, to)
                    currentIndex = to
                }
                animateShift = true
            }

            NumberAnimation {
                id: settle
                target: list
                property: "settleY"
                duration: 140
                easing.type: Easing.OutCubic
                onFinished: list.finishDrag()
            }

            delegate: TrackRow {
                lifted: index === list.dragFrom
                animateShift: list.animateShift
                shift: {
                    const from = list.dragFrom, to = list.dropTo
                    if (from < 0 || to < 0 || index === from)
                        return 0
                    if (from < to && index > from && index <= to)
                        return -list.rowHeight
                    if (from > to && index >= to && index < from)
                        return list.rowHeight
                    return 0
                }
                onPicked: list.currentIndex = index
                onActivated: bar.play(index)
                onDragStarted: (grabY) => {
                    if (list.settling)
                        return
                    // The current item outlives scrolling out of view, so the
                    // row carrying the drag is never let go mid-way.
                    list.currentIndex = index
                    list.dragTitle = title
                    list.dragArtist = artist
                    list.dragDuration = duration
                    list.grabY = grabY
                    list.dragY = mapToItem(bar, 0, grabY).y
                    list.dropTo = index
                    list.dragFrom = index
                }
                onDragMoved: (sceneY) => {
                    if (list.dragFrom < 0 || list.settling)
                        return
                    list.dragY = bar.mapFromItem(null, 0, sceneY).y
                    list.updateDrop()
                }
                onDragEnded: (dropped) => {
                    if (list.dragFrom >= 0 && !list.settling)
                        list.release(dropped)
                }
            }

            // The empty slot the track will land in.
            Rectangle {
                visible: list.dragFrom >= 0
                x: 6
                width: list.width - 12
                y: list.originY + Math.max(0, list.dropTo) * list.rowHeight
                height: list.rowHeight
                radius: Math.min(4, theme.radius)
                color: Qt.alpha(theme.accent, 0.12)
                border.width: 1
                border.color: Qt.alpha(theme.accent, 0.45)
                Behavior on y {
                    enabled: list.animateShift
                    NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
                }
            }

            // Held near the top or bottom edge, the list scrolls on its own.
            Timer {
                interval: 16
                repeat: true
                running: list.dragFrom >= 0 && !list.settling && list.contentHeight > list.height
                onTriggered: {
                    const y = list.mapFromItem(bar, 0, list.ghostY + list.rowHeight / 2).y
                    const zone = list.rowHeight
                    let step = 0
                    if (y < zone)
                        step = -Math.min(zone, zone - y) / 3
                    else if (y > list.height - zone)
                        step = Math.min(zone, y - (list.height - zone)) / 3
                    if (step === 0)
                        return
                    list.contentY = Math.max(list.originY,
                            Math.min(list.originY + list.contentHeight - list.height, list.contentY + step))
                    list.updateDrop()
                }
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

    // The track being dragged, lifted off the list and following the pointer.
    Item {
        id: ghost
        visible: list.dragFrom >= 0
        z: 5
        x: list.x + 6
        y: list.settling ? list.settleY : list.ghostY
        width: list.width - 12
        height: list.rowHeight
        scale: visible && !list.settling ? 1.02 : 1
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }

        // A soft shadow from a few widening, fading rings: no shader, so it
        // draws the same on every GPU.
        Repeater {
            model: 4
            Rectangle {
                required property int index
                anchors.fill: parent
                anchors.margins: -(index + 1) * 2
                anchors.topMargin: -(index + 1) * 2 + 4
                anchors.bottomMargin: -(index + 1) * 2 - 4
                radius: card.radius + (index + 1) * 2
                color: "transparent"
                border.width: 2
                border.color: Qt.rgba(0, 0, 0, 0.22 - index * 0.05)
            }
        }
        Rectangle {
            id: card
            anchors.fill: parent
            radius: Math.min(6, Math.max(4, theme.radius))
            color: theme.background
            border.width: 1
            border.color: theme.accent
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            // Where the row's time sits, left of its remove button.
            anchors.rightMargin: 14 + 28 + 12 - 6
            spacing: 12

            Item {
                Layout.preferredWidth: 28
                Layout.fillHeight: true
                PathIcon {
                    anchors.centerIn: parent
                    width: 20; height: 20
                    path: Icons.grip
                    color: theme.accent
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    Layout.fillWidth: true
                    text: list.dragTitle
                    color: theme.foreground
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    visible: list.dragArtist.length > 0
                    text: list.dragArtist
                    color: theme.muted
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
            Text {
                text: Icons.clock(list.dragDuration)
                color: theme.muted
                font.pixelSize: 13
                font.features: { "tnum": 1 }
            }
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
