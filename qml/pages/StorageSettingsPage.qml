import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            WorkspaceHeading { title: qsTr("Storage"); backButton: true }
            HubRow {
                kind: "download"
                title: qsTr("Default download folder")
                detail: uiPrefs.downloadFolder || qsTr("Downloads")
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {
                    pickedFolder: function(path) { return liveAccount.setDefaultStorageFolder(false, path) }
                })
            }
            HubRow {
                kind: "sync"
                title: qsTr("Default sync folder")
                detail: uiPrefs.syncFolder || qsTr("Documents/DriveFishForMega")
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {
                    pickedFolder: function(path) { return liveAccount.setDefaultStorageFolder(true, path) }
                })
            }
            Label {
                x: app.workspaceMargin
                width: parent.width - 2*x
                text: qsTr("DriveFish creates a subfolder here for each new sync pair unless you choose a folder when setting it up.")
                color: app.muted
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
            }
            HubRow {
                kind: "back"; title: qsTr("Reset default folders")
                visible: uiPrefs.downloadFolder !== "" || uiPrefs.syncFolder !== ""
                onClicked: {
                    liveAccount.setDefaultStorageFolder(false, "")
                    liveAccount.setDefaultStorageFolder(true, "")
                }
            }
            HubRow {
                kind: "storage"; title: qsTr("Offline storage")
                detail: liveAccount.offlineReady ? liveAccount.offlineUsageText : qsTr("Unlock offline storage")
                enabled: liveAccount.offlineReady && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("OfflineLimitDialog.qml"))
            }
        }
        VerticalScrollDecorator {}
    }
}
