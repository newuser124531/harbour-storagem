import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string itemId
    property string folderName
    readonly property bool loaded: liveAccount.folderAccessReady && liveAccount.folderAccessId === itemId

    function refresh() {
        if (itemId && liveAccount.active && !liveAccount.busy) liveAccount.fetchFolderAccess(itemId)
    }
    function roleName(role) {
        if (role === "WRITE") return qsTr("Read and write")
        if (role === "FULL") return qsTr("Full access")
        return qsTr("Read only")
    }

    Component.onCompleted: refresh()
    Connections {
        target: liveAccount
        onClearInput: if (!liveAccount.sessionActive) { page.itemId = ""; page.folderName = "" }
    }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaListView {
        id: list
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        clip: true
        model: page.loaded ? liveAccount.folderAccess : []
        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            MenuItem { text: qsTr("Refresh"); enabled: !liveAccount.busy; onClicked: page.refresh() }
        }
        header: Column {
            width: list.width
            spacing: Theme.paddingMedium
            WorkspaceHeading { title: qsTr("Folder access"); description: page.folderName; pulley: true; backButton: true }
            ActionControl {
                x: Theme.horizontalPageMargin
                text: qsTr("Invite someone")
                kind: "user"
                primary: true
                enabled: liveAccount.active && !liveAccount.busy && page.itemId !== ""
                onClicked: pageStack.push(Qt.resolvedUrl("CloudActionDialog.qml"),
                                          {itemId: page.itemId, targetName: page.folderName})
            }
            SectionHeader { visible: list.count > 0; text: qsTr("People with access") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: list.count === 0 || (!liveAccount.busy && liveAccount.status !== "")
                text: liveAccount.busy ? qsTr("Loading access…") :
                      liveAccount.status !== "" ? liveAccount.status :
                      page.loaded ? qsTr("No invitations or direct access.") : qsTr("Pull down to reload access.")
                textFormat: Text.PlainText
                color: app.muted
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
            }
        }
        delegate: HubRow {
            width: list.width
            kind: "user"
            title: modelData.email
            detail: modelData.pending ? qsTr("Invitation pending · %1").arg(page.roleName(modelData.access)) :
                                        page.roleName(modelData.access)
            enabled: !liveAccount.busy
            onClicked: pageStack.push(Qt.resolvedUrl("FolderMemberDialog.qml"),
                                     {itemId: page.itemId, email: modelData.email, initialRole: modelData.access})
        }
        footer: Row {
            spacing: Theme.paddingMedium
            visible: liveAccount.accessPage > 0 || liveAccount.moreAccessMembers
            ActionControl {
                text: qsTr("Previous")
                enabled: !liveAccount.busy && liveAccount.accessPage > 0
                onClicked: liveAccount.fetchFolderAccess(page.itemId, liveAccount.accessPage - 1)
            }
            ActionControl {
                text: qsTr("Next")
                enabled: !liveAccount.busy && liveAccount.moreAccessMembers
                onClicked: liveAccount.fetchFolderAccess(page.itemId, liveAccount.accessPage + 1)
            }
        }
        VerticalScrollDecorator {}
    }
}
