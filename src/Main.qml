import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Hay

import "Icons.js" as Icons

ApplicationWindow {
    id: win
    width: 460
    height: 460
    minimumWidth: 260
    minimumHeight: 260
    visible: true
    title: backend.title.length > 0 ? qsTr("%1 — Hay").arg(backend.title) : "Hay"
    color: theme.background
    Behavior on color { ColorAnimation { duration: 300 } }

    Material.theme: theme.dark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false

    Connections {
        target: backend
        function onRaiseRequested() { win.raise(); win.requestActivate() }
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut; enabled: win.helpVisible || bar.expanded
               onActivated: if (win.helpVisible) win.helpVisible = false; else bar.expanded = false }
    Shortcut { sequence: "L"; context: Qt.ApplicationShortcut; onActivated: bar.toggle() }
    // Choosing in the playlist, while it's open.
    Shortcut { sequences: ["Up", "K"]; context: Qt.ApplicationShortcut; enabled: bar.expanded; onActivated: bar.select(bar.list.currentIndex - 1) }
    Shortcut { sequences: ["Down", "J"]; context: Qt.ApplicationShortcut; enabled: bar.expanded; onActivated: bar.select(bar.list.currentIndex + 1) }
    Shortcut { sequence: "Home"; context: Qt.ApplicationShortcut; enabled: bar.expanded; onActivated: bar.select(0) }
    Shortcut { sequence: "End"; context: Qt.ApplicationShortcut; enabled: bar.expanded; onActivated: bar.select(backend.playlist.count - 1) }
    Shortcut { sequences: ["Return", "Enter"]; context: Qt.ApplicationShortcut; enabled: bar.expanded; onActivated: bar.play(bar.list.currentIndex) }
    Shortcut { sequences: ["Delete", "Backspace"]; context: Qt.ApplicationShortcut; enabled: bar.expanded; onActivated: backend.removeAt(bar.list.currentIndex) }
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
            // Files and folders anywhere on the window go to the end of the
            // playlist, and the first of them plays straight away.
            onDropped: (event) => {
                backend.add(event.urls, true)
                event.acceptProposedAction()
            }
        }

        // Just the button, with the music bending a ring around it.
        // The player keeps its place; the opened playlist slides over it.
        Item {
            id: stage
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.bottomMargin: bar.closedHeight
            readonly property real side: Math.min(width, height)
            readonly property real buttonSize: Math.max(72, Math.min(150, side * 0.26))
            readonly property real rest: buttonSize / 2 + 18

            // The whole track around the button, lit up as far as it has played.
            WaveRing {
                id: ring
                anchors.centerIn: parent
                // Only as big as the ring can get: it's redrawn every frame.
                width: Math.min(stage.side, 2 * (stage.rest + reach * (1.25 + 0.6) + 12))
                height: width
                levels: backend.waveform.levels
                // From the analyser's smooth clock while playing, so the
                // playhead glides rather than stepping with each report.
                progress: seeker.pressed ? seeker.preview
                          : backend.duration <= 0 ? 0
                          : (backend.playing && backend.spectrum.clock >= 0 ? backend.spectrum.clock
                                                                            : backend.position) / backend.duration
                // The theme's text colour throughout, quieter by opacity.
                color: theme.foreground
                dimColor: Qt.alpha(theme.foreground, 0.16)
                accent: theme.accent
                tints: backend.mood
                live: backend.spectrum.levels
                energy: backend.spectrum.beat
                radius: stage.rest
                reach: Math.max(0, Math.min(stage.buttonSize * 0.5, (stage.side / 2 - stage.rest - 16) / 1.85))
                opacity: backend.playlist.count > 0 ? 1 : 0.35
                Behavior on opacity { NumberAnimation { duration: 250 } }
            }

            // The ring is the seek bar: press or drag on it to go there.
            MouseArea {
                id: seeker
                anchors.fill: ring
                enabled: backend.currentIndex >= 0 && backend.duration > 0
                hoverEnabled: true
                cursorShape: containsMouse && onRing(mouseX, mouseY) ? Qt.PointingHandCursor : Qt.ArrowCursor
                property real preview: 0

                function onRing(x, y) {
                    const distance = Math.hypot(x - width / 2, y - height / 2)
                    return distance >= stage.rest - 10 && distance <= stage.rest + ring.reach + 16
                }
                // Clockwise from the top, 0 to 1.
                function fraction(x, y) {
                    const angle = Math.atan2(x - width / 2, -(y - height / 2))
                    return (angle < 0 ? angle + 2 * Math.PI : angle) / (2 * Math.PI)
                }
                onPressed: (mouse) => {
                    if (!onRing(mouse.x, mouse.y)) {
                        mouse.accepted = false
                        return
                    }
                    preview = fraction(mouse.x, mouse.y)
                }
                onPositionChanged: (mouse) => { if (pressed) preview = fraction(mouse.x, mouse.y) }
                onReleased: backend.seek(Math.round(preview * backend.duration))
            }

            // Just the icon: the ring is the button's edge.
            AbstractButton {
                id: playButton
                anchors.centerIn: parent
                implicitWidth: stage.buttonSize
                implicitHeight: stage.buttonSize
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                enabled: backend.playlist.count > 0
                onClicked: backend.togglePlay()
                background: Item {}
                contentItem: Item {
                    PathIcon {
                        anchors.centerIn: parent
                        width: Math.round(stage.buttonSize * 0.46)
                        height: width
                        scale: playButton.pressed ? 0.92 : 1
                        path: backend.playing ? Icons.pause : Icons.play
                        color: !playButton.enabled ? theme.faint
                               : playButton.hovered ? theme.accent : theme.foreground
                        Behavior on color { ColorAnimation { duration: 120 } }
                    }
                }
            }
        }

        PlaylistBar {
            id: bar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            // Opened, it lies over most of the window, leaving the top of
            // the ring in view.
            openHeight: Math.max(closedHeight + 120, Math.min(parent.height - 80, parent.height * 0.75))
            dropping: drop.containsDrag
        }

        // Problems are said in the window rather than worked around quietly.
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: bar.top
            anchors.bottomMargin: 12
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
                    onClicked: backend.dismissError()
                }
            }
        }

        // While music is dragged over the window: the whole window takes it.
        Rectangle {
            anchors.fill: parent
            color: Qt.alpha(theme.background, 0.95)
            border.width: 2
            border.color: theme.accent
            opacity: drop.containsDrag ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 140 } }

            Column {
                anchors.centerIn: parent
                spacing: 10
                PathIcon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 40
                    height: 40
                    path: Icons.play
                    color: theme.accent
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Drop to play")
                    color: theme.foreground
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Added to the end of the playlist")
                    color: theme.muted
                    font.pixelSize: 13
                }
            }
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
        }
    }
}
