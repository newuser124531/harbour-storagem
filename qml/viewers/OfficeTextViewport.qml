import QtQuick 2.0
import Sailfish.Silica 1.0

Item {
    id: surface
    property var preview: ({})
    readonly property bool failed: !preview.text
    Column {
        id: caption
        width: parent.width
        spacing: Theme.paddingSmall
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: surface.preview.table ? qsTr("Cell values") : qsTr("Document text")
            color: app.accent
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            visible: surface.preview.truncated === true
            text: qsTr("This preview shows part of the file.")
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontSizeSmall
            color: app.muted
        }
    }
    SilicaFlickable {
        id: scroll
        anchors { top: caption.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }
        clip: true
        contentWidth: body.width + 2 * Theme.horizontalPageMargin
        contentHeight: body.height + 2 * Theme.paddingMedium
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: surface.preview.table ? Flickable.HorizontalAndVerticalFlick : Flickable.VerticalFlick
        Text {
            id: body
            x: Theme.horizontalPageMargin
            y: Theme.paddingMedium
            width: surface.preview.table ? Math.max(scroll.width - 2 * x, implicitWidth) : scroll.width - 2 * x
            text: surface.preview.text || ""
            textFormat: Text.PlainText
            wrapMode: surface.preview.table ? Text.NoWrap : Text.Wrap
            font.pixelSize: app.fileTitleSize
            font.family: surface.preview.table ? "monospace" : Theme.fontFamily
            color: app.ink
        }
        VerticalScrollDecorator {}
    }
}
