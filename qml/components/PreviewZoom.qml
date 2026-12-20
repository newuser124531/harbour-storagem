import QtQuick 2.0
import Sailfish.Silica 1.0

Row {
    id: tools
    property real zoom: 1
    property real minimum: 0.75
    property real maximum: 3
    signal requested(real value)
    spacing: Theme.paddingSmall
    readonly property real buttonWidth: (width - 2 * spacing) / 3

    ActionControl {
        width: tools.buttonWidth
        text: qsTr("Zoom out")
        enabled: tools.zoom > tools.minimum
        onClicked: tools.requested(tools.zoom / 1.25)
    }
    ActionControl {
        width: tools.buttonWidth
        text: qsTr("%1%").arg(Math.round(tools.zoom * 100))
        Accessible.name: qsTr("Reset zoom")
        enabled: Math.abs(tools.zoom - 1) > 0.01
        onClicked: tools.requested(1)
    }
    ActionControl {
        width: tools.buttonWidth
        text: qsTr("Zoom in")
        enabled: tools.zoom < tools.maximum
        onClicked: tools.requested(tools.zoom * 1.25)
    }
}
