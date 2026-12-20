import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

WorkspacePage {
    id: page
    resumeSource: Qt.resolvedUrl("SyncsPage.qml")
    resumeProperties: ({cameraOnly: cameraOnly})
    property bool cameraOnly: false
    property string selectedRule: ""
    readonly property var visiblePairs: liveAccount.syncPairs.filter(function(pair) { return !page.cameraOnly || pair.camera })
    RemorsePopup { id: remove }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: page.tabBottomInset }
        contentHeight: content.height + Theme.paddingLarge
        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            MenuItem {
                text: page.cameraOnly ? qsTr("Add camera backup") : qsTr("Set up sync")
                enabled: liveAccount.canSync
                onClicked: pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {
                    destinationMode: page.cameraOnly ? "camera" : "sync"
                })
            }
            MenuItem {
                text: qsTr("Automatic sync settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SyncSettingsPage.qml"))
            }
            MenuItem {
                text: qsTr("Stop current sync")
                visible: liveAccount.syncing
                onClicked: liveAccount.pauseCurrentSync()
            }
        }
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingSmall
            WorkspaceHeading { title: page.cameraOnly ? qsTr("Camera backup") : qsTr("Sync and backup"); pulley: true; backButton: true }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: liveAccount.syncing ? liveAccount.status :
                    !liveAccount.offlineReady ? qsTr("Unlock remembered sign-in to manage sync.") :
                    !page.visiblePairs.length && page.cameraOnly ? qsTr("Choose where to back up photos and videos from your camera roll.") :
                    !page.visiblePairs.length ? qsTr("Open a folder in Drive and choose Folder actions to set up sync.") :
                    liveAccount.status
                wrapMode: Text.Wrap
            }
            HubRow {
                visible: !page.cameraOnly
                kind: "sync"
                title: qsTr("Set up sync")
                enabled: liveAccount.canSync
                onClicked: pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {destinationMode: "sync"})
            }
            HubRow {
                kind: "image"
                title: page.cameraOnly ? qsTr("Add camera backup") : qsTr("Camera backup")
                enabled: !page.cameraOnly || liveAccount.canSync
                onClicked: {
                    if (page.cameraOnly)
                        pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {destinationMode: "camera"})
                    else
                        pageStack.push(Qt.resolvedUrl("SyncsPage.qml"), {cameraOnly: true})
                }
            }
            HubRow {
                kind: "folder"
                title: qsTr("Browse Drive from Files")
                detail: liveAccount.driveFilesPath || liveAccount.driveMountPath || qsTr("Download-only sync")
                visible: !page.cameraOnly && (liveAccount.driveMountPath !== "" ||
                    (liveAccount.cloudDriveRoot !== "" && liveAccount.offlineReady))
                enabled: !liveAccount.busy && (liveAccount.driveMountPath !== "" || liveAccount.canSync)
                onClicked: pageStack.push(Qt.resolvedUrl("DriveFilesPage.qml"))
            }
            Repeater {
                model: page.visiblePairs
                delegate: Column {
                    width: content.width
                    property var pair: modelData
                    HubRow {
                        kind: pair.camera ? "image" : "sync"
                        title: pair.name
                        detail: pair.conflicts ? qsTr("%1 conflicts to review").arg(pair.conflicts) :
                                pair.paused ? qsTr("Paused") :
                                pair.camera ? qsTr("Camera backup") :
                                pair.downloadOnly ? qsTr("Download-only sync") :
                                pair.uploadOnly ? qsTr("Upload-only backup") : qsTr("Two-way sync")
                        onClicked: page.selectedRule = page.selectedRule === pair.id ? "" : pair.id
                    }
                    Column {
                        width: parent.width
                        visible: page.selectedRule === pair.id
                        Label {
                            x: Theme.horizontalPageMargin
                            width: parent.width - 2*x
                            text: pair.local
                            textFormat: Text.PlainText
                            wrapMode: Text.WrapAnywhere
                        }
                        HubRow {
                            kind: "sync"; title: qsTr("Sync now")
                            enabled: liveAccount.canSync
                            onClicked: liveAccount.runSyncPair(pair.id)
                        }
                        HubRow {
                            kind: "folder"; title: qsTr("Open local folder")
                            visible: !pair.camera
                            onClicked: liveAccount.openSyncDirectory(pair.id)
                        }
                        HubRow {
                            kind: "folder"; title: qsTr("Open cloud folder")
                            enabled: !liveAccount.busy && liveAccount.active && !!pair.cloud
                            onClicked: pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {folder: pair.cloud, title: pair.name})
                        }
                        HubRow {
                            kind: "settings"; title: pair.camera ? qsTr("Camera backup options") : qsTr("Schedule and exclusions")
                            enabled: liveAccount.canSync
                            onClicked: pageStack.push(Qt.resolvedUrl("SyncOptionsDialog.qml"), {pair: pair})
                        }
                        HubRow {
                            kind: "move"; title: qsTr("Change cloud destination")
                            visible: pair.camera
                            enabled: liveAccount.canSync
                            onClicked: pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {
                                destinationMode: "camera", cameraRule: pair.id
                            })
                        }
                        HubRow {
                            kind: "list"; title: qsTr("Sync history")
                            enabled: liveAccount.offlineReady
                            onClicked: pageStack.push(Qt.resolvedUrl("SyncHistoryPage.qml"), {
                                ruleId: pair.id, folderName: pair.name
                            })
                        }
                        HubRow {
                            kind: "settings"; title: pair.paused ? qsTr("Resume automatic sync") : qsTr("Pause automatic sync")
                            enabled: liveAccount.canSync
                            onClicked: liveAccount.setSyncPairPaused(pair.id, !pair.paused)
                        }
                        HubRow {
                            kind: "trash"; title: qsTr("Remove sync pair")
                            enabled: liveAccount.canSync
                            onClicked: {
                                var id = pair.id
                                remove.execute(qsTr("Removing sync pair"), function() { liveAccount.removeSyncPair(id) })
                            }
                        }
                    }
                }
            }
            WorkspaceSection { visible: !page.cameraOnly && liveAccount.syncConflicts.length > 0; text: qsTr("Files to review") }
            Repeater {
                model: page.cameraOnly ? [] : liveAccount.resolvableConflicts
                delegate: HubRow {
                    kind: "sync"; title: modelData.path; detail: modelData.deletion ? qsTr("Review deletion") : qsTr("Resolve conflict")
                    enabled: liveAccount.canSync
                    onClicked: pageStack.push(Qt.resolvedUrl("SyncConflictDialog.qml"), {path: modelData.path, ruleId: modelData.rule, deletion: modelData.deletion,
                        deletedLocally: modelData.deletedLocally, downloadOnly: modelData.downloadOnly,
                        localBytes: modelData.localBytes, cloudBytes: modelData.cloudBytes,
                        localModified: modelData.localModified, cloudModified: modelData.cloudModified})
                }
            }
            Repeater {
                model: page.cameraOnly ? [] : liveAccount.syncConflicts
                delegate: Label {
                    x: Theme.horizontalPageMargin
                    width: content.width - 2*x
                    text: modelData
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
