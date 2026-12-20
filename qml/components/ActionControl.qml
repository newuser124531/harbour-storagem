import QtQuick 2.0
import Sailfish.Silica 1.0

BackgroundItem {
    id: control
    property string text: ""
    property string kind: ""
    property bool primary: false
    property bool leading: false
    property bool quiet: false
    property color iconColor: ink
    property color labelColor: ink
    property real minimumHeight: app.controlSize
    property real cornerRadius: app.units(8)
    property real horizontalPadding: app.units(10)
    readonly property real iconSpace: kind === "" ? 0 : icon.width + contents.spacing
    readonly property color ink: primary && enabled ? app.accent : app.ink

    width: implicitWidth
    implicitWidth: Math.max(app.controlSize, label.implicitWidth + iconSpace + 2 * horizontalPadding)
    readonly property real preferredHeight: Math.max(minimumHeight, contents.implicitHeight + app.units(14))
    height: preferredHeight
    highlightedColor: "transparent"
    Accessible.name: text
    opacity: enabled ? 1 : 0.5

    Rectangle {
        anchors.fill: parent
        radius: control.cornerRadius
        color: control.highlighted ? Theme.rgba(app.accent, 0.24) :
               control.primary && control.enabled ? app.accentWash :
               control.quiet ? "transparent" : app.controlColor
    }
    Row {
        id: contents
        anchors {
            verticalCenter: parent.verticalCenter
            left: control.leading ? parent.left : undefined
            leftMargin: control.horizontalPadding
            horizontalCenter: control.leading ? undefined : parent.horizontalCenter
        }
        spacing: app.units(8)
        MFIcon {
            id: icon
            anchors.verticalCenter: parent.verticalCenter
            width: app.iconUnits(18)
            visible: control.kind !== ""
            kind: control.kind
            ink: control.iconColor
        }
        Label {
            id: label
            width: Math.min(implicitWidth, Math.max(1, control.width - 2 * control.horizontalPadding - control.iconSpace))
            anchors.verticalCenter: parent.verticalCenter
            text: control.text
            textFormat: Text.PlainText
            color: control.labelColor
            font.pixelSize: app.fileTitleSize
            font.weight: control.primary ? Font.DemiBold : Font.Normal
            wrapMode: Text.Wrap
            horizontalAlignment: control.leading ? Text.AlignLeft : Text.AlignHCenter
        }
    }
}
