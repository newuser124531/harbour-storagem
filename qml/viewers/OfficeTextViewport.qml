import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../SourcePreview.js" as SourcePreview

SilicaFlickable {
    id: surface
    property var preview: ({})
    property string fileName
    property bool offline
    property bool handoffFailed
    property real zoom: 1
    readonly property string bodyText: preview.table ? cellsMarkup(preview.text || "") : preview.text || ""
    readonly property bool failed: !preview.text
    signal openWithRequested()

    clip: true
    contentWidth: Math.max(width, body.width + 2 * Theme.horizontalPageMargin)
    contentHeight: content.height + Theme.paddingLarge
    // Let the pulley open at the top even when the whole preview fits on screen.
    boundsBehavior: Flickable.DragOverBounds
    flickableDirection: preview.table ? Flickable.HorizontalAndVerticalFlick : Flickable.VerticalFlick

    // The Office reader separates sheets with titles and cells with tabs.
    function cellsMarkup(text) {
        var markup = []
        var inTable = false
        text.split("\n").forEach(function(line) {
            var cells = line.split("\t")
            if (cells.length === 1) {
                if (inTable) markup.push("</table>")
                inTable = false
                if (line) markup.push("<h3>" + SourcePreview.escapeText(line) + "</h3>")
                return
            }
            if (!inTable) markup.push('<table border="1" cellspacing="0" cellpadding="6">')
            inTable = true
            markup.push("<tr><th>" + SourcePreview.escapeText(cells[0]) + "</th>")
            cells.slice(1).forEach(function(cell) {
                markup.push("<td>" + SourcePreview.escapeText(cell) + "</td>")
            })
            markup.push("</tr>")
        })
        if (inTable) markup.push("</table>")
        return markup.join("")
    }

    function resizeText(value) {
        var limit = Math.max(0, contentHeight - height)
        var position = limit ? contentY / limit : 0
        zoom = Math.max(0.75, Math.min(3, value))
        contentY = position * Math.max(0, contentHeight - height)
    }
    PullDownMenu {
        highlightColor: active ? app.accent : "transparent"
        backgroundColor: app.dockColor
        MenuItem {
            text: qsTranslate("NativePreviewPage", "Open with…")
            enabled: surface.offline ? liveAccount.offlineReady : liveAccount.active && !liveAccount.busy
            onClicked: surface.openWithRequested()
        }
    }
    Column {
        id: content
        width: surface.width
        spacing: Theme.paddingMedium
        WorkspaceHeading {
            pulley: true
            title: qsTranslate("NativePreviewPage", "Document")
            description: surface.fileName
        }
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
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            visible: surface.handoffFailed
            text: qsTranslate("LiveAccount", "Could not prepare a private preview.")
            wrapMode: Text.Wrap
            color: app.muted
        }
        PinchArea {
            width: surface.contentWidth
            height: body.implicitHeight
            property real startZoom
            onPinchStarted: startZoom = surface.zoom
            onPinchUpdated: surface.resizeText(startZoom * pinch.scale)
            onPinchFinished: surface.returnToBounds()
            Text {
                id: body
                x: Theme.horizontalPageMargin
                width: surface.preview.table ? Math.max(surface.width - 2 * x, implicitWidth) : surface.width - 2 * x
                text: surface.bodyText
                textFormat: surface.preview.table ? Text.RichText : Text.PlainText
                wrapMode: surface.preview.table ? Text.NoWrap : Text.Wrap
                font.pixelSize: Math.round((surface.preview.table ? app.fileMetaSize : app.fileTitleSize) * surface.zoom)
                font.family: Theme.fontFamily
                color: app.ink
            }
        }
    }
    VerticalScrollDecorator {}
}
