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
    property int section: 0
    readonly property var sheets: preview.sheets || []
    readonly property var charts: preview.charts || []
    readonly property bool showCharts: charts.length > 0 && section === sheets.length
    readonly property string bodyText: liveMarkup()
    readonly property bool failed: !preview.text && !preview.markup
    signal openWithRequested()

    clip: true
    contentWidth: Math.max(width, body.width + 2 * Theme.horizontalPageMargin)
    contentHeight: content.height + Theme.paddingLarge
    // Let the pulley open at the top even when the whole preview fits on screen.
    boundsBehavior: Flickable.DragOverBounds
    flickableDirection: preview.table ? Flickable.HorizontalAndVerticalFlick : Flickable.VerticalFlick

    function liveMarkup() {
        if (showCharts) return ""
        if (sheets.length) return cellsMarkup(sheets[Math.min(section, sheets.length - 1)].rows || "")
        if (!preview.markup) return preview.text || ""
        var assetMap = {}
        var assets = preview.assets || []
        assets.forEach(function(asset) { assetMap[asset.slot] = asset })
        return preview.markup.replace(/<img src="storagem-preview-asset-(\d+)"\/>/g, function(mark, slot) {
            var asset = assetMap[slot]
            if (!asset) return ""
            var maximum = Math.max(1, width - 2 * Theme.horizontalPageMargin)
            var fitted = Math.min(asset.width, Math.floor(maximum * 0.95))
            return '<img width="' + fitted + '" src="' + SourcePreview.escapeText(asset.url.toString()) + '"/>'
        })
    }

    // Show sparse row numbers and empty columns exactly as stored in the sheet.
    function cellsMarkup(text) {
        var rows = text.split("\n").filter(function(line) { return line.indexOf("\t") > 0 }).slice(0, 256)
            .map(function(line) { return line.split("\t") })
        if (!rows.length) return ""
        var columns = rows.reduce(function(count, row) { return Math.max(count, row.length - 1) }, 0)
        var markup = ['<table border="1" cellspacing="0" cellpadding="6"><tr><th></th>']
        for (var col = 0; col < columns; ++col) {
            var heading = col < 26 ? "" : String.fromCharCode(64 + Math.floor(col / 26))
            markup.push("<th>" + heading + String.fromCharCode(65 + col % 26) + "</th>")
        }
        markup.push("</tr>")
        rows.forEach(function(row) {
            markup.push("<tr><th>" + SourcePreview.escapeText(row[0]) + "</th>")
            for (var col = 0; col < columns; ++col) {
                var cell = row[col + 1] || ""
                var limit = cell.length > 80 ? cell.slice(0, 79) + "…" : cell
                markup.push("<td>" + SourcePreview.escapeText(limit) + "</td>")
            }
            markup.push("</tr>")
        })
        return markup.join("") + "</table>"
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
        ComboBox {
            width: parent.width
            visible: surface.sheets.length > 1 || surface.charts.length > 0
            label: qsTr("Sheet")
            onCurrentIndexChanged: {
                surface.section = Math.max(0, currentIndex)
                surface.contentX = 0
            }
            menu: ContextMenu {
                Repeater {
                    model: surface.sheets.length + (surface.charts.length > 0 ? 1 : 0)
                    MenuItem {
                        text: index < surface.sheets.length ?
                              (surface.sheets[index].name || qsTr("Sheet %1").arg(index + 1)) : qsTr("Charts")
                    }
                }
            }
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            visible: surface.preview.truncated === true ||
                     (!surface.showCharts && surface.sheets.length &&
                      surface.sheets[Math.min(surface.section, surface.sheets.length - 1)].rows.split("\n").length > 257)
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
            visible: !surface.showCharts
            property real startZoom
            onPinchStarted: startZoom = surface.zoom
            onPinchUpdated: surface.resizeText(startZoom * pinch.scale)
            onPinchFinished: surface.returnToBounds()
            Text {
                id: body
                x: Theme.horizontalPageMargin
                width: surface.preview.table ? Math.max(surface.width - 2 * x, implicitWidth) : surface.width - 2 * x
                text: surface.bodyText
                textFormat: surface.preview.table || surface.preview.markup ? Text.RichText : Text.PlainText
                wrapMode: surface.preview.table ? Text.NoWrap : Text.Wrap
                font.pixelSize: Math.round((surface.preview.table ? app.fileMetaSize : app.fileTitleSize) * surface.zoom)
                font.family: Theme.fontFamily
                color: app.ink
            }
        }
        Repeater {
            model: surface.showCharts ? surface.charts : []
            delegate: Column {
                x: Theme.horizontalPageMargin
                width: content.width - 2 * x
                spacing: Theme.paddingSmall
                Label { text: qsTr("Chart %1").arg(index + 1); color: app.accent }
                Canvas {
                    width: parent.width
                    height: Theme.itemSizeLarge * 2
                    property var values: modelData
                    onValuesChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        if (!values || !values.length) return
                        var peak = values.reduce(function(result, value) {
                            return Math.max(result, Math.abs(value))
                        }, 1)
                        var upper = 0, lower = 0
                        for (var i = 0; i < values.length; ++i) {
                            upper = Math.max(upper, values[i] / peak)
                            lower = Math.min(lower, values[i] / peak)
                        }
                        var span = upper - lower || 1
                        var plot = height - 2 * Theme.paddingMedium
                        var baseline = Theme.paddingMedium + upper * plot / span
                        var step = width / values.length
                        ctx.fillStyle = app.accent.toString()
                        for (var n = 0; n < values.length; ++n) {
                            var size = (values[n] / peak) * plot / span
                            ctx.fillRect(n * step + step * 0.15, baseline - Math.max(0, size),
                                         Math.max(1, step * 0.7), Math.max(1, Math.abs(size)))
                        }
                        ctx.fillStyle = app.muted.toString()
                        ctx.fillRect(0, baseline, width, 1)
                    }
                }
                Label {
                    width: parent.width
                    text: modelData.map(function(value) {
                        return Number(value).toLocaleString(Qt.locale(), "g", 7)
                    }).join(" · ")
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeSmall
                    color: app.muted
                }
            }
        }
    }
    VerticalScrollDecorator {}
}
