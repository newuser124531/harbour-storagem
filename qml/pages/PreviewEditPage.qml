import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property int previewTicket
    property bool awaitingPdf
    property var returnPage
    property var savedReturnPage
    property string targetFolder
    property string targetName
    property var file: ({})
    property bool ready
    property bool uploading
    property bool attempted
    property int attempts
    readonly property bool canSave: ready && liveAccount.active && !liveAccount.busy
    backNavigation: !uploading

    function checkOutput() {
        if (liveAccount.previewEditReady(previewTicket)) {
            ready = true
            return
        }
        if (++attempts >= 300) awaitingPdf = false
    }

    function uploadEdit(newVersion) {
        attempted = true
        uploading = liveAccount.savePreviewEdit(previewTicket, newVersion, targetFolder, copyName.text.trim())
    }

    Component.onCompleted: {
        file = liveAccount.previewEditInfo(previewTicket)
        if (file.name) {
            var dot = file.name.lastIndexOf(".")
            copyName.text = (dot > 0 ? file.name.slice(0, dot) + " (2)" + file.name.slice(dot) : file.name)
        }
        if (liveAccount.canMutate) {
            targetFolder = liveAccount.folderId
            targetName = liveAccount.driveTitle
        }
        checkOutput()
    }
    Component.onDestruction: liveAccount.discardPreviewEdit(previewTicket)
    Timer {
        interval: 200
        repeat: true
        running: page.awaitingPdf && !page.ready
        onTriggered: page.checkOutput()
    }
    Connections {
        target: liveAccount
        onChanged: if (page.uploading && !liveAccount.transferring) page.uploading = false
        onPreviewEditSaved: if (ticket === page.previewTicket && page.status === PageStatus.Active) {
            page.uploading = false
            pageStack.pop(page.savedReturnPage || page.returnPage)
        }
        onPreviewCleared: if (page.returnPage && pageStack.find(function(item) { return item === page })) {
            pageStack.completeAnimation()
            pageStack.pop(page.returnPage, PageStackAction.Immediate)
        }
    }

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: content.height + Theme.paddingLarge
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTranslate("SaveEditDialog", "Save edited copy") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.file.name || ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: visible
                visible: (page.awaitingPdf && !page.ready) || page.uploading
                size: BusyIndicatorSize.Medium
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: (!page.ready && !page.awaitingPdf) || (page.ready && !liveAccount.active) ||
                         (page.attempted && liveAccount.status !== "")
                text: !page.ready ? qsTranslate("LiveAccount", "Could not prepare the edited file.") :
                      !liveAccount.active ? qsTranslate("RememberedSignInPage", "Sign in to MEGA first, then return here.") :
                      liveAccount.status
                color: Theme.secondaryColor
                wrapMode: Text.Wrap
            }
            HubRow {
                kind: "upload"
                title: qsTranslate("SaveEditDialog", "Upload version")
                visible: page.ready && page.file.canVersion === true
                enabled: page.canSave
                onClicked: page.uploadEdit(true)
            }
            Column {
                width: parent.width
                visible: page.ready
                SectionHeader { text: qsTranslate("SaveDownloadDialog", "Save a copy") }
                TextField {
                    id: copyName
                    width: parent.width
                    label: qsTranslate("FileActionDialog", "Name")
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                }
                HubRow {
                    kind: "folder"
                    title: qsTranslate("UploadDialog", "Destination")
                    detail: page.targetName
                    enabled: page.canSave
                    onClicked: pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {
                        destinationMode: "upload", uploadDialog: page
                    })
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTranslate("SaveDownloadDialog", "Save a copy")
                    enabled: page.canSave && liveAccount.canMutate && page.targetFolder === liveAccount.folderId &&
                             page.targetFolder !== "" && copyName.text.trim() !== ""
                    onClicked: page.uploadEdit(false)
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
