import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Item {
    id: surface
    property var preview: ({})
    property real zoom: 1
    function resizeText(value) {
        var limit = Math.max(0, scroll.contentHeight - scroll.height)
        var position = limit ? scroll.contentY / limit : 0
        zoom = Math.max(0.75, Math.min(3, value))
        scroll.contentY = position * Math.max(0, scroll.contentHeight - scroll.height)
    }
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
    PreviewZoom {
        id: tools
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.horizontalPageMargin }
        zoom: surface.zoom
        onRequested: surface.resizeText(value)
    }
    PinchArea {
        anchors { top: caption.bottom; bottom: tools.top; left: parent.left; right: parent.right }
        property real startZoom
        onPinchStarted: startZoom = surface.zoom
        onPinchUpdated: surface.resizeText(startZoom * pinch.scale)
        SilicaFlickable {
            id: scroll
            anchors.fill: parent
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
                font.pixelSize: Math.round(app.fileTitleSize * surface.zoom)
                font.family: surface.preview.table ? "monospace" : Theme.fontFamily
                color: app.ink
            }
            VerticalScrollDecorator {}
        }
    }
}
