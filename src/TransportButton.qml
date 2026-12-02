import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

AbstractButton {
    id: button
    property string iconPath
    property bool active: false
    property bool round: false
    property int size: 40
    property string tip

    implicitWidth: size
    implicitHeight: size
    hoverEnabled: true
    // Keeps Space and the arrows on their window-wide shortcuts.
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        radius: button.round ? width / 2 : Math.min(4, theme.radius)
        color: button.pressed ? "#2c2c33" : button.hovered ? "#222228" : "transparent"
    }

    contentItem: Item {
        PathIcon {
            anchors.centerIn: parent
            width: Math.round(button.size * 0.55)
            height: width
            path: button.iconPath
            color: button.active ? theme.accent : button.enabled ? "#e6e6ea" : "#55555c"
        }
    }

    ToolTip.visible: hovered && tip.length > 0
    ToolTip.delay: 700
    ToolTip.text: tip
}
