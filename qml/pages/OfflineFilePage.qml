import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property var entry: ({})
    property bool details: false
    property string exportedName
    readonly property bool ready: liveAccount.offlineReady && !liveAccount.syncing && !!entry.copy
    readonly property bool fromCloud: liveAccount.offlineCopies.some(function(copy) {
        return copy.id === entry.copy && !copy.localEdit
    })

    Connections {
        target: liveAccount
        onChanged: if (!liveAccount.offlineReady) { page.entry = ({}); page.exportedName = "" }
        onOfflineExported: if (objectId === page.entry.id) page.exportedName = filename
    }

    RemorsePopup { id: remorse }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: content.height + Theme.paddingMedium
        Column {
            id: content
            width: parent.width
            spacing: app.units(5 * app.density)

            WorkspaceHeading { title: page.details ? qsTr("Details") : qsTr("Actions"); backButton: true }
            Label {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                text: page.entry.name || ""
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                font.pixelSize: app.fileTitleSize
                font.weight: Font.DemiBold
            }
            Label {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                text: page.details && page.entry.path && page.entry.path.length > 1 ?
                      page.entry.path.join("/") : page.entry.detail || ""
                font.pixelSize: app.fileMetaSize
                color: app.muted
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                visible: text !== ""
            }
            Column {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                spacing: app.units(2)
                visible: !page.details

                HubRow {
                    compactAction: true; arrow: false
                    kind: "info"; title: qsTr("Details")
                    enabled: page.ready
                    onClicked: pageStack.push(Qt.resolvedUrl("OfflineFilePage.qml"), {entry: page.entry, details: true})
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "document"; title: qsTr("Preview in Newuser Storage M")
                    visible: !page.entry.directory && !!page.entry.previewable
                    enabled: page.ready
                    onClicked: liveAccount.previewOffline(page.entry.copy, page.entry.id)
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "document"; title: qsTr("Open with…")
                    visible: !page.entry.directory
                    enabled: page.ready
                    onClicked: liveAccount.openWithOffline(page.entry.copy, page.entry.id)
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "download"
                    title: qsTr("Save a copy")
                    visible: !page.entry.directory
                    enabled: page.ready
                    onClicked: liveAccount.exportOffline(page.entry.copy, page.entry.id)
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "link"; title: qsTr("Export and share")
                    visible: !page.entry.directory
                    enabled: page.ready
                    onClicked: liveAccount.shareOffline(page.entry.copy, page.entry.id)
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "edit"; title: qsTr("Save edited copy to vault")
                    visible: !page.entry.directory
                    enabled: page.ready
                    onClicked: pageStack.push(Qt.resolvedUrl("SaveEditDialog.qml"), {initialName: page.exportedName})
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "upload"; title: qsTr("Upload edit as a new cloud version")
                    visible: !page.entry.directory && liveAccount.active && page.fromCloud
                    enabled: page.ready && liveAccount.canSync
                    onClicked: pageStack.push(Qt.resolvedUrl("SaveEditDialog.qml"), {
                        initialName: page.exportedName, writeBack: true,
                        copyId: page.entry.copy, objectId: page.entry.id
                    })
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "sync"; title: qsTr("Sync now")
                    visible: !!page.entry.root && page.fromCloud
                    enabled: page.ready && liveAccount.canSync
                    onClicked: liveAccount.syncOffline(page.entry.copy)
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "download"; title: qsTr("Export folder to Downloads")
                    visible: !!page.entry.root && !!page.entry.directory
                    enabled: page.ready
                    onClicked: remorse.execute(qsTr("Exporting offline folder"), function() {
                        if (page.ready) liveAccount.exportOfflineFolder(page.entry.copy)
                    })
                }
                HubRow {
                    compactAction: true; arrow: false
                    kind: "trash"; title: qsTr("Remove offline copy")
                    visible: !!page.entry.root
                    enabled: page.ready
                    destructive: true
                    onClicked: remorse.execute(qsTr("Removing offline copy"), function() {
                        if (!page.ready) return
                        liveAccount.removeOffline(page.entry.copy)
                        pageStack.pop()
                    })
                }
            }
            Label {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                text: liveAccount.status
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                visible: !page.details && text !== ""
            }
        }
        VerticalScrollDecorator {}
    }
}
