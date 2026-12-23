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
    function pageAt(y) {
        var first = 0, last = pdf.pageCount - 1
        while (first < last) {
            var middle = Math.ceil((first + last) / 2)
            if (pageTop(middle) <= y) first = middle
            else last = middle - 1
        }
        return first
    }
    function placePage(index) {
        if (!pdf.loaded || pdf.pageCount <= 0) return
        navigating = true
        pageIndex = bounds(index, 0, pdf.pageCount - 1)
        scroll.cancelFlick()
        scroll.contentY = bounds(pageTop(pageIndex), 0, Math.max(0, scroll.contentHeight - scroll.height))
        navigating = false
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
        property int anchorPage
        property real anchorX
        property real anchorY
        onPinchStarted: {
            scroll.cancelFlick()
            startZoom = surface.zoom
            var y = scroll.contentY + pinch.center.y
            anchorPage = surface.singlePage ? surface.pageIndex : surface.pageAt(y)
            var rect = sheet.pageRectangle(anchorPage)
            anchorX = (scroll.contentX + pinch.center.x) / Math.max(1, sheet.width)
            anchorY = surface.bounds((y - rect.y) / Math.max(1, rect.height), 0, 1)
        }
        onPinchUpdated: {
            surface.navigating = true
            surface.zoom = surface.bounds(startZoom * pinch.scale, 1, 3)
            var rect = sheet.pageRectangle(anchorPage)
            var minimum = surface.singlePage ? rect.y : 0
            var maximum = surface.singlePage ? rect.y + Math.max(0, rect.height - scroll.height) :
                Math.max(0, scroll.contentHeight - scroll.height)
            scroll.contentY = surface.bounds(rect.y + anchorY * rect.height - pinch.center.y, minimum, maximum)
            scroll.contentX = surface.bounds(anchorX * sheet.width - pinch.center.x, 0,
                                             Math.max(0, scroll.contentWidth - scroll.width))
            surface.navigating = false
        }
        onPinchFinished: if (!surface.singlePage) surface.pageIndex = surface.pageAt(scroll.contentY + 1)
        Flickable {
            id: scroll
            anchors.fill: parent
            clip: true
            contentWidth: sheet.width
            contentHeight: sheet.height + (pdf.loaded && pdf.pageCount > 0 ?
                Math.max(0, height - sheet.pageRectangle(pdf.pageCount - 1).height) : 0)
            boundsBehavior: Flickable.StopAtBounds
            onMovementEnded: if (!surface.singlePage && pdf.pageCount > 0)
                surface.pageIndex = surface.pageAt(contentY + 1)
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
    Row {
        id: tools
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Theme.paddingSmall }
        height: visible ? implicitHeight : 0
        visible: pdf.loaded && !pdf.locked && pdf.pageCount > 1
        HeaderAction {
            kind: "back"; description: qsTr("Previous")
            enabled: surface.pageIndex > 0
            onClicked: surface.placePage(surface.pageIndex - 1)
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Math.max(0, surface.width - 3 * app.controlSize - 2 * Theme.paddingSmall))
            text: qsTr("%1 of %2").arg(surface.pageIndex + 1).arg(pdf.pageCount)
            elide: Text.ElideRight
            font.pixelSize: app.fileMetaSize
        }
        HeaderAction {
            kind: "next"; description: qsTr("Next")
            enabled: surface.pageIndex + 1 < pdf.pageCount
            onClicked: surface.placePage(surface.pageIndex + 1)
        }
        HeaderAction {
            kind: surface.singlePage ? "list" : "document"
            description: surface.singlePage ? qsTr("Continuous") : qsTr("Single page")
            onClicked: {
                surface.singlePage = !surface.singlePage
                surface.placePage(surface.pageIndex)
            }
        }
    }
}
