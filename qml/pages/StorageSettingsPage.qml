import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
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
                detail: uiPrefs.syncFolder || qsTr("Documents/Newuser Storage M")
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {
                    pickedFolder: function(path) { return liveAccount.setDefaultStorageFolder(true, path) }
                })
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

            WorkspaceSection { text: qsTr("Transfers") }
            HubRow {
                kind: "settings"
                title: qsTr("Transfer speed limits")
                onClicked: pageStack.push(Qt.resolvedUrl("TransferLimitsDialog.qml"))
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Manual transfers on Wi-Fi only")
                checked: uiPrefs.wifiTransfers
                onCheckedChanged: if (checked !== uiPrefs.wifiTransfers) uiPrefs.wifiTransfers = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Continue queue after a failed transfer")
                checked: uiPrefs.skipFailedTransfers
                onCheckedChanged: if (checked !== uiPrefs.skipFailedTransfers) uiPrefs.skipFailedTransfers = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Parallel queue transfers")
                checked: uiPrefs.parallelTransfers
                onCheckedChanged: if (checked !== uiPrefs.parallelTransfers) uiPrefs.parallelTransfers = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Keep download progress")
                checked: uiPrefs.resumeQueuedDownloads
                onCheckedChanged: if (checked !== uiPrefs.resumeQueuedDownloads) uiPrefs.resumeQueuedDownloads = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Keep upload progress")
                checked: uiPrefs.resumeQueuedUploads
                onCheckedChanged: if (checked !== uiPrefs.resumeQueuedUploads) uiPrefs.resumeQueuedUploads = checked
            }
        }
        VerticalScrollDecorator {}
    }
}
