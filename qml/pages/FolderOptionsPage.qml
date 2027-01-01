import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string folderId
    property string folderName
    property bool rootFolder: false
    property Item folderPage
    readonly property bool folderCurrent: liveAccount.folderId === folderId && liveAccount.viewMode === ""

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: contents.height + Theme.paddingLarge
        Column {
            id: contents
            width: parent.width
            WorkspaceHeading { title: qsTr("Folder actions"); description: page.folderName; backButton: true }
            HubRow {
                visible: !page.rootFolder
                kind: "edit"
                title: qsTranslate("FileActionDialog", "Rename")
                enabled: page.folderCurrent && liveAccount.canMutate
                onClicked: pageStack.replace(Qt.resolvedUrl("FileActionDialog.qml"), {
                    operation: "folderRename", itemId: page.folderId, itemName: page.folderName, folderPage: page.folderPage
                })
            }
            HubRow {
                visible: !page.rootFolder
                kind: "download"
                title: qsTr("Make folder available offline")
                detail: liveAccount.offlineReady ? "" : qsTr("Unlock encrypted offline storage first")
                enabled: page.folderCurrent && liveAccount.canSync
                onClicked: {
                    liveAccount.pinCurrentFolder()
                    app.showOffline()
                }
            }
            HubRow {
                visible: !page.rootFolder
                kind: "download"
                title: qsTr("Download folder")
                enabled: page.folderCurrent && liveAccount.canMutate
                onClicked: pageStack.replace(Qt.resolvedUrl("FolderTransferDialog.qml"), {
                    folderId: page.folderId, folderName: page.folderName
                })
            }
            HubRow {
                visible: !page.rootFolder
                kind: "sync"
                title: qsTr("Set up sync")
                enabled: page.folderCurrent && liveAccount.canSync
                onClicked: pageStack.replace(Qt.resolvedUrl("SyncConfigDialog.qml"), {folderId: page.folderId})
            }
            HubRow {
                visible: !page.rootFolder
                kind: "upload"
                title: qsTr("File Requests")
                enabled: page.folderCurrent && liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("FileRequestsPage.qml"), {
                    folderId: page.folderId, folderName: page.folderName
                })
            }
            HubRow {
                visible: !page.rootFolder
                kind: "link"
                title: qsTr("Import MEGA link")
                enabled: page.folderCurrent && liveAccount.canMutate
                onClicked: pageStack.replace(Qt.resolvedUrl("CloudActionDialog.qml"),
                                             {importing: true, targetName: page.folderName})
            }
            HubRow {
                visible: !page.rootFolder
                kind: "trash"
                destructive: true
                title: qsTranslate("ItemActionsPage", "Move to Rubbish Bin")
                enabled: page.folderCurrent && liveAccount.canMutate
                onClicked: pageStack.replace(Qt.resolvedUrl("FileActionDialog.qml"), {
                    operation: "folderTrash", itemId: page.folderId, itemName: page.folderName, folderPage: page.folderPage
                })
            }
        }
        VerticalScrollDecorator {}
    }
}
