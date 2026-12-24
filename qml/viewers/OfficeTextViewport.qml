import QtQuick 2.0
import Sailfish.Silica 1.0
import "../SourcePreview.js" as SourcePreview

Item {
    id: surface
    property var preview: ({})
    property real zoom: 1
    readonly property string bodyText: preview.table ? cellsMarkup(preview.text || "") : preview.text || ""
    readonly property bool failed: !preview.text
    signal openWithRequested()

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
        var limit = Math.max(0, scroll.contentHeight - scroll.height)
        var position = limit ? scroll.contentY / limit : 0
        zoom = Math.max(0.75, Math.min(3, value))
        scroll.contentY = position * Math.max(0, scroll.contentHeight - scroll.height)
    }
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
    PinchArea {
        anchors { top: caption.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }
        property real startZoom
        onPinchStarted: startZoom = surface.zoom
        onPinchUpdated: surface.resizeText(startZoom * pinch.scale)
        onPinchFinished: scroll.returnToBounds()
        SilicaFlickable {
            id: scroll
            anchors.fill: parent
            clip: true
            contentWidth: body.width + 2 * Theme.horizontalPageMargin
            contentHeight: body.height + 2 * Theme.paddingMedium
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: surface.preview.table ? Flickable.HorizontalAndVerticalFlick : Flickable.VerticalFlick
            PullDownMenu {
                MenuItem {
                    text: qsTranslate("NativePreviewPage", "Open with…")
                    onClicked: surface.openWithRequested()
                }
            }
            Text {
                id: body
                x: Theme.horizontalPageMargin
                y: Theme.paddingMedium
                width: surface.preview.table ? Math.max(scroll.width - 2 * x, implicitWidth) : scroll.width - 2 * x
                text: surface.bodyText
                textFormat: surface.preview.table ? Text.RichText : Text.PlainText
                wrapMode: surface.preview.table ? Text.NoWrap : Text.Wrap
                font.pixelSize: Math.round((surface.preview.table ? app.fileMetaSize : app.fileTitleSize) * surface.zoom)
                font.family: Theme.fontFamily
                color: app.ink
            }
            VerticalScrollDecorator {}
        }
    }
}
