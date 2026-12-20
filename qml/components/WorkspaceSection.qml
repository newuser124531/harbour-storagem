import QtQuick 2.0
import Sailfish.Silica 1.0

Item {
    id: section
    property string text: ""
    width: parent.width
    height: Math.max(app.units(32), title.implicitHeight + app.units(12))

    Label {
        id: title
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                  leftMargin: app.workspaceMargin; rightMargin: app.workspaceMargin; bottomMargin: app.units(7) }
        text: section.text
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignRight
        font.pixelSize: app.fileMetaSize
        color: app.accent
        wrapMode: Text.Wrap
    }
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                  leftMargin: app.workspaceMargin; rightMargin: app.workspaceMargin }
        height: Math.max(1, app.units(1))
        color: app.lineColor
    }
}
