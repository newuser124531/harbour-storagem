import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Office.PDF 1.0 as Pdf
import "../components"

Item {
    id: surface
    property url documentUrl
    property string kind
    property real zoom: 1
    property bool singlePage: false
    property int pageIndex: 0
    property bool navigating: false
    readonly property bool failed: pdf.failure

    function bounds(value, minimum, maximum) {
        return Math.max(minimum, Math.min(maximum, value))
    }
    function pageTop(index) {
        return sheet.pageRectangle(index).y
    }
    function placePage(index) {
        if (!pdf.loaded || pdf.pageCount <= 0) return
        navigating = true
        pageIndex = bounds(index, 0, pdf.pageCount - 1)
        scroll.cancelFlick()
        scroll.contentY = bounds(pageTop(pageIndex), 0, Math.max(0, scroll.contentHeight - scroll.height))
        navigating = false
    }
    function resizePage(value) {
        if (!pdf.loaded || pdf.locked || pdf.pageCount <= 0) return
        var index = pageIndex
        zoom = bounds(value, 1, 3)
        placePage(index)
        scroll.contentX = bounds(scroll.contentX, 0, Math.max(0, scroll.contentWidth - scroll.width))
    }

    Pdf.Document {
        id: pdf
        source: surface.documentUrl.toString()
    }

    PinchArea {
        id: reader
        anchors { top: parent.top; bottom: tools.top; left: parent.left; right: parent.right }
        enabled: pdf.loaded && !pdf.locked
        property real startZoom
        onPinchStarted: startZoom = surface.zoom
        onPinchUpdated: surface.resizePage(startZoom * pinch.scale)
        Flickable {
            id: scroll
            anchors.fill: parent
            clip: true
            contentWidth: sheet.width
            contentHeight: sheet.height + (pdf.loaded && pdf.pageCount > 0 ?
                Math.max(0, height - sheet.pageRectangle(pdf.pageCount - 1).height) : 0)
            boundsBehavior: Flickable.StopAtBounds
            onMovementEnded: {
                if (!surface.singlePage && pdf.pageCount > 0) {
                    var first = 0, last = pdf.pageCount - 1
                    while (first < last) {
                        var middle = Math.ceil((first + last) / 2)
                        if (surface.pageTop(middle) <= contentY + 1) first = middle
                        else last = middle - 1
                    }
                    surface.pageIndex = first
                }
            }
            onContentYChanged: if (surface.singlePage && !surface.navigating && pdf.pageCount > 0) {
                var rect = sheet.pageRectangle(surface.pageIndex)
                var end = rect.y + Math.max(0, rect.height - height)
                var limited = surface.bounds(contentY, rect.y, end)
                if (contentY !== limited) contentY = limited
            }
            Pdf.Canvas {
                id: sheet
                document: pdf
                flickable: scroll
                width: scroll.width * surface.zoom
                spacing: Theme.paddingMedium
            }
        }
        // Blank the following page when the current one is shorter than the viewport.
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            readonly property var pageRect: pdf.loaded && pdf.pageCount > 0 ?
                sheet.pageRectangle(surface.pageIndex) : Qt.rect(0, 0, 0, 0)
            height: Math.max(0, reader.height - (pageRect.y + pageRect.height - scroll.contentY))
            visible: surface.singlePage && pdf.loaded && !pdf.locked && height > 0
            color: app.plain ? app.canvasColor : app.neutralSurface
        }
    }
    BusyIndicator {
        anchors.centerIn: reader
        running: !pdf.loaded && !pdf.failure && !pdf.locked
        size: BusyIndicatorSize.Medium
    }
    Column {
        anchors.centerIn: reader
        width: reader.width
        visible: pdf.locked
        TextField {
            id: unlock
            width: parent.width
            label: qsTr("PDF password")
            placeholderText: label
            echoMode: TextInput.Password
            EnterKey.enabled: text !== ""
            EnterKey.onClicked: {
                pdf.password = text
                text = ""
                focus = false
            }
        }
        ActionControl {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Unlock PDF")
            enabled: unlock.text !== ""
            onClicked: {
                pdf.password = unlock.text
                unlock.text = ""
                unlock.focus = false
            }
        }
    }
    Column {
        id: tools
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.paddingSmall }
        height: visible ? implicitHeight : 0
        spacing: Theme.paddingSmall
        visible: pdf.loaded && !pdf.locked && pdf.pageCount > 0
        Row {
            id: pager
            width: parent.width
            spacing: Theme.paddingSmall
            height: Math.max(previous.height, next.height, pageCount.implicitHeight)
            readonly property real arrowWidth: Math.max(Theme.itemSizeMedium, width / 4)
            ActionControl {
                id: previous
                width: pager.arrowWidth
                minimumHeight: Theme.itemSizeMedium
                kind: "back"; text: qsTr("Previous")
                enabled: surface.pageIndex > 0
                onClicked: surface.placePage(surface.pageIndex - 1)
            }
            Label {
                id: pageCount
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, parent.width - 2 * pager.arrowWidth - 2 * pager.spacing)
                text: qsTr("%1 of %2").arg(surface.pageIndex + 1).arg(pdf.pageCount)
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }
            ActionControl {
                id: next
                width: pager.arrowWidth
                minimumHeight: Theme.itemSizeMedium
                kind: "next"; text: qsTr("Next")
                enabled: surface.pageIndex + 1 < pdf.pageCount
                onClicked: surface.placePage(surface.pageIndex + 1)
            }
        }
        SegmentedControl {
            width: parent.width
            choices: [{key: "scroll", title: qsTr("Continuous")}, {key: "page", title: qsTr("Single page")}]
            currentKey: surface.singlePage ? "page" : "scroll"
            onSelected: {
                surface.singlePage = key === "page"
                surface.placePage(surface.pageIndex)
            }
        }
        PreviewZoom {
            width: parent.width
            minimum: 1
            zoom: surface.zoom
            onRequested: surface.resizePage(value)
        }
    }
}
