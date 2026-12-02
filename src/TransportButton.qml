import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

AbstractButton {
    id: button
    property string iconPath
    property bool active: false
    property bool round: false
    property int size: 40

    implicitWidth: size
    implicitHeight: size
    hoverEnabled: true
    // Keeps Space and the arrows on their window-wide shortcuts.
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        radius: button.round ? width / 2 : Math.min(4, theme.radius)
        color: button.pressed ? theme.line : button.hovered ? theme.hover : "transparent"
    }

    contentItem: Item {
        PathIcon {
            anchors.centerIn: parent
            width: Math.round(button.size * 0.55)
            height: width
            path: button.iconPath
            color: button.active ? theme.accent : button.enabled ? theme.foreground : theme.faint
        }
    }

}
