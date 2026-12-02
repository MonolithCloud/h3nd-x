import QtQuick
import QtQuick.Shapes

// A single-colour icon from an SVG path, so it can take the theme accent.
Item {
    id: icon
    property string path
    property color color: theme.foreground
    implicitWidth: 24
    implicitHeight: 24

    Shape {
        width: 24
        height: 24
        scale: Math.min(icon.width, icon.height) / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: icon.color
            strokeColor: "transparent"
            fillRule: ShapePath.WindingFill
            PathSvg { path: icon.path }
        }
    }
}
