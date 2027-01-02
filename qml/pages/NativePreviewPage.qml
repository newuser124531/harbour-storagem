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
    property bool handoffFailed
    readonly property bool available: documentUrl.toString() !== ""
    readonly property bool failed: viewer.status === Loader.Error || (viewer.item ? viewer.item.failed : false)

    function openWith() {
        if (kind === "office" || kind === "pdf") return liveAccount.openStagedPreview(previewTicket, fileName)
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
        if (kind === "office") {
            viewer.setSource(Qt.resolvedUrl("../viewers/OfficeTextViewport.qml"), {
                preview: liveAccount.readOfficePreview(documentUrl),
                fileName: page.fileName,
                copyId: page.copyId,
                itemId: page.itemId
            })
            return
        }
        var module = kind === "pdf" ? (liveAccount.storeBuild ? "BundledPdfViewport" : "PdfViewport") : "MediaViewport"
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
    SilicaFlickable {
        id: preview
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: height
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragOverBounds
        interactive: page.kind !== "office" || page.failed
        PreviewFileMenu {
            enabled: preview.interactive && page.available
            copyId: page.copyId
            itemId: page.itemId
            previewReady: page.available
            onOpenWithRequested: page.handoffFailed = page.openWith() === false
        }
        contentWidth: width
        Column {
            id: heading
            width: parent.width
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
                topMargin: page.kind === "office" ? 0 : Theme.paddingMedium
                bottom: parent.bottom
                left: parent.left
                right: parent.right
            }
            visible: page.available && !page.failed
        }
        Column {
            anchors { top: heading.bottom; left: parent.left; right: parent.right; margins: Theme.horizontalPageMargin }
            spacing: Theme.paddingMedium
            visible: !page.available || page.failed || page.handoffFailed
            Label {
                width: parent.width
                visible: !page.available || page.failed
                text: !page.available ? qsTr("Preview closed.") :
                      page.kind === "office" && viewer.status !== Loader.Error ?
                      qsTr("This file has no readable text or could not be parsed.") :
                      page.kind === "video" ? qsTr("This video could not be played here. Try opening it in Sailfish.") :
                      qsTr("This file could not be opened in Newuser Storage M.")
                color: app.muted
                wrapMode: Text.Wrap
            }
            ActionControl {
                text: qsTr("Open with…")
                kind: "document"
                visible: page.available && page.failed && (page.kind === "office" || page.kind === "pdf" || page.itemId !== "")
                enabled: page.copyId ? liveAccount.offlineReady : liveAccount.active && !liveAccount.busy
                onClicked: page.openWith()
            }
            Label {
                width: parent.width
                visible: (page.failed || page.handoffFailed) && liveAccount.status !== ""
                text: liveAccount.status
                textFormat: Text.PlainText
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
            }
        }
    }
}
