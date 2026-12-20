import QtQuick 2.0
import Sailfish.Silica 1.0

BackgroundItem {
    id: row
    property string kind: "next"
    property string title: ""
    property string detail: ""
    property color tint: app.accent
    property bool arrow: true
    property bool destructive: false
    property bool compactAction: false
    readonly property real inset: compactAction ? app.units(5) : app.workspaceMargin

    width: parent ? parent.width : 0
    height: Math.max(compactAction ? app.actionRowHeight : app.rowHeight,
                     Math.max(body.height, glyph.height) + app.units((compactAction ? 10 : 12) * app.density))
    Accessible.name: title
    Accessible.description: detail

    MFIcon {
        id: glyph
        anchors { left: parent.left; leftMargin: row.inset; verticalCenter: parent.verticalCenter }
        width: app.iconUnits(compactAction ? 18 : 19)
        ink: row.highlighted ? app.accent : row.destructive ? row.palette.errorColor : row.tint
        kind: row.kind
    }
    Column {
        id: body
        anchors {
            left: glyph.right
            leftMargin: app.units(compactAction ? 9 : 11)
            right: parent.right
            rightMargin: row.inset + (row.arrow ? marker.width + app.units(8) : 0)
            verticalCenter: parent.verticalCenter
        }
        spacing: app.units(4)
        Label {
            width: parent.width
            text: row.title
            color: row.destructive ? row.palette.errorColor : row.highlighted ? app.accent : app.ink
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.pixelSize: row.compactAction ? app.actionTitleSize : app.fileTitleSize
        }
        Label {
            width: parent.width
            visible: row.detail !== ""
            text: row.detail
            color: app.muted
            font.pixelSize: row.compactAction ? app.actionMetaSize : app.fileMetaSize
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
    }
    MFIcon {
        id: marker
        visible: row.arrow
        anchors { right: parent.right; rightMargin: row.inset; verticalCenter: parent.verticalCenter }
        width: app.iconUnits(16)
        kind: "next"
        ink: app.muted
    }
}
