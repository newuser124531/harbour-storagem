import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

Page {
    id: page
    property var entry: ({id: "", name: "", directory: false, detail: ""})
    readonly property var info: liveAccount.nodeInfoId === entry.id ? liveAccount.nodeInfo : ({})
    readonly property bool editable: info.access === "OWNER" || info.access === "OUTGOING"
    readonly property bool offline: liveAccount.offlineCopies.some(function(copy) {
        return copy.id === entry.id && !copy.localEdit
    })
    Component.onCompleted: liveAccount.fetchNodeInfo(entry.id)
    Connections {
        target: liveAccount
        onClearInput: if (!liveAccount.sessionActive) page.entry = ({id: "", name: "", directory: false, detail: ""})
    }

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: contents.height + Theme.paddingLarge
        PullDownMenu {
            MenuItem {
                text: qsTr("Refresh file details")
                enabled: liveAccount.active && !liveAccount.busy && liveAccount.viewMode !== "RUBBISH"
                onClicked: liveAccount.fetchNodeInfo(entry.id)
            }
        }
        Column {
            id: contents
            width: parent.width
            spacing: Theme.paddingSmall
            PageHeader { title: qsTr("Details") }
            HubRow { kind: Layout.fileKind(entry); title: entry.name; detail: entry.detail; arrow: false; enabled: false }
            SectionHeader { text: qsTr("Information") }
            DetailItem { label: qsTr("Type"); value: entry.directory ? qsTr("Folder") : qsTr("File") }
            HubRow {
                visible: !!page.info.path || liveAccount.viewMode === ""
                kind: "folder"
                title: qsTr("Location")
                detail: page.info.path || liveAccount.driveTitle
                arrow: false
                enabled: false
            }
            DetailItem { visible: !!entry.modifiedText; label: qsTr("Modified"); value: entry.modifiedText || "" }
            DetailItem {
                visible: !!page.info.access
                label: qsTr("Access")
                value: page.info.access === "OUTGOING" ? qsTr("Shared with others") :
                       page.info.access === "OWNER" ? qsTr("Owned by you") :
                       page.info.access === "FULL" ? qsTr("Full access") :
                       page.info.access === "WRITE" ? qsTr("Read and write") : qsTr("Read only")
            }
            DetailItem { visible: !!page.info.linked; label: qsTr("Public link"); value: qsTr("Active") }
            HubRow {
                kind: "document"; title: qsTr("Description")
                detail: page.info.description || ""
                visible: !!page.info.description
                arrow: false
                enabled: false
            }
            HubRow {
                visible: page.editable
                enabled: !liveAccount.busy
                kind: "edit"; title: qsTr("Edit description and colour label")
                onClicked: pageStack.push(Qt.resolvedUrl("EditNodeDetailsDialog.qml"), {
                    itemId: entry.id, initialDescription: page.info.description || "", initialLabel: page.info.label || 0
                })
            }
            DetailItem {
                label: qsTr("Offline copy")
                value: !liveAccount.offlineReady ? qsTr("Storage locked") : page.offline ? qsTr("Encrypted on this device") : qsTr("Cloud only")
            }
            HubRow {
                visible: page.offline
                kind: "download"
                title: qsTr("View offline copy")
                onClicked: app.showOffline(entry.id)
            }
        }
        VerticalScrollDecorator {}
    }
}
