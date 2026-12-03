import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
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

    property bool aboutVisible: false

    // A corner icon that stays out of the way: barely there until the
    // pointer comes to it.
    component GhostButton: AbstractButton {
        id: ghost
        property string iconPath
        implicitWidth: 36
        implicitHeight: 36
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        opacity: hovered ? 0.9 : 0.22
        Behavior on opacity { NumberAnimation { duration: 180 } }
        background: Item {}
        contentItem: Item {
            PathIcon {
                anchors.centerIn: parent
                width: 20
                height: 20
                path: ghost.iconPath
                color: ghost.pressed ? theme.accent : theme.foreground
            }
        }
    }

    Connections {
        target: backend
        function onRaiseRequested() { win.raise(); win.requestActivate() }
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.aboutVisible = !win.aboutVisible }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut; enabled: win.aboutVisible || bar.expanded
               onActivated: if (win.aboutVisible) win.aboutVisible = false; else bar.expanded = false }
    Shortcut { sequence: "V"; context: Qt.ApplicationShortcut; onActivated: backend.cycleVisualization() }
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

            // What's drawn: round the button (0), across the window (1), or
            // nothing (2). It follows the setting through a quick fade.
            property int shown: backend.visualization
            readonly property bool horizontal: shown === 1
            readonly property bool none: shown === 2
            property real fade: 1
            Connections {
                target: backend
                function onVisualizationChanged() { switchOver.restart() }
            }
            SequentialAnimation {
                id: switchOver
                NumberAnimation { target: stage; property: "fade"; to: 0; duration: 140; easing.type: Easing.InQuad }
                ScriptAction { script: stage.shown = backend.visualization }
                NumberAnimation { target: stage; property: "fade"; to: 1; duration: 240; easing.type: Easing.OutQuad }
            }

            // Where the song's ticks start: round the button, or a hair
            // either side of the line across the middle.
            readonly property real rest: horizontal ? 3 : buttonSize / 2 + 18
            // From the centre to the edge of the room, the way the rings reach.
            readonly property real half: horizontal ? height / 2 : side / 2
            // Across the window, the rings leave this much at each side.
            readonly property real lineWidth: width - 48

            // The hue wheel all the rings colour from, turning slowly while
            // music plays.
            property real hue: 0
            NumberAnimation on hue {
                from: 0; to: 1; duration: 90000
                loops: Animation.Infinite
                running: true
                paused: !backend.playing
            }

            // Behind the song ring, two more, each a shorter span of time,
            // sharing the room out to the edge of the window. The dial keeps
            // clear of the song ring; the outermost lies across the dial.
            // Across the window they huddle instead: the dial starts just
            // inside the song's reach, so loud ticks and beats run into it.
            readonly property real dialStart: horizontal ? rest + ring.reach * 0.95
                                                         : rest + ring.reach * 1.3 + 32
            readonly property real band: Math.max(48, half - dialStart - 6)

            Item {
                id: visuals
                anchors.fill: parent
                opacity: stage.fade
                visible: !stage.none

                // The phrase: a dial of eight bars in sixteenths, turning once
                // every eight bars with the track's beats. Two waves roll through
                // it, driven by the beat and fuller when the music is loud, with
                // each bar's one and its beats standing a little taller.
                WaveRing {
                    id: disc
                    anchors.centerIn: parent
                    readonly property real inner: stage.dialStart
                    horizontal: stage.horizontal
                    width: horizontal ? stage.lineWidth : 2 * (inner + reach * 1.3 + 8)
                    height: horizontal ? stage.height : width
                    radius: inner
                    reach: horizontal ? ring.reach * 0.7 : stage.band * 0.32
                    lineWidth: 1.5
                    // Sixteenths: 8 bars × 4 beats × 4.
                    ticks: 128
                    // Where in time the waves are: beats, or a slow drift without any.
                    readonly property real beats: backend.spectrum.hasRhythm ? backend.spectrum.beatPosition
                                                                             : drift / 360 * 32
                    readonly property real loudness: backend.waveform.levelAt(ring.progress)
                    // Steps run counterclockwise, so turning clockwise brings each
                    // one round in order.
                    levels: {
                        const steps = []
                        const swell = 0.45 + 0.55 * loudness
                        for (let i = 0; i < 128; ++i) {
                            const step = (128 - i) % 128
                            const rhythm = step % 16 === 0 ? 1 : step % 4 === 0 ? 0.55
                                         : step % 2 === 0 ? 0.3 : 0.18
                            const angle = 2 * Math.PI * i / 128
                            const wave = (0.5 + 0.5 * Math.sin(3 * angle - beats * 0.6))
                                       * (0.55 + 0.45 * Math.sin(5 * angle + beats * 0.35))
                            // The wave carries the shape; the rhythm only accents it.
                            steps.push(Math.min(1, 0.1 + 0.9 * wave * swell * (0.5 + 0.5 * rhythm)))
                        }
                        return steps
                    }
                    progress: 0
                    // Monochrome, with a little colour drifting through.
                    dimColor: theme.foreground
                    accent: theme.accent
                    prism: 0.75
                    patches: 3
                    hueSpan: 0.45
                    hueOffset: stage.hue
                    tipHue: 0.15
                    energy: backend.spectrum.beat
                    opacity: backend.playlist.count > 0 ? 0.5 : 0
                    Behavior on opacity { NumberAnimation { duration: 400 } }

                    // A track without a beat just drifts.
                    property real drift: 0
                    NumberAnimation on drift {
                        from: 0; to: 360; duration: 120000
                        loops: Animation.Infinite
                        running: true
                        paused: !backend.playing || backend.spectrum.hasRhythm
                    }
                    // Half a step back, so the one sits exactly at 12 o'clock;
                    // across the window, under the button.
                    shift: ((backend.spectrum.hasRhythm
                             ? (backend.spectrum.beatPosition % 32 + 32) % 32 / 32 * 360 : drift) - 180 / 128) / 360
                           + (horizontal ? 0.5 : 0)
                }

                // The moment: what's heard right now, bass to treble and back,
                // drifting the other way, very slowly.
                WaveRing {
                    id: outerDisc
                    anchors.centerIn: parent
                    // Out past the dial's waves, toward the window's edge; in a
                    // small window it may run past it.
                    readonly property real inner: disc.inner + disc.reach * 0.6
                                                  + (horizontal ? 0 : stage.band * 0.25)
                    horizontal: stage.horizontal
                    width: horizontal ? stage.lineWidth : 2 * (inner + reach + 8)
                    height: horizontal ? stage.height : width
                    radius: inner
                    // Slim: a fine fringe round everything.
                    reach: horizontal ? ring.reach * 0.4 : stage.band * 0.18
                    lineWidth: 1
                    ticks: 192
                    levels: {
                        const bands = backend.spectrum.levels
                        const mirrored = []
                        for (let i = 0; i < bands.length; ++i)
                            mirrored.push(bands[i])
                        for (let i = bands.length - 1; i >= 0; --i)
                            mirrored.push(bands[i])
                        return mirrored
                    }
                    progress: 0
                    dimColor: theme.foreground
                    accent: theme.accent
                    prism: 0.85
                    patches: 2
                    hueSpan: 1
                    hueOffset: stage.hue
                    tipHue: 0.2
                    opacity: backend.playlist.count > 0 ? 0.4 : 0
                    Behavior on opacity { NumberAnimation { duration: 400 } }

                    property real turn: 0
                    shift: turn
                    NumberAnimation on turn {
                        from: 1
                        to: 0
                        duration: 240000
                        loops: Animation.Infinite
                        running: true
                        paused: !backend.playing
                    }
                }

                // The whole track around the button, lit up as far as it has played.
                WaveRing {
                    id: ring
                    anchors.centerIn: parent
                    // Only as big as the ring can get: it's redrawn every frame.
                    // Across the window, the track parts round the button.
                    horizontal: stage.horizontal
                    gap: horizontal ? Math.round(stage.buttonSize * 0.46) + 40 : 0
                    lineWidth: horizontal ? 3 : 0
                    width: horizontal ? stage.lineWidth : Math.min(stage.side, 2 * (stage.rest + reach * (1.25 + 0.6) + 12))
                    height: horizontal ? stage.height : width
                    levels: backend.waveform.levels
                    // From the analyser's smooth clock while playing, so the
                    // playhead glides rather than stepping with each report.
                    progress: seeker.pressed ? seeker.preview
                              : backend.duration <= 0 ? 0
                              : (backend.playing && backend.spectrum.clock >= 0 ? backend.spectrum.clock
                                                                                : backend.position) / backend.duration
                    // The theme's text colour throughout, quieter by opacity.
                    color: theme.foreground
                    dimColor: Qt.alpha(theme.foreground, 0.5)
                    accent: theme.accent
                    prism: 0.3
                    hueSpan: 0.25
                    hueOffset: stage.hue
                    tipHue: 0.1
                    live: backend.spectrum.levels
                    energy: backend.spectrum.beat
                    radius: stage.rest
                    reach: horizontal ? Math.max(0, Math.min(stage.buttonSize * 0.42, stage.height * 0.12))
                                      : Math.max(0, Math.min(stage.buttonSize * 0.5, (stage.side / 2 - stage.rest - 16) / 1.85))
                    opacity: backend.playlist.count > 0 ? 1 : 0.35
                    Behavior on opacity { NumberAnimation { duration: 250 } }
                }

                // The ring is the seek bar: press or drag on it to go there.
                MouseArea {
                    id: seeker
                    anchors.fill: ring
                    enabled: backend.currentIndex >= 0 && backend.duration > 0
                    hoverEnabled: true
                    cursorShape: containsMouse && ring.alongAt(mouseX, mouseY) >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                    property real preview: 0

                    onPressed: (mouse) => {
                        const along = ring.alongAt(mouse.x, mouse.y)
                        if (along < 0) {
                            mouse.accepted = false
                            return
                        }
                        preview = along
                    }
                    onPositionChanged: (mouse) => { if (pressed) preview = ring.alongAt(mouse.x, mouse.y, true) }
                    onReleased: backend.seek(Math.round(preview * backend.duration))
                }
            }

            // Without a visualization, a plain circle round the button, the
            // theme's text colour with two small patches of hue turning
            // slowly round with the wheel.
            Shape {
                id: halo
                anchors.centerIn: parent
                readonly property real outer: stage.rest
                readonly property real thickness: 2
                readonly property color tint: {
                    const hue = (Math.max(0, theme.accent.hsvHue) + stage.hue) % 1
                    return Qt.tint(theme.foreground, Qt.hsva(hue, 0.72, 1, 0.75))
                }
                width: 2 * outer
                height: width
                visible: stage.none
                opacity: stage.fade * (backend.playlist.count > 0 ? 0.55 : 0.25)
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: "transparent"
                    fillRule: ShapePath.OddEvenFill
                    fillGradient: ConicalGradient {
                        centerX: halo.outer
                        centerY: halo.outer
                        angle: stage.hue * 360
                        GradientStop { position: 0.0; color: theme.foreground }
                        GradientStop { position: 0.12; color: halo.tint }
                        GradientStop { position: 0.3; color: theme.foreground }
                        GradientStop { position: 0.55; color: theme.foreground }
                        GradientStop { position: 0.66; color: halo.tint }
                        GradientStop { position: 0.8; color: theme.foreground }
                        GradientStop { position: 1.0; color: theme.foreground }
                    }
                    // A ring: the outer circle with the inner one cut out.
                    PathAngleArc {
                        centerX: halo.outer; centerY: halo.outer
                        radiusX: halo.outer; radiusY: halo.outer
                        startAngle: 0; sweepAngle: 360
                    }
                    PathMove { x: halo.outer + halo.outer - halo.thickness; y: halo.outer }
                    PathAngleArc {
                        centerX: halo.outer; centerY: halo.outer
                        radiusX: halo.outer - halo.thickness; radiusY: halo.outer - halo.thickness
                        startAngle: 0; sweepAngle: 360
                        moveToStart: false
                    }
                }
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

            // Faint in the corners above the bar: how the music is drawn,
            // and about Hay.
            GhostButton {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.margins: 8
                iconPath: [Icons.radial, Icons.horizontal, Icons.hidden][backend.visualization]
                onClicked: backend.cycleVisualization()
            }
            GhostButton {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 8
                iconPath: Icons.info
                onClicked: win.aboutVisible = true
            }
        }

        PlaylistBar {
            id: bar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            // Opened, it lies over the window as far as its top edge has
            // been dragged.
            availableHeight: parent.height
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

        AboutOverlay {
            anchors.fill: parent
            visible: win.aboutVisible
        }
    }
}
