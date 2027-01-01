import QtQuick 2.0
import Sailfish.Silica 1.0
import DriveFish.Media 1.0
import "../components"

Item {
    id: reader
    property url documentUrl
    property string kind
    property real zoom: 1
    readonly property bool failed: sheet.failed

    function goTo(index) {
        zoom = 1
        scroll.contentX = 0
        scroll.contentY = 0
        sheet.page = index
    }
    function close() { sheet.source = "" }

    PinchArea {
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: tools.top }
        clip: true
        property real initialZoom
        property point origin
        enabled: sheet.pageCount > 0
        onPinchStarted: {
            scroll.cancelFlick()
            initialZoom = reader.zoom
            origin = Qt.point((scroll.contentX + pinch.center.x) / initialZoom,
                              (scroll.contentY + pinch.center.y) / initialZoom)
        }
        onPinchUpdated: {
            reader.zoom = Math.max(1, Math.min(3, initialZoom * pinch.scale))
            scroll.contentX = Math.max(0, Math.min(scroll.contentWidth - scroll.width,
                origin.x * reader.zoom - pinch.center.x))
            scroll.contentY = Math.max(0, Math.min(scroll.contentHeight - scroll.height,
                origin.y * reader.zoom - pinch.center.y))
        }
        Flickable {
            id: scroll
            anchors.fill: parent
            contentWidth: sheet.width
            contentHeight: sheet.height
            boundsBehavior: Flickable.StopAtBounds
            PdfPreview {
                id: sheet
                source: reader.documentUrl
                width: scroll.width * reader.zoom
                height: width * aspect
            }
            VerticalScrollDecorator {}
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        running: sheet.busy
        size: BusyIndicatorSize.Medium
    }
    Column {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.horizontalPageMargin
        visible: sheet.locked
        TextField {
            id: password
            width: parent.width
            label: qsTranslate("PdfViewport", "PDF password")
            placeholderText: label
            echoMode: TextInput.Password
            EnterKey.enabled: text !== ""
            EnterKey.onClicked: unlock.clicked()
        }
        ActionControl {
            id: unlock
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTranslate("PdfViewport", "Unlock PDF")
            enabled: password.text !== ""
            onClicked: {
                sheet.unlock(password.text)
                password.text = ""
                password.focus = false
            }
        }
    }
    Row {
        id: tools
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
        visible: sheet.pageCount > 1
        height: visible ? implicitHeight : 0
        spacing: Theme.paddingSmall
        HeaderAction {
            kind: "back"
            description: qsTranslate("OfflinePreviewPage", "Previous")
            enabled: !sheet.busy && sheet.page > 0
            onClicked: reader.goTo(sheet.page - 1)
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTranslate("PdfViewport", "%1 of %2").arg(sheet.page + 1).arg(sheet.pageCount)
            color: app.muted
            font.pixelSize: app.fileMetaSize
        }
        HeaderAction {
            kind: "next"
            description: qsTranslate("OfflinePreviewPage", "Next")
            enabled: !sheet.busy && sheet.page + 1 < sheet.pageCount
            onClicked: reader.goTo(sheet.page + 1)
        }
    }
}
