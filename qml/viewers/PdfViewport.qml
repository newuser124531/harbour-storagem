import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Office.PDF 1.0 as Pdf
import "../components"

Item {
    id: surface
    property url documentUrl
    property string kind
    property real zoom: 1
    readonly property bool failed: pdf.failure

    Pdf.Document {
        id: pdf
        source: surface.documentUrl.toString()
    }

    Flickable {
        id: scroll
        anchors { top: parent.top; bottom: tools.top; left: parent.left; right: parent.right }
        clip: true
        contentWidth: sheet.width
        contentHeight: sheet.height
        boundsBehavior: Flickable.StopAtBounds
        Pdf.Canvas {
            id: sheet
            document: pdf
            flickable: scroll
            width: scroll.width * surface.zoom
            spacing: Theme.paddingMedium
        }
    }
    BusyIndicator {
        anchors.centerIn: scroll
        running: !pdf.loaded && !pdf.failure && !pdf.locked
        size: BusyIndicatorSize.Medium
    }
    Column {
        anchors.centerIn: scroll
        width: scroll.width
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
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.paddingSmall }
        visible: pdf.loaded && !pdf.locked
        HeaderAction {
            kind: "back"; description: qsTr("Previous page")
            enabled: sheet.currentPage > 0
            onClicked: scroll.contentY = Math.max(0, sheet.pageRectangle(sheet.currentPage - 1).y)
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, parent.width - 3 * app.controlSize)
            text: qsTr("%1 of %2").arg(sheet.currentPage + 1).arg(pdf.pageCount)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
        HeaderAction {
            kind: "next"; description: qsTr("Next page")
            enabled: sheet.currentPage + 1 < pdf.pageCount
            onClicked: scroll.contentY = Math.max(0, sheet.pageRectangle(sheet.currentPage + 1).y)
        }
        HeaderAction {
            kind: surface.zoom === 1 ? "plus" : "image"
            description: surface.zoom === 1 ? qsTr("Zoom in") : qsTr("Fit width")
            onClicked: {
                var oldPage = sheet.currentPage
                surface.zoom = surface.zoom === 1 ? 2 : 1
                scroll.contentX = 0
                scroll.contentY = Math.max(0, sheet.pageRectangle(oldPage).y)
            }
        }
    }
}
