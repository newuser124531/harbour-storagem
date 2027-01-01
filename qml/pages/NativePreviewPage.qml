import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property url documentUrl
    property int previewTicket
    property string kind
    property string fileName
    property string copyId
    property string itemId
    readonly property bool available: documentUrl.toString() !== ""
    readonly property bool externalPdf: kind === "pdf" && liveAccount.storeBuild
    readonly property bool failed: externalPdf || viewer.status === Loader.Error || (viewer.item ? viewer.item.failed : false)

    function openWith() {
        if (kind === "office" || externalPdf) return liveAccount.openStagedPreview(previewTicket, fileName)
        if (copyId) liveAccount.openWithOffline(copyId, itemId)
        else liveAccount.openWithCloud(itemId)
    }

    function closeDocument() {
        var ticket = previewTicket
        previewTicket = 0
        if (viewer.item && viewer.item.close) viewer.item.close()
        viewer.source = ""
        documentUrl = ""
        fileName = ""
        liveAccount.releasePreview(ticket)
    }

    Component.onCompleted: {
        if (externalPdf) return
        if (kind === "office") {
            viewer.setSource(Qt.resolvedUrl("../viewers/OfficeTextViewport.qml"), {
                preview: liveAccount.readOfficePreview(documentUrl),
                fileName: page.fileName,
                offline: page.copyId !== ""
            })
            return
        }
        var module = kind === "pdf" ? "PdfViewport" : "MediaViewport"
        viewer.setSource(Qt.resolvedUrl("../viewers/" + module + ".qml"), {
            documentUrl: page.documentUrl, kind: page.kind
        })
    }
    onStatusChanged: if (status === PageStatus.Deactivating) closeDocument()
    Component.onDestruction: if (previewTicket) liveAccount.releasePreview(previewTicket)
    Connections {
        target: liveAccount
        onPreviewCleared: if (page.available) page.closeDocument()
    }
    Connections {
        target: page.kind === "office" ? viewer.item : null
        onOpenWithRequested: viewer.item.handoffFailed = !page.openWith()
    }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    Column {
        id: heading
        width: parent.width
        y: app.topSafeInset
        visible: page.kind !== "office" || !viewer.visible
        PageHeader {
            title: page.kind === "pdf" || page.kind === "office" ? qsTr("Document") :
                   page.kind === "video" ? qsTr("Video") : qsTr("Audio")
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2*x
            text: page.fileName
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }
    Loader {
        id: viewer
        anchors {
            top: page.kind === "office" ? parent.top : heading.bottom
            topMargin: page.kind === "office" ? app.topSafeInset : Theme.paddingMedium
            bottom: parent.bottom
            bottomMargin: app.bottomSafeInset
            left: parent.left
            right: parent.right
        }
        visible: page.available && !page.failed
    }
    Column {
        anchors { top: heading.bottom; left: parent.left; right: parent.right; margins: Theme.horizontalPageMargin }
        spacing: Theme.paddingMedium
        visible: !page.available || page.failed
        Label {
            width: parent.width
            text: !page.available ? qsTr("Preview closed.") :
                  page.kind === "office" && viewer.status !== Loader.Error ?
                  qsTr("This file has no readable text or could not be parsed.") :
                  page.externalPdf ? qsTr("Open this PDF in a compatible Sailfish app.") :
                  viewer.status === Loader.Error && page.kind === "pdf" ?
                  qsTr("This PDF preview uses the Sailfish Documents PDF viewer.") :
                  page.kind === "video" ? qsTr("This video could not be played here. Try opening it in Sailfish.") :
                  qsTr("This file could not be opened in Newuser Storage M.")
            color: app.muted
            wrapMode: Text.Wrap
        }
        ActionControl {
            text: qsTr("Open with…")
            kind: "document"
            visible: page.available && page.failed && (page.kind === "office" || page.externalPdf || page.itemId !== "")
            enabled: page.copyId ? liveAccount.offlineReady : liveAccount.active && !liveAccount.busy
            onClicked: page.openWith()
        }
        Label {
            width: parent.width
            visible: page.failed && liveAccount.status !== ""
            text: liveAccount.status
            textFormat: Text.PlainText
            font.pixelSize: app.fileMetaSize
            wrapMode: Text.Wrap
        }
    }
}
