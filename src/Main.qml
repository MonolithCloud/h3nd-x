import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Shapes
import QtQuick.Layouts

import "Icons.js" as Icons

ApplicationWindow {
    id: win
    width: 980
    height: 640
    minimumWidth: 760
    minimumHeight: 480
    visible: true
    title: backend.title.length > 0 ? qsTr("%1 — Hay").arg(backend.title) : "Hay"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    readonly property color panel: "#151518"
    readonly property color dim: "#8a8a92"

    function select(index) {
        if (backend.playlist.count === 0)
            return
        list.currentIndex = Math.max(0, Math.min(backend.playlist.count - 1, index))
        list.positionViewAtIndex(list.currentIndex, ListView.Contain)
    }

    Connections {
        target: backend
        function onCurrentChanged() { win.select(backend.currentIndex) }
        function onRaiseRequested() { win.raise(); win.requestActivate() }
    }
    Component.onCompleted: select(backend.currentIndex)

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut; enabled: win.helpVisible; onActivated: win.helpVisible = false }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: backend.togglePlay() }
    Shortcut { sequence: "N"; context: Qt.ApplicationShortcut; onActivated: backend.next() }
    Shortcut { sequence: "P"; context: Qt.ApplicationShortcut; onActivated: backend.previous() }
    Shortcut { sequence: "Right"; context: Qt.ApplicationShortcut; onActivated: backend.seekBy(5000) }
    Shortcut { sequence: "Left"; context: Qt.ApplicationShortcut; onActivated: backend.seekBy(-5000) }
    Shortcut { sequence: "Shift+Right"; context: Qt.ApplicationShortcut; onActivated: backend.seekBy(30000) }
    Shortcut { sequence: "Shift+Left"; context: Qt.ApplicationShortcut; onActivated: backend.seekBy(-30000) }
    Shortcut { sequences: ["+", "=", "Shift+="]; context: Qt.ApplicationShortcut; onActivated: backend.changeVolume(0.05) }
    Shortcut { sequences: ["-", "_"]; context: Qt.ApplicationShortcut; onActivated: backend.changeVolume(-0.05) }
    Shortcut { sequence: "M"; context: Qt.ApplicationShortcut; onActivated: backend.muted = !backend.muted }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; onActivated: backend.shuffle = !backend.shuffle }
    Shortcut { sequence: "R"; context: Qt.ApplicationShortcut; onActivated: backend.cycleRepeat() }
    Shortcut { sequences: ["Up", "K"]; context: Qt.ApplicationShortcut; onActivated: win.select(list.currentIndex - 1) }
    Shortcut { sequences: ["Down", "J"]; context: Qt.ApplicationShortcut; onActivated: win.select(list.currentIndex + 1) }
    Shortcut { sequence: "Home"; context: Qt.ApplicationShortcut; onActivated: win.select(0) }
    Shortcut { sequence: "End"; context: Qt.ApplicationShortcut; onActivated: win.select(backend.playlist.count - 1) }
    Shortcut { sequences: ["Return", "Enter"]; context: Qt.ApplicationShortcut; onActivated: backend.playIndex(list.currentIndex) }
    Shortcut { sequences: ["Delete", "Backspace"]; context: Qt.ApplicationShortcut; onActivated: backend.removeAt(list.currentIndex) }
    Shortcut { sequence: "Shift+Delete"; context: Qt.ApplicationShortcut; onActivated: backend.clear() }
    Shortcut { sequence: "O"; context: Qt.ApplicationShortcut; onActivated: backend.addFiles() }
    Shortcut { sequence: "F"; context: Qt.ApplicationShortcut; onActivated: backend.addFolder() }
    Shortcut { sequences: [StandardKey.Undo]; context: Qt.ApplicationShortcut; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; context: Qt.ApplicationShortcut; onActivated: backend.redo() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        DropArea {
            id: drop
            anchors.fill: parent
            keys: ["text/uri-list"]
            onDropped: (event) => {
                backend.add(event.urls, backend.playlist.count === 0)
                event.acceptProposedAction()
            }
        }

        RowLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 24

            // Now playing: cover, title, position, and the transport.
            ColumnLayout {
                id: nowPlaying
                Layout.preferredWidth: 320
                Layout.maximumWidth: 320
                Layout.fillHeight: true
                spacing: 0

                Item {
                    id: coverBox
                    Layout.preferredWidth: size
                    Layout.preferredHeight: size
                    Layout.alignment: Qt.AlignHCenter
                    readonly property real size: Math.max(120, Math.min(320, win.height - 340))

                    Rectangle {
                        anchors.fill: parent
                        radius: theme.radius
                        color: win.panel
                        PathIcon {
                            anchors.centerIn: parent
                            visible: art.status !== Image.Ready
                            width: parent.width * 0.32
                            height: width
                            path: Icons.note
                            color: Qt.alpha(theme.accent, 0.55)
                        }
                    }

                    Image {
                        id: art
                        anchors.fill: parent
                        source: backend.coverUrl
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        sourceSize.width: 640
                        visible: false
                    }
                    // The art fills a rounded rectangle, so its corners follow
                    // the window rounding without a shader effect.
                    Shape {
                        anchors.fill: parent
                        visible: art.status === Image.Ready
                        preferredRendererType: Shape.CurveRenderer
                        ShapePath {
                            strokeColor: "transparent"
                            fillItem: art
                            PathRectangle {
                                width: coverBox.width
                                height: coverBox.height
                                radius: theme.radius
                            }
                        }
                    }
                }

                Item { Layout.preferredHeight: 22 }

                Text {
                    Layout.fillWidth: true
                    text: backend.title.length > 0 ? backend.title
                          : backend.playlist.count > 0 ? qsTr("Press Space to play") : qsTr("Nothing playing")
                    color: "#f0f0f3"
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    text: [backend.artist, backend.album].filter(s => s.length > 0).join(" · ")
                    color: win.dim
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }

                Slider {
                    id: seek
                    Layout.fillWidth: true
                    Layout.topMargin: 14
                    Layout.leftMargin: -6
                    Layout.rightMargin: -6
                    focusPolicy: Qt.NoFocus
                    enabled: backend.currentIndex >= 0 && backend.duration > 0
                    from: 0
                    to: Math.max(1, backend.duration)
                    onMoved: backend.seek(value)
                    Binding on value {
                        value: backend.position
                        when: !seek.pressed
                        restoreMode: Binding.RestoreNone
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: Icons.clock(seek.pressed ? seek.value : backend.position)
                        color: win.dim
                        font.pixelSize: 12
                        font.features: { "tnum": 1 }
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: Icons.clock(backend.duration)
                        color: win.dim
                        font.pixelSize: 12
                        font.features: { "tnum": 1 }
                    }
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 10
                    spacing: 10

                    TransportButton {
                        iconPath: Icons.shuffle
                        active: backend.shuffle
                        tip: backend.shuffle ? qsTr("Shuffle is on (S)") : qsTr("Shuffle is off (S)")
                        onClicked: backend.shuffle = !backend.shuffle
                    }
                    TransportButton {
                        size: 48
                        iconPath: Icons.previous
                        enabled: backend.playlist.count > 0
                        tip: qsTr("Previous (P)")
                        onClicked: backend.previous()
                    }
                    AbstractButton {
                        id: playButton
                        implicitWidth: 64
                        implicitHeight: 64
                        focusPolicy: Qt.NoFocus
                        hoverEnabled: true
                        enabled: backend.playlist.count > 0
                        onClicked: backend.togglePlay()
                        background: Rectangle {
                            radius: width / 2
                            color: !playButton.enabled ? "#2a2a30"
                                   : playButton.pressed ? Qt.darker(theme.accent, 1.15)
                                   : playButton.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                        }
                        contentItem: Item {
                            PathIcon {
                                anchors.centerIn: parent
                                width: 30; height: 30
                                path: backend.playing ? Icons.pause : Icons.play
                                color: playButton.enabled ? theme.accentForeground : "#55555c"
                            }
                        }
                    }
                    TransportButton {
                        size: 48
                        iconPath: Icons.next
                        enabled: backend.playlist.count > 0
                        tip: qsTr("Next (N)")
                        onClicked: backend.next()
                    }
                    TransportButton {
                        iconPath: backend.repeat === 2 ? Icons.repeatOne : Icons.repeat
                        active: backend.repeat !== 0
                        tip: backend.repeat === 0 ? qsTr("Repeat is off (R)")
                             : backend.repeat === 1 ? qsTr("Repeating the playlist (R)")
                             : qsTr("Repeating this track (R)")
                        onClicked: backend.cycleRepeat()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 10
                    spacing: 4
                    TransportButton {
                        size: 36
                        iconPath: backend.muted || backend.volume === 0 ? Icons.volumeOff : Icons.volume
                        tip: backend.muted ? qsTr("Unmute (M)") : qsTr("Mute (M)")
                        onClicked: backend.muted = !backend.muted
                    }
                    Slider {
                        Layout.fillWidth: true
                        focusPolicy: Qt.NoFocus
                        from: 0
                        to: 1
                        value: backend.muted ? 0 : backend.volume
                        onMoved: { backend.muted = false; backend.volume = value }
                    }
                }

                Item { Layout.fillHeight: true }
            }

            // The playlist.
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: theme.radius
                color: win.panel
                border.width: drop.containsDrag ? 2 : 0
                border.color: theme.accent

                ColumnLayout {
                    anchors.fill: parent
                    anchors.topMargin: 14
                    anchors.bottomMargin: 10
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 20
                        Layout.rightMargin: 12
                        spacing: 4
                        Text {
                            text: qsTr("Playlist")
                            color: "#f0f0f3"
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.leftMargin: 8
                            Layout.fillWidth: true
                            visible: backend.playlist.count > 0
                            text: qsTr("%n tracks", "", backend.playlist.count) + " · " + Icons.clock(backend.playlist.totalDuration)
                            color: win.dim
                            font.pixelSize: 13
                            elide: Text.ElideRight
                        }
                        Item { Layout.fillWidth: backend.playlist.count === 0 }
                        TransportButton {
                            size: 34
                            iconPath: Icons.add
                            tip: qsTr("Add files (O)")
                            onClicked: backend.addFiles()
                        }
                        TransportButton {
                            size: 34
                            iconPath: Icons.folder
                            tip: qsTr("Add a folder (F)")
                            onClicked: backend.addFolder()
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
                    }
                }

                Column {
                    anchors.centerIn: parent
                    width: parent.width - 64
                    visible: backend.playlist.count === 0
                    spacing: 12
                    PathIcon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 48; height: 48
                        path: Icons.note
                        color: Qt.alpha(theme.accent, 0.7)
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: qsTr("Drop music here")
                        color: "#e6e6ea"
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: qsTr("or press O to add files and F to add a folder")
                        color: win.dim
                        font.pixelSize: 14
                    }
                }
            }
        }

        // Problems are said in the window rather than worked around quietly.
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 20
            visible: backend.error.length > 0
            width: Math.min(parent.width - 48, errorRow.implicitWidth + 28)
            height: errorRow.implicitHeight + 20
            radius: theme.radius
            color: "#3a1d1f"
            border.color: "#6b2b30"

            RowLayout {
                id: errorRow
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 6
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: backend.error
                    color: "#ffd9da"
                    font.pixelSize: 13
                    wrapMode: Text.WordWrap
                }
                TransportButton {
                    size: 28
                    iconPath: Icons.close
                    tip: qsTr("Dismiss")
                    onClicked: backend.dismissError()
                }
            }
        }

        Text {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 6
            anchors.rightMargin: 30
            text: qsTr("? for shortcuts")
            color: "#4a4a52"
            font.pixelSize: 11
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
        }
    }
}
