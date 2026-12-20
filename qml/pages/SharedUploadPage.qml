import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    objectName: "sharedUploadPage"
    property string folderId: ""
    property bool requested: false
    readonly property string destinationId: liveAccount.queuedUploadFolderId || folderId
    readonly property bool hasFiles: liveAccount.sharedFileCount > 0
    readonly property bool folderReady: liveAccount.folderId !== "" && liveAccount.viewMode === "" &&
        (destinationId ? liveAccount.folderId === destinationId : !liveAccount.hasParent)
    readonly property bool canBrowse: hasFiles && !liveAccount.sharedUploading &&
        liveAccount.queuedUploadFolderId === "" && liveAccount.canMutate && folderReady

    function loadFolder() {
        if (status !== PageStatus.Active || !hasFiles || liveAccount.sharedUploading ||
            !liveAccount.active || liveAccount.busy || folderReady || requested)
            return
        requested = true
        if (destinationId) liveAccount.revisitFolder(destinationId)
        else liveAccount.root()
    }

    onDestinationIdChanged: {
        requested = false
        loadFolder()
    }
    onStatusChanged: if (status === PageStatus.Active) loadFolder()
    Connections { target: liveAccount; onChanged: page.loadFolder() }

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaListView {
        id: folders
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        clip: true
        model: page.folderReady && page.hasFiles && liveAccount.queuedUploadFolderId === "" ?
            liveAccount.entries.filter(function(entry) { return entry.directory }) : []

        header: Column {
            width: folders.width
            spacing: Theme.paddingSmall
            PageHeader {
                title: qsTr("Upload to DriveFish for MEGA")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page.hasFiles
                text: liveAccount.sharedFileNames.join("\n")
                textFormat: Text.PlainText
                maximumLineCount: 3
                elide: Text.ElideRight
                wrapMode: Text.Wrap
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: text !== ""
                text: liveAccount.sharedUploadMessage
                textFormat: Text.PlainText
                color: app.accent
                wrapMode: Text.Wrap
            }
            ProgressBar {
                width: parent.width
                visible: liveAccount.sharedUploading && liveAccount.transferring
                minimumValue: 0
                maximumValue: 100
                value: Math.max(0,liveAccount.transferPercent)
                valueText: liveAccount.transferDetail
            }
            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: page.hasFiles && !page.folderReady && liveAccount.busy
                visible: running
            }
            HubRow {
                visible: page.hasFiles && page.folderReady
                kind: "folder"
                title: qsTr("Destination")
                detail: liveAccount.driveTitle
                enabled: false
                arrow: false
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Upload here")
                visible: page.hasFiles && page.folderReady
                enabled: liveAccount.canMutate && !liveAccount.sharedUploading
                onClicked: liveAccount.sendSharedFiles(liveAccount.folderId)
            }
            HubRow {
                visible: page.canBrowse && liveAccount.hasParent
                kind: "back"
                title: qsTr("Parent folder")
                onClicked: page.folderId = liveAccount.parentId
            }
            HubRow {
                visible: page.hasFiles && !page.folderReady && liveAccount.active &&
                    !liveAccount.sharedUploading && !liveAccount.busy
                kind: "sync"
                title: qsTr("Retry loading the folder")
                onClicked: {
                    page.requested = false
                    page.loadFolder()
                }
            }
        }

        delegate: HubRow {
            kind: "folder"
            title: modelData.name
            enabled: page.canBrowse
            onClicked: {
                page.folderId = modelData.id
                folders.positionViewAtBeginning()
            }
        }

        footer: Column {
            width: folders.width
            spacing: Theme.paddingSmall
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.paddingSmall
                visible: page.canBrowse && (liveAccount.hasPrevious || liveAccount.hasNext)
                Button { text: qsTr("Previous"); enabled: liveAccount.hasPrevious; onClicked: liveAccount.previous() }
                Button { text: qsTr("Next"); enabled: liveAccount.hasNext; onClicked: liveAccount.next() }
            }
            HubRow {
                visible: page.hasFiles && !liveAccount.sharedUploading
                kind: "close"
                title: qsTr("Discard shared files")
                onClicked: liveAccount.discardSharedFiles()
            }
        }
        VerticalScrollDecorator {}
    }
}
