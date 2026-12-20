import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string mountPath: ""
    property string expandedPair: ""

    Timer {
        interval: 2000
        repeat: true
        running: page.status === PageStatus.Active
        triggeredOnStart: true
        onTriggered: page.mountPath = liveAccount.availableDriveMount()
    }

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            spacing: Theme.paddingSmall
            PageHeader { title: qsTr("Browse Drive from Files") }
            HubRow {
                kind: "folder"
                title: qsTr("Live MEGA Drive")
                detail: page.mountPath
                visible: page.mountPath !== ""
                onClicked: liveAccount.openDriveMount()
            }
            HubRow {
                kind: "copy"
                title: qsTr("Copy folder path")
                visible: page.mountPath !== ""
                onClicked: liveAccount.copyDrivePath(true)
            }
            SectionHeader { text: qsTr("Local folder") }
            HubRow {
                kind: "folder"
                title: qsTr("Open local folder")
                detail: liveAccount.driveFilesPath
                visible: liveAccount.driveFilesPath !== ""
                onClicked: liveAccount.openSyncDirectory(liveAccount.driveFilesRule)
            }
            HubRow {
                kind: "copy"
                title: qsTr("Copy folder path")
                visible: liveAccount.driveFilesPath !== ""
                onClicked: liveAccount.copyDrivePath(false)
            }
            HubRow {
                kind: "sync"
                title: qsTr("Sync now")
                visible: liveAccount.driveFilesRule !== ""
                enabled: liveAccount.canSync
                onClicked: liveAccount.runSyncPair(liveAccount.driveFilesRule)
            }
            HubRow {
                kind: "download"
                title: qsTr("Download-only sync")
                visible: liveAccount.driveFilesRule === ""
                enabled: liveAccount.canSync && liveAccount.cloudDriveRoot !== ""
                onClicked: pageStack.push(Qt.resolvedUrl("SyncConfigDialog.qml"), {
                    folderId: liveAccount.cloudDriveRoot, initialMode: 3, driveMirror: true
                })
            }
            HubRow {
                kind: "folder"
                title: qsTr("Choose cloud folder")
                enabled: liveAccount.canSync
                onClicked: pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {destinationMode: "mirror"})
            }
            Repeater {
                model: liveAccount.syncPairs.filter(function(pair) {
                    return !pair.camera && !pair.uploadOnly && pair.id !== liveAccount.driveFilesRule
                })
                delegate: Column {
                    width: body.width
                    property var pair: modelData
                    HubRow {
                        kind: "folder"
                        title: pair.name
                        detail: pair.local
                        onClicked: page.expandedPair = page.expandedPair === pair.id ? "" : pair.id
                    }
                    Column {
                        width: parent.width
                        visible: page.expandedPair === pair.id
                        HubRow {
                            kind: "folder"
                            title: qsTr("Open local folder")
                            onClicked: liveAccount.openSyncDirectory(pair.id)
                        }
                        HubRow {
                            kind: "copy"
                            title: qsTr("Copy folder path")
                            onClicked: liveAccount.copySyncPath(pair.id)
                        }
                        HubRow {
                            kind: "sync"
                            title: qsTr("Sync now")
                            enabled: liveAccount.canSync
                            onClicked: liveAccount.runSyncPair(pair.id)
                        }
                    }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
